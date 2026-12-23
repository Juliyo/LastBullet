#pragma once
// Waypoint navigation for the original Landing graph and directed arena routes.
#include "sim/world.hpp"
#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace lb::ai
{
class NavGraph
{
  public:
    explicit NavGraph(const MapData &map);
    NavGraph(NavGraph &&) = default; // not to be copied: the ruins are its own
    size_t size() const
    {
        return nodes.size();
    }
    Vec3 position(int n) const
    {
        return nodes[size_t(n)].position;
    }
    bool standing(int n) const // there is still a floor under it
    {
        return !ruins || nodes[size_t(n)].standing;
    }
    // Closest node the agent can walk to in a straight line.
    int closestNode(const PhysicsWorld &physics, Vec3 at) const;
    // A* over node indices. Uses a zero heuristic on maps with shortcuts.
    std::vector<int> search(int from, int to) const;
    // Dijkstra from one node: cost to every node, used to pick the nearest item.
    std::vector<float> costsFrom(int from) const;
    int randomNode(Random &random) const;
    // Closes the links over broken floors and opens the ones through walls
    // that are no longer there.
    void sync(const std::vector<uint8_t> &panels);
    // Once a tick: follows the buildings that come down, a few links each time.
    void follow(const PhysicsWorld &physics);
    // Somebody got stuck on the way to this waypoint: go around for a while.
    void beware(Vec3 waypoint);
    // It changes when any link opens or closes.
    uint32_t version() const
    {
        return version_;
    }
    // What it costs to walk from one point to the other and back in a straight
    // line, feeling the floor on the way; below 0, no way.
    // The built links that a probe finds closed, as {from, to}: none, while
    // everything stands.
    std::vector<std::pair<int, int>> misjudged(const PhysicsWorld &physics) const;
    static void probe(const PhysicsWorld &physics, Vec3 from, Vec3 to, float &forth, float &back, float fall = 26);

  private:
    struct Edge
    {
        int to;
        float cost;
        std::vector<int> floors, walls; // cells under it, cells in its way
        bool open = true;
        bool extra = false; // only there since something fell
        float built = 0;    // the cost it had then
    };
    struct Node
    {
        Vec3 position;
        std::vector<Edge> edges;
        int floor = -1;
        bool standing = true;
        float wary = -1; // until when it is better avoided
    };
    struct Ruins;
    std::shared_ptr<Ruins> ruins; // on maps with buildings that come down
    float clock_ = 0;
    // The nodes from which some base can still be reached.
    std::vector<uint8_t> joined;
    uint32_t joinedVersion = 0;
    float joinedAt = 0;
    void join();
    uint32_t version_ = 0;
    // The last answers of closestNode: the same places are asked again and again.
    struct Asked
    {
        Vec3 at;
        int node;
        uint32_t version;
        float until = -1;
    };
    mutable std::array<Asked, 32> asked{};
    mutable size_t nextAsked = 0;
    int findClosest(const PhysicsWorld &physics, Vec3 at) const;
    void prepareRuins(const MapData &map);
    void restore();
    void pass(int from, int to, bool open, float cost, bool extra);
    float toll(const Edge &e) const // of going through it now
    {
        const Node &n = nodes[size_t(e.to)];
        return n.wary > clock_ ? e.cost + 45 : e.cost;
    }
    bool usable(const Edge &e) const
    {
        return e.open && (!ruins || nodes[size_t(e.to)].standing);
    }
    std::vector<uint8_t> seen; // pieces at the last update
    void addBreaches(const MapData &map);
    std::vector<Node> nodes;
    bool shortcuts = false;
};

using Path = std::vector<Vec3>;

class PathPlanner
{
  public:
    PathPlanner(const NavGraph &graph, const PhysicsWorld &physics) : graph(graph), physics(physics)
    {
    }
    std::optional<Path> toPosition(Vec3 from, Vec3 to) const;
    // Nearest pickup of one kind that is available, by path cost.
    std::optional<Path> toItem(const World &world, Vec3 from, PickupKind kind, float *cost = nullptr) const;
    std::optional<Path> random(Vec3 from, Random &rng) const;
    // A waypoint around a place, to keep moving while guarding it.
    std::optional<Path> around(Vec3 from, Vec3 centre, float radius, Random &rng) const;
    // Cut off on a remnant: a place within a jump with somewhere to go from
    // it. They are tried a few at a time, from the nearest on.
    bool cut(Vec3 from) const; // hardly anywhere can be reached from here
    std::optional<Vec3> landing(Vec3 from, int skip) const;
    // Walking distance from a position to a waypoint.
    float cost(Vec3 from, int node) const;

  private:
    const NavGraph &graph;
    const PhysicsWorld &physics;
    Path build(Vec3 from, const std::vector<int> &nodes, Vec3 to) const;
};

class PathFollower
{
  public:
    void set(Path p);
    void clear()
    {
        path.clear();
    }
    bool active() const
    {
        return !path.empty();
    }
    bool finished() const
    {
        return path.empty();
    }
    Vec3 destination() const
    {
        return path.empty() ? Vec3{} : path.back();
    }
    Vec3 current() const
    {
        return path.empty() ? Vec3{} : path[std::min(index, path.size() - 1)];
    }
    // Returns the point to steer towards, advancing and smoothing the path.
    std::optional<Vec3> steer(const PhysicsWorld &physics, const MotorState &motor);
    bool stuck() const
    {
        return stuckTime > 2.5f;
    }
    bool gaveUp() const // the last call left the path for lack of progress
    {
        return gaveUp_;
    }
    bool wantsJump() const
    {
        return jumpRequest;
    }

  private:
    Path path;
    size_t index = 0;
    float stuckTime = 0, bestDistance = 1e30f;
    size_t lastIndex = size_t(-1);
    bool jumpRequest = false, gaveUp_ = false;
};
} // namespace lb::ai
