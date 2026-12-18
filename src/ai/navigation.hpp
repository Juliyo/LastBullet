#pragma once
// Waypoint navigation for the original Landing graph and directed arena routes.
#include "sim/world.hpp"
#include <optional>
#include <vector>

namespace lb::ai
{
class NavGraph
{
  public:
    explicit NavGraph(const MapData &map);
    size_t size() const
    {
        return nodes.size();
    }
    Vec3 position(int n) const
    {
        return nodes[size_t(n)].position;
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

  private:
    struct Edge
    {
        int to;
        float cost;
        std::vector<int> floors, walls; // cells under it, cells in its way
        bool open = true;
    };
    struct Node
    {
        Vec3 position;
        std::vector<Edge> edges;
        int floor = -1;
        bool standing = true;
    };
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
    bool wantsJump() const
    {
        return jumpRequest;
    }

  private:
    Path path;
    size_t index = 0;
    float stuckTime = 0, bestDistance = 1e30f;
    size_t lastIndex = size_t(-1);
    bool jumpRequest = false;
};
} // namespace lb::ai
