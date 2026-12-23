// The proving ground: an open yard with nobody in it and one building that
// can be brought down, to try the structural destruction on.
#include "sim/map.hpp"

namespace lb
{
namespace
{
constexpr float kStorey = 7.5f, kFloor = .7f, kWall = .6f;
constexpr float kWide = 38, kDeep = 26; // of the building
constexpr int kStoreys = 3;

struct Opening
{
    float from, to, sill, head; // along the wall, and up from its foot
};

struct Builder
{
    Blueprint plan;

    void add(Slab s)
    {
        plan.slabs.push_back(s);
    }
    // An upright wall from a to b, its back towards the left of the way.
    void wall(Vec3 a, Vec3 b, float height, float thick, Stuff stuff, Finish front, Finish back,
              std::vector<Opening> openings = {}, float grain = 2.3f)
    {
        const Vec3 u = (b - a).normalized(), up{0, 1, 0}, n = u.cross(up);
        const float length = distance(a, b);
        const Vec3 foot = a - n * (thick * .5f);
        auto piece = [&](float x0, float x1, float y0, float y1, Stuff s, Finish f, Finish k, float in, float deep,
                         float size) {
            if (x1 - x0 > .1f && y1 - y0 > .1f)
            {
                add({foot + u * x0 + up * y0 + n * in, u, up, x1 - x0, y1 - y0, deep, s, f, k, Finish::Raw, size, false});
            }
        };
        float at = 0;
        for (const Opening &o : openings)
        {
            piece(at, o.from, 0, height, stuff, front, back, 0, thick, grain);
            piece(o.from, o.to, 0, o.sill, stuff, front, back, 0, thick, grain);
            piece(o.from, o.to, o.head, height, stuff, front, back, 0, thick, grain);
            if (o.sill > .1f)
            {
                piece(o.from, o.to, o.sill, o.head, Stuff::Glass, Finish::Pane, Finish::Pane, thick * .5f - .05f, .1f, 1.5f);
            }
            at = o.to;
        }
        piece(at, length, 0, height, stuff, front, back, 0, thick, grain);
    }
    void box(Vec3 low, Vec3 size, Stuff stuff, Finish finish, float grain, bool loose = false)
    {
        // Lying: u east, v north, so that u x v points up.
        add({low + Vec3{0, 0, size.z}, {1, 0, 0}, {0, 0, -1}, size.x, size.z, size.y, stuff, finish, finish, finish, grain,
             loose});
    }
    void floor(float x0, float x1, float z0, float z1, float top, Finish above, Finish below)
    {
        if (x1 - x0 > .1f && z1 - z0 > .1f)
        {
            add({{x0, top - kFloor, z1}, {1, 0, 0}, {0, 0, -1}, x1 - x0, z1 - z0, kFloor, Stuff::Concrete, above, below,
                 Finish::Facade, 2.5f, false});
        }
    }
    void column(float x, float z, float foot, float height)
    {
        constexpr float side = 1.15f;
        add({{x - side * .5f, foot, z - side * .5f}, {1, 0, 0}, {0, 1, 0}, side, height, side, Stuff::Concrete,
             Finish::Interior, Finish::Interior, Finish::Interior, 1.9f, false});
    }
};
} // namespace

Blueprint provingBuilding()
{
    Builder b;
    const float x0 = -kWide / 2, x1 = kWide / 2, z0 = -kDeep / 2, z1 = kDeep / 2;
    // The stairwell, in the north-west corner.
    const float sx0 = x0 + kWall, sx1 = sx0 + 13.5f, sz0 = z0 + kWall, sz1 = sz0 + 3.8f;
    auto windows = [](float length, float first, float pitch, float width, float sill, float head) {
        std::vector<Opening> out;
        for (float at = first; at + width < length - 1.f; at += pitch)
        {
            out.push_back({at, at + width, sill, head});
        }
        return out;
    };
    for (int s = 0; s < kStoreys; s++)
    {
        const float foot = float(s) * kStorey, height = kStorey - kFloor;
        const Stuff shell = s == 0 ? Stuff::Concrete : Stuff::Brick;
        const Finish face = s == 0 ? Finish::Accent : Finish::Facade;
        const float hx = x0 + kWall * .5f, tx = x1 - kWall * .5f, hz = z0 + kWall * .5f, tz = z1 - kWall * .5f;
        // South: the front, with the entrance; north; and the two ends. The
        // walls stand under the edge of the slab above.
        std::vector<Opening> front = s ? windows(kWide, 2.6f, 5.6f, 3.4f, 1.7f, 5.2f)
                                       : std::vector<Opening>{{3, 9, 1.2f, 5.4f}, {16.4f, 21.6f, 0, 5.4f}, {29, 35, 1.2f, 5.4f}};
        b.wall({x0, foot, tz}, {x1, foot, tz}, height, kWall, shell, face, Finish::Interior, front);
        std::vector<Opening> rear = s ? windows(kWide, 2.6f, 5.6f, 3.4f, 1.7f, 5.2f)
                                      : std::vector<Opening>{{4, 7.6f, 0, 5.2f}, {14, 19, 1.7f, 5.2f}, {26, 31, 1.7f, 5.2f}};
        b.wall({x1, foot, hz}, {x0, foot, hz}, height, kWall, shell, face, Finish::Interior, rear);
        const float inner = kDeep - 2 * kWall;
        std::vector<Opening> end = s ? windows(inner, 3.2f, 7.3f, 3.6f, 1.7f, 5.2f)
                                     : std::vector<Opening>{{10.2f, 14.4f, 0, 5.2f}};
        b.wall({tx, foot, z1 - kWall}, {tx, foot, z0 + kWall}, height, kWall, shell, face, Finish::Interior, end);
        b.wall({hx, foot, z0 + kWall}, {hx, foot, z1 - kWall}, height, kWall, shell, face, Finish::Interior, end);
        for (float x : {-6.2f, 6.2f})
        {
            for (float z : {-4.6f, 4.6f})
            {
                b.column(x, z, foot, height);
            }
        }
        // Partitions, with doorways.
        b.wall({6.2f, foot, z0 + kWall}, {6.2f, foot, -5.2f}, height, .35f, Stuff::Plaster, Finish::Interior,
               Finish::Interior, {{2.2f, 5.2f, 0, 5}});
        b.wall({6.2f, foot, 5.2f}, {6.2f, foot, z1 - kWall}, height, .35f, Stuff::Plaster, Finish::Interior,
               Finish::Interior, {{1.8f, 4.8f, 0, 5}});
        b.wall({6.8f, foot, -4.6f}, {x1 - kWall, foot, -4.6f}, height, .35f, Stuff::Plaster, Finish::Interior,
               Finish::Interior, {{4.2f, 7.2f, 0, 5}});
        if (s)
        {
            b.wall({x0 + kWall, foot, 4.6f}, {-6.8f, foot, 4.6f}, height, .35f, Stuff::Plaster, Finish::Interior,
                   Finish::Interior, {{5.f, 8.f, 0, 5}});
        }
        // The slab above, around the stairwell on all but the roof... which
        // is reached too, so the hole goes all the way up.
        const float top = foot + kStorey;
        const Finish above = s == kStoreys - 1 ? Finish::Roof : s ? Finish::Boards : Finish::Tiles;
        b.floor(x0, x1, sz1, z1, top, above, Finish::Ceiling);
        b.floor(sx1, x1, z0, sz1, top, above, Finish::Ceiling);
        b.floor(x0, sx1, z0, sz0, top, above, Finish::Ceiling);
        b.floor(x0, sx0, sz0, sz1, top, above, Finish::Ceiling);
        // A straight flight along the north wall, each storey the same way.
        constexpr int steps = 13;
        const float rise = kStorey / steps, run = (sx1 - sx0) / steps;
        for (int k = 0; k < steps; k++)
        {
            const float y = foot + rise * float(k + 1), deep = std::min(1.15f, y - foot);
            b.box({sx0 + run * float(k), y - deep, sz0}, {run, deep, sz1 - sz0}, Stuff::Concrete, Finish::Tiles, 4.2f);
        }
        // Furniture, held by nothing.
        const float ground = foot + .02f;
        b.box({10, ground, 4}, {3.4f, 1.7f, 1.7f}, Stuff::Wood, Finish::Crate, 4, true);
        b.box({12.6f, ground, 8.4f}, {1.8f, 1.8f, 1.8f}, Stuff::Wood, Finish::Crate, 4, true);
        b.box({-14.f, ground, 8.6f}, {4.2f, 1.6f, 1.8f}, Stuff::Wood, Finish::Crate, 5, true);
        b.box({-1.4f, ground, -8.4f}, {1.9f, 1.9f, 1.9f}, Stuff::Wood, Finish::Crate, 4, true);
        b.box({14.f, ground, -9.6f}, {1.6f, 3.4f, 1.6f}, Stuff::Wood, Finish::Crate, 4, true);
    }
    // The parapet and, over the middle, a water tank on steel legs.
    const float roof = kStorey * kStoreys;
    b.wall({x0, roof, z1 - .25f}, {x1, roof, z1 - .25f}, 1.5f, .5f, Stuff::Brick, Finish::Facade, Finish::Facade);
    b.wall({x1, roof, z0 + .25f}, {x0, roof, z0 + .25f}, 1.5f, .5f, Stuff::Brick, Finish::Facade, Finish::Facade);
    b.wall({x1 - .25f, roof, z1 - .5f}, {x1 - .25f, roof, z0 + .5f}, 1.5f, .5f, Stuff::Brick, Finish::Facade, Finish::Facade);
    b.wall({x0 + .25f, roof, z0 + .5f}, {x0 + .25f, roof, z1 - .5f}, 1.5f, .5f, Stuff::Brick, Finish::Facade, Finish::Facade);
    const float tx = 9, tz = -1.5f;
    for (float x : {-2.4f, 2.4f})
    {
        for (float z : {-2.f, 2.f})
        {
            b.add({{tx + x - .25f, roof, tz + z - .25f}, {1, 0, 0}, {0, 1, 0}, .5f, 4, .5f, Stuff::Steel, Finish::Metal,
                   Finish::Metal, Finish::Metal, 4, false});
        }
    }
    b.box({tx - 3, roof + 4, tz - 2.6f}, {6, .4f, 5.2f}, Stuff::Steel, Finish::Metal, 6);
    b.box({tx - 2.7f, roof + 4.4f, tz - 2.3f}, {5.4f, 4.2f, 4.6f}, Stuff::Steel, Finish::Accent, 6);
    // A canopy over the entrance, on two posts.
    b.box({-5, 6.2f, z1}, {10, .5f, 5}, Stuff::Concrete, Finish::Accent, 2.4f);
    for (float x : {-4.4f, 3.9f})
    {
        b.add({{x, 0, z1 + 4}, {1, 0, 0}, {0, 1, 0}, .5f, 6.2f, .5f, Stuff::Steel, Finish::Metal, Finish::Metal,
               Finish::Metal, 7, false});
    }
    return b.plan;
}

MapData provingGround()
{
    MapData map;
    map.name = "prueba";
    map.arena = Arena::Proving;
    auto box = [&](const char *zone, Vec3 low, Vec3 high) {
        Prop p;
        p.zone = zone;
        p.colliderCenter = p.position = (low + high) * .5f;
        p.colliderHalf = (high - low) * .5f;
        map.props.push_back(p);
    };
    constexpr float yard = 72;
    box("ground", {-yard, -6, -yard}, {yard, 0, yard});
    for (float side : {-1.f, 1.f})
    {
        box("wall", {side * yard - 1, 0, -yard}, {side * yard + 1, 9, yard});
        box("wall", {-yard, 0, side * yard - 1}, {yard, 9, side * yard + 1});
    }
    // Somewhere to watch from, with steps up to it, and cover to shoot from.
    box("stand", {-14, 0, 48}, {14, 9, 56});
    for (int i = 0; i < 15; i++)
    {
        box("step", {14.f + float(14 - i) * 1.1f, 0, 49}, {15.1f + float(14 - i) * 1.1f, .6f * float(i + 1), 55});
    }
    for (Vec3 at : {Vec3{-22, 0, 32}, Vec3{0, 0, 36}, Vec3{22, 0, 32}, Vec3{40, 0, 0}, Vec3{-40, 0, 0}, Vec3{0, 0, -34}})
    {
        box("cover", at - Vec3{2.6f, 0, .6f}, at + Vec3{2.6f, 2.4f, .6f});
    }
    map.bounds = {{-yard, -6, -yard}, {yard, 46, yard}};
    for (int i = 0; i < 12; i++)
    {
        map.spawns.push_back({{-11 + 2.f * float(i), .1f, 44}, 0, i % 3});
    }
    // The show needs its machines; here they stay out of sight.
    for (int i = 0; i < 4; i++)
    {
        const Vec3 at{-60.f + 40.f * float(i), -60, -60};
        map.vaults.push_back({at, -1, at + Vec3{0, 0, 2}, 0, -1});
        map.stations.push_back({at + Vec3{0, 0, 40}, -1, at + Vec3{0, 0, 42}, 0, -1});
    }
    map.building = provingBuilding();
    return map;
}

MapData emptyStage()
{
    MapData map = provingGround();
    map.name = "plató";
    // The floor is drawn with what is built on it: a block, out of the way.
    Builder b;
    b.box({-130, 0, 120}, {4, 2, 4}, Stuff::Concrete, Finish::Accent, 2);
    map.building = b.plan;
    map.props.clear();
    auto box = [&](const char *zone, Vec3 low, Vec3 high) {
        Prop p;
        p.zone = zone;
        p.colliderCenter = p.position = (low + high) * .5f;
        p.colliderHalf = (high - low) * .5f;
        map.props.push_back(p);
    };
    constexpr float yard = 140;
    box("ground", {-yard, -6, -yard}, {yard, 0, yard});
    box("roof", {40, 16, -100}, {110, 17, 60});
    for (int i = 0; i < 12; i++)
    {
        box("step", {-50, 0, -8.f - 1.1f * float(i + 1)}, {-40, .42f * float(i + 1), -8.f - 1.1f * float(i)});
    }
    box("landing", {-50, 0, -60}, {-40, .42f * 12, -8.f - 1.1f * 12});
    map.bounds = {{-yard, -6, -yard}, {yard, 46, yard}};
    return map;
}
} // namespace lb
