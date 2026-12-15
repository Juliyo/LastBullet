#include "net/protocol.hpp"

namespace lb::net
{
bool validName(std::string_view s)
{
    return !s.empty() && s.size() <= 16 &&
           s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") ==
               std::string_view::npos;
}

std::vector<uint8_t> encodeHello(const std::string &name)
{
    Writer w;
    w.u8(unsigned(Message::Hello));
    w.u32(kProtocol);
    w.str(name);
    return std::move(w.bytes);
}
std::optional<std::string> decodeHello(Reader &r)
{
    if (r.u32() != kProtocol)
    {
        return std::nullopt;
    }
    auto name = r.str(16);
    if (!r.done() || !validName(name))
    {
        return std::nullopt;
    }
    return name;
}

std::vector<uint8_t> encodeWelcome(const Welcome &welcome)
{
    Writer w;
    w.u8(unsigned(Message::Welcome));
    w.u8(unsigned(welcome.slot));
    w.str(welcome.name);
    w.str(welcome.map);
    return std::move(w.bytes);
}
std::optional<Welcome> decodeWelcome(Reader &r)
{
    Welcome w;
    w.slot = int(r.u8());
    w.name = r.str(16);
    w.map = r.str(32);
    if (!r.done() || w.slot >= kMaxPlayers || !validName(w.name) || !parseArena(w.map))
    {
        return std::nullopt;
    }
    return w;
}

std::vector<uint8_t> encodeCommands(std::span<const Command> commands)
{
    Writer w;
    w.u8(unsigned(Message::Commands));
    w.u8(unsigned(commands.size()));
    for (const auto &c : commands)
    {
        w.u32(c.sequence);
        w.f32(c.yaw);
        w.f32(c.pitch);
        w.i8(c.forward);
        w.i8(c.strafe);
        w.i8(c.select);
        w.u8(unsigned(c.jump) | unsigned(c.fire) << 1 | unsigned(c.reload) << 2 | unsigned(c.aim) << 3 |
             unsigned(c.portalTurn) << 4 | unsigned(c.use) << 5 | unsigned(c.squad + 1) << 6);
    }
    return std::move(w.bytes);
}
std::optional<std::vector<Command>> decodeCommands(Reader &r)
{
    unsigned count = r.u8();
    if (!count || count > kCommandCopies)
    {
        return std::nullopt;
    }
    std::vector<Command> out(count);
    for (auto &c : out)
    {
        c.sequence = r.u32();
        c.yaw = r.f32(7);
        c.pitch = r.f32(2);
        c.forward = int8_t(r.i8());
        c.strafe = int8_t(r.i8());
        c.select = int8_t(r.i8());
        unsigned flags = r.u8();
        c.jump = flags & 1;
        c.fire = flags & 2;
        c.reload = flags & 4;
        c.aim = flags & 8;
        c.portalTurn = flags & 16;
        c.use = flags & 32;
        c.squad = int8_t(int(flags >> 6) - 1);
        if (std::abs(c.forward) > 1 || std::abs(c.strafe) > 1 || c.select < -1 || c.select >= kWeaponCount)
        {
            return std::nullopt;
        }
    }
    if (!r.done())
    {
        return std::nullopt;
    }
    return out;
}

std::vector<uint8_t> encodeSnapshot(const WorldState &s)
{
    Writer w;
    w.u8(unsigned(Message::Snapshot));
    w.u32(s.tick);
    w.u8(unsigned(s.match.phase));
    w.f32(s.match.timer);
    w.u8(unsigned(s.match.fragLimit));
    w.u8(unsigned(s.match.mode));
    if (s.match.mode == GameMode::Core)
    {
        const auto &c = s.match.core;
        w.u8(unsigned(c.status));
        w.i8(c.carrier);
        w.u8(c.site);
        w.u16(c.timer);
        w.u16(c.heat);
        w.vec(c.position);
    }
    if (s.match.mode == GameMode::Heist)
    {
        const auto &h = s.match.heist;
        w.u8(unsigned(h.status));
        w.i8(h.carrier);
        w.i8(h.owner);
        w.u8(h.vault);
        w.u8(h.station[0]);
        w.u8(h.station[1]);
        w.u8(h.used);
        w.u16(h.timer);
        w.vec(h.position);
        for (int cash : h.cash)
        {
            w.u32(uint32_t(cash));
        }
    }
    w.i8(s.match.winner);
    w.u32(s.match.round);
    unsigned active = 0;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        active |= unsigned(s.fighters[size_t(i)].active) << i;
    }
    w.u16(active);
    for (const auto &f : s.fighters)
    {
        if (!f.active)
        {
            continue;
        }
        w.str(f.name);
        w.u8(unsigned(f.bot) | unsigned(f.motor.grounded) << 1 | unsigned(f.motor.airJumpUsed) << 2 |
             unsigned(f.aiming) << 3 | unsigned(f.portalTurn) << 4 | unsigned(f.motor.canRedirect) << 5);
        w.u8(f.skin);
        w.vec(f.motor.position);
        w.vec(f.motor.velocity);
        w.f32(f.motor.launchTime);
        w.f32(f.motor.portalTime);
        w.f32(f.yaw);
        w.f32(f.pitch);
        w.i16(f.health);
        w.f32(f.respawn);
        w.f32(f.protection);
        const auto &a = f.arsenal;
        for (int k = 0; k < kWeaponCount; k++)
        {
            w.i16(a.clip[size_t(k)]);
            w.i16(a.reserve[size_t(k)]);
        }
        w.u8(a.owned);
        w.u8(unsigned(a.current));
        w.f32(a.cooldown);
        w.f32(a.reloading);
        w.f32(a.switching);
        w.i16(f.kills);
        w.i16(f.deaths);
        if (s.match.mode == GameMode::Core)
        {
            w.i16(f.points);
        }
        if (s.match.mode == GameMode::Heist)
        {
            w.u8(f.squad);
            w.u8(unsigned(f.task));
            w.u16(f.taskTicks);
            w.i8(f.patient);
        }
        w.u32(f.lastCommand);
    }
    w.u8(unsigned(std::min<size_t>(s.projectiles.size(), 64)));
    for (size_t i = 0; i < s.projectiles.size() && i < 64; i++)
    {
        const auto &p = s.projectiles[i];
        w.u16(p.id);
        w.i8(p.owner);
        w.vec(p.position);
        w.vec(p.velocity);
        w.f32(p.age);
    }
    w.u8(unsigned(s.pickups.size()));
    for (const auto &p : s.pickups)
    {
        w.f32(p.respawn);
    }
    w.u8(unsigned(s.panels.size()));
    for (uint8_t p : s.panels)
    {
        w.u8(p);
    }
    return std::move(w.bytes);
}

