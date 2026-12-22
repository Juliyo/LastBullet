#pragma once
// Draws the buildings of the structural simulation. All the chunks of one are
// a single mesh whose vertices know their chunk; where each chunk is, and how
// damaged, goes in a small texture. Lumps of rubble, bent bars and planted
// charges share another mesh and the same texture.
#include "client/effects.hpp"
#include "sim/physics.hpp"
#include <future>
#include <memory>
#include <vector>

namespace lb::gfx
{
class Ruins
{
    struct Flesh;

  public:
    Ruins();
    ~Ruins();
    Ruins(const Ruins &) = delete;
    Ruins &operator=(const Ruins &) = delete;

    // Follows the building: new events throw dust and lumps.
    void update(const MapData &map, const PhysicsWorld *physics, Effects &effects, float dt, float alpha);
    void clear(); // loose rubble only

    struct Part // a building, or all the furniture
    {
        std::vector<int> chunks, movers;
        Mesh skin{}, panes{};   // what is seen of it when whole
        Mesh flesh{}, shards{}; // and the broken faces, once there are any
        Vec3 middle;
        float radius = 0;
        float rest = 9; // since anything of it last moved
        uint32_t stamp = 0;
        int look = -1; // frames since something new was seen; none yet
        bool broken = false, ready = false;
        std::future<std::shared_ptr<Flesh>> coming;

        bool still() const
        {
            return rest > .7f;
        }
    };
    struct Heap // a square of the rubble that covers the ground
    {
        Mesh mesh{};
        Vec3 middle;
        uint32_t version = 0;
    };
    const std::vector<Part> &buildings() const
    {
        return parts;
    }
    const std::vector<Heap> &mounds() const
    {
        return heaps;
    }
    const Mesh &loose() const // lumps, bars and charges
    {
        return scrap;
    }
    const Mesh &ground() const
    {
        return yard;
    }
    // Something has started or stopped moving since the last call: whatever
    // was cached of the parts that stay still is out of date.
    bool takeChange()
    {
        return std::exchange(changed, false);
    }
    Texture palette() const
    {
        return places;
    }
    bool ready() const
    {
        return source != nullptr;
    }
    std::vector<Vec3> charges; // planted by the player
    bool strainView = false;

  private:
    struct Lump
    {
        Vec3 at, velocity, spin;
        float angle = 0, age = 0, life = 0, size = 0;
        Stuff stuff = Stuff::Concrete;
        bool resting = false;
        float check = 0; // until it makes sure of its support
    };
    static constexpr int kLumps = 700, kRods = 520, kCharges = 24, kRow = 256;

    const MapData *source = nullptr;
    const Structure *followed = nullptr;
    std::vector<Part> parts;
    std::vector<Heap> heaps;
    Mesh scrap{}, yard{};
    int still = 0; // the entry of what never moves
    int turn = 0;
    bool changed = false;
    std::vector<bool> dirty; // rows of the texture
    Texture places{};
    std::vector<Vector4> texels;
    int chunkCount = 0, rows = 0, nextLump = 0;
    std::vector<Lump> lumps;
    uint64_t seen = 0;
    Random random{4711};

    void build(const MapData &map, const Structure &structure);
    void unload();
    void pile(const Structure &structure);
    void track(size_t part, const Structure &structure, float dt, float alpha);
    bool write(int entry, const Mat3 &basis, Vec3 scale, Vec3 to, Vec3 origin, Vector4 extra);
    void lump(Vec3 at, Vec3 velocity, float size, Stuff stuff);
};
} // namespace lb::gfx
