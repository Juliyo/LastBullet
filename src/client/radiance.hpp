#pragma once
// The indirect light of Haneul. Nearly everything there can fall, so nothing
// is baked on the walls: a grid of probes over the arena holds the light that
// arrives from each of six directions, traced against the same slabs that the
// server brings down. What a collapse opens is traced again on its own thread.
#include "sim/map.hpp"
#include "sim/structure.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <vector>

namespace lb::gfx
{
// What the tracer has to know of the look of things.
struct Bounce
{
    Vec3 albedo{.5f, .5f, .5f}, glow;
};
struct Daylight
{
    Vec3 sunDir, sunColor;                       // towards it, and what a surface facing it gets
    std::function<Vec3(Vec3)> sky;               // seen in that direction
    std::function<Bounce(int tone, int finish, int stuff)> look;
    Vec3 ground{.40f, .41f, .39f};               // what never falls
};

class Radiance
{
  public:
    struct Cells // of the grid, from low to high, the last one not included
    {
        int x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
        bool empty() const
        {
            return x0 >= x1 || y0 >= y1 || z0 >= z1;
        }
    };
    int nx = 0, ny = 0, nz = 0;
    Vec3 origin;                          // of the first probe
    Vec3 cell{2.4f, 2.375f, 2.4f};        // four to a storey
    std::array<std::vector<uint32_t>, 6> cube; // light over pi from +x -x +y -y +z -z, R11F G11F B10F
    // How far along each axis there is a wall before the next probe, 255: none.
    // The last byte is 0 where the probe is inside something solid.
    std::vector<uint32_t> links;

    void prepare(const MapData &map, const Structure &structure, Daylight light);
    bool ready() const
    {
        return !links.empty();
    }
    // Reads or writes all of it. The seal says what it was traced from.
    bool load(const std::filesystem::path &file, uint64_t seal);
    void save(const std::filesystem::path &file, uint64_t seal) const;
    static uint64_t seal(const MapData &map);

    // `gone` has one byte a chunk. Stops halfway when `stop` is set.
    void trace(Cells cells, std::span<const uint8_t> gone, int rays, int threads, const std::atomic<bool> *stop = nullptr);
    Cells around(Vec3 low, Vec3 high) const;
    Cells all() const
    {
        return {0, 0, 0, nx, ny, nz};
    }
    Vec3 at(Vec3 p, Vec3 n) const; // the nearest probe, for the tracer and the captures

  private:
    struct Panel
    {
        Vec3 corner, u, v, n;
        float size[3]{};
        int columns = 0, rows = 0, first = 0; // which chunk is where
        Bounce faces[3];                      // front, back, rim
        bool fixed = false;
    };
    struct Node
    {
        Vec3 low, high;
        int first = 0, count = 0; // count 0: the children are first and first + 1
    };
    struct Hit
    {
        float t = 1e9f;
        Vec3 n;
        const Bounce *look = nullptr;
        bool inside = false;
    };
    Daylight sun;
    std::vector<Panel> panels;
    std::vector<int> raster, order;
    std::vector<uint8_t> beside; // probes with something close by
    std::vector<Node> nodes;

    void split(int node, std::vector<Vec3> &low, std::vector<Vec3> &high);
    Hit cast(Vec3 from, Vec3 way, float reach, std::span<const uint8_t> gone, bool any) const;
    size_t index(int x, int y, int z) const
    {
        return size_t((z * ny + y) * nx + x);
    }
};
} // namespace lb::gfx
