#pragma once
#include "client/equipment.hpp"
#include "sim/ragdoll.hpp"

namespace lb::gfx
{
inline constexpr const char *outfits[kBuildCount] = {
    "art/outfits/Light.glb", "art/outfits/Medium.glb", "art/outfits/Heavy.glb"
};

// Maps the rest space of the FBX to a live pose in world units. The gun
// and the skinned gloves use the same anchors even while sprinting.
struct SkinTransform
{
    Vec3 origin;
    Mat3 basis;
    Vec3 point(Vec3 p) const { return origin + basis * p; }
};
struct OutfitPose
{
    std::array<SkinTransform,rig::Count> joint;
    SkinTransform weapon;
};
OutfitPose dress(const rig::Pose &pose, Build build, Mat3 carry, const WeaponFit *gun, float reload = 0);
} // namespace lb::gfx
