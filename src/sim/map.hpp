#pragma once
// Gameplay geometry, navigation and spawn points, shared by server and client.
#include "sim/structure.hpp"
#include <cstdlib>
#include <array>
#include <filesystem>
#include <map>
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
    Distrito,
    Haneul,
    Proving, // the demolition test; not among the arenas a match can choose
    Alameda  // retired: nothing offers it any more
};
inline constexpr int kArenaCount = 4;
inline constexpr bool heistArena(Arena arena)
{
    return arena == Arena::Distrito || arena == Arena::Haneul || arena == Arena::Alameda;
}
inline constexpr int squadCount(Arena arena)
{
    return arena == Arena::Haneul || arena == Arena::Alameda ? 4 : 3;
}
inline const char *arenaId(Arena arena)
{
    return arena == Arena::Proving ? "prueba"
           : arena == Arena::Alameda ? "alameda"
           : arena == Arena::Haneul ? "haneul"
           : arena == Arena::Distrito ? "distrito" : arena == Arena::Vertice ? "vertice" : "landing";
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
    return arena == Arena::Proving ? "ZONA DE DEMOLICIÓN"
           : arena == Arena::Alameda ? "ALAMEDA"
           : arena == Arena::Haneul ? "HANEUL"
           : arena == Arena::Distrito ? "DISTRITO" : arena == Arena::Vertice ? "VÉRTICE" : "LANDING";
}
// The same names as the player reads them inside a sentence.
inline const char *arenaName(Arena arena)
{
    return arena == Arena::Proving ? "Zona de demolición"
           : arena == Arena::Alameda ? "Alameda"
           : arena == Arena::Haneul ? "Haneul"
           : arena == Arena::Distrito ? "Distrito" : arena == Arena::Vertice ? "Vértice" : "Landing";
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
    int panel = -1; // optional mounting on a destructible ceiling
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
    Portal,
    Zip // a cable that carries the pilot to the other end
};
struct Transit
{
    TransitKind kind;
    int from, to;
    Vec3 entrance, exit;
    float radius;
    float flight; // seconds for the arc, zero for instantaneous travel
    bool rope = false; // a Zip that climbs: straight up from the entrance, then over onto the exit
};

// Open, level places where the reactor core of Núcleo can appear. Each one
// sits on a waypoint, so bots always have a route to it.
inline constexpr int kCoreSites = 5;
struct CoreSite
{
    Vec3 position; // on the floor
    int node = -1;
};

// A machine of Atraco: a vault or a cash station.
struct Machine
{
    Vec3 position; // on the floor
    int node = -1; // waypoint in front of it
    Vec3 stand;
    float yaw = 0;
    int loose = -1; // when it stands on a floor that can break
};

// One piece of a breakable wall, floor or free-standing furnishing.
struct Cell
{
    enum Style : uint8_t
    {
        Plain,
        Window,
        Marked,
        Lintel,
        Floor,
        Fixture
    };
    int16_t group = 0, column = 0, row = 0;
    bool anchored = false;
    Style style = Plain;
    uint8_t damageScale = 1; // multiplier for light, removable cover
    int support = -1; // floor cell this one stands on
    std::vector<int> neighbours;
};

// Something heavy on a breakable floor, and where it can come to rest.
struct LooseProp
{
    int prop;
    struct Level
    {
        float y;
        int cell; // -1 when it cannot break
    };
    std::vector<Level> levels; // from the top
};
struct BarrelSpot
{
    Vec3 position; // on the floor
    uint8_t kind;
};

// A street prop drawn by the client. A solid one collides with the convex
// pieces fitted to its own mesh (art/colliders/<model>.json, see
// tools/bake_colliders.cpp), placed exactly as it is drawn.
struct Dressing
{
    std::string model; // art/props/<model>.glb, or art/<folder>/<name>.glb for "folder/name"
    Vec3 position;     // its footprint's centre, on the floor
    float yaw;         // degrees, as the boxes
    Vec3 scale;
    bool solid = false;
    int panel = -1; // visible fittings removed with their respective panel
};
// The file drawn for a dressing model, and the name of its fitted pieces.
inline std::string dressingFile(const std::string &model)
{
    return model.find('/') == std::string::npos ? "art/props/" + model + ".glb" : "art/" + model + ".glb";
}
inline std::string dressingStem(const std::string &model)
{
    return model.substr(model.rfind('/') + 1);
}
struct ConvexPiece
{
    std::vector<Vec3> points;
    std::vector<uint16_t> faces; // triangles over the points, for the debug view
};

// Elevations in row-major order, centred on the origin. Both simulations
// and the map renderer use the same diagonal on every terrain patch.
struct Terrain
{
    int columns = 0, rows = 0;
    float step = 0;
    std::vector<float> heights;

    explicit operator bool() const { return !heights.empty(); }
    float height(float x, float z) const;
};

// Where Haneul is read from: the walk through its plan has several sizes.
inline std::string haneulFolder = std::getenv("LB_HANEUL") ? std::getenv("LB_HANEUL") : "haneul";

struct MapData
{
    std::string name;
    Arena arena = Arena::Landing;
    Terrain terrain;
    std::vector<Prop> props;
    std::vector<Spawn> spawns;
    std::optional<Spawn> reserveSpawn;
    std::vector<PickupSpot> pickups;
    std::vector<NavNode> nav;
    std::vector<MapLight> lights;
    std::vector<Transit> transits;
    std::array<CoreSite, kCoreSites> coreSites{};
    std::vector<int> panels; // breakable pieces: indices of props
    std::vector<Cell> cells; // and how each one holds on to the others
    std::vector<std::vector<int>> groups; // cells of each wall or floor
    std::vector<LooseProp> loose;
    std::vector<BarrelSpot> barrels;
    std::vector<Dressing> dressing;
    // The pieces of every solid dressing model, in the model's own space.
    std::map<std::string, std::vector<ConvexPiece>> shapes;
    std::vector<Machine> vaults, stations;
    Blueprint building; // what the structural simulation can bring down
    Aabb bounds;

    // How far a loose prop has fallen with these pieces standing. Where the
    // buildings are simulated, `sunk` says it.
    float drop(int loose, const std::vector<uint8_t> &integrity, const std::vector<float> &sunk) const;
    Machine placed(const Machine &m, const std::vector<uint8_t> &integrity, const std::vector<float> &sunk) const;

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

MapData provingGround();
// An empty floor to look at the pilots on: a roof to stand in the shade of and
// some steps. Only the viewer uses it.
MapData emptyStage();

// Looks for the asset folder next to the executable and in parent folders, so
// the game runs from the build tree, an installed folder or the repository.
std::filesystem::path findAssets();
} // namespace lb
