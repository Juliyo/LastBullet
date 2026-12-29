#pragma once
// A Session is what the client plays: either a match simulated in this process
// (solo, or hosting for friends) or a connection to a remote server.
#include "ai/bot.hpp"
#include "core/crew.hpp"
#include "game/interpolation.hpp"
#include "net/transport.hpp"
#include <atomic>
#include <memory>
#include <optional>
#include <utility>

namespace lb
{
struct GameSettings
{
    int bots = 3;
    ai::Difficulty difficulty = ai::Difficulty::Medium;
    int fragLimit = 20;
    int port = net::kDefaultPort;
    bool lobby = false;
    GameMode mode = GameMode::Classic;
};

class Session
{
  public:
    virtual ~Session() = default;
    // Called every frame: network traffic.
    virtual void pump()
    {
    }
    // Called at kTickRate with the local player's command.
    virtual void tick(const Command &local) = 0;
    // Around the wait for the graphics card, when nobody looks at the session:
    // what can be got ready for the next tick is done meanwhile.
    virtual void idle()
    {
    }
    virtual void wake()
    {
    }
    // State to present. The local fighter is predicted, others interpolated.
    virtual const WorldState &state() const = 0;
    // The world tick at which the other pilots in state() stand.
    virtual double viewTick() const
    {
        return double(state().tick);
    }
    virtual const MapData &map() const = 0;
    virtual const PhysicsWorld &physics() const = 0;
    virtual std::vector<GameEvent> takeEvents() = 0;
    virtual int localSlot() const = 0;
    virtual bool ready() const
    {
        return true;
    }
    virtual std::string error() const
    {
        return {};
    }
    virtual bool hosting() const
    {
        return false;
    }
    virtual bool online() const
    {
        return false;
    }
    virtual int ping() const
    {
        return -1;
    }
    virtual void start()
    {
    }
    virtual std::string debugState(int) const
    {
        return {};
    }
};

class HostSession final : public Session
{
  public:
    // localName empty: dedicated server. port < 0: offline match.
    HostSession(std::shared_ptr<const MapData> map, const GameSettings &settings, const std::string &localName,
                bool openToNetwork);
    void pump() override;
    void tick(const Command &local) override;
    const WorldState &state() const override
    {
        return world.state();
    }
    const MapData &map() const override
    {
        return world.map();
    }
    const PhysicsWorld &physics() const override
    {
        return world.physics();
    }
    std::vector<GameEvent> takeEvents() override
    {
        return std::exchange(pending, {});
    }
    int localSlot() const override
    {
        return local;
    }
    bool hosting() const override
    {
        return server != nullptr;
    }
    bool online() const override
    {
        return server != nullptr;
    }
    void idle() override;
    void wake() override;
    void start() override
    {
        world.start();
    }
    std::string debugState(int slot) const override;
    int port() const
    {
        return server ? server->port() : 0;
    }
    int players() const;
    World &simulation()
    {
        return world;
    }

  private:
    World world;
    ai::BotDirector bots;
    std::unique_ptr<net::ServerTransport> server;
    Structure::Told told; // what the clients know of the buildings
    std::vector<GameEvent> pending;
    int local = -1;
    bool prepared = true; // the buildings are settled and the bots have decided
    std::atomic<bool> hurry = false; // the frame is waiting: go on in the next one
    void prepare(bool all);
    std::unique_ptr<Worker> aside; // last: it uses the rest
};

class RemoteSession final : public Session
{
  public:
    RemoteSession(const net::Endpoint &endpoint, const std::string &name);
    void pump() override;
    void tick(const Command &local) override;
    const WorldState &state() const override
    {
        return view;
    }
    double viewTick() const override
    {
        return buffer.time();
    }
    const MapData &map() const override
    {
        return *mapData;
    }
    const PhysicsWorld &physics() const override
    {
        return *physicsWorld;
    }
    std::vector<GameEvent> takeEvents() override
    {
        return std::exchange(pending, {});
    }
    int localSlot() const override
    {
        return slot;
    }
    bool ready() const override
    {
        return received;
    }
    std::string error() const override;
    bool online() const override
    {
        return true;
    }
    int ping() const override
    {
        return transport.ping();
    }

  private:
    net::ClientTransport transport;
    std::shared_ptr<const MapData> mapData;
    std::unique_ptr<PhysicsWorld> physicsWorld;
    WorldState latest, view;
    SnapshotBuffer buffer;
    std::vector<GameEvent> pending;
    std::vector<std::vector<uint8_t>> ruins; // heard before the map was loaded
    std::array<Command, 128> history{};
    uint32_t sequence = 0;
    int slot = -1;
    bool received = false;
    float sinceSnapshot = 0;
    std::string failure;

    void onSnapshot(WorldState s);
    void rebuildView();
};
} // namespace lb
