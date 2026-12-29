// Keeps the routes true while the buildings come down: floors that have gone,
// ways that the rubble blocks, and the new ones it opens.
#include "ai/navigation.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace lb::ai
{
namespace
{
constexpr float kSpan = 9;     // how long a new link may be
constexpr float kLeap = 2.35f;  // what a jump climbs, with some to spare
constexpr float kFall = 26;    // how far down it is worth jumping
constexpr int kProbes = 4;     // links looked at in each tick
constexpr float kSoon = .5f, kLater = 3; // seconds after a change
} // namespace

struct NavGraph::Ruins
{
    struct Link
    {
        int a, b;
        bool forth, back; // built ways; the others are only there for the ruins
        bool fresh;       // neither of them: a possible shortcut
    };
    struct Cell
    {
        std::vector<int> nodes, links;
        float due = -1, last = -1; // when to look at it again, and the last time
        bool queued = false;
    };
    std::vector<Vec3> home; // of each node
    std::vector<Link> links;
    std::vector<int> bases;    // nodes by the spawns
    std::vector<int> transits; // nodes at the ends of each: from, to
    std::vector<uint8_t> severed;
    int columns = 0, rows = 0;
    float x = 0, z = 0;
    static constexpr float side = 8;
    std::vector<Cell> cells;
    std::vector<int> queue; // cells to look at, the first one from `at` on
    size_t at = 0;
    bool started = false;
    uint32_t era = 0;
    uint64_t changes = 0;
    std::vector<int> state; // of every chunk at the last look
    std::vector<int> fallen;
    std::vector<Vec3> lies; // where each of them was then
    std::vector<uint32_t> tiles;
    size_t turn = 0;
    float hillsAt = 0;

    Cell &cell(Vec3 p)
    {
        const int i = std::clamp(int((p.x - x) / side), 0, columns - 1), j = std::clamp(int((p.z - z) / side), 0, rows - 1);
        return cells[size_t(j * columns + i)];
    }
    void mark(Vec3 p, float now, float reach = 2.5f)
    {
        const int i0 = std::clamp(int((p.x - reach - x) / side), 0, columns - 1),
                  i1 = std::clamp(int((p.x + reach - x) / side), 0, columns - 1),
                  j0 = std::clamp(int((p.z - reach - z) / side), 0, rows - 1),
                  j1 = std::clamp(int((p.z + reach - z) / side), 0, rows - 1);
        for (int j = j0; j <= j1; j++)
        {
            for (int i = i0; i <= i1; i++)
            {
                Cell &c = cells[size_t(j * columns + i)];
                c.due = c.due < 0 ? now + kSoon : c.due;
                c.last = now + kLater;
            }
        }
    }
};

void NavGraph::prepareRuins(const MapData &map)
{
    if (map.building.slabs.empty() || nodes.empty())
    {
        return;
    }
    ruins = std::make_shared<Ruins>();
    Ruins &r = *ruins;
    Vec3 low = nodes[0].position, high = low;
    for (const auto &n : nodes)
    {
        r.home.push_back(n.position);
        low = {std::min(low.x, n.position.x), 0, std::min(low.z, n.position.z)};
        high = {std::max(high.x, n.position.x), 0, std::max(high.z, n.position.z)};
    }
    r.x = low.x - 1;
    r.z = low.z - 1;
    r.columns = int((high.x - r.x) / Ruins::side) + 1;
    r.rows = int((high.z - r.z) / Ruins::side) + 1;
    r.cells.resize(size_t(r.columns * r.rows));
    for (size_t i = 0; i < nodes.size(); i++)
    {
        r.cell(nodes[i].position).nodes.push_back(int(i));
    }
    auto isTransit = [&](int a, int b) {
        return std::any_of(map.transits.begin(), map.transits.end(), [&](const Transit &t) { return t.from == a && t.to == b; });
    };
    auto linked = [&](int a, int b) {
        const auto &edges = nodes[size_t(a)].edges;
        return std::any_of(edges.begin(), edges.end(), [&](const Edge &e) { return e.to == b; });
    };
    auto add = [&](Ruins::Link l) {
        const Vec3 p = nodes[size_t(l.a)].position, q = nodes[size_t(l.b)].position;
        Ruins::Cell *seen[3] = {&r.cell(p), &r.cell((p + q) * .5f), &r.cell(q)};
        for (int k = 0; k < 3; k++)
        {
            if (std::find(seen, seen + k, seen[k]) == seen + k)
            {
                seen[k]->links.push_back(int(r.links.size()));
            }
        }
        r.links.push_back(l);
    };
    auto overPad = [&](Vec3 a, Vec3 b) {
        const Vec3 d = (b - a).flat();
        return std::any_of(map.transits.begin(), map.transits.end(), [&](const Transit &t) {
            const float u = std::clamp((t.entrance - a).flat().dot(d) / std::max(.01f, d.lengthSq()), 0.f, 1.f);
            const Vec3 off = lerp(a, b, u) - t.entrance;
            return t.kind != TransitKind::Zip && std::abs(off.y) < 3 && off.flat().length() < t.radius + 1.2f;
        });
    };
    for (int a = 0; a < int(nodes.size()); a++)
    {
        for (const auto &e : nodes[size_t(a)].edges)
        {
            const bool back = linked(e.to, a);
            if (!isTransit(a, e.to) && !isTransit(e.to, a) && (a < e.to || !back))
            {
                add({a, e.to, true, back, false});
            }
        }
        // The nearest ones that are not linked: a wall may fall, or a floor.
        std::vector<std::pair<float, int>> near;
        const Vec3 p = nodes[size_t(a)].position;
        const int i = int((p.x - r.x) / Ruins::side), j = int((p.z - r.z) / Ruins::side);
        for (int v = std::max(0, j - 2); v <= std::min(r.rows - 1, j + 2); v++)
        {
            for (int u = std::max(0, i - 2); u <= std::min(r.columns - 1, i + 2); u++)
            {
                for (int b : r.cells[size_t(v * r.columns + u)].nodes)
                {
                    const Vec3 d = nodes[size_t(b)].position - p;
                    const float flat = d.flat().length();
                    if (b > a && flat > .8f && flat < kSpan && std::abs(d.y) < kFall && !linked(a, b) && !linked(b, a))
                    {
                        near.push_back({flat + std::abs(d.y) * .7f, b});
                    }
                }
            }
        }
        std::sort(near.begin(), near.end());
        // And a few that are only for jumping down, or for whoever comes from there.
        int close = 0, deep = 0;
        std::erase_if(near, [&](const auto &n) {
            return std::abs(nodes[size_t(n.second)].position.y - p.y) > 5 ? ++deep > 4 : ++close > 12;
        });
        for (const auto &[far, b] : near)
        {
            if (!overPad(p, nodes[size_t(b)].position))
            {
                add({a, b, false, false, true});
            }
        }
    }
    for (const auto &t : map.transits)
    {
        r.transits.push_back(t.from);
        r.transits.push_back(t.to);
    }
    r.severed.assign(map.transits.size(), 0);
    for (const auto &s : map.spawns)
    {
        int best = 0;
        for (int i = 0; i < int(nodes.size()); i++)
        {
            best = distance(nodes[size_t(i)].position, s.position) < distance(nodes[size_t(best)].position, s.position) ? i : best;
        }
        if (std::find(r.bases.begin(), r.bases.end(), best) == r.bases.end())
        {
            r.bases.push_back(best);
        }
    }
}

void NavGraph::join()
{
    joinedVersion = version_;
    joinedAt = clock_;
    std::vector<std::vector<int>> from(nodes.size());
    for (size_t i = 0; i < nodes.size(); i++)
    {
        for (const auto &e : nodes[i].edges)
        {
            if (nodes[i].standing && usable(e))
            {
                from[size_t(e.to)].push_back(int(i));
            }
        }
    }
    joined.assign(nodes.size(), 0);
    std::vector<int> todo;
    auto reach = [&](int n) {
        if (nodes[size_t(n)].standing && !std::exchange(joined[size_t(n)], uint8_t(1)))
        {
            todo.push_back(n);
        }
    };
    for (int n : ruins->bases)
    {
        reach(n);
    }
    while (!todo.empty())
    {
        const int n = todo.back();
        todo.pop_back();
        for (int before : from[size_t(n)])
        {
            reach(before);
        }
    }
}

// Opens or closes one way between two nodes.
void NavGraph::pass(int from, int to, bool open, float cost, bool extra)
{
    auto &edges = nodes[size_t(from)].edges;
    const auto e = std::find_if(edges.begin(), edges.end(), [&](const Edge &x) { return x.to == to; });
    if (e == edges.end())
    {
        if (open && extra)
        {
            edges.push_back({to, cost, {}, {}});
            edges.back().extra = true;
            version_++;
        }
        return;
    }
    if (e->open != open)
    {
        version_++;
    }
    if (e->extra && !open)
    {
        edges.erase(e);
        return;
    }
    e->open = open;
    e->cost = open ? cost : e->cost;
}

// As built again, for a new round.
void NavGraph::restore()
{
    Ruins &r = *ruins;
    for (size_t i = 0; i < nodes.size(); i++)
    {
        auto &n = nodes[i];
        n.position = r.home[i];
        n.standing = true;
        n.wary = -1;
        std::erase_if(n.edges, [](const Edge &e) { return e.extra; });
        for (auto &e : n.edges)
        {
            e.open = true;
            e.cost = e.built;
        }
    }
    for (auto &c : r.cells)
    {
        c.due = c.last = -1;
        c.queued = false;
    }
    r.queue.clear();
    joined.clear();
    r.at = 0;
    r.fallen.clear();
    r.lies.clear();
    std::fill(r.severed.begin(), r.severed.end(), 0);
    version_++;
}

// Walks from one point to the other in small steps, feeling for the floor and
// for room to stand. What each way costs, or below 0 when there is none.
namespace
{
// The floor under a point. A ray may slip through the joint between two pieces
// of a slab: when it falls, another one a hand away has to agree.
RayHit floorUnder(const PhysicsWorld &physics, Vec3 at, float up, float down)
{
    const RayHit hit = physics.raycast(at + Vec3{0, up, 0}, at - Vec3{0, down, 0});
    if (hit.hit && hit.point.y > at.y - .6f)
    {
        return hit;
    }
    const Vec3 aside = at + Vec3{.19f, 0, .13f};
    const RayHit other = physics.raycast(aside + Vec3{0, up, 0}, aside - Vec3{0, down, 0});
    return other.hit && (!hit.hit || other.point.y > hit.point.y) ? other : hit;
}
} // namespace

void NavGraph::probe(const PhysicsWorld &physics, Vec3 p, Vec3 q, float &forth, float &back, float fall)
{
    forth = back = -1;
    const Vec3 way = q - p;
    const float flat = way.flat().length();
    const int steps = std::max(1, int(std::ceil(flat / .55f)));
    float tollForth = 0, tollBack = 0, y = p.y, length = 0;
    bool up = true, down = true;
    int crack = 0; // steps left over one
    Vec3 at = p;
    for (int i = 1; i <= steps; i++)
    {
        const float t = float(i) / float(steps);
        Vec3 next{p.x + way.x * t, y, p.z + way.z * t};
        RayHit floor = floorUnder(physics, next, 2.35f, fall);
        if (!floor.hit || floor.point.y < y - 1.f)
        {
            // A crack between two roofs, no wider than a stride?
            for (int k = i + 1; k <= std::min(i + 2, steps) && crack == 0; k++)
            {
                const float s = float(k) / float(steps);
                const RayHit beyond = physics.raycast(Vec3{p.x + way.x * s, y + 2.35f, p.z + way.z * s}, Vec3{p.x + way.x * s, y - .7f, p.z + way.z * s});
                crack = beyond.hit ? k - i : 0;
            }
            if (crack > 0)
            {
                crack--;
                floor.hit = true;
                floor.point.y = y;
                tollForth += 1;
                tollBack += 1;
            }
        }
        else
        {
            crack = 0;
        }
        if (!floor.hit)
        {
            return;
        }
        next.y = floor.point.y;
        const float rise = next.y - y;
        if (std::abs(rise) > tuning::stepHeight + .1f)
        {
            // A jump one way and a drop the other.
            float &climb = rise > 0 ? tollForth : tollBack;
            bool &can = rise > 0 ? up : down;
            can = can && std::abs(rise) < kLeap;
            climb += 5;
            (rise > 0 ? tollBack : tollForth) += 1 + .8f * std::abs(rise);
        }
        const float high = std::max(next.y, y);
        // With the feet on the floor or, over loose stones, just above them.
        // A corner that is only grazed is slid around.
        const Vec3 side = Vec3{-way.z, 0, way.x} * (.45f / std::max(.01f, flat));
        bool clear = false;
        for (const auto &[aside, lift] : {std::pair{0.f, .12f}, {0.f, .7f}, {1.f, .12f}, {-1.f, .12f}, {2.f, .12f}, {-2.f, .12f}})
        {
            const Vec3 a = Vec3{at.x, high + lift, at.z} + side * aside, b = Vec3{next.x, high + lift, next.z} + side * aside;
            if (physics.capsuleClear(a, b))
            {
                clear = true;
                break;
            }
        }
        // The way itself, which the sides could go around: no wall across it.
        for (float h : {1.3f, 3.2f})
        {
            clear = clear && physics.lineOfSight(Vec3{at.x, high + h, at.z}, Vec3{next.x, high + h, next.z});
        }
        if (!clear || (!up && !down))
        {
            return;
        }
        length += distance(at, next);
        y = next.y;
        at = next;
    }
    if (std::abs(y - q.y) > .8f)
    {
        return;
    }
    forth = up ? length + tollForth : -1;
    back = down ? length + tollBack : -1;
}

void NavGraph::follow(const PhysicsWorld &physics)
{
    clock_ += kTickDt;
    const Structure *building = physics.structure();
    if (!ruins || !building)
    {
        return;
    }
    Ruins &r = *ruins;
    const auto &chunks = building->chunks();
    const auto &mound = building->mound();
    if (!r.started || r.era != building->era())
    {
        if (std::exchange(r.started, true))
        {
            restore();
        }
        r.era = building->era();
        r.changes = 0;
        r.state.assign(chunks.size(), Structure::Standing);
        r.tiles = mound.tiles;
    }
    if (r.changes != building->changes())
    {
        r.changes = building->changes();
        for (size_t i = 0; i < chunks.size(); i++)
        {
            const int now = building->state(int(i)), before = r.state[i];
            if (now == before)
            {
                continue;
            }
            r.state[i] = now;
            if (before == Structure::Standing)
            {
                r.mark(chunks[i].centre, clock_);
            }
            if (now >= 0 && before < 0)
            {
                r.fallen.push_back(int(i));
                r.lies.push_back(chunks[i].centre);
            }
        }
        for (size_t t = 0; t < r.severed.size(); t++)
        {
            if (!r.severed[t] && physics.severed(int(t)))
            {
                r.severed[t] = 1;
                pass(r.transits[t * 2], r.transits[t * 2 + 1], false, 0, false);
            }
        }
    }
    // Where the pieces come to rest, a few of them each tick.
    for (size_t k = 0, share = r.fallen.size() / 16 + 1; k < share && !r.fallen.empty(); k++)
    {
        r.turn = (r.turn + 1) % r.fallen.size();
        const int i = r.fallen[r.turn];
        Vec3 &lies = r.lies[r.turn];
        if (r.state[size_t(i)] < 0)
        {
            r.mark(lies, clock_);
            r.fallen[r.turn] = r.fallen.back();
            lies = r.lies.back();
            r.fallen.pop_back();
            r.lies.pop_back();
            continue;
        }
        if (const Vec3 now = building->pose(i).position; distance(now, lies) > .45f)
        {
            r.mark(lies, clock_);
            r.mark(now, clock_);
            lies = now;
        }
    }
    // The hills of rubble rise for a while: now and then is enough.
    const bool hills = clock_ >= r.hillsAt;
    r.hillsAt = hills ? clock_ + 1.6f : r.hillsAt;
    for (size_t t = 0; hills && t < mound.tiles.size() && t < r.tiles.size(); t++)
    {
        if (r.tiles[t] != mound.tiles[t])
        {
            r.tiles[t] = mound.tiles[t];
            const float wide = Structure::Mound::tile * mound.cell;
            r.mark({mound.x + (float(int(t) % mound.across) + .5f) * wide, 0, mound.z + (float(int(t) / mound.across) + .5f) * wide},
                   clock_, wide * .5f);
        }
    }
    for (size_t i = 0; i < r.cells.size(); i++)
    {
        auto &c = r.cells[i];
        if (c.due >= 0 && clock_ >= c.due && !c.queued)
        {
            c.queued = true;
            c.due = c.last > clock_ ? c.last : -1;
            r.queue.push_back(int(i));
        }
    }
    if (joinedVersion != version_ && clock_ - joinedAt > .5f)
    {
        join();
    }
    int left = kProbes;
    while (!r.queue.empty() && left > 0)
    {
        Ruins::Cell &c = r.cells[size_t(r.queue.front())];
        if (r.at == 0)
        {
            for (int n : c.nodes)
            {
                // The floor may be somewhat lower now, or higher with the rubble.
                Node &node = nodes[size_t(n)];
                const Vec3 home = r.home[size_t(n)];
                const RayHit floor = floorUnder(physics, home, 3, 1.6f);
                const bool was = node.standing;
                node.standing = floor.hit && floor.normal.y > .5f;
                const float y = node.standing ? floor.point.y : home.y;
                version_ += was != node.standing;
                node.position.y = std::abs(y - home.y) < .06f ? home.y : y;
            }
        }
        for (; r.at < c.links.size() && left > 0; r.at++)
        {
            const Ruins::Link &l = r.links[size_t(c.links[r.at])];
            const Node &a = nodes[size_t(l.a)], &b = nodes[size_t(l.b)];
            float forth = -1, back = -1;
            if (a.standing && b.standing)
            {
                probe(physics, a.position, b.position, forth, back);
                left--;
            }
            pass(l.a, l.b, forth >= 0, forth, true);
            pass(l.b, l.a, back >= 0, back, true);
        }
        if (r.at >= c.links.size())
        {
            r.at = 0;
            c.queued = false;
            r.queue.erase(r.queue.begin());
        }
    }
}

std::vector<std::pair<int, int>> NavGraph::misjudged(const PhysicsWorld &physics) const
{
    std::vector<std::pair<int, int>> out;
    for (const auto &l : ruins ? ruins->links : std::vector<Ruins::Link>{})
    {
        float forth = 0, back = 0;
        if (l.forth)
        {
            probe(physics, nodes[size_t(l.a)].position, nodes[size_t(l.b)].position, forth, back);
        }
        if (forth < 0)
        {
            out.push_back({l.a, l.b});
        }
        if (l.back && back < 0)
        {
            out.push_back({l.b, l.a});
        }
    }
    return out;
}

void NavGraph::beware(Vec3 waypoint)
{
    for (auto &n : nodes)
    {
        if (distance(n.position, waypoint) < .3f)
        {
            n.wary = clock_ + 9;
        }
    }
}
} // namespace lb::ai
