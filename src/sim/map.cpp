#include "sim/map.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace lb
{
namespace
{
using json = nlohmann::json;

float number(const json &o, const char *key, float fallback = 0)
{
    auto it = o.find(key);
    return it != o.end() && it->is_number() ? it->get<float>() : fallback;
}
// Unity is left handed; the original MapLoader flipped Z and the X/Y angles.
Vec3 position(const json &o)
{
    return {number(o, "posX"), number(o, "posY"), -number(o, "posZ")};
}
std::string stem(std::string name)
{
    // Unity duplicates are named "Barril (1)"; they share the mesh.
    auto paren = name.find(" (");
    if (paren != std::string::npos)
    {
        name.erase(paren);
    }
    return name;
}
// The original export leaves narrow slots between a few adjacent modules.
// Grow just the indicated edges into their neighbours. Distances below are
// in world units, measured between the 2017 OBJ vertices, not texture seams.
// All of these pieces have centred pivots and axis-aligned X/Z edges.
void closeLandingJoints(Prop &p, Vec3 size)
{
    struct Repair
    {
        std::string_view mesh;
        float west, east, north, south;
    };
    static constexpr Repair joints[] = {
        {"CT21", 0, .15f, 0, 0},      // ptoA17, beside the loading bay
        {"CT9", 0, .14f, 0, 0},       // window44, above the CT ramp
        {"CT4", 0, .15f, 0, .06f},    // concrete corner against CT5/window14
        {"Conector2", 0, .31f, 0, 0}, // end wall behind the Point A sign
        {"Conector4", .08f, 0, 0, .12f}, {"Conector5", 0, .023f, 0, .18f}, {"Conector3", .094f, 0, 0, 0},
        {"ptoA16", .094f, 0, .104f, 0}, // lower deck under the Point A rail
        {"CT12", 0, .37f, 0, 0},        // floor under CT10's recessed face
        {"CT1", 0, .046f, 0, 0},         {"CT3", 0, .046f, 0, .078f},      {"CT2", .118f, 0, 0, .05f},
        {"mid5", .145f, 0, 0, 0}, // stair treads against mid8
        {"mid8", .032f, 0, 0, 0},        {"mid2", 0, 0, 0, .17f},          {"mid4", 0, .065f, 0, .17f}};
    if (p.mesh == "CT8")
    {
        // This is a face, not a solid box. The missing end of CT9 was
        // authored as a separate plane without a Bullet collider.
        p.position.x += .051f;
        p.position.z -= .128f;
        p.scale.z *= 1.128f;
    }
    for (auto &r : joints)
    {
        if (p.mesh != r.mesh)
        {
            continue;
        }
        p.position.x += .5f * (r.east - r.west);
        p.position.z += .5f * (r.south - r.north);
        if (size.x > 0)
        {
            p.scale.x += (r.west + r.east) / size.x;
        }
        if (size.z > 0)
        {
            p.scale.z += (r.north + r.south) / size.z;
        }
        break;
    }
}
void addProp(MapData &map, const json &o, const std::string &zone)
{
    Prop p;
    p.mesh = stem(o.value("nombre", ""));
    p.zone = zone;
    p.position = position(o);
    if (p.mesh == "PtoA11")
    {
        // The corner wedge over the Point A pad stops 0.55 m short of the
        // walkway in the original export, leaving a slot down to the pad. Its
        // top is 1 cm below the walkway, so the edge it gains hides under it.
        p.position.z += .6f;
        p.position.x -= .027f; // tuck the other edge under PtoA10
    }
    p.rotation = {-number(o, "rotX"), -number(o, "rotY"), number(o, "rotZ")};
    p.scale = {number(o, "sizeX", 1), number(o, "sizeY", 1), number(o, "sizeZ", 1)};
    p.basis = Mat3::fromEulerYXZ(p.rotation);
    Vec3 localCenter{number(o, "colliderX"), number(o, "colliderY"), -number(o, "colliderZ")};
    Vec3 size{number(o, "colliderSizeX"), number(o, "colliderSizeY"), number(o, "colliderSizeZ")};
    closeLandingJoints(p, size);
    p.colliderCenter = p.position + p.basis * (localCenter * p.scale);
    p.colliderHalf = {std::abs(size.x * p.scale.x) * .5f, std::abs(size.y * p.scale.y) * .5f,
                      std::abs(size.z * p.scale.z) * .5f};
    map.props.push_back(std::move(p));
}
std::optional<PickupKind> pickupFromTag(const std::string &tag)
{
    if (tag == "LifeObject")
    {
        return PickupKind::Health;
    }
    if (tag == "AsaltoDrop")
    {
        return PickupKind::Assault;
    }
    if (tag == "SniperDrop")
    {
        return PickupKind::Sniper;
    }
    if (tag == "RocketLauncherDrop")
    {
        return PickupKind::Rocket;
    }
    return std::nullopt;
}
// Vértice uses the same metre, Y-up coordinate system as the simulation.
// All references between transit zones and the nav graph are node indices.
Vec3 vector3(const json &a)
{
    auto v = a.get<std::array<float, 3>>();
    for (float f : v)
    {
        if (!std::isfinite(f) || std::abs(f) > 4000)
        {
            throw std::runtime_error("arena: invalid vector");
        }
    }
    return {v[0], v[1], v[2]};
}
bool covers(const Prop &box, Vec3 p)
{
    Vec3 d = p - box.colliderCenter;
    return std::abs(d.dot(box.basis.column(0))) <= box.colliderHalf.x + .01f &&
           std::abs(d.dot(box.basis.column(2))) <= box.colliderHalf.z + .01f;
}

// What holds what: neighbours in the same wall or floor, the floor under each
// wall, and everything heavy that would fall through a hole.
void readStructure(MapData &map, const json &cells)
{
    if (cells.size() != map.panels.size() || cells.size() > 4000)
    {
        throw std::runtime_error("arena: invalid structure");
    }
    auto box = [&](size_t cell) -> const Prop & { return map.props[size_t(map.panels[cell])]; };
    for (const auto &c : cells)
    {
        Cell cell;
        cell.group = c.at(0).get<int16_t>();
        cell.column = c.at(1).get<int16_t>();
        cell.row = c.at(2).get<int16_t>();
        cell.anchored = c.at(3).get<int>() != 0;
        cell.style = Cell::Style(std::clamp(c.at(4).get<int>(), 0, int(Cell::Floor)));
        if (cell.group < 0 || cell.group > 1000)
        {
            throw std::runtime_error("arena: invalid group");
        }
        map.groups.resize(std::max(map.groups.size(), size_t(cell.group) + 1));
        map.groups[size_t(cell.group)].push_back(int(map.cells.size()));
        map.cells.push_back(cell);
    }
    for (const auto &group : map.groups)
    {
        for (int a : group)
        {
            for (int b : group)
            {
                auto &x = map.cells[size_t(a)];
                const auto &y = map.cells[size_t(b)];
                if (std::abs(x.column - y.column) + std::abs(x.row - y.row) == 1)
                {
                    x.neighbours.push_back(b);
                }
            }
        }
    }
    for (size_t i = 0; i < map.cells.size(); i++)
    {
        auto &cell = map.cells[i];
        float bottom = box(i).colliderCenter.y - box(i).colliderHalf.y;
        for (size_t j = 0; cell.style != Cell::Floor && cell.row == 0 && j < map.cells.size(); j++)
        {
            if (map.cells[j].style == Cell::Floor &&
                std::abs(box(j).colliderCenter.y + box(j).colliderHalf.y - bottom) < .05f &&
                covers(box(j), box(i).colliderCenter))
            {
                cell.support = int(j);
            }
        }
    }
    for (size_t i = 0; i < map.props.size(); i++)
    {
        const auto &p = map.props[i];
        float bottom = p.colliderCenter.y - p.colliderHalf.y;
        if ((p.zone != "vault" && p.zone != "station" && p.zone != "crate") || bottom < 1)
        {
            continue;
        }
        LooseProp loose{int(i), {}};
        for (size_t j = 0; j < map.props.size(); j++)
        {
            const auto &o = map.props[j];
            float top = o.colliderCenter.y + o.colliderHalf.y;
            if ((o.zone == "slab" || o.zone == "deck") && top < bottom + .1f && covers(o, p.colliderCenter))
            {
                loose.levels.push_back({top, o.zone == "slab" ? map.panelOf(j) : -1});
            }
        }
        std::sort(loose.levels.begin(), loose.levels.end(), [](const auto &a, const auto &b) { return a.y > b.y; });
        if (loose.levels.empty() || loose.levels[0].cell < 0)
        {
            continue;
        }
        for (auto *list : {&map.vaults, &map.stations})
        {
            for (auto &m : *list)
            {
                if (distance(m.position, p.colliderCenter - Vec3{0, p.colliderHalf.y, 0}) < .1f)
                {
                    m.loose = int(map.loose.size());
                }
            }
        }
        map.loose.push_back(std::move(loose));
    }
}

void readArena(MapData &map, const json &root, Arena arena)
{
    if (root.at("format") != std::string(arenaId(arena)) + (arena == Arena::Distrito ? "-2" : "-1"))
    {
        throw std::runtime_error("Unknown arena format");
    }
    map.arena = arena;
    for (const auto &box : root.at("boxes"))
    {
        Prop p;
        p.zone = box.at(0).get<std::string>();
        p.position = p.colliderCenter = vector3(box.at(1));
        p.colliderHalf = vector3(box.at(2)) * .5f;
        p.rotation = vector3(box.at(3));
        p.basis = Mat3::fromEulerYXZ(p.rotation);
        if (std::min({p.colliderHalf.x, p.colliderHalf.y, p.colliderHalf.z}) <= 0)
        {
            throw std::runtime_error("arena: empty box");
        }
        if (p.zone == "chunk" || p.zone == "slab")
        {
            map.panels.push_back(int(map.props.size()));
        }
        map.props.push_back(p);
    }
    for (const auto &node : root.at("nodes"))
    {
        map.nav.push_back({vector3(node.at(0)), node.at(1).get<std::vector<int>>()});
    }
    auto point = [&](int id) {
        if (id < 0 || size_t(id) >= map.nav.size())
        {
            throw std::runtime_error("arena: invalid node");
        }
        return map.nav[size_t(id)].position;
    };
    for (const auto &node : map.nav)
    {
        for (int id : node.links)
        {
            point(id);
        }
    }
    for (int id : root.at("spawns"))
    {
        map.spawns.push_back({point(id)});
    }
    for (const auto &item : root.at("items"))
    {
        int id = item.at(1);
        auto kind = pickupFromTag(item.at(0).get<std::string>());
        if (!kind || map.pickups.size() >= 255)
        {
            throw std::runtime_error("arena: invalid pickup");
        }
        map.pickups.push_back({*kind, point(id), id});
    }
    for (const auto &t : root.at("transits"))
    {
        int from = t.at(0), to = t.at(1);
        float radius = t.at(2), flight = t.at(3);
        if (from == to || radius < 1.f || radius > 4.f || flight < 0 || flight > 6 || (flight > 0 && flight < .5f))
        {
            throw std::runtime_error("arena: invalid transit");
        }
        auto kind = t.size() > 4 ? TransitKind::Zip : flight > 0 ? TransitKind::Launch : TransitKind::Portal;
        const bool rope = t.size() > 4 && t.at(4) == "rope";
        map.transits.push_back({kind, from, to, point(from), point(to), radius, flight, rope});
        map.nav[size_t(from)].links = {to};
    }
    for (const auto &lamp : root.at("lights"))
    {
        map.lights.push_back({vector3(lamp.at(0)), vector3(lamp.at(1)).normalized(), vector3(lamp.at(2))});
    }
    if (arena != Arena::Distrito)
    {
        return;
    }
    // Every third of the arena is the base of one squad.
    for (size_t i = 0; i < map.spawns.size(); i++)
    {
        map.spawns[i].base = int(i * 3 / map.spawns.size());
    }
    for (auto [name, list] : {std::pair{"vaults", &map.vaults}, std::pair{"stations", &map.stations}})
    {
        for (const auto &m : root.at(name))
        {
            int id = m.at(1);
            list->push_back({vector3(m.at(0)), id, point(id), radians(m.at(2).get<float>())});
        }
    }
    for (const auto &b : root.at("canisters"))
    {
        map.barrels.push_back({vector3(b.at(0)), b.at(1).get<uint8_t>()});
    }
    if (root.contains("dressing"))
    {
        for (const auto &d : root.at("dressing"))
        {
            map.dressing.push_back({d.at(0).get<std::string>(), vector3(d.at(1)), d.at(2).get<float>(), vector3(d.at(3)),
                                    d.size() > 4 && d.at(4).get<int>() != 0});
        }
    }
    readStructure(map, root.at("cells"));
    const auto &cores = root.at("cores");
    if (cores.size() != map.coreSites.size() || map.barrels.size() > 96 || !map.hostsHeist())
    {
        throw std::runtime_error("arena: invalid objectives");
    }
    for (size_t i = 0; i < map.coreSites.size(); i++)
    {
        int id = cores[i];
        map.coreSites[i] = {point(id), id};
    }
}
} // namespace

int MapData::panelOf(size_t prop) const
{
    auto it = std::lower_bound(panels.begin(), panels.end(), int(prop));
    return it != panels.end() && *it == int(prop) ? int(it - panels.begin()) : -1;
}

float MapData::drop(int index, const std::vector<uint8_t> &integrity) const
{
    if (index < 0)
    {
        return 0;
    }
    const auto &levels = loose[size_t(index)].levels;
    for (const auto &level : levels)
    {
        if (level.cell < 0 || size_t(level.cell) >= integrity.size() || integrity[size_t(level.cell)])
        {
            return levels[0].y - level.y;
        }
    }
    return 0;
}

Machine MapData::placed(const Machine &m, const std::vector<uint8_t> &integrity) const
{
    Machine out = m;
    float d = drop(m.loose, integrity);
    out.position.y -= d;
    out.stand.y -= d;
    return out;
}

MapData MapData::parse(const std::string &text, std::string name)
{
    auto root = json::parse(text);
    MapData map;
    map.name = std::move(name);
    if (map.name != "landing" && parseArena(map.name))
    {
        readArena(map, root, parseArena(map.name).value());
    }
    else if (!root.is_array())
    {
        throw std::runtime_error("landing.json: expected an array of objects");
    }
    else
    {
        for (const auto &o : root)
        {
            const std::string tag = o.value("tag", "");
            if (tag == "Zona")
            {
                for (const auto &child : o.value("o_children", json::array()))
                {
                    if (child.value("tag", "") == "PhysicEntity")
                    {
                        addProp(map, child, o.value("nombre", ""));
                    }
                }
            }
            else if (tag == "PhysicEntity")
            {
                addProp(map, o, "");
            }
            else if (tag == "Spawn")
            {
                map.spawns.push_back({position(o)});
            }
            else if (tag == "DirectionalLight" || tag == "PointLight")
            {
                MapLight light;
                light.position = position(o);
                light.direction =
                    Vec3{number(o, "forwardX"), number(o, "forwardY", -1), -number(o, "forwardZ")}.normalized();
                light.color = {number(o, "color_r", 1), number(o, "color_g", 1), number(o, "color_b", 1)};
                map.lights.push_back(light);
            }
            else if (tag == "Grafo")
            {
                const auto &nodes = o.value("n_children", json::array());
                map.nav.resize(nodes.size());
                for (const auto &n : nodes)
                {
                    size_t id = std::stoul(n.value("name", "0"));
                    if (id >= map.nav.size())
                    {
                        throw std::runtime_error("landing.json: waypoint id out of range");
                    }
                    auto &node = map.nav[id];
                    node.position = position(n);
                    for (const auto &link : n.value("conexiones", json::array()))
                    {
                        int to = link.get<int>();
                        if (to >= 0 && size_t(to) < nodes.size() && size_t(to) != id)
                        {
                            node.links.push_back(to);
                        }
                    }
                    if (auto kind = pickupFromTag(n.value("extraInfo", "")))
                    {
                        map.pickups.push_back({*kind, node.position, int(id)});
                    }
                }
            }
        }
    }
    if (map.props.empty() || map.spawns.empty())
    {
        throw std::runtime_error(map.name + ".json: the map has no geometry or no spawn points");
    }
    map.bounds = {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
    for (const auto &p : map.props)
    {
        Vec3 extent{0, 0, 0};
        for (int axis = 0; axis < 3; axis++)
        {
            Vec3 c = p.basis.column(axis);
            float h = axis == 0 ? p.colliderHalf.x : axis == 1 ? p.colliderHalf.y : p.colliderHalf.z;
            extent += Vec3{std::abs(c.x), std::abs(c.y), std::abs(c.z)} * h;
        }
        Vec3 lo = p.colliderCenter - extent, hi = p.colliderCenter + extent;
        map.bounds.min = {std::min(map.bounds.min.x, lo.x), std::min(map.bounds.min.y, lo.y),
                          std::min(map.bounds.min.z, lo.z)};
        map.bounds.max = {std::max(map.bounds.max.x, hi.x), std::max(map.bounds.max.y, hi.y),
                          std::max(map.bounds.max.z, hi.z)};
    }
    // Spawns had no orientation in the export: face the middle of the arena.
    Vec3 middle = (map.bounds.min + map.bounds.max) * .5f;
    for (auto &s : map.spawns)
    {
        s.yaw = yawTowards(middle - s.position);
    }
    // Landing has seven authored starts but the game supports eight pilots.
    // Waypoint 29 is a level, three-way junction clear of props and pickups.
    constexpr size_t landingReserve = 29;
    if (map.name == "landing" && map.nav.size() > landingReserve)
    {
        const auto &p = map.nav[landingReserve].position;
        map.reserveSpawn = Spawn{p, yawTowards(middle - p)};
    }
    auto site = [&](int node, float floor) {
        Vec3 at = map.nav.at(size_t(node)).position;
        at.y = floor;
        return CoreSite{at, node};
    };
    if (map.arena == Arena::Vertice)
    {
        map.coreSites = {site(12, 16), site(60, 24), site(170, 0), site(186, 32), site(110, 8)};
    }
    else if (map.name == "landing" && map.nav.size() > 83)
    {
        map.coreSites = {site(27, 3.66f), site(16, .77f), site(42, 3.66f), site(69, 4.91f), site(83, 2.11f)};
    }
    return map;
}

MapData MapData::load(const std::filesystem::path &file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("Cannot open " + file.string());
    }
    std::stringstream text;
    text << in.rdbuf();
    MapData map = parse(text.str(), file.stem().string());
    // art/<arena>/<arena>.json: the fitted pieces are in art/colliders.
    const auto colliders = file.parent_path().parent_path() / "colliders";
    for (const auto &d : map.dressing)
    {
        if (!d.solid || map.shapes.contains(d.model))
        {
            continue;
        }
        const auto path = colliders / (dressingStem(d.model) + ".json");
        std::ifstream shape(path, std::ios::binary);
        if (!shape)
        {
            throw std::runtime_error("Cannot open " + path.string() + " (build the colliders target)");
        }
        auto &pieces = map.shapes[d.model];
        const json file = json::parse(shape); // kept alive: the loop walks inside it
        for (const auto &hull : file.at("hulls"))
        {
            ConvexPiece piece;
            for (size_t i = 0; i + 2 < hull.size(); i += 3)
            {
                piece.points.push_back({hull[i].get<float>(), hull[i + 1].get<float>(), hull[i + 2].get<float>()});
            }
            if (file.contains("faces") && pieces.size() < file.at("faces").size())
            {
                for (const auto &v : file.at("faces")[pieces.size()])
                {
                    piece.faces.push_back(v.get<uint16_t>());
                }
            }
            pieces.push_back(std::move(piece));
        }
        if (pieces.empty())
        {
            throw std::runtime_error(path.string() + ": no pieces");
        }
    }
    return map;
}

MapData MapData::loadArena(const std::filesystem::path &assets, Arena arena)
{
    const std::string id = arenaId(arena);
    return load(arena == Arena::Landing ? assets / "maps/landing.json"
                                        : assets.parent_path() / "art" / id / (id + ".json"));
}

std::filesystem::path findAssets()
{
    namespace fs = std::filesystem;
    std::error_code ec;
    // A shortcut, an IDE or a launcher may supply an unrelated working
    // directory. Prefer the files shipped with this particular executable.
    fs::path executable;
#ifdef _WIN32
    std::wstring name(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, name.data(), DWORD(name.size()));
    if (n > 0 && n < name.size())
    {
        executable = name.substr(0, n);
    }
#elif defined(__linux__)
    executable = fs::read_symlink("/proc/self/exe", ec);
#endif
    for (auto dir : {executable.parent_path(), fs::current_path(ec)})
    {
        while (!dir.empty())
        {
            auto assets = dir / "assets";
            if (fs::is_regular_file(assets / "maps" / "landing.json", ec))
            {
                return assets;
            }
            if (dir == dir.parent_path())
            {
                break;
            }
            dir = dir.parent_path();
        }
    }
    return {};
}
} // namespace lb
