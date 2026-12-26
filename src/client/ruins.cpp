#include "client/ruins.hpp"
#include "core/crew.hpp"
#include "core/profile.hpp"
#include <map>
#include <optional>
#include <unordered_map>
#include <cmath>
#include <cstring>
#include <rlgl.h>

namespace lb::gfx
{
namespace
{
// The look of a face, in the alpha of its vertices: finishes as they are,
// and the broken faces by what they are made of.
constexpr int kRawKind = 32, kRustKind = 40, kChargeKind = 41, kYardKind = 42, kKerbKind = 43, kHeapKind = 44;
constexpr int kFrameKind = 45, kSkirtingKind = 46, kSealKind = 47; // joinery of Haneul
constexpr int kFine = 2; // cells of the drawn mound for each one of the simulated

struct Sculptor
{
    std::vector<float> positions, normals, uv2;
    std::vector<unsigned char> colors;
    std::vector<unsigned short> indices; // once welded
    float style = 0; // whose colours, and which way the building faces

    void triangle(Vec3 a, Vec3 b, Vec3 c, Vec3 n, int entry, int kind, float shade = 1)
    {
        for (Vec3 p : {a, b, c})
        {
            positions.insert(positions.end(), {p.x, p.y, p.z});
            normals.insert(normals.end(), {n.x, n.y, n.z});
            uv2.insert(uv2.end(), {float(entry), style});
            const auto tone = static_cast<unsigned char>(std::clamp(shade * 200.f, 0.f, 255.f));
            colors.insert(colors.end(), {tone, tone, tone, static_cast<unsigned char>(kind)});
        }
    }
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, int entry, int kind, float shade = 1)
    {
        const Vec3 n = (b - a).cross(d - a).normalized();
        triangle(a, b, c, n, entry, kind, shade);
        triangle(a, c, d, n, entry, kind, shade);
    }
    void box(Vec3 low, Vec3 high, int entry, int kind)
    {
        const Vec3 p[8] = {low,
                           {high.x, low.y, low.z},
                           {high.x, high.y, low.z},
                           {low.x, high.y, low.z},
                           {low.x, low.y, high.z},
                           {high.x, low.y, high.z},
                           high,
                           {low.x, high.y, high.z}};
        constexpr int f[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {3, 7, 6, 2}, {0, 4, 7, 3}, {1, 2, 6, 5}};
        for (const auto &q : f)
        {
            quad(p[q[0]], p[q[1]], p[q[2]], p[q[3]], entry, kind);
        }
    }
    // Corners that are the same are kept once. Those of a face are near each
    // other, so only the last ones are looked at.
    void weld()
    {
        const size_t count = positions.size() / 3;
        Sculptor few;
        std::vector<unsigned short> which(count);
        size_t kept = 0;
        for (size_t v = 0; v < count; v++)
        {
            size_t same = kept;
            for (size_t k = kept; k > 0 && k + 64 > kept; k--)
            {
                const size_t o = k - 1;
                if (!std::memcmp(&few.positions[o * 3], &positions[v * 3], 12) && !std::memcmp(&few.normals[o * 3], &normals[v * 3], 12) &&
                    !std::memcmp(&few.uv2[o * 2], &uv2[v * 2], 8) && !std::memcmp(&few.colors[o * 4], &colors[v * 4], 4))
                {
                    same = o;
                    break;
                }
            }
            if (same == kept)
            {
                if (kept == 65535)
                {
                    return; // too many for its indices: it stays as it was
                }
                few.positions.insert(few.positions.end(), {positions[v * 3], positions[v * 3 + 1], positions[v * 3 + 2]});
                few.normals.insert(few.normals.end(), {normals[v * 3], normals[v * 3 + 1], normals[v * 3 + 2]});
                few.uv2.insert(few.uv2.end(), {uv2[v * 2], uv2[v * 2 + 1]});
                few.colors.insert(few.colors.end(), {colors[v * 4], colors[v * 4 + 1], colors[v * 4 + 2], colors[v * 4 + 3]});
                kept++;
            }
            which[v] = static_cast<unsigned short>(same);
        }
        few.indices = std::move(which);
        *this = std::move(few);
    }
    // `keep` leaves a copy at hand, to change it later.
    Mesh upload(bool keep = false) const
    {
        auto copy = [](const auto &from) {
            using T = typename std::decay_t<decltype(from)>::value_type;
            auto *to = static_cast<T *>(MemAlloc(unsigned(from.size() * sizeof(T))));
            std::memcpy(to, from.data(), from.size() * sizeof(T));
            return to;
        };
        Mesh m{};
        if (positions.empty())
        {
            return m;
        }
        m.vertexCount = int(positions.size() / 3);
        m.triangleCount = int(indices.empty() ? positions.size() / 9 : indices.size() / 3);
        m.vertices = copy(positions);
        m.normals = copy(normals);
        m.texcoords2 = copy(uv2);
        m.colors = copy(colors);
        m.indices = indices.empty() ? nullptr : copy(indices); // these stay: they say how to draw it
        UploadMesh(&m, keep);
        if (!keep)
        {
            MemFree(m.vertices);
            MemFree(m.normals);
            MemFree(m.texcoords2);
            MemFree(m.colors);
            m.vertices = m.normals = m.texcoords2 = nullptr;
            m.colors = nullptr;
        }
        return m;
    }
};

// The same offset for the same place, whichever chunk asks: the broken edges
// of two neighbours fit each other.
Vec3 jag(Vec3 p)
{
    auto hash = [](int x, int y, int z, int k) {
        uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u + uint32_t(k) * 1274126177u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return float((h ^ (h >> 16)) & 0xffff) / 65535.f - .5f;
    };
    const int x = int(std::lround(p.x * 50)), y = int(std::lround(p.y * 50)), z = int(std::lround(p.z * 50));
    return {hash(x, y, z, 1), hash(x, y, z, 2), hash(x, y, z, 3)};
}

// One chunk as it was built: the faces to be seen while its building is whole,
// or those that only a break uncovers.
void carve(const Structure::Chunk &chunk, const Slab &slab, int i, bool inside, Sculptor &solid, Sculptor &glass)
{
    if (slab.hidden)
    {
        return; // see Props
    }
    const Vec3 n = slab.u.cross(slab.v);
    const int raw = kRawKind + int(slab.stuff);
    const bool pane = slab.stuff == Stuff::Glass;
    Sculptor &out = pane ? glass : solid;
    // One tone for all the pieces of a slab, or its cuts would show before it breaks.
    const bool haneul = slab.tone >= 17;
    const float shade = haneul ? (pane ? 1.f : .97f + .06f * (jag(slab.corner).x + .5f)) : .93f + .14f * (jag(chunk.centre).x + .5f);
    auto at = [&](float x, float y, float z) { return slab.corner + slab.u * x + slab.v * y + n * z; };
    const float rough = pane || slab.stuff == Stuff::Steel || slab.stuff == Stuff::Wood ? 0.f
                        : slab.stuff == Stuff::Plaster                                 ? .12f
                                                                                         : .26f;
    // The outline with its broken edges subdivided and roughened.
    struct Point
    {
        float x, y;
        bool cut, corner;
    };
    std::vector<Point> ring;
    for (size_t c = 0; c < chunk.outline.size(); c++)
    {
        const auto &a = chunk.outline[c], &b = chunk.outline[(c + 1) % chunk.outline.size()];
        const float length = std::hypot(b.x - a.x, b.y - a.y);
        const int parts = a.cut && rough > 0 ? std::max(1, int(length / .5f)) : 1;
        for (int k = 0; k < parts; k++)
        {
            const float t = float(k) / float(parts);
            Point p{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.cut, k == 0};
            if (k > 0)
            {
                const Vec3 j = jag(at(p.x, p.y, 0));
                p.x += j.x * rough;
                p.y += j.y * rough;
            }
            ring.push_back(p);
        }
    }
    const Vec3 middle = chunk.centre - slab.corner;
    const float mx = middle.dot(slab.u), my = middle.dot(slab.v);
    for (size_t c = 0; c < ring.size(); c++)
    {
        const Point a = ring[c], b = ring[(c + 1) % ring.size()];
        if (!inside)
        {
            out.triangle(at(mx, my, slab.depth), at(a.x, a.y, slab.depth), at(b.x, b.y, slab.depth), n, i,
                         int(slab.front), shade);
            out.triangle(at(mx, my, 0), at(b.x, b.y, 0), at(a.x, a.y, 0), -n, i, int(slab.back), shade);
        }
        if (inside != a.cut)
        {
            continue;
        }
        if (!a.cut || rough == 0)
        {
            out.quad(at(a.x, a.y, 0), at(b.x, b.y, 0), at(b.x, b.y, slab.depth), at(a.x, a.y, slab.depth), i,
                     a.cut || (slab.rim == Finish::Raw && slab.tone < 16) ? raw : int(slab.rim), shade);
            continue;
        }
        // Across a break the face is not flat either.
        auto inner = [&](const Point &p, float z) {
            const Vec3 q = at(p.x, p.y, z);
            const Vec3 j = jag(q + Vec3{.31f, .17f, .23f});
            return q + (slab.u * j.x + slab.v * j.y) * (rough * 1.5f);
        };
        const float z1 = slab.depth * .36f, z2 = slab.depth * .68f;
        const Vec3 rows[4][2] = {{at(a.x, a.y, 0), at(b.x, b.y, 0)},
                                 {inner(a, z1), inner(b, z1)},
                                 {inner(a, z2), inner(b, z2)},
                                 {at(a.x, a.y, slab.depth), at(b.x, b.y, slab.depth)}};
        for (int r = 0; r < 3; r++)
        {
            out.quad(rows[r][0], rows[r][1], rows[r + 1][1], rows[r + 1][0], i, raw, shade);
        }
        // Reinforcement: inside the neighbour until it is gone.
        if (slab.stuff == Stuff::Concrete && c % 2 == 0 && slab.width > 2)
        {
            const Vec3 along = (at(b.x, b.y, 0) - at(a.x, a.y, 0)).normalized(), outwards = along.cross(n);
            const Vec3 j = jag(at(a.x, a.y, .4f));
            const float reach = .45f + .55f * (j.x + .5f), thick = .035f;
            const Vec3 root = (rows[1][0] + rows[1][1]) * .5f - outwards * .15f;
            const Vec3 tip = root + outwards * (reach + .15f) + (n * j.y + along * j.z) * .45f;
            const Vec3 s1 = along * thick, s2 = n * thick;
            const Vec3 o[4] = {s1, s2, -s1, -s2};
            for (int k = 0; k < 4; k++)
            {
                const Vec3 p = o[k], q = o[(k + 1) % 4];
                out.quad(root + p, root + q, tip + q, tip + p, i, kRustKind);
            }
        }
    }
}

// The part of a line across a slab that falls on one of its chunks.
bool crossed(const Structure::Chunk &chunk, bool upright, float where, float &from, float &to)
{
    from = 1e9f;
    to = -1e9f;
    for (size_t c = 0; c < chunk.outline.size(); c++)
    {
        const auto &a = chunk.outline[c], &b = chunk.outline[(c + 1) % chunk.outline.size()];
        const float p = upright ? a.x : a.y, q = upright ? b.x : b.y;
        if ((p <= where) == (q <= where))
        {
            continue;
        }
        const float t = (where - p) / (q - p), at = upright ? a.y + (b.y - a.y) * t : a.x + (b.x - a.x) * t;
        from = std::min(from, at);
        to = std::max(to, at);
    }
    return to - from > .02f;
}

// Is there anything of the building at a point? It tells the ends of the walls
// that are the sides of a door from those that meet another wall.
class Presence
{
  public:
    explicit Presence(const Blueprint &plan) : slabs(plan.slabs)
    {
        for (int i = 0; i < int(slabs.size()); i++)
        {
            const Slab &s = slabs[size_t(i)];
            if (s.loose || s.hidden)
            {
                continue;
            }
            const Vec3 n = s.u.cross(s.v);
            Vec3 low = s.corner, high = s.corner;
            for (int k = 1; k < 8; k++)
            {
                const Vec3 p = s.corner + (k & 1 ? s.u * s.width : Vec3{}) + (k & 2 ? s.v * s.height : Vec3{}) + (k & 4 ? n * s.depth : Vec3{});
                low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
            }
            for (int x = cell(low.x); x <= cell(high.x); x++)
            {
                for (int z = cell(low.z); z <= cell(high.z); z++)
                {
                    cells[key(x, z)].push_back(i);
                }
            }
        }
    }
    bool at(const Vec3 &p) const
    {
        const auto found = cells.find(key(cell(p.x), cell(p.z)));
        if (found == cells.end())
        {
            return false;
        }
        for (const int i : found->second)
        {
            const Slab &s = slabs[size_t(i)];
            const Vec3 d = p - s.corner;
            const float x = d.dot(s.u), y = d.dot(s.v), z = d.dot(s.u.cross(s.v));
            if (x > -.02f && x < s.width + .02f && y > -.02f && y < s.height + .02f && z > -.02f && z < s.depth + .02f)
            {
                return true;
            }
        }
        return false;
    }

