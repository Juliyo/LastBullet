#pragma once
// Wire format. Little endian, floats sent bit-exact so client prediction
// replays from the very same state the server simulated.
#include "sim/world.hpp"
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace lb::net
{
inline constexpr uint32_t kProtocol = 0x4C420355; // "LB" 3.5.5, the buildings of Distrito come down
inline constexpr int kDefaultPort = 25610;
inline constexpr int kCommandCopies = 4;

enum class Channel : uint8_t
{
    Reliable = 0,
    Unreliable = 1
};
enum class Message : uint8_t
{
    Hello = 1,
    Welcome,
    Commands,
    Snapshot,
    Events,
    Refused,
    Ruins, // what has changed in the buildings
    Motion // and where their falling parts are
};
enum class Refusal : uint8_t
{
    Full = 1,
    Version,
    BadName,
    Timeout
};

class Writer
{
  public:
    std::vector<uint8_t> bytes;
    void u8(unsigned v)
    {
        bytes.push_back(uint8_t(v));
    }
    void u16(unsigned v)
    {
        u8(v);
        u8(v >> 8);
    }
    void u32(uint32_t v)
    {
        u16(v & 0xFFFF);
        u16(v >> 16);
    }
    void i8(int v)
    {
        u8(uint8_t(int8_t(v)));
    }
    void i16(int v)
    {
        u16(uint16_t(int16_t(v)));
    }
    void f32(float v)
    {
        uint32_t bits;
        std::memcpy(&bits, &v, 4);
        u32(bits);
    }
    void vec(Vec3 v)
    {
        f32(v.x);
        f32(v.y);
        f32(v.z);
    }
    void str(const std::string &s)
    {
        u8(unsigned(std::min<size_t>(s.size(), 32)));
        bytes.insert(bytes.end(), s.begin(), s.begin() + std::ptrdiff_t(std::min<size_t>(s.size(), 32)));
    }
};

class Reader
{
    const uint8_t *data;
    size_t left;
    bool good = true;

  public:
    explicit Reader(std::span<const uint8_t> s) : data(s.data()), left(s.size())
    {
    }
    bool ok() const
    {
        return good;
    }
    bool done() const
    {
        return good && left == 0;
    }
    // All that is left, for whoever knows how to read it.
    std::span<const uint8_t> rest()
    {
        return {data, std::exchange(left, 0)};
    }
    unsigned u8()
    {
        if (!left)
        {
            good = false;
            return 0;
        }
        left--;
        return *data++;
    }
    unsigned u16()
    {
        unsigned a = u8();
        return a | (u8() << 8);
    }
    uint32_t u32()
    {
        uint32_t a = u16();
        return a | (uint32_t(u16()) << 16);
    }
    int i8()
    {
        return int8_t(uint8_t(u8()));
    }
    int i16()
    {
        return int16_t(uint16_t(u16()));
    }
    float f32(float limit = 1e5f)
    {
        uint32_t bits = u32();
        float v;
        std::memcpy(&v, &bits, 4);
        if (!std::isfinite(v) || std::abs(v) > limit)
        {
            good = false;
            return 0;
        }
        return v;
    }
    Vec3 vec(float limit = 1e5f)
    {
        return {f32(limit), f32(limit), f32(limit)};
    }
    std::string str(size_t max = 32)
    {
        size_t n = u8();
        if (n > left || n > max)
        {
            good = false;
            return {};
        }
        std::string s(reinterpret_cast<const char *>(data), n);
        data += n;
        left -= n;
        return s;
    }
};

bool validName(std::string_view name);

struct Welcome
{
    int slot = -1;
    std::string name, map;
};

std::vector<uint8_t> encodeHello(const std::string &name);
std::optional<std::string> decodeHello(Reader &r);
std::vector<uint8_t> encodeWelcome(const Welcome &w);
std::optional<Welcome> decodeWelcome(Reader &r);
std::vector<uint8_t> encodeCommands(std::span<const Command> commands);
std::optional<std::vector<Command>> decodeCommands(Reader &r);
std::vector<uint8_t> encodeSnapshot(const WorldState &state);
// Pickups, walls and machines are checked against the map the client loaded.
bool decodeSnapshot(Reader &r, const MapData &map, WorldState &out);
std::vector<uint8_t> encodeEvents(uint32_t tick, std::span<const GameEvent> events);
std::optional<std::vector<GameEvent>> decodeEvents(Reader &r);
// The buildings write their own packets (sim/structure.hpp).
std::vector<uint8_t> encodeRuins(Message type, std::span<const uint8_t> bytes);
} // namespace lb::net
