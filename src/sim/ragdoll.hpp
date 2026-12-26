#pragma once
// Falling pilots, in BulletDynamics.
#include "core/rig.hpp"
#include <cstdint>
#include <memory>
#include <vector>

namespace lb
{
struct MapData;
class Structure;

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
