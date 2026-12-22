#include "net/transport.hpp"
#include <array>
#include <charconv>
#include <mutex>
#include <stdexcept>
#define NOMINMAX
#include <enet/enet.h>
#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <netdb.h>
#include <unistd.h>
#endif

namespace lb::net
{
namespace
{
constexpr char kQuery[] = "LastBullet/3.5 find";
constexpr char kAnswer[] = "LastBullet/3.5 here|";
constexpr int kPeerLimit = kMaxPlayers + 2; // room to refuse politely when full

std::mutex descriptionMutex;
std::string description = "LastBullet";

// Answers LAN discovery on the game socket itself.
int ENET_CALLBACK intercept(ENetHost *host, ENetEvent *)
{
    if (host->receivedDataLength != sizeof(kQuery) || std::memcmp(host->receivedData, kQuery, sizeof(kQuery)))
    {
        return 0;
    }
    std::string reply;
    {
        std::lock_guard lock(descriptionMutex);
        reply = std::string(kAnswer) + description;
    }
    ENetBuffer buf{};
    buf.data = reply.data();
    buf.dataLength = reply.size();
    enet_socket_send(host->socket, &host->receivedAddress, &buf, 1);
    return 1;
}

void transmit(ENetPeer *peer, const std::vector<uint8_t> &bytes, Channel channel)
{
    auto flags = channel == Channel::Reliable ? ENET_PACKET_FLAG_RELIABLE : ENET_PACKET_FLAG_UNRELIABLE_FRAGMENT;
    auto *packet = enet_packet_create(bytes.data(), bytes.size(), flags);
    if (packet && enet_peer_send(peer, uint8_t(channel), packet) < 0)
    {
        enet_packet_destroy(packet);
    }
}

struct Host
{
    ENetHost *h;
    Host(const ENetAddress *address, size_t peers) : h(enet_host_create(address, peers, 2, 0, 0))
    {
        if (!h)
        {
            throw std::runtime_error(address ? "No se pudo abrir el puerto UDP " + std::to_string(address->port)
                                             : "No se pudo crear el socket UDP");
        }
        h->maximumPacketSize = 4096;
        h->maximumWaitingData = 1 << 18;
    }
    // ENet checks this bound on both sides, before fragmenting and before
    // accepting fragments. A fully damaged Alameda with 12 pilots can use 6 KiB,
    // and so can a building of Distrito that falls in one piece.
    void configureArena(const Welcome &welcome)
    {
        if (welcome.map == arenaId(Arena::Alameda) || welcome.map == arenaId(Arena::Distrito) ||
            welcome.map == arenaId(Arena::Haneul))
        {
            h->maximumPacketSize = 8192;
        }
    }
    ~Host()
    {
        enet_host_destroy(h);
    }
};
} // namespace

NetworkSystem::NetworkSystem()
{
    if (enet_initialize() != 0)
    {
        throw std::runtime_error("No se pudo iniciar la red");
    }
}
NetworkSystem::~NetworkSystem()
{
    enet_deinitialize();
}

void setDiscoveryDescription(std::string text)
{
    std::lock_guard lock(descriptionMutex);
    description = std::move(text);
}

bool parseEndpoint(std::string_view text, Endpoint &out)
{
    auto colon = text.rfind(':');
    std::string_view host = text.substr(0, colon);
    int port = kDefaultPort;
    if (colon != std::string_view::npos)
    {
        auto digits = text.substr(colon + 1);
        auto [p, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), port);
        if (ec != std::errc{} || p != digits.data() + digits.size() || port < 1 || port > 65535)
        {
            return false;
        }
    }
    if (host.empty() || host.size() > 63 ||
        host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") !=
            std::string_view::npos)
    {
        return false;
    }
    out = {std::string(host), port};
    return true;
}

