#include "ai/navigation.hpp"
#include <algorithm>
#include <queue>

namespace lb::ai
{
namespace
{
// A centre ray can miss the edge that is still supporting the pilot's feet.
// Only project to a lower floor when the capsule has actually left the ledge.
Vec3 onFloor(const PhysicsWorld &physics, Vec3 p, float depth)
{
    const auto hit = physics.raycast(p + Vec3{0, .5f, 0}, p - Vec3{0, depth, 0});
    if (hit.hit && (physics.transits().empty() || p.y - hit.point.y < .5f || !physics.supported(p)))
    {
        p.y = hit.point.y;
    }
    return p;
}

// A dodge may finish on a relay cabinet or portal arch, above all the
// walkable links. Check for a clear way off the roof onto a nearby route.
bool canDrop(const PhysicsWorld &physics, Vec3 from, Vec3 to)
{
    float drop = from.y - to.y;
    float span = (to - from).flat().lengthSq();
    if (drop < tuning::stepHeight || drop > (physics.structure() ? 52.f : 6.f) || span < 1.f || span > 12.f * 12.f)
    {
        return false;
    }
    Vec3 up{0, .08f, 0};
    Vec3 over{to.x, from.y, to.z};
    Vec3 above{0, .75f, 0}; // over the kerb of a roof
    return (physics.capsuleClear(from + up, over + up) ||
            (physics.structure() && physics.capsuleClear(from + above, over + above))) &&
           physics.capsuleClear(over + up, to + up);
}

// When stranded outside a rail, a single jump can get back onto the
// platform. Verify the low obstruction, headroom and floor on its far side.
bool canVault(const PhysicsWorld &physics, Vec3 from, Vec3 target)
{
    Vec3 step = (target - from).flat();
    float d = step.length();
    if (d < 1.f)
    {
        return false;
    }
    step = step * (std::min(d, 2.4f) / d);
    // Rubble lies lower than the rails of the other arenas.
    Vec3 knee = from + Vec3{0, physics.structure() ? .72f : 1.f, 0};
    Vec3 high = from + Vec3{0, physics.structure() ? 2.5f : 2.3f, 0};
    // A fallen post is too low for the knee and too high for a step.
    const Vec3 shin = from + Vec3{0, .2f, 0};
    const bool blocked = !physics.lineOfSight(knee, knee + step) ||
                         (physics.structure() && !physics.capsuleClear(shin, shin + step));
    return blocked && physics.capsuleClear(from, high) &&
           physics.capsuleClear(high, high + step) &&
           (physics.raycast(knee + step, knee + step - Vec3{0, 2, 0}).hit ||
            (physics.structure() && target.y < from.y - 3)); // over the parapet, and down
}

// Two rays, at knee and head height, approximate the capsule's clearance.
bool walkable(const PhysicsWorld &physics, Vec3 a, Vec3 b)
{
    if (std::abs(a.y - b.y) > 3.5f)
    {
        return false;
    }
    if (!physics.transits().empty())
    {
        // Clear sight through a gap does not mean we can walk across it.
        // Also avoid cutting across an unrelated pad on the way to a goal.
        Vec3 delta = (b - a).flat();
        for (const auto &t : physics.transits())
        {
            // Test the whole swept segment with room for lateral inertia.
            // Sparse point samples miss tangents to a circular trigger.
            float u = std::clamp((t.entrance - a).flat().dot(delta) / std::max(.0001f, delta.lengthSq()), 0.f, 1.f);
            Vec3 nearest = lerp(a, b, u) - t.entrance;
            if (std::abs(nearest.y) > 2.f)
            {
                continue;
            }
            bool portal = t.kind == TransitKind::Portal;
            if (distance(t.entrance, b) < .5f)
            {
                // In Vértice all arches run along X. Align with the opening
                // before approaching instead of cutting through the frame.
                if (portal && std::abs(delta.x) > 1.6f)
                {
                    return false;
                }
                continue;
            }
            float margin = portal ? 3.62f : t.radius + 1.12f;
            if (u > .0001f && nearest.flat().lengthSq() < margin * margin)
            {
                return false;
            }
        }
        int samples = int(std::ceil(delta.length() / 1.2f));
        for (int i = 1; i < samples; i++)
        {
            Vec3 p = lerp(a, b, float(i) / float(samples));
            // A ray just seeing ground somewhere below a ramp still allows
            // a diagonal shortcut into its vertical side. Follow its grade.
            if (!physics.raycast(p + Vec3{0, .48f, 0}, p - Vec3{0, .48f, 0}).hit)
            {
                return false;
            }
        }
    }
    // Rays along both sides of the capsule too: a line that only grazes a
    // corner is not a way the body fits through.
    Vec3 side = (b - a).flat();
    side = side.lengthSq() > 1e-6f ? Vec3{-side.z, 0, side.x}.normalized() * (tuning::capsuleRadius * .9f) : Vec3{};
    for (float h : {1.1f, 3.2f})
    {
        for (Vec3 o : {Vec3{}, side, side * -1.f})
        {
            if (!physics.lineOfSight(a + o + Vec3{0, h, 0}, b + o + Vec3{0, h, 0}))
            {
                return false;
            }
        }
    }
    // A post is thin enough to stand between those rays.
    const Vec3 lift{0, .65f, 0};
    return !physics.structure() || physics.capsuleClear(a + lift, b + lift);
}
} // namespace

NavGraph::NavGraph(const MapData &map)
{
    shortcuts = !map.transits.empty();
    nodes.resize(map.nav.size());
    for (size_t i = 0; i < map.nav.size(); i++)
    {
        nodes[i].position = map.nav[i].position;
    }
    // The original graph was directed; links are kept as exported and mirrored
    // when the way back is climbable (a double jump reaches about 4.5 m).
    auto link = [&](int a, int b) {
        auto &edges = nodes[size_t(a)].edges;
        if (std::none_of(edges.begin(), edges.end(), [&](const Edge &e) { return e.to == b; }))
        {
            float cost = distance(nodes[size_t(a)].position, nodes[size_t(b)].position);
            for (const auto &t : map.transits)
            {
                if (a == t.from && b == t.to)
                {
                    cost = tuning::runSpeed * (t.flight + .12f);
                }
            }
            edges.push_back({b, cost, {}, {}});
        }
    };
    for (size_t i = 0; i < map.nav.size(); i++)
    {
        for (int to : map.nav[i].links)
        {
            link(int(i), to);
            if (!shortcuts && nodes[i].position.y - nodes[size_t(to)].position.y < 3.8f)
            {
                link(to, int(i));
            }
        }
    }
    if (!map.cells.empty())
    {
        seen.assign(map.cells.size(), 1);
        addBreaches(map);
    }
    for (auto &n : nodes)
    {
        for (auto &e : n.edges)
        {
            e.built = e.cost;
        }
    }
    prepareRuins(map);
}

namespace
{
bool over(const Prop &box, Vec3 p, float margin)
{
    Vec3 d = p - box.colliderCenter;
    return std::abs(d.dot(box.basis.column(0))) <= box.colliderHalf.x + margin &&
           std::abs(d.dot(box.basis.column(2))) <= box.colliderHalf.z + margin;
}
} // namespace

// The floors under each link, and extra links that a wall blocks today.
void NavGraph::addBreaches(const MapData &map)
{
    std::vector<size_t> near;
    // Returns false when something that never breaks is in the way.
    auto survey = [&](Vec3 a, Vec3 b, Edge &e, bool solids) {
        const float reach = distance(a, b) * .5f;
        const Vec3 middle = (a + b) * .5f;
        const int steps = std::max(1, int(std::ceil(reach * 2 / .5f)));
        near.clear();
        for (size_t i = 0; i < map.props.size(); i++)
        {
            const auto &p = map.props[i];
            if ((p.colliderCenter - middle).flat().length() < reach + p.colliderHalf.flat().length() + 1 &&
                std::abs(p.colliderCenter.y - middle.y) < p.colliderHalf.y + 6)
            {
                near.push_back(i);
            }
        }
        for (int s = 0; s <= steps; s++)
        {
            Vec3 p = lerp(a, b, float(s) / float(steps));
            // In Alameda the bottom of a new opening often rests directly
            // on the surveyed terrain instead of a separate floor box.
            bool held = solids && map.terrain && std::abs(map.terrain.height(p.x, p.z) - p.y) < .1f;
            for (size_t i : near)
            {
                const auto &prop = map.props[i];
                const float bottom = prop.colliderCenter.y - prop.colliderHalf.y,
                            top = prop.colliderCenter.y + prop.colliderHalf.y;
                const int cell = map.panelOf(i);
                if (std::abs(top - p.y) < .1f && over(prop, p, .01f))
                {
                    if (cell >= 0 && std::find(e.floors.begin(), e.floors.end(), cell) == e.floors.end())
                    {
                        e.floors.push_back(cell);
                    }
                    held = true;
                }
                else if (solids && top > p.y + .4f && bottom < p.y + 4.05f && over(prop, p, .62f))
                {
                    if (cell < 0)
                    {
                        return false;
                    }
                    if (std::find(e.walls.begin(), e.walls.end(), cell) == e.walls.end())
                    {
                        e.walls.push_back(cell);
                    }
                }
            }
            if (solids && !held)
            {
                return false;
            }
        }
        return true;
    };
    for (size_t i = 0; i < nodes.size(); i++)
    {
        Edge here;
        survey(nodes[i].position, nodes[i].position, here, false);
        nodes[i].floor = here.floors.empty() ? -1 : here.floors[0];
        for (auto &e : nodes[i].edges)
        {
            survey(nodes[i].position, nodes[size_t(e.to)].position, e, false);
        }
    }
    auto pad = [&](size_t n) {
        return std::any_of(map.transits.begin(), map.transits.end(), [&](const Transit &t) { return t.from == int(n); });
    };
    for (size_t a = 0; a < nodes.size(); a++)
    {
        for (size_t b = a + 1; b < nodes.size(); b++)
        {
            const Vec3 p = nodes[a].position, q = nodes[b].position;
            const auto &linked = nodes[a].edges;
            if (std::abs(p.y - q.y) > .1f || distance(p, q) > 9 || pad(a) || pad(b) ||
                std::any_of(linked.begin(), linked.end(), [&](const Edge &e) { return e.to == int(b); }))
            {
                continue;
            }
            Edge e{int(b), distance(p, q), {}, {}, false};
            if (survey(p, q, e, true) && !e.walls.empty() && e.walls.size() <= 8)
            {
                nodes[a].edges.push_back(e);
                e.to = int(a);
                nodes[b].edges.push_back(e);
            }
        }
    }
}

void NavGraph::sync(const std::vector<uint8_t> &panels)
{
    auto changed = [&] {
        for (size_t i = 0; i < panels.size(); i++)
        {
            if ((panels[i] > 0) != (seen[i] > 0))
            {
                return true;
            }
        }
        return false;
    };
    if (panels.size() != seen.size() || !changed())
    {
        return;
    }
    seen = panels;
    auto stands = [&](int cell) { return seen[size_t(cell)] > 0; };
    for (auto &n : nodes)
    {
        n.standing = n.floor < 0 || stands(n.floor);
        for (auto &e : n.edges)
        {
            e.open = std::all_of(e.floors.begin(), e.floors.end(), stands) &&
                     std::none_of(e.walls.begin(), e.walls.end(), stands);
        }
    }
}

int NavGraph::closestNode(const PhysicsWorld &physics, Vec3 at) const
{
    if (!ruins)
    {
        return findClosest(physics, at);
    }
    for (const auto &a : asked)
    {
        if (a.until > clock_ && a.version == version_ && (a.at - at).lengthSq() < .3f * .3f)
        {
            return a.node;
        }
    }
    const int node = findClosest(physics, at);
    asked[nextAsked++ % asked.size()] = {at, node, version_, clock_ + 1.5f};
    return node;
}

int NavGraph::findClosest(const PhysicsWorld &physics, Vec3 at) const
{
    // Measure from the ground under the agent: in mid jump every node can look
    // too far below to walk to.
    at = onFloor(physics, at, 30.f);
    std::vector<std::pair<float, int>> order;
    order.reserve(nodes.size());
    for (size_t i = 0; i < nodes.size(); i++)
    {
        if (nodes[i].standing)
        {
            order.push_back({distance(nodes[i].position, at) + (nodes[i].wary > clock_ ? 20.f : 0.f), int(i)});
        }
    }
    // The nearest nodes can all be behind a wall (a nook between buildings):
    // keep looking further out for one in reach, but not across the whole
    // district: each look is a sweep through the world.
    const size_t looks = ruins ? 26 : 48;
    if (order.size() > looks)
    {
        std::partial_sort(order.begin(), order.begin() + looks, order.end());
        order.resize(looks);
    }
    else
    {
        std::sort(order.begin(), order.end());
    }
    // Cut off from the rest by the ruins: of no use to go on.
    auto leads = [&](int n) { return joined.empty() || joined[size_t(n)]; };
    for (size_t k = 0; k < order.size(); k++)
    {
        if (leads(order[k].second) && walkable(physics, at, nodes[size_t(order[k].second)].position))
        {
            return order[k].second;
        }
    }
    if (!joined.empty())
    {
        // Among the rubble: over a stone, or down from a ledge.
        std::vector<std::pair<float, int>> out;
        for (size_t i = 0; i < nodes.size(); i++)
        {
            const Vec3 way = nodes[i].position - at;
            if (joined[i] && way.y < 3 && way.y > -51 && way.flat().lengthSq() < 17 * 17)
            {
                out.push_back({way.flat().length() + std::abs(way.y) * .5f + (nodes[i].wary > clock_ ? 20.f : 0.f), int(i)});
            }
        }
        std::sort(out.begin(), out.end());
        for (size_t k = 0; k < std::min<size_t>(out.size(), 16); k++)
        {
            float forth = -1, back = -1;
            probe(physics, at, nodes[size_t(out[k].second)].position, forth, back, 52);
            if (forth >= 0)
            {
                return out[k].second;
            }
        }
    }
    if (shortcuts)
    {
        int lower = -1;
        for (auto [cost, index] : order)
        {
            auto goal = nodes[size_t(index)].position;
            if (canDrop(physics, at, goal))
            {
                return index;
            }
            // The outside of a lift has a narrow rail. If a corner prevents
            // a direct drop, slide along it towards the lower end of the lane
            // instead of repeatedly selecting the floor above our heads.
            if (lower < 0 && cost < 12.f && goal.y < at.y && at.y - goal.y < 6.f && (goal - at).flat().lengthSq() > 9.f)
            {
                lower = index;
            }
        }
        if (lower >= 0)
        {
            return lower;
        }
    }
    return order.empty() ? -1 : order.front().second;
}

std::vector<int> NavGraph::search(int from, int to) const
{
    if (from < 0 || to < 0)
    {
        return {};
    }
    const size_t n = nodes.size();
    auto estimate = [&](int id) {
        return shortcuts ? 0.f : distance(nodes[size_t(id)].position, nodes[size_t(to)].position);
    };
    std::vector<float> g(n, 1e30f);
    std::vector<int> parent(n, -1);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> open;
    g[size_t(from)] = 0;
    open.push({0, from});
    while (!open.empty())
    {
        auto [f, at] = open.top();
        open.pop();
        if (at == to)
        {
            break;
        }
        if (f - estimate(at) > g[size_t(at)] + 1e-3f)
        {
            continue; // stale entry
        }
        for (const auto &e : nodes[size_t(at)].edges)
        {
            float cost = g[size_t(at)] + toll(e);
            if (usable(e) && cost < g[size_t(e.to)])
            {
                g[size_t(e.to)] = cost;
                parent[size_t(e.to)] = at;
                open.push({cost + estimate(e.to), e.to});
            }
        }
    }
    if (from != to && parent[size_t(to)] < 0)
    {
        if (!ruins)
        {
            return {};
        }
        // Cut off by the ruins: as near as it is possible to get.
        const Vec3 goal = nodes[size_t(to)].position;
        float nearest = distance(nodes[size_t(from)].position, goal) - 4;
        to = -1;
        for (size_t i = 0; i < n; i++)
        {
            if (parent[i] >= 0 && distance(nodes[i].position, goal) < nearest)
            {
                nearest = distance(nodes[i].position, goal);
                to = int(i);
            }
        }
        if (to < 0)
        {
            return {};
        }
    }
    std::vector<int> route;
    for (int at = to; at >= 0; at = at == from ? -1 : parent[size_t(at)])
    {
        route.push_back(at);
    }
    std::reverse(route.begin(), route.end());
    return route;
}

std::vector<float> NavGraph::costsFrom(int from) const
{
    std::vector<float> g(nodes.size(), 1e30f);
    if (from < 0)
    {
        return g;
    }
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> open;
    g[size_t(from)] = 0;
    open.push({0, from});
    while (!open.empty())
    {
        auto [cost, at] = open.top();
        open.pop();
        if (cost > g[size_t(at)])
        {
            continue;
        }
        for (const auto &e : nodes[size_t(at)].edges)
        {
            if (usable(e) && cost + toll(e) < g[size_t(e.to)])
            {
                g[size_t(e.to)] = cost + toll(e);
                open.push({g[size_t(e.to)], e.to});
            }
        }
    }
    return g;
}

int NavGraph::randomNode(Random &random) const
{
    return nodes.empty() ? -1 : random.below(int(nodes.size()));
}

Path PathPlanner::build(Vec3 from, const std::vector<int> &route, Vec3 to) const
{
    Path path;
    for (int n : route)
    {
        path.push_back(graph.position(n));
    }
    if (path.empty() ||
        (distance(path.back(), to) > .5f && (physics.transits().empty() || walkable(physics, path.back(), to))))
    {
        // A chase can end in mid-air, behind a rail or on another deck.
        // Keep the final reachable waypoint if the last step is impossible.
        path.push_back(to);
    }
    // Skip the first node when the second one is already in reach.
    while (path.size() > 1 && walkable(physics, from, path[1]))
    {
        path.erase(path.begin());
    }
    return path;
}

std::optional<Path> PathPlanner::toPosition(Vec3 from, Vec3 to) const
{
    if (!physics.transits().empty())
    {
        // Never order a pilot to stand at the last airborne position of a
        // moving target. Prefer the actual deck under that position.
        to = onFloor(physics, to, 55.f);
    }
    if (walkable(physics, from, to) && distance(from, to) < 25)
    {
        return Path{to};
    }
    int a = graph.closestNode(physics, from), b = graph.closestNode(physics, to);
    auto route = graph.search(a, b);
    if (route.empty())
    {
        return std::nullopt;
    }
    return build(from, route, to);
}

std::optional<Path> PathPlanner::toItem(const World &world, Vec3 from, PickupKind kind, float *cost) const
{
    int start = graph.closestNode(physics, from);
    auto costs = graph.costsFrom(start);
    const auto &spots = world.map().pickups;
    int best = -1;
    float bestCost = 1e29f;
    for (size_t i = 0; i < spots.size(); i++)
    {
        if (spots[i].kind != kind || spots[i].node < 0 || !world.state().pickups[i].available())
        {
            continue;
        }
        float c = costs[size_t(spots[i].node)];
        if (c < bestCost)
        {
            bestCost = c;
            best = int(i);
        }
    }
    if (best < 0)
    {
        return std::nullopt;
    }
    if (cost)
    {
        *cost = bestCost;
    }
    auto route = graph.search(start, spots[size_t(best)].node);
    if (route.empty())
    {
        return std::nullopt;
    }
    return build(from, route, spots[size_t(best)].position);
}

std::optional<Path> PathPlanner::random(Vec3 from, Random &rng) const
{
    for (int attempt = 0; attempt < 6; attempt++)
    {
        int goal = graph.randomNode(rng);
        if (goal < 0)
        {
            return std::nullopt;
        }
        bool entrance = std::any_of(physics.transits().begin(), physics.transits().end(),
                                    [&](const Transit &t) { return t.from == goal; });
        if (entrance || distance(graph.position(goal), from) < 12)
        {
            continue;
        }
        if (auto p = toPosition(from, graph.position(goal)))
        {
            return p;
        }
    }
    return std::nullopt;
}

std::optional<Path> PathPlanner::around(Vec3 from, Vec3 centre, float radius, Random &rng) const
{
    std::vector<int> near;
    for (int i = 0; i < int(graph.size()); i++)
    {
        Vec3 p = graph.position(i);
        bool entrance = std::any_of(physics.transits().begin(), physics.transits().end(),
                                    [&](const Transit &t) { return t.from == i; });
        if (!entrance && std::abs(p.y - centre.y) < 2 && distance(p, centre) < radius && distance(p, from) > 3)
        {
            near.push_back(i);
        }
    }
    if (near.empty())
    {
        return std::nullopt;
    }
    return toPosition(from, graph.position(near[size_t(rng.below(int(near.size())))]));
}

bool PathPlanner::cut(Vec3 from) const
{
    const auto costs = graph.costsFrom(graph.closestNode(physics, from));
    return size_t(std::count_if(costs.begin(), costs.end(), [](float c) { return c < 1e6f; })) <= graph.size() / 8;
}

std::optional<Vec3> PathPlanner::landing(Vec3 from, int skip) const
{
    std::vector<std::pair<float, int>> near;
    for (int i = 0; i < int(graph.size()); i++)
    {
        const Vec3 p = graph.position(i);
        const float fall = from.y - p.y, away = (p - from).flat().length();
        if (fall < -2.3f || fall > 75 || away < 1.5f || !graph.standing(i) ||
            away > std::min(20.f, tuning::runSpeed * .7f * (1 + std::sqrt(2 * std::max(fall, 0.f) / tuning::gravity))))
        {
            continue;
        }
        const Vec3 chest = from + Vec3{0, 1.6f, 0}, over{p.x, std::max(chest.y, p.y + 1.6f), p.z};
        if (physics.lineOfSight(chest, over) && physics.lineOfSight(over, p + Vec3{0, .8f, 0}))
        {
            near.push_back({away + .3f * std::abs(fall), i});
        }
    }
    std::sort(near.begin(), near.end());
    for (size_t k = size_t(skip); k < std::min(near.size(), size_t(skip) + 3); k++)
    {
        const auto costs = graph.costsFrom(near[k].second);
        if (size_t(std::count_if(costs.begin(), costs.end(), [](float c) { return c < 1e6f; })) > graph.size() / 8)
        {
            return graph.position(near[k].second);
        }
    }
    return std::nullopt;
}

float PathPlanner::cost(Vec3 from, int node) const
{
    return graph.costsFrom(graph.closestNode(physics, from))[size_t(node)];
}

void PathFollower::set(Path p)
{
    path = std::move(p);
    index = 0;
    stuckTime = 0;
    bestDistance = 1e30f;
    lastIndex = size_t(-1);
    jumpRequest = false;
}

std::optional<Vec3> PathFollower::steer(const PhysicsWorld &physics, const MotorState &motor)
{
    jumpRequest = gaveUp_ = false;
    if (path.empty())
    {
        return std::nullopt;
    }
    Vec3 at = motor.position;
    // The trigger fires before we touch the centre of its waypoint. Consume
    // the entrance on takeoff/arrival so we never steer back into it.
    if (motor.launchTime > 0 || motor.portalTime > 0)
    {
        for (const auto &t : physics.transits())
        {
            if (distance(t.entrance, path[index]) < .2f && index + 1 < path.size() &&
                distance(t.exit, path[index + 1]) < .2f && (motor.launchTime > 0 || distance(t.exit, at) < 4.f))
            {
                ++index;
                break;
            }
        }
        if (motor.launchTime > 0)
        {
            return path[index];
        }
    }
    // Advance past reached waypoints and the ones we can already cut to.
    while (index < path.size())
    {
        Vec3 d = path[index] - at;
        bool vertical = !physics.transits().empty();
        bool reached = d.flat().length() < (vertical ? 1.0f : 1.4f) && std::abs(d.y) < (vertical ? 1.1f : 3.f);
        if (!physics.transits().empty() && index + 1 < path.size() && std::abs(path[index + 1].y - path[index].y) > 6.f)
        {
            bool entrance = false;
            for (const auto &t : physics.transits())
            {
                if (distance(t.entrance, path[index]) < .2f)
                {
                    entrance = true;
                }
            }
            if (entrance)
            {
                reached = false;
            }
        }
        bool shortcut = index + 1 < path.size() && walkable(physics, at, path[index + 1]) &&
                        std::abs(path[index + 1].y - at.y) < 1.f;
        if (!reached && !shortcut)
        {
            break;
        }
        index++;
    }
    if (index >= path.size())
    {
        path.clear();
        return std::nullopt;
    }
    // Stuck detection: no progress towards the waypoint for a while.
    Vec3 target = path[index];
    float d = (target - at).flat().length();
    // A long drop can spend more than half a second directly above the
    // goal. The lack of horizontal motion there is intentional.
    if (index != lastIndex || d < bestDistance - .05f || (!physics.transits().empty() && !motor.grounded))
    {
        bestDistance = d;
        lastIndex = index;
        stuckTime = 0;
    }
    else
    {
        stuckTime += kTickDt;
    }
    // Jump onto higher waypoints or when blocked, and use the air jump at the
    // top of the first one to reach ledges a single jump cannot.
    // Vértice's rising edges are ramps. Jumping at every segment
    // overshoots turns and can leave the pilot on the roof of a portal.
    if (!physics.transits().empty())
    {
        // The original route may have been planned in flight. Once we
        // touch down, a node above us or right underneath us is stale.
        // Keep intentional long drops from the observation deck.
        float rise = target.y - at.y;
        if (motor.grounded && stuckTime > .35f && canVault(physics, at, target))
        {
            jumpRequest = true;
            return target;
        }
        // Among ruins, the ways down were felt on the way: on to the very edge.
        const bool under = rise < -3.55f && (physics.structure() ? d < .3f : d < 3.f && !canDrop(physics, at, target));
        if (motor.grounded &&
            (rise > 3.55f || under || stuckTime > .55f))
        {
            gaveUp_ = stuckTime > .55f || (physics.structure() && d < 3);
            path.clear();
            return std::nullopt;
        }
        return target;
    }
    float rise = target.y - at.y;
    if (motor.grounded)
    {
        // A knockback can drop a pilot from Landing's upper walkway into
        // the loading bay. Replan via the ramp before attempting a jump
        // if even the theoretical double jump plus a step cannot reach it.
        constexpr float maxRise =
            (tuning::jumpSpeed * tuning::jumpSpeed + tuning::airJumpSpeed * tuning::airJumpSpeed) /
                (2 * tuning::gravity) +
            tuning::stepHeight;
        if (stuckTime > .25f)
        {
            Vec3 step = (target - at).flat().normalized() * std::min(d, 2.f);
            Vec3 knee = at + Vec3{0, 1, 0}, peak = at + Vec3{0, maxRise + tuning::capsuleRadius, 0};
            bool wall = !physics.lineOfSight(knee, knee + step) && !physics.lineOfSight(peak, peak + step);
            if (rise > maxRise || wall)
            {
                path.clear();
                return std::nullopt;
            }
        }
        jumpRequest = stuckTime > .4f || (rise > tuning::stepHeight + .2f && d < 4.5f);
    }
    else
    {
        jumpRequest = !motor.airJumpUsed && motor.velocity.y < 1.5f && (rise > .7f || stuckTime > .4f);
    }
    return target;
}
} // namespace lb::ai
