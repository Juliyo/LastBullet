#pragma once
// Gameplay geometry, navigation and spawn points, shared by server and client.
#include "core/math.hpp"
#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lb
{
enum class Arena : uint8_t
{
    Landing,
    Vertice,
    Distrito
};
inline constexpr int kArenaCount = 3;
inline const char *arenaId(Arena arena)
{
    return arena == Arena::Distrito ? "distrito" : arena == Arena::Vertice ? "vertice" : "landing";
}
inline std::optional<Arena> parseArena(std::string_view name)
{
    for (int i = 0; i < kArenaCount; i++)
    {
        if (name == arenaId(Arena(i)))
        {
            return Arena(i);
        }
    }
    return std::nullopt;
}
inline const char *arenaTitle(Arena arena)
{
    return arena == Arena::Distrito ? "DISTRITO" : arena == Arena::Vertice ? "VÉRTICE" : "LANDING";
}
// The same names as the player reads them inside a sentence.
inline const char *arenaName(Arena arena)
{
    return arena == Arena::Distrito ? "Distrito" : arena == Arena::Vertice ? "Vértice" : "Landing";
}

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
    int base = -1; // squad that starts the round here
};
enum class TransitKind : uint8_t
{
    Launch,
    Portal
};
struct Transit
{
    TransitKind kind;
    int from, to;
    Vec3 entrance, exit;
    float radius;
    float flight; // seconds for the arc, zero for instantaneous travel
};

// Open, level places where the reactor core of Núcleo can appear. Each one
// sits on a waypoint, so bots always have a route to it.
inline constexpr int kCoreSites = 5;
struct CoreSite
{
    Vec3 position; // on the floor
    int node = -1;
};

// A machine of Atraco: a vault or a cash station. Solid, always in place.
struct Machine
{
    Vec3 position; // on the floor
    int node = -1; // waypoint in front of it
    Vec3 stand;
    float yaw = 0;
};

struct MapData
{
    std::string name;
    Arena arena = Arena::Landing;
    std::vector<Prop> props;
    std::vector<Spawn> spawns;
    std::optional<Spawn> reserveSpawn;
    std::vector<PickupSpot> pickups;
    std::vector<NavNode> nav;
    std::vector<MapLight> lights;
    std::vector<Transit> transits;
    std::array<CoreSite, kCoreSites> coreSites{};
    std::vector<int> panels; // breakable walls: indices of props
    std::vector<Machine> vaults, stations;
    Aabb bounds;

    bool hostsHeist() const
    {
        return !vaults.empty() && stations.size() > 1;
    }
    // Number of panel in props, or -1.
    int panelOf(size_t prop) const;

    static MapData load(const std::filesystem::path &file);
    static MapData loadArena(const std::filesystem::path &assets, Arena arena);
    static MapData parse(const std::string &json, std::string name = "landing");
};

// Looks for the asset folder next to the executable and in parent folders, so
// the game runs from the build tree, an installed folder or the repository.
std::filesystem::path findAssets();
} // namespace lb
