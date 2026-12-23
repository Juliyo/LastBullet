#include "client/radiance.hpp"
#include <cstring>
#include <fstream>
#include <numeric>
#include <raylib.h>
#include <thread>

namespace lb::gfx
{
namespace
{
constexpr float kRaster = .6f; // of the chunks on each slab
constexpr uint32_t kFormat = 3;

uint32_t pack(Vec3 c)
{
    // Unsigned floats of 11, 11 and 10 bits: the top of a half.
    auto small = [](float v, int mantissa) {
        v = std::clamp(v, 0.f, 60000.f);
        if (v < 6.2e-5f)
        {
            return uint32_t(0);
        }
        uint32_t bits;
        std::memcpy(&bits, &v, 4);
        bits += uint32_t(1) << (22 - mantissa); // to the nearest
        return ((bits >> 23) - 112) << mantissa | (bits >> (23 - mantissa) & ((1u << mantissa) - 1));
    };
    return small(c.x, 6) | small(c.y, 6) << 11 | small(c.z, 5) << 22;
}
Vec3 unpack(uint32_t c)
{
    auto big = [](uint32_t v, int mantissa) {
        const uint32_t e = v >> mantissa, m = v & ((1u << mantissa) - 1);
        return e ? std::ldexp(1.f + float(m) / float(1u << mantissa), int(e) - 15) : 0.f;
    };
    return {big(c & 2047, 6), big(c >> 11 & 2047, 6), big(c >> 22, 5)};
}
float part(Vec3 v, int k)
{
    return k == 0 ? v.x : k == 1 ? v.y : v.z;
}
// Directions spread evenly over the sphere.
std::vector<Vec3> sphere(int count)
{
    std::vector<Vec3> out;
    for (int i = 0; i < count; i++)
    {
        const float y = 1 - (2 * float(i) + 1) / float(count), r = std::sqrt(1 - y * y), a = float(i) * 2.39996323f;
        out.push_back({std::cos(a) * r, y, std::sin(a) * r});
    }
    return out;
}
} // namespace

uint64_t Radiance::seal(const MapData &map)
{
    uint64_t h = 1469598103934665603ull + kFormat;
    auto mix = [&](const void *p, size_t n) {
        for (size_t i = 0; i < n; i++)
        {
            h = (h ^ static_cast<const uint8_t *>(p)[i]) * 1099511628211ull;
        }
    };
    for (const auto &s : map.building.slabs)
    {
        const float f[] = {s.corner.x, s.corner.y, s.corner.z, s.u.x, s.u.y, s.u.z, s.v.x, s.v.y, s.v.z, s.width, s.height, s.depth};
        mix(f, sizeof(f));
        const int k[] = {int(s.stuff), int(s.front), int(s.back), int(s.rim), s.tone};
        mix(k, sizeof(k));
    }
    for (const auto &p : map.props)
    {
        const float f[] = {p.colliderCenter.x, p.colliderCenter.y, p.colliderCenter.z, p.colliderHalf.x, p.colliderHalf.y, p.colliderHalf.z};
        mix(f, sizeof(f));
    }
    return h;
}

void Radiance::prepare(const MapData &map, const Structure &structure, Daylight light)
{
    sun = std::move(light);
    panels.clear();
    raster.clear();
    const auto &slabs = map.building.slabs;
    std::vector<int> where(slabs.size(), -1);
    Vec3 low{1e9f, 1e9f, 1e9f}, high = -low;
    for (size_t i = 0; i < slabs.size(); i++)
    {
        const Slab &s = slabs[i];
        if (s.stuff == Stuff::Glass || s.loose || s.hidden)
        {
            continue; // the light goes through
        }
        Panel p{s.corner, s.u, s.v, s.u.cross(s.v), {s.width, s.height, s.depth}};
        p.columns = std::max(1, int(std::ceil(s.width / kRaster)));
        p.rows = std::max(1, int(std::ceil(s.height / kRaster)));
        p.first = int(raster.size());
        raster.resize(raster.size() + size_t(p.columns * p.rows), -1);
        const Finish faces[] = {s.front, s.back, s.rim};
        for (int k = 0; k < 3; k++)
        {
            p.faces[k] = sun.look(s.tone, int(faces[k]), int(s.stuff));
        }
        where[i] = int(panels.size());
        panels.push_back(p);
    }
    const auto &chunks = structure.chunks();
    for (size_t c = 0; c < chunks.size(); c++)
    {
        const int w = where[size_t(chunks[c].slab)];
        if (w < 0)
        {
            continue;
        }
        const Panel &p = panels[size_t(w)];
        const auto &o = chunks[c].outline;
        const float dx = p.size[0] / float(p.columns), dy = p.size[1] / float(p.rows);
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        for (const auto &q : o)
        {
            x0 = std::min(x0, q.x), x1 = std::max(x1, q.x), y0 = std::min(y0, q.y), y1 = std::max(y1, q.y);
        }
        for (int j = std::max(0, int(y0 / dy)); j < std::min(p.rows, int(y1 / dy) + 1); j++)
        {
            for (int i = std::max(0, int(x0 / dx)); i < std::min(p.columns, int(x1 / dx) + 1); i++)
            {
                const float x = (float(i) + .5f) * dx, y = (float(j) + .5f) * dy;
                bool in = false;
                for (size_t a = 0, b = o.size() - 1; a < o.size(); b = a++)
                {
                    if ((o[a].y > y) != (o[b].y > y) && x < o[a].x + (y - o[a].y) / (o[b].y - o[a].y) * (o[b].x - o[a].x))
                    {
                        in = !in;
                    }
                }
                if (in)
                {
                    raster[size_t(p.first + j * p.columns + i)] = int(c);
                }
            }
        }
    }
    for (const auto &b : map.props)
    {
        Panel p;
        p.u = b.basis.column(0);
        p.v = b.basis.column(1);
        p.n = b.basis.column(2);
        p.size[0] = b.colliderHalf.x * 2;
        p.size[1] = b.colliderHalf.y * 2;
        p.size[2] = b.colliderHalf.z * 2;
        p.corner = b.colliderCenter - p.u * b.colliderHalf.x - p.v * b.colliderHalf.y - p.n * b.colliderHalf.z;
        p.fixed = true;
        p.faces[0] = p.faces[1] = p.faces[2] = {sun.ground, {}};
        panels.push_back(p);
    }
    std::vector<Vec3> lows, highs;
    for (const auto &p : panels)
    {
        Vec3 a{1e9f, 1e9f, 1e9f}, b = -a;
        for (int k = 0; k < 8; k++)
        {
            const Vec3 q = p.corner + p.u * (k & 1 ? p.size[0] : 0) + p.v * (k & 2 ? p.size[1] : 0) + p.n * (k & 4 ? p.size[2] : 0);
            a = {std::min(a.x, q.x), std::min(a.y, q.y), std::min(a.z, q.z)};
            b = {std::max(b.x, q.x), std::max(b.y, q.y), std::max(b.z, q.z)};
        }
        lows.push_back(a);
        highs.push_back(b);
        low = {std::min(low.x, a.x), std::min(low.y, a.y), std::min(low.z, a.z)};
        high = {std::max(high.x, b.x), std::max(high.y, b.y), std::max(high.z, b.z)};
    }
    order.resize(panels.size());
    std::iota(order.begin(), order.end(), 0);
    nodes.assign(1, {{}, {}, 0, int(panels.size())});
    nodes.reserve(panels.size() * 2);
    split(0, lows, highs);

    // A storey starts at each multiple of 9.5: a probe in the middle of each quarter.
    low.y = std::max(low.y, -9.5f);
    origin = {low.x - 6, std::floor(low.y / 9.5f) * 9.5f + cell.y * .5f, low.z - 6};
    nx = int((high.x + 6 - origin.x) / cell.x) + 2;
    ny = int((high.y + 9 - origin.y) / cell.y) + 2;
    nz = int((high.z + 6 - origin.z) / cell.z) + 2;
    links.clear();
    beside.assign(size_t(nx) * size_t(ny) * size_t(nz), 0);
    for (size_t i = 0; i < panels.size(); i++)
    {
        const Cells c = around(lows[i] - Vec3{2.4f, 2.4f, 2.4f}, highs[i] + Vec3{2.4f, 4.5f, 2.4f});
        for (int z = c.z0; z < c.z1; z++)
        {
            for (int y = c.y0; y < c.y1; y++)
            {
                std::fill_n(beside.begin() + long(index(c.x0, y, z)), std::max(0, c.x1 - c.x0), uint8_t(1));
            }
        }
    }
}

void Radiance::split(int at, std::vector<Vec3> &low, std::vector<Vec3> &high)
{
    const int first = nodes[size_t(at)].first, count = nodes[size_t(at)].count;
    Vec3 a{1e9f, 1e9f, 1e9f}, b = -a, c = a, d = b;
    for (int i = first; i < first + count; i++)
    {
        const Vec3 l = low[size_t(order[size_t(i)])], h = high[size_t(order[size_t(i)])], m = (l + h) * .5f;
        a = {std::min(a.x, l.x), std::min(a.y, l.y), std::min(a.z, l.z)};
        b = {std::max(b.x, h.x), std::max(b.y, h.y), std::max(b.z, h.z)};
        c = {std::min(c.x, m.x), std::min(c.y, m.y), std::min(c.z, m.z)};
        d = {std::max(d.x, m.x), std::max(d.y, m.y), std::max(d.z, m.z)};
    }
    nodes[size_t(at)].low = a;
    nodes[size_t(at)].high = b;
    const Vec3 e = d - c;
    const int axis = e.x > e.y && e.x > e.z ? 0 : e.y > e.z ? 1 : 2;
    if (count <= 3 || part(e, axis) < .01f)
    {
        return;
    }
    const int half = count / 2;
    std::nth_element(order.begin() + first, order.begin() + first + half, order.begin() + first + count, [&](int p, int q) {
        return part(low[size_t(p)] + high[size_t(p)], axis) < part(low[size_t(q)] + high[size_t(q)], axis);
    });
    const int child = int(nodes.size());
    nodes[size_t(at)].first = child;
    nodes[size_t(at)].count = 0;
    nodes.push_back({{}, {}, first, half});
    nodes.push_back({{}, {}, first + half, count - half});
    split(child, low, high);
    split(child + 1, low, high);
}

Radiance::Hit Radiance::cast(Vec3 from, Vec3 way, float reach, std::span<const uint8_t> gone, bool any) const
{
    Hit best;
    best.t = reach;
    const Vec3 inv{1 / (std::abs(way.x) > 1e-7f ? way.x : 1e-7f), 1 / (std::abs(way.y) > 1e-7f ? way.y : 1e-7f),
                   1 / (std::abs(way.z) > 1e-7f ? way.z : 1e-7f)};
    auto enters = [&](const Node &n) {
        const float x0 = (n.low.x - from.x) * inv.x, x1 = (n.high.x - from.x) * inv.x;
        const float y0 = (n.low.y - from.y) * inv.y, y1 = (n.high.y - from.y) * inv.y;
        const float z0 = (n.low.z - from.z) * inv.z, z1 = (n.high.z - from.z) * inv.z;
        const float a = std::max({std::min(x0, x1), std::min(y0, y1), std::min(z0, z1), 0.f});
        const float b = std::min({std::max(x0, x1), std::max(y0, y1), std::max(z0, z1), best.t});
        return a <= b ? a : 1e9f;
    };
    int stack[64], top = 0;
    if (nodes.empty() || enters(nodes[0]) > 1e8f)
    {
        return best;
    }
    stack[top++] = 0;
    while (top)
    {
        const Node &node = nodes[size_t(stack[--top])];
        if (!node.count)
        {
            const float a = enters(nodes[size_t(node.first)]), b = enters(nodes[size_t(node.first + 1)]);
            const int near = a < b ? 0 : 1;
            if (std::max(a, b) < 1e8f)
            {
                stack[top++] = node.first + 1 - near;
            }
            if (std::min(a, b) < 1e8f)
            {
                stack[top++] = node.first + near;
            }
            continue;
        }
        for (int i = node.first; i < node.first + node.count; i++)
        {
            const Panel &p = panels[size_t(order[size_t(i)])];
            const Vec3 r = from - p.corner;
            const float o[3] = {r.dot(p.u), r.dot(p.v), r.dot(p.n)}, d[3] = {way.dot(p.u), way.dot(p.v), way.dot(p.n)};
            float t0 = -1e9f, t1 = best.t;
            int face = -1;
            for (int k = 0; k < 3 && t0 <= t1; k++)
            {
                if (std::abs(d[k]) < 1e-7f)
                {
                    t1 = o[k] < 0 || o[k] > p.size[k] ? -1e9f : t1;
                    continue;
                }
                const float a = (d[k] > 0 ? -o[k] : p.size[k] - o[k]) / d[k], b = (d[k] > 0 ? p.size[k] - o[k] : -o[k]) / d[k];
                if (a > t0)
                {
                    t0 = a;
                    face = k;
                }
                t1 = std::min(t1, b);
            }
            if (t0 > t1 || t1 < 0)
            {
                continue;
            }
            if (!p.fixed)
            {
                auto stands = [&](float t) {
                    const int x = std::clamp(int((o[0] + d[0] * t) / p.size[0] * float(p.columns)), 0, p.columns - 1);
                    const int y = std::clamp(int((o[1] + d[1] * t) / p.size[1] * float(p.rows)), 0, p.rows - 1);
                    const int chunk = raster[size_t(p.first + y * p.columns + x)];
                    return chunk >= 0 && (gone.empty() || !gone[size_t(chunk)]);
                };
                if (!stands(std::max(t0, 0.f)) && !stands(t1))
                {
                    continue;
                }
            }
            if (t0 < 0)
            {
                best.t = 0;
                best.inside = true;
                return best;
            }
            best.t = t0;
            best.look = &p.faces[face == 2 ? (d[2] < 0 ? 0 : 1) : 2];
            best.n = (face == 0 ? p.u : face == 1 ? p.v : p.n) * (d[face] > 0 ? -1.f : 1.f);
            if (any)
            {
                return best;
            }
        }
    }
    return best;
}

Vec3 Radiance::at(Vec3 p, Vec3 n) const
{
    const Vec3 q = p + n * (cell.x * .55f) - origin;
    const int x = std::clamp(int(std::lround(q.x / cell.x)), 0, nx - 1), y = std::clamp(int(std::lround(q.y / cell.y)), 0, ny - 1),
              z = std::clamp(int(std::lround(q.z / cell.z)), 0, nz - 1);
    const size_t i = index(x, y, z);
    return unpack(cube[n.x > 0 ? 0 : 1][i]) * (n.x * n.x) + unpack(cube[n.y > 0 ? 2 : 3][i]) * (n.y * n.y) +
           unpack(cube[n.z > 0 ? 4 : 5][i]) * (n.z * n.z);
}

Radiance::Cells Radiance::around(Vec3 low, Vec3 high) const
{
    const Vec3 a = low - origin, b = high - origin;
    return {std::max(0, int(a.x / cell.x)),          std::max(0, int(a.y / cell.y)),          std::max(0, int(a.z / cell.z)),
            std::min(nx, int(b.x / cell.x) + 2), std::min(ny, int(b.y / cell.y) + 2), std::min(nz, int(b.z / cell.z) + 2)};
}

void Radiance::trace(Cells cells, std::span<const uint8_t> gone, int rays, int threads, const std::atomic<bool> *stop)
{
    const size_t total = size_t(nx) * size_t(ny) * size_t(nz);
    if (links.size() != total)
    {
        links.assign(total, 0xffffffffu);
        for (auto &c : cube)
        {
            c.assign(total, 0);
        }
    }
    const std::vector<Vec3> ways = sphere(rays), few = sphere(std::max(16, rays / 6));
    std::atomic<int> next{cells.z0};
    auto work = [&] {
        for (int z; (z = next++) < cells.z1;)
        {
            for (int y = cells.y0; y < cells.y1; y++)
            {
                for (int x = cells.x0; x < cells.x1; x++)
                {
                    if (stop && stop->load(std::memory_order_relaxed))
                    {
                        return;
                    }
                    const Vec3 p = origin + Vec3{float(x), float(y), float(z)} * cell;
                    const size_t i = index(x, y, z);
                    uint32_t link = 0;
                    bool solid = false;
                    for (int k = 0; k < 3 && !solid; k++)
                    {
                        const Vec3 way{k == 0 ? 1.f : 0.f, k == 1 ? 1.f : 0.f, k == 2 ? 1.f : 0.f};
                        const float step = part(cell, k);
                        const Hit h = cast(p, way, step, gone, false);
                        solid |= h.inside;
                        link |= uint32_t(h.look ? std::clamp(int(h.t / step * 254), 0, 254) : 255) << (8 * k);
                    }
                    links[i] = solid ? 0x00ffffffu : link | 0xff000000u;
                    if (solid)
                    {
                        continue;
                    }
                    // Each probe turns the rays its own way: no pattern repeats.
                    uint32_t seed = uint32_t(i) * 2654435761u;
                    seed ^= seed >> 15;
                    const Mat3 turn = Mat3::rotationY(float(seed & 1023) * (2 * kPi / 1024)) *
                                      Mat3::rotationX(float(seed >> 10 & 1023) * (2 * kPi / 1024));
                    Vec3 sum[6];
                    float weight[6]{};
                    // Out in the open little changes from one to the next.
                    for (Vec3 way : beside[i] ? ways : few)
                    {
                        way = turn * way;
                        const Hit h = cast(p, way, 420, gone, false);
                        Vec3 light;
                        if (h.inside)
                        {
                            continue;
                        }
                        if (!h.look)
                        {
                            light = sun.sky(way);
                        }
                        else
                        {
                            const Vec3 q = p + way * h.t + h.n * .03f;
                            Vec3 falls = at(q, h.n);
                            const float facing = h.n.dot(sun.sunDir);
                            if (facing > 0 && !cast(q, sun.sunDir, 420, gone, true).look)
                            {
                                falls += sun.sunColor * (facing / kPi);
                            }
                            light = h.look->albedo * falls + (h.n.y < -.5f ? h.look->glow : Vec3{});
                        }
                        for (int k = 0; k < 6; k++)
                        {
                            const float w = part(way, k / 2) * (k & 1 ? -1.f : 1.f);
                            if (w > 0)
                            {
                                sum[k] += light * w;
                                weight[k] += w;
                            }
                        }
                    }
                    for (int k = 0; k < 6; k++)
                    {
                        cube[size_t(k)][i] = pack(sum[k] / std::max(weight[k], 1e-3f));
                    }
                }
            }
        }
    };
    std::vector<std::thread> hands;
    for (int i = 1; i < threads; i++)
    {
        hands.emplace_back(work);
    }
    work();
    for (auto &h : hands)
    {
        h.join();
    }
}

namespace
{
struct Header
{
    char magic[4]{'L', 'B', 'L', 'V'};
    uint32_t format = kFormat;
    uint64_t seal = 0;
    int32_t size[3]{};
    uint32_t packed = 0;
};
} // namespace

bool Radiance::load(const std::filesystem::path &file, uint64_t seal)
{
    std::ifstream in(file, std::ios::binary);
    Header h, want;
    if (!in.read(reinterpret_cast<char *>(&h), sizeof(h)) || std::memcmp(h.magic, want.magic, 4) || h.format != kFormat ||
        h.seal != seal || h.size[0] != nx || h.size[1] != ny || h.size[2] != nz || h.packed > 400'000'000u)
    {
        return false;
    }
    std::vector<unsigned char> bytes(h.packed);
    if (!in.read(reinterpret_cast<char *>(bytes.data()), std::streamsize(bytes.size())))
    {
        return false;
    }
    int size = 0;
    unsigned char *data = DecompressData(bytes.data(), int(bytes.size()), &size);
    const size_t total = size_t(nx) * size_t(ny) * size_t(nz);
    const bool good = data && size_t(size) == total * 28;
    if (good)
    {
        // Byte planes: the high ones of neighbours are alike, and pack better.
        auto read = [&](std::vector<uint32_t> &to, size_t part) {
            to.assign(total, 0);
            for (size_t b = 0; b < 4; b++)
            {
                const unsigned char *from = data + (part * 4 + b) * total;
                for (size_t i = 0; i < total; i++)
                {
                    to[i] |= uint32_t(from[i]) << (8 * b);
                }
            }
        };
        for (size_t k = 0; k < 6; k++)
        {
            read(cube[k], k);
        }
        read(links, 6);
    }
    MemFree(data);
    return good;
}

void Radiance::save(const std::filesystem::path &file, uint64_t seal) const
{
    const size_t total = links.size();
    std::vector<unsigned char> data(total * 28);
    auto write = [&](const std::vector<uint32_t> &from, size_t part) {
        for (size_t b = 0; b < 4; b++)
        {
            for (size_t i = 0; i < total; i++)
            {
                data[(part * 4 + b) * total + i] = static_cast<unsigned char>(from[i] >> (8 * b));
            }
        }
    };
    for (size_t k = 0; k < 6; k++)
    {
        write(cube[k], k);
    }
    write(links, 6);
    int packed = 0;
    unsigned char *bytes = CompressData(data.data(), int(data.size()), &packed);
    Header h;
    h.seal = seal;
    h.size[0] = nx, h.size[1] = ny, h.size[2] = nz;
    h.packed = uint32_t(packed);
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char *>(&h), sizeof(h));
    out.write(reinterpret_cast<const char *>(bytes), packed);
    MemFree(bytes);
}
} // namespace lb::gfx
