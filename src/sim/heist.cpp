// Rules of Atraco: the route of the loot from a vault to a station, what each
// pilot does with the use key, and the squads.
#include "sim/world.hpp"
#include <algorithm>

namespace lb
{
namespace
{
constexpr float lootRadius = .45f;
}

void World::announce(HeistEvent e, int actor, int value, Vec3 at, int target)
{
    emit({EventType::Heist, int8_t(actor), int8_t(target), uint8_t(e), int16_t(value), at, {}});
}


// ---------------------------------------------------------------- squads --
// Friends end up together: a human joins the squad with more humans as long
// as there is room, and the bots fill the rest evenly.
int World::chooseSquad(bool bot)
{
    if (rules_.mode != GameMode::Heist)
    {
        return 0;
    }
    const int squads = state_.match.heist.squads;
    std::array<int, heist::maxSquads> humans{}, total{};
    for (const auto &f : state_.fighters)
    {
        if (f.active)
        {
            total[f.squad]++;
            humans[f.squad] += !f.bot;
        }
    }
    int best = 0;
    auto value = [&](int s) {
        return bot ? -total[size_t(s)] : humans[size_t(s)] >= heist::squadSize ? -1 : humans[size_t(s)];
    };
    for (int s = 1; s < squads; s++)
    {
        if (value(s) > value(best))
        {
            best = s;
        }
    }
    if (!bot && total[size_t(best)] >= heist::squadSize)
    {
        // A bot of that squad makes room and moves to the emptiest one.
        for (auto &f : state_.fighters)
        {
            if (f.active && f.bot && f.squad == best)
            {
                f.squad = uint8_t(std::min_element(total.begin(), total.begin() + squads) - total.begin());
                f.skin = heist::skins[f.squad];
                break;
            }
        }
    }
    return best;
}

void World::changeSquad(int slot, int squad)
{
    auto &f = state_.fighters[size_t(slot)];
    if (!f.active || squad < 0 || squad >= state_.match.heist.squads || f.squad == squad)
    {
        return;
    }
    const int old = f.squad;
    int swap = -1;
    if (state_.members(squad) >= heist::squadSize)
    {
        for (int i = 0; i < kMaxPlayers; i++)
        {
            const auto &o = state_.fighters[size_t(i)];
            if (o.active && o.bot && o.squad == squad)
            {
                swap = i;
            }
        }
        if (swap < 0)
        {
            return; // full of people
        }
    }
    for (auto [who, to] : {std::pair{slot, squad}, std::pair{swap, old}})
    {
        if (who >= 0)
        {
            auto &o = state_.fighters[size_t(who)];
            o.squad = uint8_t(to);
            o.skin = heist::skins[size_t(to)];
            o.health = 0; // does not block its own new place
        }
    }
    spawn(slot);
    if (swap >= 0)
    {
        spawn(swap);
    }
}

void World::pay(int squad, int amount)
{
    auto &m = state_.match;
    auto &cash = m.heist.cash[size_t(squad)];
    cash = std::clamp(cash + amount, 0, m.goal());
    if (cash >= m.goal() && m.phase == Phase::Playing)
    {
        crown(squad);
    }
}

// The round goes to the squad; its best pilot gives it a face.
void World::crown(int squad)
{
    auto &m = state_.match;
    int best = -1;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &f = state_.fighters[size_t(i)];
        if (f.active && f.squad == squad && (best < 0 || m.ahead(f, state_.fighters[size_t(best)])))
        {
            best = i;
        }
    }
    if (best >= 0)
    {
        finishRound(best);
    }
}

// ------------------------------------------------------------------ show --
// From the second vault on, the producers change something for everybody.
void World::startShow()
{
    auto &h = state_.match.heist;
    if (h.opened <= heist::loots || h.show != Show::None)
    {
        return;
    }
    const int kinds = int(Show::Count) - 1;
    h.show = Show((int(h.show) + random_.below(kinds - 1)) % kinds + 1);
    h.showTimer = heist::showTicks;
    announce(HeistEvent::Show, -1, int(h.show), {});
}

