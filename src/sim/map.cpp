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

// Something that can fall, and the machine that it is.
void adopt(MapData &map, const Prop &p, LooseProp loose)
{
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

// The buildings, slab by slab: see tools/distrito_layout.py.
void readBuildings(MapData &map, const json &slabs, const json &sites)
{
    for (const auto &yaw : sites)
    {
        map.building.yaw.push_back(yaw.get<float>());
    }
    if (slabs.empty() || slabs.size() > 12000 || sites.empty() || sites.size() > 64)
    {
        throw std::runtime_error("arena: invalid buildings");
    }
    auto within = [](const json &v, int count) {
        const int i = v.get<int>();
        if (i < 0 || i >= count)
        {
            throw std::runtime_error("arena: invalid slab");
        }
        return i;
    };
    for (const auto &o : slabs)
    {
        Slab s;
        s.site = within(o.at(0), int(sites.size()));
        s.tone = within(o.at(1), 32) + 1; // 0 is the building of the proving ground
        s.corner = vector3(o.at(2));
        s.u = vector3(o.at(3)).normalized();
        s.v = vector3(o.at(4));
        s.v = (s.v - s.u * s.v.dot(s.u)).normalized();
        const Vec3 size = vector3(o.at(5));
        s.width = size.x;
        s.height = size.y;
        s.depth = size.z;
        s.stuff = Stuff(within(o.at(6), kStuffCount));
        s.front = Finish(within(o.at(7), int(Finish::Crate) + 1));
        s.back = Finish(within(o.at(8), int(Finish::Crate) + 1));
        s.rim = Finish(within(o.at(9), int(Finish::Crate) + 1));
        s.grain = o.at(10).get<float>();
        s.loose = (o.at(11).get<int>() & 1) != 0;
        s.hidden = (o.at(11).get<int>() & 2) != 0;
        for (size_t c = 12; c < o.size(); c++)
        {
            s.clips.push_back(vector3(o.at(c)));
        }
        if (std::min({s.width, s.height, s.depth}) <= 0 || std::max({s.width, s.height, s.depth}) > 200 ||
            !(s.grain >= 1 && s.grain <= 20))
        {
            throw std::runtime_error("arena: invalid slab");
        }
        map.building.slabs.push_back(s);
    }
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
        const int style = c.at(4).get<int>();
        if (style < Cell::Plain || style > (map.arena == Arena::Alameda ? Cell::Fixture : Cell::Floor) ||
            (style == Cell::Fixture) != (box(map.cells.size()).zone == "fixture"))
        {
            throw std::runtime_error("arena: invalid piece");
        }
        cell.style = Cell::Style(style);
        if (style == Cell::Fixture && c.size() > 5)
        {
            cell.damageScale = uint8_t(std::clamp(c.at(5).get<int>(), 1, 8));
        }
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
        if (!map.building.slabs.empty())
        {
            // The simulation says where it ends up.
            adopt(map, p, std::move(loose));
            continue;
        }
        for (size_t j = 0; j < map.props.size(); j++)
        {
            const auto &o = map.props[j];
            float top = o.colliderCenter.y + o.colliderHalf.y;
            if ((o.zone == "slab" || o.zone == "deck") && top < bottom + .1f && covers(o, p.colliderCenter))
            {
                loose.levels.push_back({top, o.zone == "slab" ? map.panelOf(j) : -1});
            }
        }
        if (map.terrain)
        {
            loose.levels.push_back({map.terrain.height(p.colliderCenter.x, p.colliderCenter.z), -1});
        }
        std::sort(loose.levels.begin(), loose.levels.end(), [](const auto &a, const auto &b) { return a.y > b.y; });
        if (loose.levels.empty() || loose.levels[0].cell < 0)
        {
            continue;
        }
        adopt(map, p, std::move(loose));
    }
}

