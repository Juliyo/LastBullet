#pragma once
// ENet transport: connection management only. Game logic lives in sessions.
#include "net/protocol.hpp"
#include <functional>
#include <memory>
#include <string_view>

namespace lb::net
{
// RAII for enet_initialize. Keep one alive while using any transport.
struct NetworkSystem
{
    NetworkSystem();
    ~NetworkSystem();
    NetworkSystem(const NetworkSystem &) = delete;
    NetworkSystem &operator=(const NetworkSystem &) = delete;
};

struct Endpoint
{
    std::string host;
    int port = kDefaultPort;
};
// Accepts "1.2.3.4", "1.2.3.4:5000" and host names ("pc-julio:25610").
bool parseEndpoint(std::string_view text, Endpoint &out);
std::vector<std::string> localAddresses();

class ServerTransport
{
  public:
    struct Handlers
    {
        std::function<int(const std::string &name)> join; // returns slot or -1
        std::function<void(int slot)> leave;
        std::function<void(int slot, const std::vector<Command> &)> commands;
        std::function<Welcome(int slot)> welcome;
        std::function<std::vector<std::vector<uint8_t>>(int slot)> greet; // what else a newcomer must know
    };
    ServerTransport(int port, Handlers handlers);
    ~ServerTransport();
    void poll();
    void broadcast(const std::vector<uint8_t> &bytes, Channel channel);
    void flush();
    int port() const;
    int connected() const;
    int ping(int slot) const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

class ClientTransport
{
  public:
    enum class Status
    {
        Connecting,
        Joined,
        Failed
    };
    ClientTransport(const Endpoint &server, std::string name);
    ~ClientTransport();
    // Delivers Snapshot, Events, Ruins and Motion payloads (message byte included).
    void poll(const std::function<void(Message, Reader &)> &onMessage);
    void send(const std::vector<uint8_t> &bytes, Channel channel);
    Status status() const;
    const std::string &error() const;
    const Welcome &welcome() const;
    int ping() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

class Discovery
{
  public:
    struct Found
    {
        std::string address;
        std::string description;
    };
    Discovery();
    ~Discovery();
    void search(int port = kDefaultPort);
    void poll();
    const std::vector<Found> &results() const
    {
        return found;
    }

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    std::vector<Found> found;
};
// The running server answers discovery broadcasts with this text.
void setDiscoveryDescription(std::string text);
} // namespace lb::net
