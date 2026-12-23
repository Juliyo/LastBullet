#pragma once

#include "core/math.hpp"
#include <string>
#include <vector>

namespace lb::gfx
{

struct ModelInstance
{
    Vec3 position{};
    Mat3 basis{};
    Vec3 scale{1.f, 1.f, 1.f};
};

struct ModelBatch
{
    std::string modelPath{};    // This would ideally become "ModelHandle" instead of a string
    std::vector<ModelInstance> instances{};
};

} // namespace lb::gfx