std::vector<std::string> localAddresses()
{
    char name[256] = {};
    std::vector<std::string> out;
    addrinfo hints{}, *list = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (!gethostname(name, sizeof(name)) && !getaddrinfo(name, nullptr, &hints, &list))
    {
        for (auto *a = list; a; a = a->ai_next)
        {
            ENetAddress address{};
            address.host = reinterpret_cast<sockaddr_in *>(a->ai_addr)->sin_addr.s_addr;
            char ip[32] = {};
            enet_address_get_host_ip(&address, ip, sizeof(ip));
            if (std::strncmp(ip, "127.", 4) && std::find(out.begin(), out.end(), ip) == out.end())
            {
                out.emplace_back(ip);
            }
        }
        freeaddrinfo(list);
    }
    return out;
}

// ------------------------------------------------------------------ server --
struct ServerTransport::Impl : Host
{
    struct Peer
    {
        int slot = -1;
        uint32_t lastSequence = 0, joinedAt = 0;
    };
    Handlers handlers;
    std::array<Peer, kPeerLimit> peers{};
    Impl(ENetAddress address, Handlers h) : Host(&address, kPeerLimit), handlers(std::move(h))
    {
        this->h->intercept = intercept;
    }
    Peer &of(ENetPeer *p)
    {
        return peers[size_t(p - h->peers)];
    }
};

ServerTransport::ServerTransport(int port, Handlers handlers)
{
    ENetAddress address{};
    address.host = ENET_HOST_ANY;
    address.port = uint16_t(port);
    impl = std::make_unique<Impl>(address, std::move(handlers));
}

ServerTransport::~ServerTransport()
{
    for (size_t i = 0; i < impl->peers.size(); i++)
    {
        if (impl->h->peers[i].state == ENET_PEER_STATE_CONNECTED)
        {
            enet_peer_disconnect_now(&impl->h->peers[i], 0);
        }
    }
}

int ServerTransport::port() const
{
    return impl->h->address.port;
}

int ServerTransport::connected() const
{
    int n = 0;
    for (const auto &p : impl->peers)
    {
        n += p.slot >= 0;
    }
    return n;
}

int ServerTransport::ping(int slot) const
{
    for (size_t i = 0; i < impl->peers.size(); i++)
    {
        if (impl->peers[i].slot == slot)
        {
            return int(impl->h->peers[i].roundTripTime);
        }
    }
    return -1;
}

void ServerTransport::poll()
{
    ENetEvent ev;
    for (int budget = 512; budget > 0 && enet_host_service(impl->h, &ev, 0) > 0; --budget)
    {
        auto &peer = impl->of(ev.peer);
        switch (ev.type)
        {
        case ENET_EVENT_TYPE_CONNECT:
            peer = {};
            peer.joinedAt = enet_time_get();
            enet_peer_timeout(ev.peer, 32, 3000, 8000);
            break;
        case ENET_EVENT_TYPE_DISCONNECT:
            if (peer.slot >= 0)
            {
                impl->handlers.leave(peer.slot);
            }
            peer = {};
            break;
        case ENET_EVENT_TYPE_RECEIVE: {
            Reader r({ev.packet->data, ev.packet->dataLength});
            auto type = Message(r.u8());
            if (type == Message::Hello && peer.slot < 0)
            {
                auto name = decodeHello(r);
                int slot = name ? impl->handlers.join(*name) : -1;
                if (slot < 0)
                {
                    Writer w;
                    w.u8(unsigned(Message::Refused));
                    w.u8(unsigned(name ? Refusal::Full : Refusal::Version));
                    transmit(ev.peer, w.bytes, Channel::Reliable);
                    enet_peer_disconnect_later(ev.peer, 0);
                }
                else
                {
                    peer.slot = slot;
                    auto welcome = impl->handlers.welcome(slot);
                    impl->configureArena(welcome);
                    transmit(ev.peer, encodeWelcome(welcome), Channel::Reliable);
                    if (impl->handlers.greet)
                    {
                        for (const auto &packet : impl->handlers.greet(slot))
                        {
                            transmit(ev.peer, packet, Channel::Reliable);
                        }
                    }
                }
            }
            else if (type == Message::Commands && peer.slot >= 0)
            {
                if (auto commands = decodeCommands(r))
                {
                    // Commands arrive redundantly; keep only the new ones, in order.
                    std::vector<Command> fresh;
                    for (const auto &c : *commands)
                    {
                        uint32_t gap = c.sequence - peer.lastSequence;
                        if (gap && gap < 0x80000000u)
                        {
                            fresh.push_back(c);
                            peer.lastSequence = c.sequence;
                        }
                    }
                    if (!fresh.empty())
                    {
                        impl->handlers.commands(peer.slot, fresh);
                    }
                }
            }
            enet_packet_destroy(ev.packet);
            break;
        }
        default:
            break;
        }
    }
    // Drop peers that connect but never say hello.
    for (size_t i = 0; i < impl->peers.size(); i++)
    {
        auto *p = &impl->h->peers[i];
        if (p->state == ENET_PEER_STATE_CONNECTED && impl->peers[i].slot < 0 &&
            enet_time_get() - impl->peers[i].joinedAt > 5000)
        {
            enet_peer_disconnect_now(p, 0);
        }
    }
}