void World::updateShow()
{
    auto &h = state_.match.heist;
    // The prize lasts until somebody takes it.
    if (h.show == Show::None || h.show == Show::Jackpot)
    {
        return;
    }
    if (h.showTimer == 0 || --h.showTimer == 0)
    {
        h.show = Show::None;
        return;
    }
    if (h.show == Show::Meteors && h.showTimer % 34 == 0)
    {
        float a = random_.range(0, 2 * kPi), r = std::sqrt(random_.unit()) * 100;
        Vec3 target{std::cos(a) * r, 0, std::sin(a) * r};
        Projectile p;
        p.id = state_.nextProjectile++;
        state_.nextProjectile += !state_.nextProjectile;
        p.kind = Shell::Meteor;
        p.position = target + Vec3{random_.range(-35, 35), 90, random_.range(-35, 35)};
        p.velocity = (target - p.position).normalized() * 46;
        p.age = -2; // it comes from far away
        state_.projectiles.push_back(p);
    }
}

// ------------------------------------------------------------------ loot --
void World::resetHeist()
{
    state_.match.heist = {};
    state_.match.heist.squads = squadCount(map_->arena);
    for (int box = 0; box < heist::loots; box++)
    {
        resetLoot(box, kTickRate);
    }
}

// Another vault for this loot, and two stations that are not next to it.
void World::resetLoot(int box, int wait)
{
    auto &h = state_.match.heist;
    auto &l = h.loot[size_t(box)];
    // Far from the other one, so that the squads have to choose.
    auto rank = [&](const std::vector<Machine> &machines, Vec3 from, float close, auto taken) {
        std::vector<std::pair<float, int>> order;
        for (int i = 0; i < int(machines.size()); i++)
        {
            float d = distance(machines[size_t(i)].position, from);
            order.push_back({(taken(i) ? 5000.f : 0.f) + (d < close ? 1000.f : 0.f) + random_.range(0, 100), i});
        }
        std::sort(order.begin(), order.end());
        return order;
    };
    const auto &other = h.loot[size_t((box + 1) % heist::loots)];
    const int old = l.vault;
    const bool opening = other.position.lengthSq() < .01f;
    const auto vaults = rank(map_->vaults, opening ? Vec3{0, 300, 0} : other.position, 70,
                             [&](int i) { return i == old || (!opening && i == other.vault); });
    l = {};
    l.vault = uint8_t(vaults[0].second);
    l.position = map_->placed(map_->vaults[l.vault], state_.panels, state_.sunk).stand;
    const auto stations = rank(map_->stations, l.position, 45, [&](int i) {
        return !opening && (i == other.station[0] || i == other.station[1]);
    });
    l.station = {uint8_t(stations[0].second), uint8_t(stations[1].second)};
    l.timer = uint16_t(wait);
    lastHolder_[size_t(box)] = -1;
    holderDelay_[size_t(box)] = 0;
}

void World::takeLoot(int box, int slot)
{
    auto &h = state_.match.heist.loot[size_t(box)];
    h.status = LootStatus::Carried;
    h.carrier = int8_t(slot);
    h.velocity = {};
    h.timer = 0;
    lastHolder_[size_t(box)] = slot;
    throwArmed_[size_t(slot)] = false;
    auto &f = state_.fighters[size_t(slot)];
    f.protection = f.cloak = 0;
    f.loaded = true;
    f.gear = Gear::Weapon;
    f.beam = -1;
    f.motor.dashTime = 0;
    f.aiming = false;
    announce(HeistEvent::Taken, slot, f.squad, h.position, box);
}

