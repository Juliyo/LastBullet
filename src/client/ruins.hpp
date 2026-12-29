#pragma once
// Draws the buildings of the structural simulation. All the chunks of one are
// a single mesh whose vertices know their chunk; where each chunk is, and how
// damaged, goes in a small texture. Lumps of rubble, bent bars and planted
// charges share another mesh and the same texture.
#include "client/effects.hpp"
#include "sim/physics.hpp"
#include <memory>
#include <utility>
#include <vector>

namespace lb
{
class Worker;
}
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

    struct Part // a block of a building, or of the furniture
    {
        std::vector<int> chunks, movers;
        Mesh skin{}, panes{};   // what is seen of it when whole
        Mesh flesh{}, shards{}; // and the broken faces, once there are any
        Vec3 low, high; // as built
        Vec3 middle;    // and with what has fallen from it
        float radius = 0;
        float rest = 9; // since anything of it last moved
        bool broken = false, furniture = false, asked = false;
        unsigned baked = 0; // the maps of still shadows that have it

        void bound(Vec3 a, Vec3 b)
        {
            middle = (a + b) * .5f;
            radius = (b - a).length() * .5f;
        }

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
    // The still shadows of map 0 (all of it) or 1 (around the player) are being
    // drawn again: with the blocks at rest, which until next time are its own.
    void bake(int map);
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
        float due = 0;   // time that has gone by since it was moved
    };
    static constexpr int kLumps = 700, kRods = 520, kCharges = 24, kRow = 256;

    const MapData *source = nullptr;
    const Structure *followed = nullptr;
    struct Site
    {
        std::vector<size_t> parts;
        uint32_t stamp = 0;
        int look = -1; // frames since something new was seen; none yet
    };
    std::vector<Site> sites; // the last one, the furniture
    std::vector<Part> parts;
    std::vector<size_t> waiting; // blocks just broken
    size_t carving = 0;
    std::vector<Structure::Chunk> shapes;
    Blueprint plan;
    std::unique_ptr<Flesh> carved;
    std::unique_ptr<Worker> carver;
    std::vector<Heap> heaps;
    Mesh scrap{}, yard{};
    int still = 0; // the entry of what never moves
    int turn = 0, beat = 0;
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
    void track(size_t site, const Structure &structure, float dt, float alpha);
    void settle(Part &part, bool moved, float dt);
    void open();
    bool write(int entry, const Mat3 &basis, Vec3 scale, Vec3 to, Vec3 origin, Vector4 extra);
    void lump(Vec3 at, Vec3 velocity, float size, Stuff stuff);
};
} // namespace lb::gfx
