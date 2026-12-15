// Rules of Atraco: the route of the loot from a vault to a station, what each
// pilot does with the use key, and the three squads.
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

void World::hitPanel(int index, int amount)
{
    auto &left = state_.panels[size_t(index)];
    if (!left)
    {
        return;
    }
    left = uint8_t(std::max(0, int(left) - amount));
    if (!left)
    {
        physics_->setPanels(state_.panels);
        const auto &wall = map_->props[size_t(map_->panels[size_t(index)])];
        emit({EventType::Panel, -1, -1, 0, int16_t(index), wall.colliderCenter, wall.basis.column(2)});
    }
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
    std::array<int, heist::squads> humans{}, total{};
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
    for (int s = 1; s < heist::squads; s++)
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
                f.squad = uint8_t(std::min_element(total.begin(), total.end()) - total.begin());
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
    if (!f.active || squad >= heist::squads || f.squad == squad)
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
    if (cash < m.goal() || m.phase != Phase::Playing)
    {
        return;
    }
    // The round goes to the squad; its best pilot gives it a face.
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

// ------------------------------------------------------------------ loot --
void World::resetHeist(bool newRound)
{
    auto &h = state_.match.heist;
    HeistState next;
    if (!newRound)
    {
        next.cash = h.cash;
    }
    // Never the same vault twice in a row, nor a station next to it.
    const int vaults = int(map_->vaults.size()), stations = int(map_->stations.size());
    next.vault = uint8_t((int(h.vault) + 1 + random_.below(vaults - 1)) % vaults);
    next.position = map_->vaults[next.vault].stand;
    std::vector<std::pair<float, int>> order;
    for (int i = 0; i < stations; i++)
    {
        float d = distance(map_->stations[size_t(i)].position, next.position);
        order.push_back({(d < 26 ? 1000.f : 0.f) + random_.range(0, 100), i});
    }
    std::sort(order.begin(), order.end());
    next.station = {uint8_t(order[0].second), uint8_t(order[1].second)};
    next.timer = uint16_t(newRound ? kTickRate : heist::breakTicks);
    h = next;
    lastHolder_ = -1;
    holderDelay_ = 0;
}

void World::takeLoot(int slot)
{
    auto &h = state_.match.heist;
    h.status = LootStatus::Carried;
    h.carrier = int8_t(slot);
    h.velocity = {};
    h.timer = 0;
    lastHolder_ = slot;
    throwArmed_ = false;
    auto &f = state_.fighters[size_t(slot)];
    f.protection = 0;
    f.aiming = false;
    announce(HeistEvent::Taken, slot, f.squad, h.position);
}

void World::releaseLoot(Vec3 velocity, HeistEvent why)
{
    auto &h = state_.match.heist;
    const int owner = h.carrier;
    const auto &f = state_.fighters[size_t(owner)];
    h.carrier = -1;
    h.status = LootStatus::Loose;
    h.timer = heist::looseTicks;
    h.velocity = velocity;
    // Start from the chest, or from the last free point before a wall.
    Vec3 chest = f.chest(), out = chest + forwardFrom(f.yaw) * 1.1f;
    auto wall = physics_->sweepSphere(chest, out, lootRadius);
    h.position = wall.hit ? lerp(chest, wall.point, .8f) : out;
    holderDelay_ = heist::catchDelay;
    announce(why, owner, f.squad, h.position);
}

void World::deposit(int station, int squad)
{
    auto &h = state_.match.heist;
    const int actor = h.carrier >= 0 ? h.carrier : lastHolder_;
    h.status = LootStatus::Transfer;
    h.carrier = -1;
    h.owner = int8_t(squad);
    h.used = uint8_t(station);
    h.timer = heist::transferTicks;
    h.velocity = {};
    h.position = map_->stations[h.station[size_t(station)]].position;
    announce(HeistEvent::Deposited, actor, squad, h.position);
}

// A heavy box: it bounces a little and comes to rest.
void World::moveLoot()
{
    auto &h = state_.match.heist;
    h.velocity.y = std::max(h.velocity.y - 30.f * kTickDt, -50.f);
    Vec3 step = h.velocity * kTickDt;
    for (int i = 0; i < 3 && step.lengthSq() > 1e-8f; i++)
    {
        auto hit = physics_->sweepSphere(h.position, h.position + step, lootRadius);
        if (!hit.hit)
        {
            h.position += step;
            break;
        }
        float rest = 1 - std::clamp(hit.distance / std::max(step.length(), 1e-5f), 0.f, 1.f);
        h.position = hit.point + hit.normal * .01f;
        float into = h.velocity.dot(hit.normal);
        if (into < 0)
        {
            h.velocity -= hit.normal * (into * (into < -5 ? 1.35f : 1.f));
            float grip = hit.normal.y > .6f ? .82f : .9f;
            h.velocity.x *= grip;
            h.velocity.z *= grip;
        }
        step = h.velocity * (kTickDt * rest);
    }
}

// --------------------------------------------------------------- use key --
void World::updateTask(int slot, const Command &c)
{
    auto &m = state_.match;
    auto &h = m.heist;
    auto &f = state_.fighters[size_t(slot)];
    Task task = Task::None;
    int patient = -1;
    auto near = [&](Vec3 at, float reach) {
        Vec3 d = at - f.motor.position;
        return std::abs(d.y) < 3.2f && d.flat().length() < reach;
    };
    if (f.alive() && c.use && !c.fire && !m.hauling(slot))
    {
        float closest = heist::reviveReach;
        for (int i = 0; i < kMaxPlayers; i++)
        {
            const auto &o = state_.fighters[size_t(i)];
            float d = (o.motor.position - f.motor.position).flat().length();
            if (o.active && !o.alive() && o.respawn > 0 && state_.allied(slot, i) && d < closest &&
                near(o.motor.position, heist::reviveReach))
            {
                closest = d;
                patient = i;
                task = Task::Revive;
            }
        }
        if (task == Task::None && h.status == LootStatus::Locked && near(map_->vaults[h.vault].position, heist::reach))
        {
            task = Task::Vault;
        }
        if (task == Task::None && h.status == LootStatus::Transfer && h.owner != f.squad &&
            near(h.position, heist::reach))
        {
            task = Task::Station;
        }
    }
    if (task != f.task || patient != f.patient)
    {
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
    auto &h = state_.match.heist;
    auto &f = state_.fighters[size_t(slot)];
    switch (task)
    {
    case Task::Vault:
        h.status = LootStatus::Loose;
        h.timer = heist::looseTicks;
        h.position = map_->vaults[h.vault].stand + Vec3{0, 1.6f, 0};
        h.velocity = {0, 5, 0};
        lastHolder_ = -1;
        announce(HeistEvent::Opened, slot, f.squad, h.position);
        break;
    case Task::Station:
        h.owner = int8_t(f.squad);
        announce(HeistEvent::Stolen, slot, f.squad, h.position);
        break;
    case Task::Revive: {
        auto &o = state_.fighters[size_t(patient)];
        o.health = heist::reviveHealth;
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
    v.patient = -1;
    if (m.hauling(victim))
    {
        releaseLoot(Vec3{0, 6, 0} + forwardFrom(v.yaw) * 2.f, HeistEvent::Dropped);
    }
    // The squad needs to reach the place, so it goes to the floor below.
    auto ground = physics_->raycast(v.motor.position + Vec3{0, .5f, 0}, v.motor.position - Vec3{0, 60, 0});
    if (ground.hit)
    {
        v.motor.position.y = ground.point.y + .02f;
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
    holderDelay_ = std::max(0, holderDelay_ - 1);
    auto stationAt = [&](Vec3 at, float reach) {
        for (int i = 0; i < 2; i++)
        {
            Vec3 d = map_->stations[h.station[size_t(i)]].position - at;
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
            announce(HeistEvent::Vault, -1, h.vault, map_->vaults[h.vault].position);
        }
        break;
    case LootStatus::Locked:
        break;
    case LootStatus::Carried: {
        const auto &f = state_.fighters[size_t(h.carrier)];
        h.position = f.motor.position + Vec3{0, 1.7f, 0};
        if (int s = stationAt(f.motor.position, heist::reach); s >= 0)
        {
            deposit(s, f.squad);
        }
        break;
    }
    case LootStatus::Loose: {
        moveLoot();
        if (h.position.y < physics_->killHeight() || --h.timer == 0)
        {
            resetHeist(false);
            h.timer = 2 * kTickRate;
            break;
        }
        if (int s = stationAt(h.position - Vec3{0, 1, 0}, 2.9f); s >= 0 && lastHolder_ >= 0)
        {
            deposit(s, state_.fighters[size_t(lastHolder_)].squad);
            break;
        }
        int taker = -1;
        float nearest = heist::lootReach;
        for (int i = 0; i < kMaxPlayers; i++)
        {
            const auto &f = state_.fighters[size_t(i)];
            Vec3 d = h.position - f.motor.position;
            if (f.alive() && d.y > -1.f && d.y < 4.5f && d.flat().length() < nearest &&
                (i != lastHolder_ || !holderDelay_))
            {
                nearest = d.flat().length();
                taker = i;
            }
        }
        if (taker >= 0)
        {
            takeLoot(taker);
        }
        break;
    }
    case LootStatus::Transfer:
        if (--h.timer == 0)
        {
            const int squad = h.owner;
            announce(HeistEvent::Paid, -1, squad, h.position);
            resetHeist(false);
            pay(squad, heist::lootValue);
        }
        break;
    }
}
} // namespace lb