void World::releaseLoot(int box, Vec3 velocity, HeistEvent why)
{
    auto &h = state_.match.heist.loot[size_t(box)];
    const int owner = h.carrier;
    auto &f = state_.fighters[size_t(owner)];
    f.loaded = false;
    h.carrier = -1;
    h.status = LootStatus::Loose;
    h.timer = heist::looseTicks;
    h.velocity = velocity;
    // Start from the chest, or from the last free point before a wall.
    Vec3 chest = f.chest(), out = chest + forwardFrom(f.yaw) * 1.1f;
    auto wall = physics_->sweepSphere(chest, out, lootRadius);
    h.position = wall.hit ? lerp(chest, wall.point, .8f) : out;
    holderDelay_[size_t(box)] = heist::catchDelay;
    announce(why, owner, f.squad, h.position, box);
}

void World::deposit(int box, int station, int squad)
{
    auto &h = state_.match.heist.loot[size_t(box)];
    const int actor = h.carrier >= 0 ? h.carrier : lastHolder_[size_t(box)];
    if(h.carrier>=0) state_.fighters[size_t(h.carrier)].loaded=false;
    h.status = LootStatus::Transfer;
    h.carrier = -1;
    h.owner = int8_t(squad);
    h.used = uint8_t(station);
    h.timer = heist::transferTicks;
    h.velocity = {};
    h.position = state_.station(*map_, box, station).position;
    announce(HeistEvent::Deposited, actor, squad, h.position, box);
}

// --------------------------------------------------------------- use key --
Interaction WorldState::interaction(const MapData &map,int slot) const
{
    const auto &f=fighters[size_t(slot)];
    if(match.mode!=GameMode::Heist || !f.alive() || match.hauling(slot) || f.holding>=0 || f.motor.dashTime>0 || f.motor.zip>=0)
        return {};
    auto near=[&](Vec3 at,float reach) {
        Vec3 d=at-f.motor.position;
        return std::abs(d.y)<3.2f && d.flat().lengthSq()<reach*reach;
    };
    float closest=heist::reviveReach;
    Interaction focus;
    for(int i=0;i<kMaxPlayers;++i)
    {
        const auto &o=fighters[size_t(i)];
        if(o.active && !o.alive() && o.respawn>0 && allied(slot,i) && near(o.motor.position,closest) &&
           std::none_of(fighters.begin(),fighters.end(),[i](const Fighter &p){return p.holding==i;}))
        {
            closest=(o.motor.position-f.motor.position).flat().length();
            focus={Task::Revive,i};
        }
    }
    if(focus.task!=Task::None) return focus;
    for(int i=0;i<heist::loots;++i)
    {
        const auto &l=match.heist.loot[size_t(i)];
        if(l.status==LootStatus::Locked && near(vault(map,i).position,heist::reach))
            return {Task::Vault,-1,i};
        if(l.status==LootStatus::Transfer && l.owner!=f.squad && near(l.position,heist::reach))
            return {Task::Station,-1,i};
    }
    return {};
}

void World::updateTask(int slot, const Command &c)
{
    auto &f = state_.fighters[size_t(slot)];
    const auto [task,patient,box] = c.use && !c.fire && !c.grab ? state_.interaction(*map_,slot) : Interaction{};
    if (task != Task::None)
    {
        f.cloak = 0;
    }
    if (patient >= 0)
    {
        // Nobody disappears from the hands of whoever is helping them.
        auto &o = state_.fighters[size_t(patient)];
        o.respawn = std::max(o.respawn, .2f);
    }
    if (task != f.task || patient != f.patient || box!=f.box)
    {
        f.box=uint8_t(box);
        f.task = task;
        f.patient = int8_t(patient);
        f.taskTicks = 0;
    }
    if (task != Task::None && ++f.taskTicks >= taskDuration(task))
    {
        f.task = Task::None;
        f.patient = -1;
        f.taskTicks = 0;
        finishTask(slot, task, patient);
    }
}

