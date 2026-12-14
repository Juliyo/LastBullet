#include "sim/map.hpp"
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
    }
    p.rotation = {-number(o, "rotX"), -number(o, "rotY"), number(o, "rotZ")};
    p.scale = {number(o, "sizeX", 1), number(o, "sizeY", 1), number(o, "sizeZ", 1)};
    p.basis = Mat3::fromEulerYXZ(p.rotation);
    Vec3 localCenter{number(o, "colliderX"), number(o, "colliderY"), -number(o, "colliderZ")};
    Vec3 size{number(o, "colliderSizeX"), number(o, "colliderSizeY"), number(o, "colliderSizeZ")};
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
} // namespace

MapData MapData::parse(const std::string &text, std::string name)
{
    auto root = json::parse(text);
    if (!root.is_array())
    {
        throw std::runtime_error("landing.json: expected an array of objects");
    }
    MapData map;
    map.name = std::move(name);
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
    if (map.props.empty() || map.spawns.empty())
    {
        throw std::runtime_error("landing.json: the map has no geometry or no spawn points");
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
    return parse(text.str(), file.stem().string());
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
