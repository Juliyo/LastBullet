// An eight-pilot match exercises bot replacement, refusal and hot joining.
#include "game/session.hpp"
#include <chrono>
#include <cstdio>
#include <set>
#include <stdexcept>
#include <thread>

using namespace lb;

namespace
{
void check(bool pass, const char *why)
{
    if (!pass)
    {
        throw std::runtime_error(why);
    }
}

float checkStarts(const WorldState &state, const PhysicsWorld &physics)
{
    float closest = 1e6f;
    for (int i = 0; i < kMaxPlayers; ++i)
    {
        const auto &pilot = state.fighters[i];
        check(pilot.alive(), "missing pilot in full room");
        auto motor = pilot.motor;
        for (int step = 0; step < 20; ++step)
        {
            physics.move(motor, {}, kTickDt);
        }
        check(motor.grounded && distance(motor.position, pilot.motor.position) < .15f, "unstable start");
        for (int j = 0; j < i; ++j)
        {
            closest = std::min(closest, distance(motor.position, state.fighters[j].motor.position));
        }
    }
    check(closest > 10, "two players share a start");
    return closest;
}

void fullRoom(Arena arena, GameMode mode)
{
    auto map = std::make_shared<const MapData>(MapData::loadArena(findAssets(), arena));
    GameSettings settings{.bots = kMaxPlayers - 1, .port = 0, .lobby = true, .mode = mode};
    HostSession host(map, settings, "Piloto", true);
    check(host.port() > 0 && host.players() == 1, "host did not open a lobby");
    float closest = checkStarts(host.state(), host.physics());
    net::Endpoint address{"127.0.0.1", host.port()};
    std::array<std::unique_ptr<RemoteSession>, kMaxPlayers - 1> guests;
    for (auto &guest : guests)
    {
        guest = std::make_unique<RemoteSession>(address, "Piloto");
    }

    auto waitUntil = [&](auto done, const char *why) {
        for (int i = 0; i < 600; ++i)
        {
            host.tick({});
            for (auto &guest : guests)
            {
                if (guest)
                {
                    guest->tick({});
                    check(guest->error().empty(), "an existing guest disconnected");
                }
            }
            if (done())
            {
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        throw std::runtime_error(why);
    };
    auto synced = [&] {
        if (host.players() != kMaxPlayers)
        {
            return false;
        }
        for (auto &guest : guests)
        {
            if (!guest->ready() || guest->state().match.phase != host.state().match.phase)
            {
                return false;
            }
            check(guest->map().arena == arena && guest->state().match.mode == mode, "wrong map or rules");
            for (int i = 0; i < kMaxPlayers; ++i)
            {
                const auto &f = guest->state().fighters[i];
                if (!f.active || f.bot || f.name != host.state().fighters[i].name)
                {
                    return false;
                }
            }
        }
        return true;
    };
    waitUntil(synced, "bots did not yield all seven guest slots");
    std::set<int> slots{host.localSlot()};
    std::set<std::string> names;
    for (auto &guest : guests)
    {
        slots.insert(guest->localSlot());
    }
    for (const auto &f : host.state().fighters)
    {
        names.insert(f.name);
    }
    check(slots.size() == kMaxPlayers && names.size() == kMaxPlayers, "duplicate slot or nickname");
    checkStarts(host.state(), host.physics());

    {
        RemoteSession ninth(address, "Extra");
        waitUntil(
            [&] {
                ninth.pump();
                return !ninth.error().empty();
            },
            "extra client never received a refusal");
        check(!ninth.ready() && ninth.error() == "La sala está llena", "wrong reason for refusal");
    }
    host.start();
    checkStarts(host.state(), host.physics());
    waitUntil([&] { return host.state().match.phase == Phase::Playing && synced(); }, "failed countdown");

    int freed = guests.front()->localSlot();
    guests.front().reset();
    waitUntil([&] { return host.players() == kMaxPlayers - 1 && !host.state().fighters[freed].active; },
              "slot not released on exit");
    guests.front() = std::make_unique<RemoteSession>(address, "Relevo");
    waitUntil(synced, "late join did not reach all players");
    check(guests.front()->localSlot() == freed && host.state().fighters[freed].name == "Relevo",
          "wrong slot after rejoin");
    checkStarts(host.state(), host.physics());
    std::printf("%s: eight pilots, minimum separation %.1f m, refusal and rejoin OK\n", map->name.c_str(), closest);
}
} // namespace

int main()
{
    try
    {
        net::NetworkSystem network;
        fullRoom(Arena::Landing, GameMode::Classic);
        fullRoom(Arena::Vertice, GameMode::Arsenal);
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "Lobby: %s\n", e.what());
        return 1;
    }
}