void ServerTransport::broadcast(const std::vector<uint8_t> &bytes, Channel channel)
{
    for (size_t i = 0; i < impl->peers.size(); i++)
    {
        if (impl->peers[i].slot >= 0 && impl->h->peers[i].state == ENET_PEER_STATE_CONNECTED)
        {
            transmit(&impl->h->peers[i], bytes, channel);
        }
    }
}

void ServerTransport::flush()
{
    enet_host_flush(impl->h);
}

// ------------------------------------------------------------------ client --
struct ClientTransport::Impl : Host
{
    ENetPeer *peer = nullptr;
    std::string name, error;
    Status status = Status::Connecting;
    Welcome welcome;
    uint32_t lastHeard = enet_time_get();
    Impl() : Host(nullptr, 1)
    {
    }
};

ClientTransport::ClientTransport(const Endpoint &server, std::string name) : impl(std::make_unique<Impl>())
{
    ENetAddress address{};
    address.port = uint16_t(server.port);
    if (enet_address_set_host(&address, server.host.c_str()) != 0)
    {
        throw std::runtime_error("No se encuentra el servidor " + server.host);
    }
    impl->name = std::move(name);
    impl->peer = enet_host_connect(impl->h, &address, 2, kProtocol);
    if (!impl->peer)
    {
        throw std::runtime_error("No se pudo conectar");
    }
    enet_peer_timeout(impl->peer, 32, 3000, 8000);
}

ClientTransport::~ClientTransport()
{
    if (impl->peer && impl->status != Status::Failed)
    {
        enet_peer_disconnect_now(impl->peer, 0);
    }
}

void ClientTransport::poll(const std::function<void(Message, Reader &)> &onMessage)
{
    ENetEvent ev;
    for (int n = 0; n < 256 && impl->status != Status::Failed && enet_host_service(impl->h, &ev, 0) > 0; n++)
    {
        if (ev.type == ENET_EVENT_TYPE_CONNECT)
        {
            transmit(ev.peer, encodeHello(impl->name), Channel::Reliable);
            impl->lastHeard = enet_time_get();
        }
        else if (ev.type == ENET_EVENT_TYPE_DISCONNECT)
        {
            if (impl->error.empty())
            {
                impl->error = impl->status == Status::Connecting ? "No se pudo conectar con el servidor"
                                                                 : "El servidor cerró la conexión";
            }
            impl->status = Status::Failed;
        }
        else if (ev.type == ENET_EVENT_TYPE_RECEIVE)
        {
            impl->lastHeard = enet_time_get();
            Reader r({ev.packet->data, ev.packet->dataLength});
            auto type = Message(r.u8());
            if (type == Message::Welcome)
            {
                if (auto w = decodeWelcome(r))
                {
                    impl->configureArena(*w);
                    impl->welcome = *w;
                    impl->status = Status::Joined;
                }
                else
                {
                    impl->error = "Respuesta del servidor no válida";
                    impl->status = Status::Failed;
                }
            }
            else if (type == Message::Refused)
            {
                auto why = Refusal(r.u8());
                impl->error = why == Refusal::Full ? "La sala está llena" : "Versión del juego incompatible";
                impl->status = Status::Failed;
            }
            else if (impl->status == Status::Joined)
            {
                onMessage(type, r);
            }
            enet_packet_destroy(ev.packet);
        }
    }
    if (impl->status != Status::Failed && enet_time_get() - impl->lastHeard > 8000)
    {
        impl->error = "Sin respuesta. Revisa la dirección y que el puerto UDP esté abierto.";
        impl->status = Status::Failed;
    }
}

