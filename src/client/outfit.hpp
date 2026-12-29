#pragma once
#include "client/equipment.hpp"
#include "client/skeleton.hpp"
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
    std::array<SkinTransform,kSkinJoints> joint; // the bones, then the two gloves
    SkinTransform weapon;
};
// The clothes on their skeleton: the body from the clips, standing as its
// stance says and bent to where it looks; weapon and gloves where the clips
// or the gameplay pose hold them, the arms reaching for the gloves.
OutfitPose dress(const AnimationLibrary &lib, Build build, const LocalPose &locals, const Stance &stance, const Gait &gait,
                 Vec3 feet, Mat3 facing, const rig::Pose &pose, Mat3 carry, const WeaponFit *gun, float reload = 0);
} // namespace lb::gfx