  private:
    static int cell(float v)
    {
        return int(std::floor(v / 8));
    }
    static long long key(int x, int z)
    {
        return (static_cast<long long>(x) << 32) ^ static_cast<unsigned>(z);
    }
    const std::vector<Slab> &slabs;
    std::unordered_map<long long, std::vector<int>> cells;
};

// Joinery: the frames of the panes, with their mullions and seals, and the
// skirtings of the walls. Each length of it goes with the chunk behind it.
void join(const Structure::Chunk &chunk, const Slab &slab, int i, const Presence &there, Sculptor &out)
{
    if (slab.hidden || slab.loose || slab.tone < 17)
    {
        return;
    }
    const Vec3 n = slab.u.cross(slab.v);
    auto at = [&](float x, float y, float z) { return slab.corner + slab.u * x + slab.v * y + n * z; };
    // A bar with its long edges bevelled: from a to b, `w` to each side of the line, z0 to z1 deep.
    auto bar = [&](Vec3 a, Vec3 b, Vec3 side, float w, float z0, float z1, int kind, bool ends) {
        const float e = std::min({.022f, w * .4f, (z1 - z0) * .3f});
        const Vec3 ring[8] = {side * -w + n * (z0 + e), side * (-w + e) + n * z0, side * (w - e) + n * z0, side * w + n * (z0 + e),
                              side * w + n * (z1 - e), side * (w - e) + n * z1, side * (-w + e) + n * z1, side * -w + n * (z1 - e)};
        const bool turned = (b - a).cross(side).dot(n) < 0;
        for (int k = 0; k < 8; k++)
        {
            const Vec3 p = ring[k], q = ring[(k + 1) % 8];
            turned ? out.quad(a + p, b + p, b + q, a + q, i, kind) : out.quad(a + q, b + q, b + p, a + p, i, kind);
        }
        for (int k = 1; ends && k < 7; k++)
        {
            const Vec3 m = (b - a).normalized();
            for (const Vec3 &c : {a, b})
            {
                const bool far = &c != &a;
                const Vec3 p = c + ring[0], q = c + ring[k], r = c + ring[k + 1], way = far ? m : -m;
                (q - p).cross(r - p).dot(way) > 0 ? out.triangle(p, q, r, way, i, kind) : out.triangle(p, r, q, way, i, kind);
            }
        }
    };
    const float w = slab.width, h = slab.height;
    if (slab.stuff == Stuff::Glass)
    {
        const bool roof = std::abs(n.y) > .5f;
        const float half = roof ? .10f : .085f, deep = slab.depth * .5f + (roof ? .14f : .13f), mid = slab.depth * .5f;
        auto line = [&](bool upright, float where, float side, float thick, float out_, int kind) {
            float from, to;
            if (!crossed(chunk, upright, std::clamp(where, .004f, (upright ? w : h) - .004f), from, to))
            {
                return;
            }
            const Vec3 a = upright ? at(where + side, from, mid) : at(from, where + side, mid), b = upright ? at(where + side, to, mid) : at(to, where + side, mid);
            const bool ends = from < .03f || to > (upright ? h : w) - .03f;
            bar(a, b, upright ? slab.u : slab.v, thick, -out_, out_, kind, ends);
        };
        for (const bool upright : {true, false})
        {
            const float long_ = upright ? w : h;
            // The seal shows as a thin dark line between the frame and the glass.
            for (const float end : {0.f, 1.f})
            {
                const float s = end > 0 ? -1.f : 1.f;
                line(upright, long_ * end, s * half, half, deep, kFrameKind);
                line(upright, long_ * end, s * (half * 2 + .018f), .02f, deep * .55f, kSealKind);
            }
            // As wide as glass comes, with a rail where hands would push it.
            const int parts = std::max(1, int(std::lround(long_ / (upright ? 3.4f : 9.f))));
            for (int k = 1; k < parts; k++)
            {
                line(upright, long_ * float(k) / float(parts), 0, half * .72f, deep, kFrameKind);
                for (const float s : {-1.f, 1.f})
                {
                    line(upright, long_ * float(k) / float(parts), s * (half * .72f + .014f), .016f, deep * .55f, kSealKind);
                }
            }
        }
        if (!roof && h > 4.6f && w > 1.2f)
        {
            line(false, h > 6.5f ? 6.1f : h - 1.5f, 0, half * .62f, deep * .9f, kFrameKind);
        }
        return;
    }
    if (std::abs(slab.v.y) < .99f || h < 1.6f || slab.stuff == Stuff::Steel)
    {
        return;
    }
    // Linings: the sides and the head of what is left open to walk through. Not
    // at the works (its tone is 27), where nobody has hung a door yet.
    if (slab.depth > .25f && w > slab.depth * 2.2f && slab.tone != 27)
    {
        const float over = .045f, half = .13f, mid = slab.depth * .5f;
        float from, to;
        for (const float end : {0.f, 1.f})
        {
            const float s = end > 0 ? -1.f : 1.f, x = w * end;
            // Up to where something closes it.
            float head = .6f;
            while (head < h && !there.at(at(x - s * .3f, head, mid)))
            {
                head += .1f;
            }
            if (h > 4 && head > 4 && head < h - .2f && crossed(chunk, true, std::clamp(x, .004f, w - .004f), from, to) && from < head)
            {
                to = std::min(to, head);
                const float line = x + s * (half - over);
                bar(at(line, from, 0), at(line, to, 0), slab.u, half, -over, slab.depth + over, kFrameKind, true);
            }
        }
        const float sill = std::fmod(slab.corner.y + 95.f, 9.5f);
        if (sill > 5 && sill < 9 && crossed(chunk, false, .004f, from, to) && !there.at(at((from + to) * .5f, -.12f, mid)))
        {
            bar(at(from, half - over, 0), at(to, half - over, 0), slab.v, half, -over, slab.depth + over, kFrameKind, true);
        }
    }
    // Skirtings: along the foot of every inner wall that stands on a floor.
    const float foot = std::fmod(slab.corner.y + 95.f + .02f, 9.5f);
    float from, to;
    if (foot < .06f && crossed(chunk, false, .1f, from, to))
    {
        for (const bool front : {false, true})
        {
            const Finish f = front ? slab.front : slab.back;
            if (f != Finish::Interior && f != Finish::Boards)
            {
                continue;
            }
            const float z = front ? slab.depth : 0;
            const Vec3 a = at(from, .15f, z), b = at(to, .15f, z);
            bar(a, b, slab.v, .15f, front ? -.02f : -.045f, front ? .045f : .02f, kSkirtingKind, true);
        }
    }
}

Vec3 least(Vec3 a, Vec3 b)
{
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
}
Vec3 most(Vec3 a, Vec3 b)
{
    return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
}

// Whose colours, and the way the building faces, in a single number.
float style(const Blueprint &plan, const Slab &slab)
{
    float yaw = size_t(slab.site) < plan.yaw.size() ? std::fmod(plan.yaw[size_t(slab.site)], 2 * kPi) : 0.f;
    yaw += yaw < 0 ? 2 * kPi : 0;
    return float(slab.tone) * 8 + yaw;
}
} // namespace