void readArena(MapData &map, const json &root, Arena arena)
{
    if (root.at("format") != std::string(arenaId(arena)) + (arena == Arena::Distrito || arena == Arena::Haneul ? "-3" : heistArena(arena) ? "-2" : "-1"))
    {
        throw std::runtime_error("Unknown arena format");
    }
    map.arena = arena;
    if (arena == Arena::Alameda && root.contains("terrain"))
    {
        const auto &data = root.at("terrain");
        auto &ground = map.terrain;
        ground.columns = data.at("columns").get<int>();
        ground.rows = data.at("rows").get<int>();
        ground.step = data.at("step").get<float>();
        const auto &heights = data.at("heights");
        if (ground.columns < 2 || ground.rows < 2 || ground.columns > 512 || ground.rows > 512 ||
            !(ground.step >= .25f && ground.step <= 8) || !heights.is_array() ||
            heights.size() != size_t(ground.columns * ground.rows))
        {
            throw std::runtime_error("arena: invalid terrain");
        }
        ground.heights.reserve(heights.size());
        for (const auto &sample : heights)
        {
            const float y = sample.get<float>();
            if (!std::isfinite(y) || std::abs(y) > 400)
            {
                throw std::runtime_error("arena: invalid elevation");
            }
            ground.heights.push_back(y);
        }
    }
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
        if (p.zone == "chunk" || p.zone == "slab" || (map.arena == Arena::Alameda && p.zone == "fixture"))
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
        if (arena == Arena::Alameda && lamp.size() > 3)
        {
            const int panel = lamp.at(3);
            if (panel < 0 || size_t(panel) >= map.panels.size())
            {
                throw std::runtime_error("arena: invalid light mounting");
            }
            map.lights.back().panel = panel;
        }
    }
    if (!heistArena(arena))
    {
        return;
    }
    // Each squad owns one consecutive block of start points.
    for (size_t i = 0; i < map.spawns.size(); i++)
    {
        map.spawns[i].base = int(i * squadCount(arena) / map.spawns.size());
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
            if (arena == Arena::Alameda && d.size() > 5)
            {
                auto &detail = map.dressing.back();
                detail.panel = d.at(5).get<int>();
                if (detail.solid || detail.panel < 0 || size_t(detail.panel) >= map.panels.size())
                {
                    throw std::runtime_error("arena: invalid facade mounting");
                }
            }
        }
    }
    if (root.contains("slabs"))
    {
        readBuildings(map, root.at("slabs"), root.at("sites"));
        for (const auto &g : root.value("grounds", json::array()))
        {
            map.building.grounds.push_back({g.at(0).get<float>(), g.at(1).get<float>(), g.at(2).get<float>(), g.at(3).get<float>()});
        }
        for (const auto &p : map.props)
        {
            // Haneul stands on roofs, with nothing between them.
            if (arena == Arena::Haneul && p.zone == "deck" && !root.contains("grounds"))
            {
                const Vec3 a = p.colliderCenter - p.colliderHalf, b = p.colliderCenter + p.colliderHalf;
                map.building.grounds.push_back({a.x, b.x, a.z, b.z});
            }
            if (p.zone == "shaft") // a skyscraper to build on
            {
                const Vec3 a = p.colliderCenter - p.colliderHalf, b = p.colliderCenter + p.colliderHalf;
                map.building.raised.push_back({a.x, b.x, a.z, b.z, b.y});
            }
        }
    }
    readStructure(map, root.value("cells", json::array()));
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

float Terrain::height(float x, float z) const
{
    if (!*this)
    {
        return 0;
    }
    x = std::clamp(x / step + float(columns - 1) * .5f, 0.f, float(columns - 1));
    z = std::clamp(z / step + float(rows - 1) * .5f, 0.f, float(rows - 1));
    const int i = std::min(int(x), columns - 2), j = std::min(int(z), rows - 2);
    const float u = x - float(i), v = z - float(j);
    const auto *cell = heights.data() + j * columns + i;
    if (u + v <= 1.f)
    {
        return cell[0] * (1.f - u - v) + cell[1] * u + cell[columns] * v;
    }
    return cell[columns + 1] * (u + v - 1.f) + cell[columns] * (1.f - u) + cell[1] * (1.f - v);
}

float MapData::drop(int index, const std::vector<uint8_t> &integrity, const std::vector<float> &sunk) const
{
    if (index < 0)
    {
        return 0;
    }
    if (!building.slabs.empty())
    {
        return size_t(index) < sunk.size() ? sunk[size_t(index)] : 0.f;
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

Machine MapData::placed(const Machine &m, const std::vector<uint8_t> &integrity, const std::vector<float> &sunk) const
{
    Machine out = m;
    float d = drop(m.loose, integrity, sunk);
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
    if (const auto &terrain = map.terrain)
    {
        const auto [low, high] = std::minmax_element(terrain.heights.begin(), terrain.heights.end());
        const float x = float(terrain.columns - 1) * terrain.step * .5f;
        const float z = float(terrain.rows - 1) * terrain.step * .5f;
        map.bounds.min = {std::min(map.bounds.min.x, -x), std::min(map.bounds.min.y, *low),
                          std::min(map.bounds.min.z, -z)};
        map.bounds.max = {std::max(map.bounds.max.x, x), std::max(map.bounds.max.y, *high),
                          std::max(map.bounds.max.z, z)};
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
    if (arena == Arena::Proving)
    {
        return provingGround();
    }
    const std::string id = arenaId(arena);
    return load(arena == Arena::Landing ? assets / "maps/landing.json"
                                        : assets.parent_path() / "art" / (arena == Arena::Haneul ? haneulFolder : id) / (id + ".json"));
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
