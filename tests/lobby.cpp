// A full room of every size exercises bot replacement, refusal and hot joining.
#include "game/session.hpp"
#include <chrono>
#include <cstdio>
#include <set>
#include <span>
#include <stdexcept>
#include <thread>
#include <vector>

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

float checkStarts(const WorldState &state, const PhysicsWorld &physics, float apart = 10)
{
    float closest = 1e6f;
    const int seats = capacity(state.match.mode);
    for (int i = 0; i < seats; ++i)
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
    check(closest > apart, "two players share a start");
    return closest;
}

void fullRoom(Arena arena, GameMode mode)
{
    const int seats = capacity(mode);
    // The three pilots of a squad start together.
    const float apart = mode == GameMode::Heist ? 3.f : 10.f;
    auto map = std::make_shared<const MapData>(MapData::loadArena(findAssets(), arena));
    GameSettings settings{.bots = seats - 1, .port = 0, .lobby = true, .mode = mode};
    HostSession host(map, settings, "Piloto", true);
    check(host.port() > 0 && host.players() == 1, "host did not open a lobby");
    float closest = checkStarts(host.state(), host.physics(), apart);
    net::Endpoint address{"127.0.0.1", host.port()};
    std::vector<std::unique_ptr<RemoteSession>> guests(size_t(seats - 1));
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
        if (host.players() != seats)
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
            for (int i = 0; i < seats; ++i)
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
    waitUntil(synced, "bots did not yield every guest slot");
    std::set<int> slots{host.localSlot()};
    std::set<std::string> names;
    for (auto &guest : guests)
    {
        slots.insert(guest->localSlot());
    }
    for (const auto &f : std::span(host.state().fighters).first(size_t(seats)))
    {
        names.insert(f.name);
    }
    check(int(slots.size()) == seats && int(names.size()) == seats, "duplicate slot or nickname");
    checkStarts(host.state(), host.physics(), apart);

    {
        RemoteSession extra(address, "Extra");
        waitUntil(
            [&] {
                extra.pump();
                return !extra.error().empty();
            },
            "extra client never received a refusal");
        check(!extra.ready() && extra.error() == "La sala está llena", "wrong reason for refusal");
    }
    host.start();
    checkStarts(host.state(), host.physics(), apart);
    waitUntil([&] { return host.state().match.phase == Phase::Playing && synced(); }, "failed countdown");

    int freed = guests.front()->localSlot();
    guests.front().reset();
    waitUntil([&] { return host.players() == seats - 1 && !host.state().fighters[freed].active; },
              "slot not released on exit");
    guests.front() = std::make_unique<RemoteSession>(address, "Relevo");
    waitUntil(synced, "late join did not reach all players");
    check(guests.front()->localSlot() == freed && host.state().fighters[freed].name == "Relevo",
          "wrong slot after rejoin");
    checkStarts(host.state(), host.physics(), apart);
    std::printf("%s: %d pilots, minimum separation %.1f m, refusal and rejoin OK\n", map->name.c_str(), seats, closest);
}
} // namespace

int main()
{
    try
    {
        net::NetworkSystem network;
        fullRoom(Arena::Landing, GameMode::Classic);
        fullRoom(Arena::Vertice, GameMode::Arsenal);
        fullRoom(Arena::Distrito, GameMode::Heist);
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "Lobby: %s\n", e.what());
        return 1;
    }
}
