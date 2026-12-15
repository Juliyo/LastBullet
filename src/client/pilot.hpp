#pragma once
#include "client/assets.hpp"
#include "sim/ragdoll.hpp"

namespace lb::gfx
{
// A transform in the original Y-up character frame. No skeleton files
// survived, but UV triangle order is stable across all seven vertex clips.
bool samplePilot(const VertexAnimation &clip, const VertexAnimation::Instance &pose, Vec3 feet, const Mat3 &facing,
                 rig::Pose &out);
std::vector<rig::Pose> bakePoses(const VertexAnimation &clip, VertexAnimation::Instance &inst);
} // namespace lb::gfx