bool decodeSnapshot(Reader &r, const MapData &map, WorldState &out)
{
    WorldState s;
    s.tick = r.u32();
    unsigned phase = r.u8();
    s.match.phase = Phase(phase);
    s.match.timer = r.f32(1000);
    s.match.fragLimit = int(r.u8());
    unsigned mode = r.u8();
    if (s.match.fragLimit < 1 || s.match.fragLimit > 99 || mode > unsigned(GameMode::Heist))
    {
        return false;
    }
    s.match.mode = GameMode(mode);
    auto &c = s.match.core;
    if (s.match.mode == GameMode::Core)
    {
        unsigned status = r.u8();
        c.status = CoreStatus(status);
        c.carrier = int8_t(r.i8());
        c.site = uint8_t(r.u8());
        c.timer = uint16_t(r.u16());
        c.heat = uint16_t(r.u16());
        c.position = r.vec(5000);
        if (status > unsigned(CoreStatus::Carried) || c.carrier < -1 || c.carrier >= kMaxPlayers ||
            (c.status == CoreStatus::Carried) != (c.carrier >= 0) || c.site >= kCoreSites || c.heat > core::overheat)
        {
            return false;
        }
    }
    auto &h = s.match.heist;
    if (s.match.mode == GameMode::Heist)
    {
        unsigned status = r.u8();
        h.status = LootStatus(status);
        h.carrier = int8_t(r.i8());
        h.owner = int8_t(r.i8());
        h.vault = uint8_t(r.u8());
        h.station[0] = uint8_t(r.u8());
        h.station[1] = uint8_t(r.u8());
        h.used = uint8_t(r.u8());
        h.timer = uint16_t(r.u16());
        h.position = r.vec(5000);
        for (auto &cash : h.cash)
        {
            cash = int32_t(r.u32());
            if (cash < 0 || cash > s.match.goal())
            {
                return false;
            }
        }
        if (status > unsigned(LootStatus::Transfer) || h.carrier < -1 || h.carrier >= kMaxPlayers ||
            (h.status == LootStatus::Carried) != (h.carrier >= 0) || h.owner < -1 || h.owner >= heist::squads ||
            (h.status == LootStatus::Transfer) != (h.owner >= 0) || h.vault >= map.vaults.size() ||
            std::max(h.station[0], h.station[1]) >= map.stations.size() || h.used > 1)
        {
            return false;
        }
    }
    s.match.winner = r.i8();
    s.match.round = r.u32();
    if (phase > unsigned(Phase::Intermission) || s.match.winner >= kMaxPlayers)
    {
        return false;
    }
    unsigned active = r.u16();
    if ((c.carrier >= 0 && !(active & (1u << c.carrier))) || (h.carrier >= 0 && !(active & (1u << h.carrier))) ||
        active >> kMaxPlayers)
    {
        return false;
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        if (!(active & (1u << i)))
        {
            continue;
        }
        auto &f = s.fighters[size_t(i)];
        f.active = true;
        f.name = r.str(16);
        unsigned flags = r.u8();
        f.bot = flags & 1;
        f.motor.grounded = flags & 2;
        f.motor.airJumpUsed = flags & 4;
        f.aiming = flags & 8;
        f.portalTurn = flags & 16;
        f.motor.canRedirect = flags & 32;
        f.skin = uint8_t(r.u8());
        f.motor.position = r.vec(5000);
        f.motor.velocity = r.vec(500);
        f.motor.launchTime = r.f32(3);
        f.motor.portalTime = r.f32(1);
        f.yaw = r.f32(7);
        f.pitch = r.f32(2);
        f.health = int16_t(r.i16());
        f.respawn = r.f32(100);
        f.protection = r.f32(100);
        auto &a = f.arsenal;
        for (int k = 0; k < kWeaponCount; k++)
        {
            a.clip[size_t(k)] = int16_t(r.i16());
            a.reserve[size_t(k)] = int16_t(r.i16());
        }
        a.owned = uint8_t(r.u8());
        unsigned current = r.u8();
        a.current = a.pending = Weapon(current < kWeaponCount ? current : 0);
        a.cooldown = r.f32(100);
        a.reloading = r.f32(100);
        a.switching = r.f32(100);
        f.kills = int16_t(r.i16());
        f.deaths = int16_t(r.i16());
        if (s.match.mode == GameMode::Core)
        {
            f.points = int16_t(r.i16());
        }
        if (s.match.mode == GameMode::Heist)
        {
            f.squad = uint8_t(r.u8());
            unsigned task = r.u8();
            f.task = Task(task);
            f.taskTicks = uint16_t(r.u16());
            f.patient = int8_t(r.i8());
            if (f.squad >= heist::squads || task > unsigned(Task::Revive) || f.patient < -1 || f.patient >= kMaxPlayers)
            {
                return false;
            }
        }
        f.lastCommand = r.u32();
        if (!validName(f.name) || f.health < 0 || f.health > 100 || current >= kWeaponCount)
        {
            return false;
        }
    }
    unsigned projectiles = r.u8();
    for (unsigned i = 0; i < projectiles; i++)
    {
        Projectile p;
        p.id = uint16_t(r.u16());
        p.owner = int8_t(r.i8());
        p.position = r.vec(5000);
        p.velocity = r.vec(500);
        p.age = r.f32(100);
        s.projectiles.push_back(p);
    }
    unsigned count = r.u8();
    if (count != map.pickups.size())
    {
        return false;
    }
    s.pickups.resize(count);
    for (auto &p : s.pickups)
    {
        p.respawn = r.f32(1000);
    }
    if (r.u8() != map.panels.size())
    {
        return false;
    }
    s.panels.resize(map.panels.size());
    for (auto &p : s.panels)
    {
        p = uint8_t(r.u8());
    }
    if (!r.done())
    {
        return false;
    }
    out = std::move(s);
    return true;
}

