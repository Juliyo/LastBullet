#pragma once
// The buildings of the heist arenas on screen. Each wall and floor is a single mesh
// welded from the pieces that are still standing, rebuilt when one breaks.
#include "client/assets.hpp"
#include "sim/world.hpp"
#include <map>
#include <utility>

namespace lb::gfx
{
class City
{
  public:
    struct Wreck // a piece that has just come down
    {
        Vec3 centre, half;
        Mat3 basis;
        bool floor = false, furnishing = false;
    };
    struct Rubble
    {
        Vec3 position, velocity, spin, size;
        float age = 0, life = 0, floor = 0, angle = 0;
        uint8_t kind = 0;
    };

    explicit City(ModelLibrary &models) : models(models)
    {
    }
    ~City();
    City(const City &) = delete;
    City &operator=(const City &) = delete;

    // Follows the state of the round. An empty list means nothing is broken.
    void sync(const MapData &map, const std::vector<uint8_t> &panels, const std::vector<float> &sunk,
              const PhysicsWorld *physics, float dt);
    void clear();

    // Meshes changed since the last call: whatever was cached is out of date.
    bool takeChange()
    {
        return std::exchange(changed, false);
    }
    std::vector<Wreck> takeWrecks()
    {
        return std::exchange(wrecks, {});
    }
    int integrity(int panel) const
    {
        return panel < 0 ? 2 : seen[size_t(panel)];
    }
    const std::vector<StaticModel> &walls() const
    {
        return welded;
    }
    struct Instance
    {
        Matrix transform;
        Vector4 sphere;
        int panel;
    };
    struct Batch
    {
        const StaticModel *model = nullptr;
        std::vector<Instance> instances;
    };
    const auto &fittings() const
    {
        return batches;
    }
    struct Cracked
    {
        const StaticModel *model;
        Matrix transform;
    };
    const std::vector<Cracked> &damaged() const
    {
        return cracked;
    }
    const std::vector<Rubble> &rubble() const
    {
        return pieces;
    }
    // Smoothed height that a loose prop has fallen so far.
    float drop(int loose) const
    {
        return loose >= 0 && size_t(loose) < fallen.size() ? fallen[size_t(loose)] : 0.f;
    }

  private:
    ModelLibrary &models;
    const MapData *current = nullptr;
    std::vector<uint8_t> seen; // 0 gone, 1 cracked, 2 whole
    std::vector<StaticModel> welded;
    std::map<std::string, Batch> batches;
    std::vector<int> owner; // whose colours each group wears
    std::vector<Cracked> cracked;
    std::vector<Rubble> pieces;
    std::vector<Wreck> wrecks;
    std::vector<float> fallen, speed;
    Random random{4711};
    size_t turn = 0;
    bool changed = false;

    const StaticModel *look(size_t cell) const;
    Matrix placement(size_t cell) const;
    void weld(size_t group);
    void shatter(size_t cell, const PhysicsWorld *physics);
};
} // namespace lb::gfx
