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

namespace lb
{
class PhysicsWorld;
}

namespace lb::gfx
{
// A value that follows another as a weight on a spring does. Exact for any
// frame time, so that it feels the same at 60 and at 300 frames.
struct Spring
{
    float value = 0, speed = 0;
    // `beats` a second; `damping` 1 comes back without passing over.
    void follow(float target, float beats, float damping, float dt);
};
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
    float stride = 0; // metres a loop of a walk or a run covers
    // When each foot comes down and leaves, as shares of the loop, and how far
    // into the library's own clip this one starts.
    std::array<float, 2> land{}, leave{};
    float lead = 0;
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
    int clavicle[2], upper[2], lower[2], hand[2], thigh[2], calf[2], foot[2], ball[2];
    int index[2], middle[2], pinky[2]; // the knuckles
};

using BodyPose = std::array<Frame3, kBones>;

// What the body does beyond its clips: metres of the clothes, model space.
struct Stance
{
    bool placed = false;       // false: just the clips
    float yaw = 0;             // the hips, to the left of where it aims
    float tip = 0, roll = 0;   // the whole body from the ankles, radians
    Vec3 pelvis;               // the hips moved
    std::array<Vec3, 2> ankle; // where each foot is
    std::array<Mat3, 2> tilt;  // and how the ground turns it
};
// The shortest rotation that takes a direction onto another.
Mat3 shortest(Vec3 from, Vec3 to);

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
    // The clips with the hips turned, leaning and moved; then the legs to
    // where the feet are.
    void stand(const BodyRig &rig, const LocalPose &locals, const Stance &stance, BodyPose &out) const;
    void plant(const Stance &stance, BodyPose &pose) const;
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
    float yaw = 0;       // where it aims in the world
    float turn = 0;      // how fast that turns, small and smooth
    Vec3 velocity;       // right, up, back: world units a second
    float rise = 0;      // up, world units a second
    float landed = 0;    // 0 to 1 in the frame it comes down
    float kick = 1;      // seconds since the second jump
    float recoil = 0;    // of the last round, 0 to 1
    Vec3 blow;           // of the last hit: pushes the chest, right, up, back
    bool kneel = false, dance = false;
    float reload = -1;   // how far into it, 0 to 1; under 0, not reloading
    bool dry = false;    // with nothing left in the weapon
    float draw = 0;      // 1 just as another weapon is picked, 0 once it is up
};

class BodyMotion
{
  public:
    LocalPose update(const AnimationLibrary &lib, Build build, const Gait &gait, Vec3 position, float time,
                     float dt, int slot, const PhysicsWorld *physics = nullptr);
    const Stance &feet() const
    {
        return stance;
    }

  private:
    bool started = false;
    Vec3 last{};
    bool back = false, flying = false;
    float phase = 0, aside = 0, legsYaw = 0, moving = 0, residue = 0, pace = 0;
    float airborne = 0, kicked = 1, kneeling = 0, knelt = 0;
    // What is left of the way it moved before, bone by bone.
    int mode = 0;
    float since = 9, fade = .2f;
    LocalPose shown;
    std::array<Quat, kBones> carried{};
    Vec3 carriedPelvis;
    // Weight.
    Vec3 lastVelocity, heave;
    Spring tip, roll, dip;
    // Turning on the spot, and where each foot holds.
    float hips = 0, turned = 0, idleFor = 0, stepping = 1, stepFrom = 0, stepTo = 0, stepYaw = 0;
    std::array<bool, 2> locked{};
    std::array<Vec3, 2> spot{}, slack{}, placed{}, from{};
    std::array<float, 2> ground{};
    float sunk = 0;
    Stance stance;
};
} // namespace lb::gfx
