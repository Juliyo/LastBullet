#pragma once
// The arena description. It is read from the same landing.json the 2017 game
// exported from the Unity scene, so the layout, spawns, pickups and the bots'
// waypoint graph are exactly those of the original map.
#include "core/math.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace lb
{
enum class PickupKind : uint8_t
{
    Health,
    Assault,
    Sniper,
    Rocket
};

struct Prop
{
    std::string mesh; // file stem inside assets/props
    std::string zone; // clipping zone it belonged to in the original engine
    Vec3 position, rotation, scale{1, 1, 1};
    Mat3 basis; // rotation only
    Vec3 colliderCenter, colliderHalf;
};
struct MapLight
{
    Vec3 position, direction, color;
};
struct PickupSpot
{
    PickupKind kind;
    Vec3 position;
    int node = -1;
};
struct NavNode
{
    Vec3 position;
    std::vector<int> links;
};
struct Spawn
{
    Vec3 position;
    float yaw = 0;
};

struct MapData
{
    std::string name;
    std::vector<Prop> props;
    std::vector<Spawn> spawns;
    std::vector<PickupSpot> pickups;
    std::vector<NavNode> nav;
    std::vector<MapLight> lights;
    Aabb bounds;

    static MapData load(const std::filesystem::path &file);
    static MapData parse(const std::string &json, std::string name = "landing");
};

// Looks for the asset folder next to the executable and in parent folders, so
// the game runs from the build tree, an installed folder or the repository.
std::filesystem::path findAssets();
} // namespace lb
