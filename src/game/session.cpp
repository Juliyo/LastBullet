#include "core/profile.hpp"
#include "game/session.hpp"
#include <stdexcept>

namespace lb
{
namespace
{
constexpr const char *kBotNames[] = {"Vega", "Atlas", "Lyra", "Orion", "Nova", "Io", "Zenit", "Altair", "Duna", "Nadir", "Sol"};
} // namespace

// -------------------------------------------------------------------- host --
HostSession::HostSession(std::shared_ptr<const MapData> map, const GameSettings &settings, const std::string &localName,
                         bool openToNetwork)
    : world(map, {.fragLimit = settings.fragLimit, .lobby = settings.lobby, .mode = settings.mode}),
      bots(*map, settings.difficulty)
{
    world.putOff(true);
    world.part();
    prepared = false;
    if (!localName.empty())
    {
        local = world.join(localName, false);
    }
    for (int i = 0; i < std::clamp(settings.bots, 0, capacity(settings.mode, map->arena) - 1); i++)
    {
        int slot = world.join(kBotNames[size_t(i) % std::size(kBotNames)], true);
        if (slot >= 0)
        {
            bots.add(slot);
        }
    }
    if (openToNetwork)
    {
        net::ServerTransport::Handlers h;
        h.join = [this](const std::string &name) {
            int slot = world.join(name, false);
            if (slot < 0)
            {
                // Make room for a human by removing a bot.
                for (int i = kMaxPlayers - 1; i >= 0; i--)
                {
                    if (bots.controls(i))
                    {
                        bots.remove(i);
                        world.leave(i);
                        slot = world.join(name, false);
                        break;
                    }
                }
            }
            return slot;
        };
        h.leave = [this](int slot) { world.leave(slot); };
        h.commands = [this](int slot, const std::vector<Command> &cs) {
            for (const auto &c : cs)
            {
                world.submit(slot, c);
            }
        };
        h.welcome = [this](int slot) {
            return net::Welcome{slot, world.state().fighters[size_t(slot)].name, world.map().name};
        };
        h.greet = [this](int) {
            std::vector<std::vector<uint8_t>> out;
            if (const auto *building = world.physics().structure())
            {
                Structure::Told fresh;
                for (const auto &packet : building->news(fresh))
                {
                    out.push_back(net::encodeRuins(net::Message::Ruins, packet));
                }
                if (server->connected() <= 1)
                {
                    told = std::move(fresh); // nobody else was listening
                }
            }
            return out;
        };
        server = std::make_unique<net::ServerTransport>(settings.port, std::move(h));
    }
}

int HostSession::players() const
{
    int n = 0;
    for (const auto &f : world.state().fighters)
    {
        n += f.active && !f.bot;
    }
    return n;
}

void HostSession::pump()
{
    if (server)
    {
        server->poll();
    }
}

void HostSession::tick(const Command &localCommand)
{
    pump();
    prepare(true);
    prepared = false;
    world.trade(aside != nullptr);
    if (auto *building = world.physics().structure())
    {
        building->present();
    }
    if (local >= 0)
    {
        world.submit(local, localCommand);
    }
    {
        const profile::Scope watched(profile::WorldStep);
        world.step();
    }
    auto events = world.takeEvents();
    bots.observe(world, events);
    if (server)
    {
        if (!events.empty())
        {
            server->broadcast(net::encodeEvents(world.state().tick, events), net::Channel::Reliable);
        }
        if (world.state().tick % 2 == 0)
        {
            server->broadcast(net::encodeSnapshot(world.state()), net::Channel::Unreliable);
            if (const auto *building = world.physics().structure(); building && server->connected())
            {
                for (const auto &packet : building->news(told))
                {
                    server->broadcast(net::encodeRuins(net::Message::Ruins, packet), net::Channel::Reliable);
                }
                if (const auto moving = building->motion(told); !moving.empty())
                {
                    server->broadcast(net::encodeRuins(net::Message::Motion, moving), net::Channel::Unreliable);
                }
            }
        }
        server->flush();
        const auto &m = world.state().match;
        net::setDiscoveryDescription(std::string(arenaName(world.map().arena)) + " / " + modeTitle(m.mode) + "   " +
                                     std::to_string(players()) + "/" + std::to_string(capacity(m.mode, world.map().arena)));
    }
    pending.insert(pending.end(), events.begin(), events.end());
    // Floors on their way down carry the pilots: not while the picture is drawn.
    while (aside && world.settleSome())
    {
    }
}

// What comes between one step of the world and the next, all of it or only
// until the frame wants to go on.
void HostSession::prepare(bool all)
{
    if (prepared)
    {
        return;
    }
    while (all || !hurry)
    {
        if (world.settleSome())
        {
            continue;
        }
        const profile::Scope watched(profile::Bots);
        if (!bots.driveSome(world))
        {
            prepared = true;
            return;
        }
    }
}

void HostSession::idle()
{
    if (prepared)
    {
        return;
    }
    if (!aside)
    {
        aside = std::make_unique<Worker>();
    }
    hurry = false;
    aside->start([this] { prepare(false); });
}

void HostSession::wake()
{
    if (aside)
    {
        hurry = true;
        aside->wait();
    }
}

std::string HostSession::debugState(int slot) const
{
    if (auto *b = bots.bot(slot))
    {
        return std::string(b->stateName()) + b->waypointText();
    }
    return {};
}

// ------------------------------------------------------------------ remote --
RemoteSession::RemoteSession(const net::Endpoint &endpoint, const std::string &name) : transport(endpoint, name)
{
}

std::string RemoteSession::error() const
{
    if (!failure.empty())
    {
        return failure;
    }
    return transport.status() == net::ClientTransport::Status::Failed ? transport.error() : std::string{};
}

void RemoteSession::pump()
{
    if (!failure.empty())
    {
        return;
    }
    transport.poll([this](net::Message type, net::Reader &r) {
        if (type == net::Message::Ruins && !physicsWorld)
        {
            const auto bytes = r.rest();
            ruins.emplace_back(bytes.begin(), bytes.end());
            return;
        }
        if (!mapData)
        {
            return;
        }
        if (type == net::Message::Ruins || type == net::Message::Motion)
        {
            const auto bytes = r.rest();
            if (auto *building = physicsWorld->structure())
            {
                const bool fine = type == net::Message::Ruins ? building->hear(bytes.data(), bytes.size())
                                                              : building->follow(bytes.data(), bytes.size());
                if (!fine && type == net::Message::Ruins)
                {
                    failure = "El servidor ha enviado datos no válidos";
                }
            }
            return;
        }
        if (type == net::Message::Snapshot)
        {
            WorldState s;
            if (net::decodeSnapshot(r, *mapData, s) && (!received || s.tick > latest.tick))
            {
                onSnapshot(std::move(s));
            }
        }
        else if (type == net::Message::Events)
        {
            if (auto events = net::decodeEvents(r))
            {
                pending.insert(pending.end(), events->begin(), events->end());
            }
        }
    });
    if (!mapData && transport.status() == net::ClientTransport::Status::Joined)
    {
        const auto &w = transport.welcome();
        try
        {
            mapData = std::make_shared<const MapData>(MapData::loadArena(findAssets(), parseArena(w.map).value()));
            physicsWorld = std::make_unique<PhysicsWorld>(*mapData);
            if (auto *building = physicsWorld->structure())
            {
                building->mirror();
                for (const auto &packet : ruins)
                {
                    building->hear(packet.data(), packet.size());
                }
            }
            ruins.clear();
            slot = w.slot;
        }
        catch (const std::exception &e)
        {
            failure = std::string("No tienes el mapa del servidor: ") + e.what();
        }
    }
}

void RemoteSession::onSnapshot(WorldState s)
{
    buffer.push(s);
    latest = std::move(s);
    physicsWorld->setPanels(latest.panels, latest.sunk);
    physicsWorld->setEnvironment(latest.environment());
    received = true;
    sinceSnapshot = 0;
    rebuildView();
}

// Server state for everyone, then the local player's unacknowledged commands
// replayed on top (client-side prediction with reconciliation).
void RemoteSession::rebuildView()
{
    view = latest;
    if (slot < 0 || !view.fighters[size_t(slot)].active)
    {
        return;
    }
    auto &me = view.fighters[size_t(slot)];
    if (me.alive() && view.match.phase == Phase::Playing)
    {
        uint32_t pending = sequence - me.lastCommand;
        if (pending < history.size())
        {
            for (uint32_t s = me.lastCommand + 1; s != sequence + 1; s++)
            {
                World::simulateMovement(*physicsWorld, me, history[s % history.size()]);
            }
        }
    }
    // Remote fighters: their own clock, a little behind the server.
    for (int i = 0; i < kMaxPlayers; i++)
    {
        if (i != slot && view.fighters[size_t(i)].active)
        {
            buffer.sample(i, view.fighters[size_t(i)]);
        }
    }
    for (auto &p : view.projectiles)
    {
        p.position += p.velocity * sinceSnapshot;
    }
}

void RemoteSession::tick(const Command &local)
{
    pump();
    if (!received || slot < 0)
    {
        return;
    }
    sinceSnapshot += kTickDt;
    if (auto *building = physicsWorld->structure())
    {
        building->step(kTickDt);
        building->present();
    }
    buffer.advance();
    Command c = local;
    c.sequence = ++sequence;
    history[sequence % history.size()] = c;
    std::array<Command, net::kCommandCopies> bundle;
    size_t count = std::min<size_t>(net::kCommandCopies, sequence);
    for (size_t i = 0; i < count; i++)
    {
        bundle[i] = history[(sequence - count + 1 + i) % history.size()];
    }
    transport.send(net::encodeCommands({bundle.data(), count}), net::Channel::Unreliable);
    rebuildView();
}
} // namespace lb