// What a break uncovers in one building. It takes a while to work out, so it
// is done aside, once, when the building is first hurt.
struct Ruins::Flesh
{
    Sculptor solid, glass;
};

Ruins::Ruins() : carver(std::make_unique<Worker>())
{
}
Ruins::~Ruins()
{
    unload();
}

void Ruins::unload()
{
    auto drop = [](Mesh &m) {
        if (m.vertexCount)
        {
            UnloadMesh(m);
        }
        m = {};
    };
    carver->wait();
    carved.reset();
    waiting.clear();
    for (Part &p : parts)
    {
        drop(p.skin);
        drop(p.panes);
        drop(p.flesh);
        drop(p.shards);
    }
    parts.clear();
    for (Heap &h : heaps)
    {
        drop(h.mesh);
    }
    heaps.clear();
    drop(scrap);
    drop(yard);
    if (places.id)
    {
        rlUnloadTexture(places.id);
    }
    places = {};
    source = nullptr;
    followed = nullptr;
}

void Ruins::clear()
{
    lumps.assign(kLumps, {});
    charges.clear();
}

void Ruins::build(const MapData &map, const Structure &structure)
{
    unload();
    source = &map;
    const auto &chunks = structure.chunks();
    chunkCount = int(chunks.size());
    shapes = chunks;
    plan = map.building;
    Sculptor solid, open;
    const Presence there(map.building);
    // Each building goes in blocks of a few rooms: only those in view are
    // drawn, the nearest first, and only what moves is drawn again for its shadow.
    std::map<std::tuple<int, int, int, int>, size_t> blocks;
    sites.assign(map.building.yaw.empty() ? 2 : map.building.yaw.size() + 1, {});
    for (int i = 0; i < chunkCount; i++)
    {
        const Slab &slab = map.building.slabs[size_t(chunks[size_t(i)].slab)];
        const Vec3 c = chunks[size_t(i)].centre;
        // The furniture goes on its own: it moves while its building does not.
        const int site = slab.loose ? int(sites.size()) - 1 : slab.site;
        const auto [at, fresh] = blocks.try_emplace({site, int(std::floor(c.x / 19)), int(std::floor(c.y / 9.5f)), int(std::floor(c.z / 19))}, parts.size());
        if (fresh)
        {
            parts.emplace_back();
            parts.back().furniture = slab.loose;
            sites[size_t(site)].parts.push_back(at->second);
        }
        parts[at->second].chunks.push_back(i);
    }
    std::vector<std::pair<Sculptor, Sculptor>> made(parts.size());
    Crew::shared().each(int(parts.size()), [&](int k) {
        Part &part = parts[size_t(k)];
        auto &[skin, panes] = made[size_t(k)];
        Vec3 low{1e9f, 1e9f, 1e9f}, high = -low;
        for (int i : part.chunks)
        {
            const auto &chunk = chunks[size_t(i)];
            const Slab &slab = map.building.slabs[size_t(chunk.slab)];
            skin.style = panes.style = style(map.building, slab);
            carve(chunk, slab, i, false, skin, panes);
            join(chunk, slab, i, there, skin);
            if (part.furniture)
            {
                carve(chunk, slab, i, true, skin, panes);
            }
            const Vec3 r{chunk.reach, chunk.reach, chunk.reach};
            low = least(low, chunk.centre - r);
            high = most(high, chunk.centre + r);
        }
        part.low = low;
        part.high = high;
        part.bound(low, high);
        skin.weld();
        panes.weld();
    });
    for (size_t k = 0; k < parts.size(); k++)
    {
        parts[k].skin = made[k].first.upload();
        parts[k].panes = made[k].second.upload();
    }
    // Lumps: boxes with their corners pushed about.
    int entry = chunkCount;
    for (int i = 0; i < kLumps; i++, entry++)
    {
        const Vec3 home{float(i % 29) * 3.1f, float(i % 7) * 2.7f, float(i % 13) * 3.7f}; // for the texture only
        Vec3 p[8];
        for (int k = 0; k < 8; k++)
        {
            const Vec3 corner{k & 1 ? .5f : -.5f, k & 2 ? .36f : -.36f, k & 4 ? .44f : -.44f};
            p[k] = home + corner + jag(home + corner) * .5f;
        }
        constexpr int f[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
        for (const auto &q : f)
        {
            solid.quad(p[q[0]], p[q[1]], p[q[2]], p[q[3]], entry, kRawKind);
        }
    }
    for (int i = 0; i < kRods; i++, entry++)
    {
        solid.box({-.5f, 0, -.5f}, {.5f, 1, .5f}, entry, kRustKind);
    }
    for (int i = 0; i < kCharges; i++, entry++)
    {
        solid.box({-.45f, -.3f, -.2f}, {.45f, .3f, .2f}, entry, kChargeKind);
        solid.box({-.12f, -.12f, .2f}, {.12f, .12f, .32f}, entry, kChargeKind + 8);
    }
    // The yard, on an entry that never moves.
    still = entry++;
    for (const auto &p : map.props)
    {
        if (map.arena == Arena::Proving)
        {
            open.box(p.colliderCenter - p.colliderHalf, p.colliderCenter + p.colliderHalf, still,
                     p.zone == "ground" ? kYardKind : kKerbKind);
        }
    }
    scrap = solid.upload();
    yard = open.upload();
    heaps.resize(structure.mound().tiles.size());
    rows = (entry + kRow - 1) / kRow;
    texels.assign(size_t(rows * kRow * 4), {});
    dirty.assign(size_t(rows), false);
    write(still, Mat3{}, {1, 1, 1}, {}, {}, {});
    places.id = rlLoadTexture(texels.data(), kRow * 4, rows, RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, 1);
    places.width = kRow * 4;
    places.height = rows;
    places.mipmaps = 1;
    places.format = RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32;
    rlTextureParameters(places.id, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_NEAREST);
    rlTextureParameters(places.id, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_NEAREST);
    this->clear();
    structure.eventsSince(seen);
    changed = true;
}

// Rows of the transform that takes `origin`, scaled and turned, to `to`. Says
// whether it was somewhere else.
bool Ruins::write(int entry, const Mat3 &basis, Vec3 scale, Vec3 to, Vec3 origin, Vector4 extra)
{
    Vector4 *out = &texels[size_t(entry * 4)], fresh[4];
    const Vec3 offset = to - basis * (origin * scale);
    const float o[3] = {offset.x, offset.y, offset.z};
    for (int r = 0; r < 3; r++)
    {
        fresh[r] = {basis.m[r][0] * scale.x, basis.m[r][1] * scale.y, basis.m[r][2] * scale.z, o[r]};
    }
    fresh[3] = extra;
    if (!std::memcmp(out, fresh, sizeof(fresh)))
    {
        return false;
    }
    const bool moved = std::memcmp(out, fresh, 3 * sizeof(Vector4)) != 0;
    std::memcpy(out, fresh, sizeof(fresh));
    dirty[size_t(entry / kRow)] = true;
    return moved;
}

// Lifts the drawn mound to the simulated heights, with some roughness. Each
// square of it is only made when something falls there.
void Ruins::pile(const Structure &structure)
{
    const auto &from = structure.mound();
    constexpr int side = Structure::Mound::tile * kFine;
    const int columns = (from.columns - 1) * kFine + 1, down = (from.rows - 1) * kFine + 1;
    const float step = from.cell / kFine;
    auto smooth = [&](int i, int j) {
        i = std::clamp(i, 0, columns - 1);
        j = std::clamp(j, 0, down - 1);
        const int x = std::min(i / kFine, from.columns - 2), y = std::min(j / kFine, from.rows - 2);
        const float u = float(i) / kFine - float(x), v = float(j) / kFine - float(y);
        auto at = [&](int c, int r) { return from.heights[size_t(r * from.columns + c)]; };
        return (at(x, y) * (1 - u) + at(x + 1, y) * u) * (1 - v) + (at(x, y + 1) * (1 - u) + at(x + 1, y + 1) * u) * v;
    };
    int budget = 2;
    for (size_t k = 0; k < heaps.size() && budget > 0; k++)
    {
        const size_t t = (k + size_t(turn)) % heaps.size();
        Heap &heap = heaps[t];
        if (heap.version == from.tiles[t])
        {
            continue;
        }
        heap.version = from.tiles[t];
        const int i0 = int(t) % from.across * side, j0 = int(t) / from.across * side;
        const int across = std::min(side, columns - 1 - i0), up = std::min(side, down - 1 - j0);
        if (across <= 0 || up <= 0)
        {
            continue;
        }
        const int wide = across + 3; // one more all around, for the normals
        std::vector<float> h(size_t(wide * (up + 3))), base(h.size());
        float most = -1;
        for (int j = 0; j < up + 3; j++)
        {
            for (int i = 0; i < wide; i++)
            {
                const int x = i0 + i - 1, y = j0 + j - 1;
                const float b = smooth(x, y);
                most = std::max(most, b);
                base[size_t(j * wide + i)] = b;
                h[size_t(j * wide + i)] = b + jag({float(x) * 1.7f, 3, float(y) * 1.3f}).x * .5f *
                                                  std::clamp((b + .08f) * 1.4f, 0.f, 1.f);
            }
        }
        if (most <= -.1f && !heap.mesh.vertexCount)
        {
            continue;
        }
        budget--;
        if (!heap.mesh.vertexCount)
        {
            Sculptor flat;
            for (int j = 0; j < up; j++)
            {
                for (int i = 0; i < across; i++)
                {
                    auto corner = [&](int di, int dj) {
                        return Vec3{from.x + float(i0 + i + di) * step, 0, from.z + float(j0 + j + dj) * step};
                    };
                    if (std::min({smooth(i0 + i, j0 + j), smooth(i0 + i + 1, j0 + j), smooth(i0 + i, j0 + j + 1),
                                  smooth(i0 + i + 1, j0 + j + 1)}) < -1)
                    {
                        continue; // past the edge of the ground
                    }
                    flat.quad(corner(0, 0), corner(0, 1), corner(1, 1), corner(1, 0), still, kHeapKind);
                }
            }
            heap.mesh = flat.upload(true);
            heap.middle = {from.x + (float(i0) + float(across) * .5f) * step, 1, from.z + (float(j0) + float(up) * .5f) * step};
        }
        Mesh &m = heap.mesh;
        for (int v = 0; v < m.vertexCount; v++)
        {
            const size_t p = size_t(v) * 3;
            const int i = int(std::lround((m.vertices[p] - from.x) / step)) - i0 + 1;
            const int j = int(std::lround((m.vertices[p + 2] - from.z) / step)) - j0 + 1;
            const size_t at = size_t(j * wide + i);
            // Bare ground stays well below the yard.
            const float cover = std::clamp((base[at] + .1f) * 3.2f, 0.f, 1.f);
            m.vertices[p + 1] = cover <= 0 ? -.5f : std::max(.03f, h[at]);
            const Vec3 n = Vec3{h[at - 1] - h[at + 1], 2 * step, h[at - size_t(wide)] - h[at + size_t(wide)]}.normalized();
            m.normals[p] = n.x;
            m.normals[p + 1] = n.y;
            m.normals[p + 2] = n.z;
            m.colors[size_t(v) * 4 + 1] = static_cast<unsigned char>(cover * 255);
        }
        UpdateMeshBuffer(m, 0, m.vertices, m.vertexCount * 3 * int(sizeof(float)), 0);
        UpdateMeshBuffer(m, 2, m.normals, m.vertexCount * 3 * int(sizeof(float)), 0);
        UpdateMeshBuffer(m, 3, m.colors, m.vertexCount * 4, 0);
    }
    turn += 7;
}

// Follows one building: where its chunks are, and what has to be drawn of it.
void Ruins::track(size_t index, const Structure &structure, float dt, float alpha)
{
    Site &site = sites[index];
    // What can change does so once a tick; in between, only what is in the air
    // has to be moved along.
    const uint32_t stamp = structure.stamp(index + 1 == sites.size() ? -1 : int(index));
    const bool news = stamp != site.stamp || site.look < 0;
    site.stamp = stamp;
    site.look = news ? 0 : site.look + 1;
    for (const size_t k : site.parts)
    {
        Part &part = parts[k];
        if (!news && (site.look >= 40 || part.movers.empty()))
        {
            settle(part, false, dt);
            continue;
        }
        bool moved = false;
        Vec3 low = part.low, high = part.high;
        auto carry = [&](int i, Vector4 extra) {
            const auto &chunk = structure.chunks()[size_t(i)];
            const auto p = structure.pose(i, alpha);
            const Vec3 r{chunk.reach, chunk.reach, chunk.reach};
            low = least(low, p.position - r);
            high = most(high, p.position + r);
            moved |= write(i, p.basis, {1, 1, 1}, p.position, chunk.centre, extra);
        };
        if (news)
        {
            part.broken = false;
            part.movers.clear();
            for (int i : part.chunks)
            {
                const int state = structure.state(i);
                part.broken |= state != Structure::Standing;
                if (state == Structure::Gone)
                {
                    moved |= write(i, Mat3{}, {0, 0, 0}, {0, -500, 0}, structure.chunks()[size_t(i)].centre, {});
                    continue;
                }
                // Its lights go out as it falls.
                const Vector4 extra{structure.damage(i), structure.load(i), state >= 0 && !part.furniture ? -1.f : 0.f, structure.coat(i)};
                if (state >= 0)
                {
                    part.movers.push_back(i);
                    carry(i, extra);
                }
                else
                {
                    moved |= write(i, Mat3{}, {1, 1, 1}, {}, {}, extra);
                }
            }
        }
        else
        {
            for (int i : part.movers)
            {
                carry(i, texels[size_t(i * 4 + 3)]);
            }
        }
        part.bound(low, high);
        settle(part, moved, dt);
    }
}

// Whether a block has come to rest, and the faces that its breaks uncover.
void Ruins::settle(Part &part, bool moved, float dt)
{
    const bool rested = part.still();
    part.rest = moved ? 0 : part.rest + dt;
    changed |= rested != part.still();
    if (part.broken && !part.furniture && !part.asked)
    {
        part.asked = true;
        waiting.push_back(size_t(&part - parts.data()));
    }
}

// Works out aside what the breaks uncover, a block at a time.
void Ruins::open()
{
    if (!carver->idle())
    {
        return;
    }
    if (carved)
    {
        Part &part = parts[carving];
        part.flesh = carved->solid.upload();
        part.shards = carved->glass.upload();
        carved.reset();
        return;
    }
    if (waiting.empty())
    {
        return;
    }
    carving = waiting.front();
    waiting.erase(waiting.begin());
    carver->start([this] { // on its own copy: the building may go before it ends
        auto out = std::make_unique<Flesh>();
        for (int i : parts[carving].chunks)
        {
            const auto &chunk = shapes[size_t(i)];
            const Slab &slab = plan.slabs[size_t(chunk.slab)];
            out->solid.style = out->glass.style = style(plan, slab);
            carve(chunk, slab, i, true, out->solid, out->glass);
        }
        out->solid.weld();
        out->glass.weld();
        carved = std::move(out);
    });
}

void Ruins::bake(int map)
{
    for (Part &p : parts)
    {
        p.baked = p.still() ? p.baked | 1u << map : p.baked & ~(1u << map);
    }
}

void Ruins::lump(Vec3 at, Vec3 velocity, float size, Stuff stuff)
{
    Lump &l = lumps[size_t(nextLump)];
    nextLump = (nextLump + 1) % kLumps;
    l = {};
    l.at = at;
    l.velocity = velocity;
    l.spin = Vec3{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)}.normalized();
    l.angle = random.range(0, 6);
    l.size = size;
    l.stuff = stuff;
    // Most of it is gone soon; the mound takes its place.
    l.life = random.unit() < .07f ? random.range(40, 90) : random.range(1.6f, 4);
}

