#include "net/protocol.hpp"

namespace lb::net
{
bool validName(std::string_view s)
{
    return !s.empty() && s.size() <= 16 &&
           s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") ==
               std::string_view::npos;
}

namespace
{
// Two bits for each breakable piece, in words of eight pieces. A word that is
// still whole only costs one bit.
void writePieces(Writer &w, const std::vector<uint8_t> &panels)
{
    std::vector<uint16_t> words((panels.size() + 7) / 8);
    for (size_t i = 0; i < panels.size(); i++)
    {
        words[i / 8] |= uint16_t((2 - panel::level(panels[i])) << (i % 8 * 2));
    }
    for (size_t i = 0; i < words.size(); i += 8)
    {
        unsigned mask = 0;
        for (size_t k = i; k < std::min(i + 8, words.size()); k++)
        {
            mask |= unsigned(words[k] != 0) << (k - i);
        }
        w.u8(mask);
        for (size_t k = i; k < std::min(i + 8, words.size()); k++)
        {
            if (words[k])
            {
                w.u16(words[k]);
            }
        }
    }
}
// The machines that have gone down with their floor, to the centimetre.
void writeSunk(Writer &w, const std::vector<float> &sunk)
{
    w.u8(unsigned(sunk.size()));
    for (float s : sunk)
    {
        w.u16(unsigned(std::clamp(s * 100.f, 0.f, 65535.f)));
    }
}
bool readSunk(Reader &r, const MapData &map, std::vector<float> &sunk)
{
    if (r.u8() != unsigned(map.loose.size() & 255))
    {
        return false;
    }
    sunk.resize(map.loose.size());
    for (float &s : sunk)
    {
        s = float(r.u16()) / 100.f;
    }
    return true;
}
bool readPieces(Reader &r, std::vector<uint8_t> &panels)
{
    constexpr uint8_t values[] = {panel::integrity, panel::integrity / 2, 0};
    for (size_t i = 0; i < panels.size(); i += 64)
    {
        unsigned mask = r.u8();
        for (size_t k = 0; k < 8 && i + k * 8 < panels.size(); k++)
        {
            unsigned word = mask >> k & 1 ? r.u16() : 0;
            for (size_t p = 0; p < 8 && i + k * 8 + p < panels.size(); p++)
            {
                unsigned level = word >> (p * 2) & 3;
                if (level > 2)
                {
                    return false;
                }
                panels[i + k * 8 + p] = values[level];
            }
        }
    }
    return r.ok();
}
unsigned tenths(float seconds)
{
    return unsigned(std::clamp(std::ceil(seconds * 10), 0.f, 255.f));
}

void writeKit(Writer &w, const Fighter &f)
{
    w.u8(f.squad);
    w.u8(unsigned(f.task));
    w.u16(f.taskTicks);
    w.i8(f.patient);
    w.u8(f.box);
    w.u8(unsigned(f.build) | unsigned(f.wanted) << 2 | unsigned(f.motor.dashTime > 0) << 4 |
         unsigned(f.motor.zipBack) << 5 | unsigned(f.arm & 1) << 6);
    w.f32(f.energy);
    w.u8(tenths(f.gadget));
    w.u8(tenths(f.grenade));
    w.u8(tenths(f.scanner));
    w.u8(tenths(f.cloak));
    w.u8(tenths(f.quiet));
    w.i8(f.beam);
    w.i8(f.holding);
    w.i8(f.motor.zip);
    if (f.motor.dashTime > 0)
    {
        w.f32(f.motor.dashTime);
        w.f32(f.motor.dash.x);
        w.f32(f.motor.dash.z);
        w.f32(f.motor.dash.y);
    }
}
bool readKit(Reader &r, const MapData &map, Fighter &f)
{
    f.squad = uint8_t(r.u8());
    unsigned task = r.u8();
    f.task = Task(task);
    f.taskTicks = uint16_t(r.u16());
    f.patient = int8_t(r.i8());
    f.box = uint8_t(r.u8());
    unsigned packed = r.u8(), build = packed & 3, wanted = packed >> 2 & 3;
    f.energy = r.f32(1.01f);
    f.gadget = float(r.u8()) / 10;
    f.grenade = float(r.u8()) / 10;
    f.scanner = float(r.u8()) / 10;
    f.cloak = float(r.u8()) / 10;
    f.quiet = float(r.u8()) / 10;
    f.beam = int8_t(r.i8());
    f.holding = int8_t(r.i8());
    f.motor.zip = int8_t(r.i8());
    f.motor.zipBack = packed & 32;
    if (packed & 16)
    {
        f.motor.dashTime = r.f32(5);
        f.motor.dash.x = r.f32(100);
        f.motor.dash.z = r.f32(100);
        f.motor.dash.y = r.f32(100);
    }
    const int slots = capacity(GameMode::Heist, map.arena);
    if (f.squad >= squadCount(map.arena) || task > unsigned(Task::Revive) || f.patient < -1 || f.patient >= slots || f.box >= heist::loots ||
        build >= unsigned(kBuildCount) || wanted >= unsigned(kBuildCount) || f.beam < -1 || f.beam >= slots ||
        f.holding < -1 || f.holding >= Fighter::kBarrel + int(map.barrels.size()) ||
        (f.holding >= slots && f.holding < Fighter::kBarrel) || f.motor.zip < -1 ||
        f.motor.zip >= int(map.transits.size()) ||
        (f.motor.zip >= 0 && map.transits[size_t(f.motor.zip)].kind != TransitKind::Zip))
    {
        return false;
    }
    f.build = Build(build);
    f.wanted = Build(wanted);
    f.arm = uint8_t(packed >> 6 & 1);
    f.vitality = spec(f.build).health;
    f.motor.pace = spec(f.build).pace;
    f.arsenal.endless = true;
    return true;
}

void writeDevices(Writer &w, const WorldState &s)
{
    w.u8(unsigned(s.devices.size()));
    for (const auto &d : s.devices)
    {
        w.u8(unsigned(d.kind) | unsigned(d.squad) << 4);
        w.i8(d.owner);
        w.i16(d.health);
        w.f32(d.left);
        w.vec(d.position);
    }
    // Only the canisters that are not waiting in their usual place.
    std::vector<uint8_t> moved;
    for (size_t i = 0; i < s.canisters.size(); i++)
    {
        const auto &b = s.canisters[i];
        if (b.status != CanisterStatus::Resting || b.timer != 0)
        {
            moved.push_back(uint8_t(i));
        }
    }
    w.u8(unsigned(moved.size()));
    for (size_t i : moved)
    {
        w.u8(unsigned(i));
        w.u8(unsigned(s.canisters[i].status));
        w.vec(s.canisters[i].position);
    }
}
bool readDevices(Reader &r, const MapData &map, WorldState &s)
{
    unsigned count = r.u8();
    if (count > 32)
    {
        return false;
    }
    for (unsigned i = 0; i < count; i++)
    {
        Device d;
        unsigned kind = r.u8();
        d.squad = uint8_t(kind >> 4);
        kind &= 15;
        d.kind = DeviceKind(kind);
        d.owner = int8_t(r.i8());
        d.health = int16_t(r.i16());
        d.left = r.f32(100);
        d.position = r.vec(5000);
        if (kind > unsigned(DeviceKind::Dome) || d.squad >= s.match.heist.squads || d.owner < -1 || d.owner >= capacity(GameMode::Heist, map.arena))
        {
            return false;
        }
        s.devices.push_back(d);
    }
    s.canisters.resize(map.barrels.size());
    for (size_t i = 0; i < s.canisters.size(); i++)
    {
        s.canisters[i].position = map.barrels[i].position + Vec3{0, canister::height / 2, 0};
    }
    for (unsigned moved = r.u8(); moved > 0; moved--)
    {
        const size_t i = r.u8();
        const unsigned status = r.u8();
        const Vec3 position = r.vec(5000);
        if (i >= s.canisters.size() || status > unsigned(CanisterStatus::Gone))
        {
            return false;
        }
        s.canisters[i].status = CanisterStatus(status);
        s.canisters[i].position = position;
    }
    return true;
}
} // namespace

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
        // Keep the original three squad codes. Only four squads need the
        // fourth one, using the spare high bit of the last action byte.
        const unsigned team = unsigned(c.squad + 1);
        w.u8(unsigned(c.jump) | unsigned(c.fire) << 1 | unsigned(c.reload) << 2 | unsigned(c.aim) << 3 |
             unsigned(c.portalTurn) << 4 | unsigned(c.use) << 5 | (team & 3) << 6);
        w.u8(unsigned(c.ability) | unsigned(c.gadget) << 1 | unsigned(c.grenade) << 2 | unsigned(c.grab) << 3 |
             unsigned(c.build + 1) << 4 | unsigned(c.sprint) << 6 | unsigned(c.scan) << 7);
        w.u8(unsigned(c.gear) | unsigned(c.ping) << 3 | unsigned(c.zip) << 4 | unsigned(c.arm + 1) << 5 |
             (team & 4) << 5);
        w.u32(c.seen);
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
        unsigned kit = r.u8();
        c.ability = kit & 1;
        c.gadget = kit & 2;
        c.grenade = kit & 4;
        c.grab = kit & 8;
        c.build = int8_t(int((kit >> 4)&3) - 1);
        c.sprint = kit & 64;
        c.scan = kit & 128;
        unsigned action = r.u8();
        c.squad = int8_t(int((flags >> 6) | ((action & 128) >> 5)) - 1);
        c.gear = Gear(action & 7);
        c.ping = action & 8;
        c.zip = action & 16;
        c.arm = int8_t(int(action >> 5 & 3) - 1);
        c.seen = r.u32();
        if(c.gear > Gear::Scanner || c.squad >= heist::maxSquads || c.arm > 1)
        {
            return std::nullopt;
        }
        if (c.build >= kBuildCount || std::abs(c.forward) > 1 || std::abs(c.strafe) > 1 || c.select < -1 || c.select >= kWeaponCount)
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
        for (const auto &l : h.loot)
        {
            w.u8(unsigned(l.status));
            w.i8(l.carrier);
            w.i8(l.owner);
            w.u8(l.vault);
            w.u8(l.station[0]);
            w.u8(l.station[1]);
            w.u8(l.used);
            w.u16(l.timer);
            w.vec(l.position);
        }
        for (int i = 0; i < h.squads; ++i)
        {
            w.u32(uint32_t(h.cash[size_t(i)]));
        }
        w.u16(unsigned(h.clock));
        w.u8(unsigned(h.show));
        w.u16(h.showTimer);
        w.u8(h.opened);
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
             unsigned(f.aiming) << 3 | unsigned(f.portalTurn) << 4 | unsigned(f.motor.canRedirect) << 5 |
             unsigned(f.abilityHeld) << 6 | unsigned(f.loaded) << 7);
        w.u8(f.skin);
        w.u8(unsigned(f.gear) | unsigned(f.motor.sprinting) << 3);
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
        w.u8(a.owned);
        for (int k = 0; k < kWeaponCount; k++)
        {
            if (a.has(Weapon(k)))
            {
                w.u8(unsigned(a.clip[size_t(k)]));
                w.u16(unsigned(a.reserve[size_t(k)]));
            }
        }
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
            writeKit(w, f);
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
        w.u8(unsigned(p.kind));
    }
    if (s.match.mode == GameMode::Heist)
    {
        writeDevices(w, s); // and no weapon pads
        writePieces(w, s.panels);
        writeSunk(w, s.sunk);
        return std::move(w.bytes);
    }
    w.u8(unsigned(s.pickups.size()));
    for (const auto &p : s.pickups)
    {
        w.f32(p.respawn);
    }
    writePieces(w, s.panels);
    writeSunk(w, s.sunk);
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
    if (map.arena == Arena::Alameda && s.match.mode != GameMode::Heist)
    {
        return false;
    }
    const int slots = capacity(s.match.mode, map.arena);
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
        h.squads = squadCount(map.arena);
        for (auto &l : h.loot)
        {
            unsigned status = r.u8();
            l.status = LootStatus(status);
            l.carrier = int8_t(r.i8());
            l.owner = int8_t(r.i8());
            l.vault = uint8_t(r.u8());
            l.station[0] = uint8_t(r.u8());
            l.station[1] = uint8_t(r.u8());
            l.used = uint8_t(r.u8());
            l.timer = uint16_t(r.u16());
            l.position = r.vec(5000);
            if (status > unsigned(LootStatus::Transfer) || l.carrier < -1 || l.carrier >= slots ||
                (l.status == LootStatus::Carried) != (l.carrier >= 0) || l.owner < -1 || l.owner >= h.squads ||
                (l.status == LootStatus::Transfer) != (l.owner >= 0) || l.vault >= map.vaults.size() ||
                std::max(l.station[0], l.station[1]) >= map.stations.size() || l.used > 1)
            {
                return false;
            }
        }
        for (int i = 0; i < h.squads; ++i)
        {
            auto &cash = h.cash[size_t(i)];
            cash = int32_t(r.u32());
            if (cash < 0 || cash > s.match.goal())
            {
                return false;
            }
        }
        h.clock = int(r.u16());
        unsigned show = r.u8();
        h.show = Show(show);
        h.showTimer = uint16_t(r.u16());
        h.opened = uint8_t(r.u8());
        if (show >= unsigned(Show::Count) || (h.loot[0].carrier >= 0 && h.loot[0].carrier == h.loot[1].carrier))
        {
            return false;
        }
    }
    s.match.winner = r.i8();
    s.match.round = r.u32();
    if (phase > unsigned(Phase::Intermission) || s.match.winner >= slots)
    {
        return false;
    }
    unsigned active = r.u16();
    auto missing = [&](int slot) { return slot >= 0 && !(active & (1u << slot)); };
    if (missing(c.carrier) || missing(h.loot[0].carrier) || missing(h.loot[1].carrier) || active >> slots)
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
        f.abilityHeld = flags & 64;
        f.loaded = flags & 128;
        f.skin = uint8_t(r.u8());
        unsigned action = r.u8();
        f.gear = Gear(action & 7);
        f.motor.sprinting = action & 8;
        if(f.gear>Gear::Scanner || (action&0xf0) || (s.match.mode!=GameMode::Heist && f.gear!=Gear::Weapon))
        {
            return false;
        }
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
        a.owned = uint8_t(r.u8());
        for (int k = 0; k < kWeaponCount; k++)
        {
            if (a.has(Weapon(k)))
            {
                a.clip[size_t(k)] = int16_t(r.u8());
                a.reserve[size_t(k)] = int16_t(r.u16());
            }
        }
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
            if (!readKit(r, map, f))
            {
                return false;
            }
        }
        f.lastCommand = r.u32();
        if (!validName(f.name) || f.health < 0 || f.health > f.vitality || current >= kWeaponCount)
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
        unsigned kind = r.u8();
        p.kind = Shell(kind);
        if (kind > unsigned(Shell::Dome))
        {
            return false;
        }
        s.projectiles.push_back(p);
    }
    s.panels.resize(map.panels.size());
    if (s.match.mode == GameMode::Heist)
    {
        s.pickups.resize(map.pickups.size());
        if (!readDevices(r, map, s) || !readPieces(r, s.panels) || !readSunk(r, map, s.sunk) || !r.done())
        {
            return false;
        }
        out = std::move(s);
        return true;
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
    if (!readPieces(r, s.panels) || !readSunk(r, map, s.sunk) || !r.done())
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

std::vector<uint8_t> encodeRuins(Message type, std::span<const uint8_t> bytes)
{
    Writer w;
    w.u8(unsigned(type));
    w.bytes.insert(w.bytes.end(), bytes.begin(), bytes.end());
    return std::move(w.bytes);
}
} // namespace lb::net
