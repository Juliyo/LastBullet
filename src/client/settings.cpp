#include "client/settings.hpp"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>

namespace lb::client
{
namespace
{
std::filesystem::path file()
{
    std::error_code ec;
    const auto assets = findAssets();
    if (!assets.empty() && std::filesystem::is_regular_file(assets.parent_path() / "portable.txt", ec))
    {
        return assets.parent_path() / "lastbullet.cfg";
    }
    if (const char *base = std::getenv("LOCALAPPDATA"))
    {
        auto dir = std::filesystem::path(base) / "LastBullet";
        std::filesystem::create_directories(dir, ec);
        if (!ec)
        {
            return dir / "lastbullet.cfg";
        }
    }
    return "lastbullet.cfg";
}
int integer(const std::map<std::string, std::string> &values, const char *key, int fallback, int lo, int hi)
{
    auto it = values.find(key);
    if (it == values.end())
    {
        return fallback;
    }
    char *end = nullptr;
    long v = std::strtol(it->second.c_str(), &end, 10);
    if (end == it->second.c_str())
    {
        return fallback;
    }
    return int(std::clamp<long>(v, lo, hi));
}
} // namespace

void Settings::load()
{
    std::ifstream in(file());
    std::map<std::string, std::string> values;
    for (std::string line; std::getline(in, line);)
    {
        auto eq = line.find('=');
        if (eq != std::string::npos)
        {
            values[line.substr(0, eq)] = line.substr(eq + 1);
        }
    }
    if (auto it = values.find("name"); it != values.end() && net::validName(it->second))
    {
        name = it->second;
    }
    net::Endpoint e;
    if (auto it = values.find("address");
        it != values.end() && it->second.size() <= 64 && net::parseEndpoint(it->second, e))
    {
        address = it->second;
    }
    game.bots = integer(values, "bots", game.bots, 0, kMaxPlayers - 1);
    game.difficulty = ai::Difficulty(integer(values, "difficulty", int(game.difficulty), 0, 3));
    game.fragLimit = integer(values, "fragLimit", game.fragLimit, 5, 50);
    game.mode = GameMode(integer(values, "mode", int(game.mode), 0, 3));
    arena = Arena(integer(values, "arena", int(arena), 0, kArenaCount - 1));
    if (arena == Arena::Alameda)
    {
        game.mode = GameMode::Heist;
    }
    else if (game.mode == GameMode::Heist && !heistArena(arena))
    {
        arena = Arena::Distrito;
    }
    game.bots = std::min(game.bots, capacity(game.mode, arena) - 1);
    game.port = integer(values, "port", game.port, 1024, 65535);
    sensitivity = integer(values, "sensitivity", sensitivity, 1, 15);
    volume = integer(values, "volume", volume, 0, 100);
    music = integer(values, "music", music, 0, 100);
    quality = integer(values, "quality", quality, 0, 3);
    fov = integer(values, "fov", fov, 70, 110);
    fullscreen = integer(values, "fullscreen", fullscreen, 0, 1) != 0;
    resolution = integer(values, "resolution", resolution, 0, kResolutionCount - 1);
    invertY = integer(values, "invertY", invertY, 0, 1) != 0;
    reducedMotion = integer(values, "reducedMotion", reducedMotion, 0, 1) != 0;
}

void Settings::save() const
{
    std::ofstream out(file());
    out << "name=" << name << "\naddress=" << address << "\nbots=" << game.bots << "\nmode=" << int(game.mode)
        << "\narena=" << int(arena) << "\ndifficulty=" << int(game.difficulty) << "\nfragLimit=" << game.fragLimit
        << "\nport=" << game.port << "\nsensitivity=" << sensitivity << "\nvolume=" << volume << "\nmusic=" << music
        << "\nquality=" << quality << "\nfov=" << fov << "\nfullscreen=" << int(fullscreen)
        << "\nresolution=" << resolution
        << "\ninvertY=" << int(invertY) << "\nreducedMotion=" << int(reducedMotion) << "\n";
}
} // namespace lb::client
