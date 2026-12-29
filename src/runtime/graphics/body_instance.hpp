#pragma once

#include "core/rig.hpp"

namespace lb::gfx
{

// A pilot's body to draw as it is, with nobody in it.
struct BodyInstance
{
    rig::Pose pose{};
    int skin = 0;
};

} // namespace lb::gfx