void Ruins::update(const MapData &map, const PhysicsWorld *physics, Effects &effects, float dt, float alpha)
{
    const Structure *structure = physics ? physics->structure() : nullptr;
    if (!structure)
    {
        return;
    }
    if (source != &map || followed != structure)
    {
        // The flesh being worked out reads the building it was asked for.
        build(map, *structure);
        followed = structure;
    }
    std::optional<profile::Scope> watched;
    watched.emplace(profile::RuinsEvents);
    const auto events = structure->eventsSince(seen);
    // A big collapse is thousands of small events: share out what is drawn.
    const float share = std::min(1.f, 26.f / float(std::max<size_t>(1, events.size())));
    for (const auto &e : events)
    {
        const bool drawn = random.unit() < share;
        const Vec3 any{random.range(-1, 1), random.range(-.2f, 1), random.range(-1, 1)};
        switch (e.kind)
        {
        case Structure::Happening::Crumble: {
            const int count = e.stuff == Stuff::Glass ? 5 : std::clamp(int(e.size * 2.6f), 3, 9);
            for (int k = 0; k < count; k++)
            {
                const Vec3 out{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)};
                lump(e.at + out * .8f, e.direction * random.range(.3f, 1.f) + out * 4.f + Vec3{0, 2, 0},
                     (e.stuff == Stuff::Glass ? .22f : random.range(.25f, .75f)), e.stuff);
            }
            if (e.stuff == Stuff::Glass)
            {
                effects.shards(e.at, e.direction);
            }
            else
            {
                effects.rubbleDust(e.at, e.direction * .25f, 1.8f + .3f * e.size, e.stuff == Stuff::Brick);
            }
            break;
        }
        case Structure::Happening::Tear:
            if (drawn)
            {
                effects.rubbleDust(e.at, any * 1.4f, .5f + .55f * std::min(2.f, e.size), e.stuff == Stuff::Brick);
                if (e.stuff != Stuff::Glass)
                {
                    lump(e.at, any * 3.f, random.range(.14f, .4f), e.stuff);
                }
            }
            break;
        case Structure::Happening::Impact:
            if (drawn && e.size > 20)
            {
                const float big = std::min(4.6f, .8f + e.size / 420.f);
                for (int k = 0; k < (big > 2 ? 5 : 3); k++)
                {
                    const float a = random.range(0, 6.28f);
                    effects.rubbleDust(e.at, Vec3{std::cos(a), .25f, std::sin(a)} * (2.5f * big), big, e.stuff == Stuff::Brick);
                }
                lump(e.at, any * 4.f, random.range(.2f, .5f), e.stuff);
            }
            break;
        case Structure::Happening::Release:
            effects.rubbleDust(e.at, any, 1.4f + std::min(3.f, e.size * .025f), e.stuff == Stuff::Brick);
            break;
        case Structure::Happening::Groan:
            // Grit runs out of the crack before anything falls.
            if (drawn)
            {
                effects.rubbleDust(e.at, {any.x * .3f, -1.5f, any.z * .3f}, .45f, e.stuff == Stuff::Brick);
            }
            break;
        }
    }
    watched.emplace(profile::RuinsTrack);
    for (size_t i = 0; i < sites.size(); i++)
    {
        track(i, *structure, dt, alpha);
    }
    open();
    watched.emplace(profile::RuinsPile);
    pile(*structure);
    watched.emplace(profile::RuinsLumps);
    beat++;
    int entry = chunkCount;
    for (int i = 0; i < kLumps; i++, entry++)
    {
        Lump &l = lumps[size_t(i)];
        const Vec3 home{float(i % 29) * 3.1f, float(i % 7) * 2.7f, float(i % 13) * 3.7f};
        l.age += dt;
        l.due += dt;
        // They fall in turns, a third in each frame: in between they go on as they were.
        const bool turnOf = (i + beat) % 3 == 0;
        if (l.life <= 0 || l.age > l.life)
        {
            write(entry, Mat3{}, {0, 0, 0}, {0, -500, 0}, home, {});
            continue;
        }
        if (turnOf && l.resting && (l.check -= l.due) <= 0)
        {
            // What it fell on may have fallen in turn.
            l.check = random.range(.2f, .5f);
            l.resting = physics->raycast(l.at, l.at - Vec3{0, l.size * .6f + .1f, 0}).hit;
            l.velocity = l.resting ? Vec3{} : l.velocity;
        }
        if (turnOf && !l.resting && l.due > 0)
        {
            l.velocity.y -= 27 * l.due;
            const Vec3 next = l.at + l.velocity * l.due;
            if (const auto hit = physics->raycast(l.at, next + l.velocity.normalized() * (l.size * .3f)); hit.hit)
            {
                l.at = hit.point + hit.normal * (l.size * .3f);
                const float in = l.velocity.dot(hit.normal);
                l.velocity = (l.velocity - hit.normal * in) * .6f - hit.normal * (in * .25f);
                l.resting = hit.normal.y > .6f && l.velocity.length() < 1.6f;
            }
            else
            {
                l.at = next;
            }
            l.angle += l.velocity.length() * l.due * 1.3f / std::max(.2f, l.size);
        }
        l.due = turnOf ? 0 : l.due;
        const float onward = l.resting ? 0 : l.due, angle = l.angle + l.velocity.length() * onward * 1.3f / std::max(.2f, l.size);
        const Vec3 x = l.spin, y = x.cross(std::abs(x.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}).normalized(), z = x.cross(y);
        const float c = std::cos(angle), s = std::sin(angle);
        const Vec3 v = y * c + z * s, w = z * c - y * s;
        const Mat3 turn{{{x.x, v.x, w.x}, {x.y, v.y, w.y}, {x.z, v.z, w.z}}};
        const float size = l.size * std::min(1.f, (l.life - l.age) * 1.2f);
        write(entry, turn, {size, size, size}, l.at + l.velocity * onward, home, {0, 0, float(int(l.stuff) + 1), 0});
    }
    // Each bar is drawn from inside one chunk to inside the other.
    const auto bars = structure->bars();
    size_t bar = 0;
    for (int i = 0; i < kRods; i++, entry++)
    {
        if (bar / 2 >= bars.size())
        {
            write(entry, Mat3{}, {0, 0, 0}, {0, -500, 0}, {}, {});
            continue;
        }
        const auto &b = bars[bar / 2];
        const int chunk = bar % 2 ? b.b : b.a;
        bar++;
        if (chunk < 0)
        {
            write(entry, Mat3{}, {0, 0, 0}, {0, -500, 0}, {}, {});
            continue;
        }
        const auto p = structure->pose(chunk, alpha);
        const Vec3 centre = structure->chunks()[size_t(chunk)].centre;
        const Vec3 pivot = p.position + p.basis * (b.pivot - centre), in = (p.position - pivot).normalized();
        const Vec3 side = in.cross(std::abs(in.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}).normalized(), third = side.cross(in);
        const Mat3 turn{{{side.x, in.x, third.x}, {side.y, in.y, third.y}, {side.z, in.z, third.z}}};
        write(entry, turn, {.08f, .9f, .08f}, pivot, {}, {0, 0, 0, 1});
    }
    for (int i = 0; i < kCharges; i++, entry++)
    {
        const bool on = i < int(charges.size());
        write(entry, Mat3{}, on ? Vec3{1, 1, 1} : Vec3{}, on ? charges[size_t(i)] : Vec3{0, -500, 0}, {}, {0, 0, 0, 1});
    }
    watched.emplace(profile::RuinsUpload);
    for (int row = 0; row < rows; row++)
    {
        int last = row;
        while (last < rows && dirty[size_t(last)])
        {
            dirty[size_t(last++)] = false;
        }
        if (last > row)
        {
            rlUpdateTexture(places.id, 0, row, kRow * 4, last - row, RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32,
                            &texels[size_t(row * kRow * 4)]);
            row = last;
        }
    }
}
} // namespace lb::gfx
