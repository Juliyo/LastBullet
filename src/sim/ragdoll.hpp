#pragma once
// Anatomical pose shared by the animation sampler and BulletDynamics.
// Transforms and joints are in world space, lengths in game units.
#include "core/math.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace lb
{
struct MapData;
class Structure;
namespace rig
{
enum Bone
{
    Hips,
    Chest,
    Head,
    UpperL,
    UpperR,
    LowerL,
    LowerR,
    HandL,
    HandR,
    ThighL,
    ThighR,
    ShinL,
    ShinR,
    BootL,
    BootR,
    Count
};
inline constexpr float scale = .023f; // cm in the original character artwork
struct Segment
{
    Vec3 centre;
    Mat3 basis;
    Vec3 pivot; // joint with parent, in the animated pose
    float length = 0;
};
using Pose = std::array<Segment, Count>;
} // namespace rig

class RagdollWorld
{
    struct Impl;
    std::unique_ptr<Impl> impl;

  public:
    explicit RagdollWorld(const MapData &map);
    ~RagdollWorld();
    void spawn(int slot, const rig::Pose &pose, Vec3 velocity);
    bool active(int slot) const;
    void remove(int slot);
    void step(float dt);
    void read(int slot, rig::Pose &pose) const;
    void impulse(Vec3 origin, float magnitude);
    void setPanels(const std::vector<uint8_t> &integrity, const std::vector<float> &sunk);
    // The buildings that carry their own weight, as they stand now.
    void follow(const Structure &structure);
};
} // namespace lb
