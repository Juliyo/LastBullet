#pragma once
// The pilots' clothes on a real skeleton: the 65 bones of the Universal
// Animation Library (Quaternius, CC0), fitted to each build's clothes by
// tools/rig_outfits.py, and the library's clips that move it.
#include "sim/kit.hpp"
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace lb::gfx
{
inline constexpr int kBones = 65;
// Two more skin slots after the bones: the gloves, which the renderer puts
// on the weapon itself.
inline constexpr int kGloveL = 65, kGloveR = 66, kSkinJoints = 67;

struct Quat
{
    float x = 0, y = 0, z = 0, w = 1;
};
Mat3 toMat3(Quat q);
Quat nlerp(Quat a, Quat b, float t);

// A rigid transform: local axes and origin.
struct Frame3
{
    Mat3 basis;
    Vec3 origin;
    Vec3 point(Vec3 p) const
    {
        return origin + basis * p;
    }
    Frame3 operator*(const Frame3 &b) const
    {
        return {basis * b.basis, origin + basis * b.origin};
    }
    Frame3 inverse() const;
};
Mat3 transpose(const Mat3 &m);

// Local rotations of every bone and where the pelvis is, in the library's
// own units (the rig scales them).
struct LocalPose
{
    std::array<Quat, kBones> rotation;
    Vec3 pelvis;
};
LocalPose blend(const LocalPose &a, const LocalPose &b, float t);

struct Clip
{
    std::string name;
    int frames = 0;
    float fps = 30, length = 0;
    float stride = 0; // metres a loop of the library's walk or run covers
    std::vector<float> data;
};

// One build's skeleton in the rest space of its clothes (metres, -Z forward).
// How big each build's clothes are drawn: world units per metre across
// (bulk) and up (height), and the helmet and the gloves, which keep their
// own round proportions. The clothes were authored on a 1.85 m reference.
struct BuildShape
{
    float bulk, height, head, hands;
};
BuildShape buildShape(Build build);

// The skeleton fitted to one build's clothes. The build's width is set into
// the rest pose (bind), so the bones turn rigidly and the world scale is
// uniform: a wider or narrower body never shears as it moves. unbind takes
// a vertex of the clothes as authored to its bone; plain is the bind
// before the widening.
struct BodyRig
{
    float scale = 1; // library metres to clothes metres
    std::array<int, kBones> parent{};
    std::array<Vec3, kBones> offset{}, rest{};
    std::array<Frame3, kBones> bind{}, unbind{}, plain{};
};

// Bones by role; the same order for every build.
struct BoneIds
{
    int root, pelvis, spine1, spine2, spine3, neck, head;
    int clavicle[2], upper[2], lower[2], hand[2], thigh[2], calf[2], foot[2];
};

using BodyPose = std::array<Frame3, kBones>;

class AnimationLibrary
{
  public:
    // art/anim/ual.json and .bin, art/outfits/<Build>.rig.json.
    bool load(const std::filesystem::path &root = {});
    bool ready() const
    {
        return loaded;
    }
    const BodyRig &rig(Build b) const
    {
        return rigs[size_t(b)];
    }
    const BoneIds &ids() const
    {
        return bones;
    }
    const Clip *clip(std::string_view name) const;
    LocalPose sample(const Clip &clip, float phase, bool loop) const;
    // Model space of the clothes; descendants follow their parents.
    void forward(const BodyRig &rig, const LocalPose &pose, BodyPose &out) const;
    // Turns a bone and everything hanging from it about a point.
    void turn(BodyPose &pose, int bone, const Mat3 &r, Vec3 pivot) const;
    bool descends(int bone, int ancestor) const
    {
        return below[size_t(bone)][size_t(ancestor)];
    }
    // The weapon's axes in the right hand's, as the armed clips (Rifle_*,
    // Aim_*) hold it; hasGrip is false with clips baked before them.
    // Each build's own, with its own armed clips (<Build>:Rifle_*), when
    // they were baked.
    Mat3 grip(Build build) const
    {
        return toMat3(fitted[size_t(build)] ? buildGrip[size_t(build)] : gripRotation);
    }
    bool ownClips(Build build) const
    {
        return fitted[size_t(build)];
    }
    bool hasGrip() const
    {
        return gripped;
    }

  private:
    bool loaded = false;
    bool gripped = false;
    Quat gripRotation{};
    std::array<bool, kBuildCount> fitted{};
    std::array<Quat, kBuildCount> buildGrip{};
    std::array<BodyRig, kBuildCount> rigs{};
    std::vector<Clip> clips;
    std::array<std::string, kBones> names;
    std::array<std::array<bool, kBones>, kBones> below{};
    BoneIds bones{};
};

// The clips a pilot plays, chosen and blended from its locomotion.
struct Gait
{
    float run = 0, sprint = 0, flight = 0, arc = 0, crouch = 0, pitch = 0, aim = 0;
    float lowered = 0; // on the move and not shooting: the weapon at low ready
    Vec3 travel{0, 0, -1};
    float speed = 0; // world units per second
    bool armed = true;
};

class BodyMotion
{
  public:
    LocalPose update(const AnimationLibrary &lib, Build build, const Gait &gait, Vec3 position, float time,
                     float dt, int slot);
    float legYaw() const
    {
        return legs;
    }

  private:
    bool started = false;
    Vec3 last{};
    float walkPhase = 0, legs = 0, back = 0;
};
} // namespace lb::gfx
