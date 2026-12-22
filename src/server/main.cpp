// Headless dedicated server: LastBulletServer --port 25610 --bots 3 --difficulty 1 --goal 20
#include "game/session.hpp"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

namespace
{
volatile std::sig_atomic_t running = 1;
void stop(int)
{
    running = 0;
}
void usage()
{
    std::puts("LastBulletServer [--port N] [--bots 0-11] [--difficulty 0-3] [--goal 1-99]\n"
              "                 [--arsenal | --core | --heist]   (Atraco defaults to distrito)\n"
              "                 [--map landing|vertice|distrito|haneul] [--lobby | --wait-for 1-12]\n"
              "                 [--ticks N]   (exit after N ticks, for tests)");
}
} // namespace

int main(int argc, char **argv)
{
    lb::GameSettings settings;
    lb::Arena arena = lb::Arena::Landing;
    long long ticks = -1;
    int waitFor = 0;
    for (int i = 1; i < argc; i++)
    {
        auto arg = std::string(argv[i]);
        auto value = [&](int lo, int hi) {
            if (i + 1 >= argc)
            {
                throw std::invalid_argument(arg + " needs a value");
            }
            return std::clamp(std::stoi(argv[++i]), lo, hi);
        };
        try
        {
            if (arg == "--port")
            {
                settings.port = value(1, 65535);
            }
            else if (arg == "--map")
            {
                if (i + 1 >= argc || !lb::parseArena(argv[i + 1]))
                {
                    throw std::invalid_argument("Use --map landing, vertice, distrito or haneul");
                }
                arena = lb::parseArena(argv[++i]).value();
            }
            else if (arg == "--bots")
            {
                settings.bots = value(0, lb::kMaxPlayers - 1);
            }
            else if (arg == "--difficulty")
            {
                settings.difficulty = lb::ai::Difficulty(value(0, 3));
            }
            else if (arg == "--goal")
            {
                settings.fragLimit = value(1, 99);
            }
            else if (arg == "--arsenal")
            {
                settings.mode = lb::GameMode::Arsenal;
            }
            else if (arg == "--core")
            {
                settings.mode = lb::GameMode::Core;
            }
            else if (arg == "--heist")
            {
                settings.mode = lb::GameMode::Heist;
            }
            else if (arg == "--ticks")
            {
                ticks = value(1, 1 << 30);
            }
            else if (arg == "--lobby" || arg == "--wait-for")
            {
                waitFor = arg == "--lobby" ? 1 : value(1, lb::kMaxPlayers);
                settings.lobby = true;
            }
            else
            {
                usage();
                return arg == "--help" ? 0 : 2;
            }
        }
        catch (const std::exception &e)
        {
            std::fprintf(stderr, "%s\n", e.what());
            return 2;
        }
    }
    std::signal(SIGINT, stop);
    std::signal(SIGTERM, stop);
    try
    {
        lb::net::NetworkSystem network;
        auto assets = lb::findAssets();
        if (assets.empty())
        {
            throw std::runtime_error("Missing assets/maps/landing.json");
        }
        if (arena == lb::Arena::Alameda)
        {
            settings.mode = lb::GameMode::Heist;
        }
        else if (settings.mode == lb::GameMode::Heist && !lb::heistArena(arena))
        {
            arena = lb::Arena::Distrito;
        }
        const int slots = lb::capacity(settings.mode, arena);
        settings.bots = std::min(settings.bots, slots - 1);
        waitFor = std::min(waitFor, slots);
        auto map = std::make_shared<const lb::MapData>(lb::MapData::loadArena(assets, arena));
        lb::HostSession session(map, settings, "", true);
        std::printf("LastBullet server on UDP %d, map %s, %d bots\n", session.port(), map->name.c_str(), settings.bots);
        for (const auto &ip : lb::net::localAddresses())
        {
            std::printf("  %s:%d\n", ip.c_str(), session.port());
        }
        if (waitFor)
        {
            std::printf("Waiting for %d human player(s)\n", waitFor);
        }
        std::fflush(stdout);
        using clock = std::chrono::steady_clock;
        auto next = clock::now();
        const auto step = std::chrono::nanoseconds(1'000'000'000 / lb::kTickRate);
        int lastWinner = -1;
        uint32_t lastRound = 0;
        while (running && ticks != 0)
        {
            session.tick({});
            if (waitFor && session.players() >= waitFor)
            {
                session.start();
                std::printf("Starting with %d human player(s)\n", session.players());
                waitFor = 0;
            }
            for (const auto &e : session.takeEvents())
            {
                if (e.type == lb::EventType::Kill && e.actor >= 0 && e.target >= 0)
                {
                    const auto &f = session.state().fighters;
                    std::printf("%s -> %s\n", f[size_t(e.actor)].name.c_str(), f[size_t(e.target)].name.c_str());
                }
            }
            const auto &m = session.state().match;
            if (m.winner >= 0 && (m.winner != lastWinner || m.round != lastRound))
            {
                lastWinner = m.winner;
                lastRound = m.round;
                std::printf("WINNER %s\n", session.state().fighters[size_t(m.winner)].name.c_str());
            }
            std::fflush(stdout);
            if (ticks > 0)
            {
                --ticks;
                continue; // test mode runs as fast as possible
            }
            next += step;
            auto now = clock::now();
            if (next < now - std::chrono::milliseconds(250))
            {
                next = now; // the machine stalled; do not try to catch up
            }
            std::this_thread::sleep_until(next);
        }
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