void World::finishTask(int slot, Task task, int patient)
{
    auto &f = state_.fighters[size_t(slot)];
    auto &h = state_.match.heist.loot[f.box];
    switch (task)
    {
    case Task::Vault:
        h.status = LootStatus::Loose;
        h.timer = heist::looseTicks;
        h.position = state_.vault(*map_, f.box).stand + Vec3{0, 1.6f, 0};
        h.velocity = {0, 5, 0};
        lastHolder_[f.box] = -1;
        announce(HeistEvent::Opened, slot, f.squad, h.position, f.box);
        break;
    case Task::Station:
        h.owner = int8_t(f.squad);
        announce(HeistEvent::Stolen, slot, f.squad, h.position, f.box);
        break;
    case Task::Revive: {
        auto &o = state_.fighters[size_t(patient)];
        // A figure may lie where a whole pilot does not fit.
        for (float up : {.1f, .6f, 1.2f})
        {
            Vec3 feet = o.motor.position + Vec3{0, up, 0};
            if (physics_->capsuleClear(feet, feet + Vec3{0, .05f, 0}))
            {
                o.motor.position = feet;
                break;
            }
        }
        o.health = int16_t(float(o.vitality) * heist::reviveHealth);
        o.quiet = 0;
        o.respawn = 0;
        o.protection = 1.f;
        o.motor.velocity = {};
        o.motor.grounded = false;
        o.lastAttacker = -1;
        announce(HeistEvent::Revived, slot, f.squad, o.motor.position, patient);
        break;
    }
    case Task::None:
        break;
    }
}

void World::heistKill(int attacker, int victim)
{
    auto &m = state_.match;
    auto &v = state_.fighters[size_t(victim)];
    v.respawn = heist::respawn;
    v.task = Task::None;
    v.taskTicks = 0;
    v.patient = v.beam = -1;
    v.cloak = 0;
    v.gear = Gear::Weapon;
    v.motor.dashTime = 0;
    v.motor.zip = -1;
    if (v.holding >= 0)
    {
        toss(victim, 0);
    }
    if (m.hauling(victim))
    {
        releaseLoot(m.heist.carriedBy(victim), Vec3{0, 6, 0} + forwardFrom(v.yaw) * 2.f, HeistEvent::Dropped);
    }

    if (attacker >= 0 && attacker != victim)
    {
        pay(state_.fighters[size_t(attacker)].squad, heist::killValue);
    }
    if (m.phase == Phase::Playing && state_.members(v.squad) > 1 && !state_.members(v.squad, true))
    {
        // Nobody is left to revive them: they pay for it and return together.
        m.heist.cash[v.squad] -= m.heist.cash[v.squad] * heist::wipeShare / 100;
        for (auto &f : state_.fighters)
        {
            if (f.active && f.squad == v.squad)
            {
                f.respawn = heist::wipeRespawn;
            }
        }
        announce(HeistEvent::Wiped, attacker, v.squad, v.motor.position);
    }
}

void World::updateHeist(const std::array<Command, kMaxPlayers> &commands)
{
    auto &h = state_.match.heist;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        updateTask(i, commands[size_t(i)]);
    }
    updateFallen();
    updateBarrels();
    updateDevices();
    updateShow();
    if (state_.match.phase != Phase::Playing)
    {
        return;
    }
    if (h.clock > 0 && --h.clock == 0 && (h.transferring() || h.leader() < 0))
    {
        announce(HeistEvent::Overtime, -1, 0, {});
    }
    if (h.clock == 0 && !h.transferring() && h.leader() >= 0)
    {
        crown(h.leader());
        return;
    }
    for (int box = 0; box < heist::loots && state_.match.phase == Phase::Playing; box++)
    {
        updateLoot(box);
    }
}