void ClientTransport::send(const std::vector<uint8_t> &bytes, Channel channel)
{
    if (impl->status == Status::Joined)
    {
        transmit(impl->peer, bytes, channel);
        enet_host_flush(impl->h);
    }
}

ClientTransport::Status ClientTransport::status() const
{
    return impl->status;
}
const std::string &ClientTransport::error() const
{
    return impl->error;
}
const Welcome &ClientTransport::welcome() const
{
    return impl->welcome;
}
int ClientTransport::ping() const
{
    return impl->peer ? int(impl->peer->roundTripTime) : -1;
}

// --------------------------------------------------------------- discovery --
struct Discovery::Impl
{
    int port = kDefaultPort;
    ENetSocket sock = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    ~Impl()
    {
        if (sock != ENET_SOCKET_NULL)
        {
            enet_socket_destroy(sock);
        }
    }
};

Discovery::Discovery() : impl(std::make_unique<Impl>())
{
    if (impl->sock != ENET_SOCKET_NULL)
    {
        enet_socket_set_option(impl->sock, ENET_SOCKOPT_BROADCAST, 1);
        enet_socket_set_option(impl->sock, ENET_SOCKOPT_NONBLOCK, 1);
    }
}
Discovery::~Discovery() = default;

void Discovery::search(int port)
{
    impl->port = port;
    found.clear();
    if (impl->sock == ENET_SOCKET_NULL)
    {
        return;
    }
    ENetBuffer buf{};
    buf.data = const_cast<char *>(kQuery);
    buf.dataLength = sizeof(kQuery);
    for (const char *target : {"255.255.255.255", "127.0.0.1"})
    {
        ENetAddress dest{};
        enet_address_set_host_ip(&dest, target);
        dest.port = uint16_t(port);
        enet_socket_send(impl->sock, &dest, &buf, 1);
    }
}

void Discovery::poll()
{
    if (impl->sock == ENET_SOCKET_NULL)
    {
        return;
    }
    ENetAddress from{};
    char bytes[256];
    ENetBuffer buf{};
    buf.data = bytes;
    buf.dataLength = sizeof(bytes);
    for (int n = 0; n < 32; n++)
    {
        int len = enet_socket_receive(impl->sock, &from, &buf, 1);
        if (len <= 0)
        {
            break;
        }
        constexpr size_t prefix = sizeof(kAnswer) - 1;
        if (size_t(len) < prefix || std::memcmp(bytes, kAnswer, prefix) || from.port != impl->port)
        {
            continue;
        }
        char ip[32] = {};
        enet_address_get_host_ip(&from, ip, sizeof(ip));
        std::string address = ip;
        if (impl->port != kDefaultPort)
        {
            address += ":" + std::to_string(impl->port);
        }
        // The loopback answer duplicates the LAN one when hosting locally.
        if (address.rfind("127.", 0) == 0 && !found.empty())
        {
            continue;
        }
        if (std::none_of(found.begin(), found.end(), [&](const Found &f) { return f.address == address; }) &&
            found.size() < 16)
        {
            found.push_back({address, std::string(bytes + prefix, size_t(len) - prefix)});
        }
    }
}
} // namespace lb::net
