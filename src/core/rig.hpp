#pragma once
// Anatomical pose of a pilot, shared by the animation sampler, the ragdolls
// and the bodies left behind. Transforms and joints are in world space,
// lengths in game units.
#include "core/math.hpp"

#include <array>

namespace lb::rig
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
} // namespace lb::rig