void World::updateLoot(int box)
{
    auto &round = state_.match.heist;
    auto &h = round.loot[size_t(box)];
    int &lastHolder = lastHolder_[size_t(box)], &delay = holderDelay_[size_t(box)];
    delay = std::max(0, delay - 1);

    auto stationAt = [&](Vec3 at, float reach) {
        for (int i = 0; i < 2; i++)
        {
            Vec3 d = state_.station(*map_, box, i).position - at;
            if (std::abs(d.y) < 3.2f && d.flat().length() < reach)
            {
                return i;
            }
        }
        return -1;
    };
    switch (h.status)
    {
    case LootStatus::Waiting:
        if (--h.timer == 0)
        {
            h.status = LootStatus::Locked;
            round.opened = uint8_t(std::min(200, round.opened + 1));
            h.position = state_.vault(*map_, box).stand;
            h.timer = heist::lockedTicks;
            announce(HeistEvent::Vault, -1, h.vault, h.position, box);
            startShow();
        }
        break;
    case LootStatus::Locked: {
        // Nobody bothers: it moves somewhere else. Work on it stops the clock.
        bool working = false;
        for (const auto &f : state_.fighters)
        {
            working |= f.active && f.alive() && f.task == Task::Vault && f.box == box;
        }
        if (!working && h.timer > 0 && --h.timer == 0)
        {
            resetLoot(box, 4 * kTickRate);
        }
        break;
    }
    case LootStatus::Carried: {
        const auto &f = state_.fighters[size_t(h.carrier)];
        h.position = f.motor.position + Vec3{0, 1.7f, 0};
        if (int s = stationAt(f.motor.position, heist::reach); s >= 0)
        {
            deposit(box, s, f.squad);
        }
        break;
    }
    case LootStatus::Loose: {
        // Light enough to throw far, heavy enough not to bounce about.
        tumble(h.position, h.velocity, lootRadius, .35f, heist::lootGravity);
        // Dropped onto a medium's trampoline it springs back up.
        for (const auto &d : state_.devices)
        {
            const Vec3 off = h.position - d.position;
            if (d.kind == DeviceKind::Pad && h.velocity.y <= 0 && off.y > -.3f && off.y < 1.f &&
                off.flat().length() < kit::padRadius)
            {
                h.velocity = {h.velocity.x * .6f, tuning::padLift * .7f, h.velocity.z * .6f};
                emit({EventType::Kit, -1, -1, uint8_t(KitEvent::Bounce), 0, h.position, {}});
                break;
            }
        }
        if (h.position.y < physics_->killHeight() || --h.timer == 0)
        {
            resetLoot(box, 2 * kTickRate);
            break;
        }
        if (int s = stationAt(h.position - Vec3{0, 1, 0}, heist::dunkReach); s >= 0 && lastHolder >= 0)
        {
            deposit(box, s, state_.fighters[size_t(lastHolder)].squad);
            break;
        }
        int taker = -1;
        float nearest = heist::lootReach;
        for (int i = 0; i < kMaxPlayers; i++)
        {
            const auto &f = state_.fighters[size_t(i)];
            Vec3 d = h.position - f.motor.position;
            // Players take it with E, or catch it in the air (a pass); bots
            // still scoop it up by walking over it.
            const bool flying = h.velocity.lengthSq() > 9;
            if ((f.bot || flying) && f.alive() && f.holding < 0 && !state_.match.hauling(i) && d.y > -1.f && d.y < 4.5f && d.flat().length() < nearest &&
                (i != lastHolder || !delay))
            {
                nearest = d.flat().length();
                taker = i;
            }
        }
        if (taker >= 0)
        {
            takeLoot(box, taker);
        }
        break;
    }
    case LootStatus::Transfer:
        h.position = state_.station(*map_, box, h.used).position;
        if (--h.timer == 0)
        {
            const int squad = h.owner, prize = round.prize();
            announce(HeistEvent::Paid, -1, squad, h.position, box);
            events_.back().b.x = float(prize);
            resetLoot(box, heist::breakTicks);
            if (round.show == Show::Jackpot)
            {
                round.show = Show::None;
            }
            pay(squad, prize);
        }
        break;
    }
}
} // namespace lb