std::vector<uint8_t> encodeEvents(uint32_t tick, std::span<const GameEvent> events)
{
    Writer w;
    w.u8(unsigned(Message::Events));
    w.u32(tick);
    w.u8(unsigned(std::min<size_t>(events.size(), 255)));
    for (size_t i = 0; i < events.size() && i < 255; i++)
    {
        const auto &e = events[i];
        w.u8(unsigned(e.type));
        w.i8(e.actor);
        w.i8(e.target);
        w.u8(e.detail);
        w.i16(e.value);
        w.vec(e.a);
        w.vec(e.b);
    }
    return std::move(w.bytes);
}
std::optional<std::vector<GameEvent>> decodeEvents(Reader &r)
{
    r.u32();
    unsigned count = r.u8();
    std::vector<GameEvent> out(count);
    for (auto &e : out)
    {
        unsigned type = r.u8();
        e.type = EventType(type);
        e.actor = int8_t(r.i8());
        e.target = int8_t(r.i8());
        e.detail = uint8_t(r.u8());
        e.value = int16_t(r.i16());
        e.a = r.vec(5000);
        e.b = r.vec(5000);
        if (type > unsigned(EventType::Round) || e.actor >= kMaxPlayers || e.target >= kMaxPlayers)
        {
            return std::nullopt;
        }
    }
    if (!r.done())
    {
        return std::nullopt;
    }
    return out;
}
} // namespace lb::net
