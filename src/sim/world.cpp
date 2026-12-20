#include "sim/world.hpp"
#include <stdexcept>

namespace lb
{
namespace
{
constexpr float pickupReach = 2.2f;
constexpr float hitRadius = .65f;
} // namespace

// Distance from a ray to a vertical capsule, or a negative value on a miss.
float rayCapsule(Vec3 ro, Vec3 rd, Vec3 base, float height, float r)
{
    Vec3 pa = base + Vec3{0, r, 0}, pb = base + Vec3{0, height - r, 0};
    Vec3 ba = pb - pa, oa = ro - pa;
    float baba = ba.dot(ba), bard = ba.dot(rd), baoa = ba.dot(oa), rdoa = rd.dot(oa), oaoa = oa.dot(oa);
    float a = baba - bard * bard;
    if (a > 1e-6f)
    {
        float b = baba * rdoa - baoa * bard;
        float c = baba * oaoa - baoa * baoa - r * r * baba;
        float h = b * b - a * c;
        if (h < 0)
        {
            return -1;
        }
        float t = (-b - std::sqrt(h)) / a;
        float y = baoa + t * bard;
        if (y > 0 && y < baba)
        {
            return t >= 0 ? t : -1;
        }
    }
    // Hemispherical caps.
    float best = -1;
    for (Vec3 center : {pa, pb})
    {
        Vec3 oc = ro - center;
        float b = rd.dot(oc), c = oc.dot(oc) - r * r, h = b * b - c;
        if (h > 0)
        {
            float t = -b - std::sqrt(h);
            if (t >= 0 && (best < 0 || t < best))
            {
                best = t;
            }
        }
    }
    return best;
}

float pickupRespawnTime(PickupKind kind)
{
    switch (kind)
    {
    case PickupKind::Health:
        return 8;
    case PickupKind::Assault:
        return 8;
    case PickupKind::Sniper:
        return 12;
    case PickupKind::Rocket:
        return 15;
    }
    return 10;
}

int hitCapsule(const WorldState &s, Vec3 from, Vec3 dir, float maxDistance, int ignore, float &distance)
{
    int victim = -1;
    distance = maxDistance;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &f = s.fighters[i];
        if (i == ignore || !f.alive() || s.allied(ignore, i))
        {
            continue; // shots go through the pilot's own squad
        }
        float t = rayCapsule(from, dir, f.motor.position, tuning::capsuleHeight, hitRadius);
        if (t >= 0 && t < distance)
        {
            distance = t;
            victim = i;
        }
    }
    return victim;
}

World::World(std::shared_ptr<const MapData> map, MatchRules rules)
    : map_(std::move(map)), physics_(std::make_unique<PhysicsWorld>(*map_)), rules_(rules)
{
    if (rules_.mode == GameMode::Heist && !map_->hostsHeist())
    {
        throw std::invalid_argument("Atraco needs the Distrito arena");
    }
    state_.pickups.resize(map_->pickups.size());
    state_.panels.assign(map_->panels.size(), panel::integrity);
    state_.match.fragLimit = std::clamp(rules_.fragLimit, 1, 99);
    state_.match.mode = rules_.mode;
    state_.match.phase = rules_.lobby ? Phase::Lobby : Phase::Countdown;
    state_.match.timer = rules_.countdown;
    if (rules_.mode == GameMode::Core)
    {
        placeCore();
    }
    if (rules_.mode == GameMode::Heist)
    {
        resetHeist();
        resetBarrels();
    }
}
World::~World() = default;

int World::join(std::string name, bool bot)
{
    if (name.empty())
    {
        return -1;
    }
    name = name.substr(0, 16);
    auto taken = [&](const std::string &n) {
        for (const auto &f : state_.fighters)
        {
            if (f.active && f.name == n)
            {
                return true;
            }
        }
        return false;
    };
    std::string unique = name;
    for (int suffix = 2; taken(unique); suffix++)
    {
        unique = name.substr(0, 13) + "_" + std::to_string(suffix);
    }
    int vacant = 0;
    while (vacant < capacity(rules_.mode) && state_.fighters[size_t(vacant)].active)
    {
        vacant++;
    }
    if (vacant == capacity(rules_.mode))
    {
        return -1;
    }
    const int squad = chooseSquad(bot);
    {
        const int i = vacant;
        auto &f = state_.fighters[size_t(i)];
        f = {};
        f.squad = uint8_t(squad);
        f.name = unique;
        f.active = true;
        f.bot = bot;
        f.skin = rules_.mode == GameMode::Heist ? heist::skins[size_t(squad)] : uint8_t(i);
        inbox_[size_t(i)] = {};
        if (bot)
        {
            f.wanted = missingBuild(i);
        }
        spawn(i);
    }
    return vacant;
}

void World::leave(int slot)
{
    if (slot < 0 || slot >= kMaxPlayers)
    {
        return;
    }
    if (state_.match.carrying(slot))
    {
        dropCore(-1);
    }
    if (state_.match.hauling(slot))
    {
        releaseLoot(state_.match.heist.carriedBy(slot), {}, HeistEvent::Dropped);
    }
    std::replace(lastHolder_.begin(), lastHolder_.end(), slot, -1);
    if (state_.fighters[size_t(slot)].holding >= 0)
    {
        toss(slot, 0);
    }
    for (auto &f : state_.fighters)
    {
        f.holding = f.holding == slot ? int8_t(-1) : f.holding;
        f.beam = f.beam == slot ? int8_t(-1) : f.beam;
    }
    for (auto &b : state_.canisters)
    {
        b.culprit = b.culprit == slot ? int8_t(-1) : b.culprit;
    }
    std::erase_if(state_.devices, [&](const Device &d) { return d.owner == slot; });
    state_.fighters[slot] = {};
    inbox_[slot] = {};
    std::erase_if(state_.projectiles, [&](const Projectile &p) { return p.owner == slot; });
    for (auto &other : state_.fighters)
    {
        if (other.lastAttacker == slot)
        {
            other.lastAttacker = -1;
        }
    }
}

void World::start()
{
    if (state_.match.phase == Phase::Lobby)
    {
        restartRound();
    }
}

void World::submit(int slot, const Command &c)
{
    if (slot < 0 || slot >= kMaxPlayers || !state_.fighters[slot].active)
    {
        return;
    }
    auto &box = inbox_[slot];
    box.queue.push_back(c);
    // Keep latency bounded: a client that bursts commands loses the oldest
    // movement, but its button presses still count.
    while (box.queue.size() > 6)
    {
        auto dropped = box.queue.front();
        box.queue.pop_front();
        auto &next = box.queue.front();
        next.jump |= dropped.jump;
        next.reload |= dropped.reload;
        next.gadget |= dropped.gadget;
        next.grenade |= dropped.grenade;
        next.grab |= dropped.grab;
        next.scan |= dropped.scan;
        next.ping |= dropped.ping;
        next.ability |= dropped.ability;
        if (next.build < 0)
        {
            next.build = dropped.build;
        }
        if (next.select < 0)
        {
            next.select = dropped.select;
        }
        if (next.squad < 0)
        {
            next.squad = dropped.squad;
        }
    }
}

std::vector<GameEvent> World::takeEvents()
{
    return std::exchange(events_, {});
}

void World::spawn(int slot)
{
    auto &f = state_.fighters[slot];
    // Spawn as far as possible from living opponents, with a little noise.
    const Spawn *best = &map_->spawns.front();
    float bestScore = -1;
    constexpr float clearance = 4.f;
    const bool squads = rules_.mode == GameMode::Heist;
    const bool opening = squads && state_.match.phase != Phase::Playing;
    // The first spawn of each base is the middle of the group.
    const auto base = std::find_if(map_->spawns.begin(), map_->spawns.end(),
                                   [&](const Spawn &s) { return squads && s.base == f.squad; });
    const Vec3 home = base != map_->spawns.end() ? base->position : Vec3{};
    for (const auto &s : map_->spawns)
    {
        float nearest = 200, crowd = 200;
        for (int j = 0; j < kMaxPlayers; j++)
        {
            const auto &o = state_.fighters[j];
            if (j != slot && o.alive())
            {
                float d = distance(o.motor.position, s.position);
                crowd = std::min(crowd, d);
                nearest = state_.allied(slot, j) ? nearest : std::min(nearest, d);
            }
        }
        // Randomness must never make an occupied spawn beat a clear one.
        const float noise = random_.range(0, 12);
        float score = nearest < clearance ? nearest : nearest + noise;
        if (squads)
        {
            // Start at the base. Later, far enough from the enemy but not on
            // the other side of the arena from what is going on.
            Vec3 action = state_.match.heist.loot[0].position;
            for (const auto &l : state_.match.heist.loot)
            {
                action = distance(l.position, s.position) < distance(action, s.position) ? l.position : action;
            }
            score = crowd < clearance ? crowd * .1f
                    : opening         ? (s.base == f.squad ? 400.f - 2 * distance(s.position, home) : 10.f) + noise
                                      : 100 + std::min(nearest, 45.f) * 2 + noise -
                                            .5f * (action - s.position).length();
        }
        if (score > bestScore)
        {
            bestScore = score;
            best = &s;
        }
    }
    if (!squads && bestScore < clearance && map_->reserveSpawn)
    {
        best = &*map_->reserveSpawn;
    }
    f.motor = {};
    f.motor.position = best->position;
    f.motor.position.y = physics_->floorBelow(best->position + Vec3{0, 1, 0}, 8) + .02f;
    f.yaw = best->yaw;
    f.pitch = 0;
    f.health = 100;
    f.respawn = 0;
    f.protection = rules_.spawnProtection;
    if (rules_.mode == GameMode::Arsenal)
    {
        f.arsenal.equipOnly(progressionWeapon(f.kills));
    }
    else if (rules_.mode == GameMode::Heist)
    {
        equip(slot);
    }
    else
    {
        f.arsenal.reset();
    }
    f.aiming = false;
    f.portalTurn = false;
    f.task = Task::None;
    f.taskTicks = 0;
    f.patient = -1;
    f.lastAttacker = -1;
    inbox_[slot].last = {};
    inbox_[slot].last.yaw = f.yaw;
    emit({EventType::Spawn, int8_t(slot), -1, 0, 0, f.motor.position, {}});
}

void World::restartRound()
{
    auto &m = state_.match;
    m.phase = Phase::Countdown;
    m.timer = rules_.countdown;
    m.winner = -1;
    if (m.mode == GameMode::Core)
    {
        placeCore();
    }
    if (m.mode == GameMode::Heist)
    {
        resetHeist();
        for (auto &f : state_.fighters)
        {
            f.health = 0; // nobody blocks a base from the place of the last round
            f.holding = -1;
        }
        resetBarrels();
        state_.devices.clear();
    }
    state_.panels.assign(map_->panels.size(), panel::integrity);
    physics_->setPanels(state_.panels);
    state_.projectiles.clear();
    for (auto &p : state_.pickups)
    {
        p = {};
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        auto &f = state_.fighters[i];
        if (f.active)
        {
            f.kills = f.deaths = f.points = 0;
            spawn(i);
        }
    }
}

void World::finishRound(int winner)
{
    auto &m = state_.match;
    m.phase = Phase::Intermission;
    m.timer = rules_.intermission;
    m.winner = winner;
    emit({EventType::Round, int8_t(winner), -1, 0, 0, {}, {}});
}

// ------------------------------------------------------------------ núcleo --
void World::award(int slot, int points)
{
    auto &m = state_.match;
    if (m.phase != Phase::Playing)
    {
        return;
    }
    auto &f = state_.fighters[slot];
    f.points = int16_t(std::min(f.points + points, m.goal()));
    if (f.points >= m.goal())
    {
        finishRound(slot);
    }
}

// Any site but the last one, so the fight always moves across the arena.
void World::placeCore()
{
    auto &c = state_.match.core;
    int site = (int(c.site) + 1 + random_.below(kCoreSites - 1)) % kCoreSites;
    c = {};
    c.site = uint8_t(site);
    c.position = map_->coreSites[size_t(site)].position;
    emit({EventType::Core, -1, -1, uint8_t(CoreEvent::Moved), 0, c.position, {}});
}

void World::dropCore(int killer)
{
    auto &c = state_.match.core;
    int owner = c.carrier;
    Vec3 at = state_.fighters[owner].motor.position;
    c.carrier = -1;
    // It falls to the deck below. Over the void it returns to a site instead.
    auto ground = physics_->raycast(at + Vec3{0, .5f, 0}, at - Vec3{0, 60, 0});
    if (at.y < physics_->killHeight() || !ground.hit)
    {
        placeCore();
        return;
    }
    c.status = CoreStatus::Loose;
    c.timer = core::looseTime;
    c.heat = 0;
    c.position = at;
    coreFloor_ = ground.point.y;
    emit({EventType::Core, int8_t(owner), int8_t(killer), uint8_t(CoreEvent::Dropped), 0, at, {}});
}

void World::detonateCore()
{
    auto &m = state_.match;
    int owner = m.core.carrier;
    Vec3 at = state_.fighters[owner].chest();
    emit({EventType::Core, int8_t(owner), -1, uint8_t(CoreEvent::Detonated), 0, at, {}});
    // The carrier still holds the core here: whoever is caught scores for them.
    for (int i = 0; i < kMaxPlayers; i++)
    {
        auto &f = state_.fighters[i];
        float d = distance(f.chest(), at);
        if (i == owner || !f.alive() || d >= core::blastRadius || !physics_->lineOfSight(at, f.chest()))
        {
            continue;
        }
        float falloff = 1 - d / core::blastRadius;
        Vec3 push = (f.chest() - at).normalized();
        push.y = std::max(push.y, .4f);
        f.motor.velocity += push.normalized() * (rocket::knockback * falloff);
        f.motor.grounded = false;
        damage(owner, i, int(core::blastDamage * (.2f + .8f * falloff)), kCoreBlast, f.chest(), at);
    }
    if (m.phase != Phase::Playing)
    {
        return; // the blast itself won the round
    }
    m.core.carrier = -1;
    kill(owner, owner, kCoreBlast);
    placeCore();
}

void World::updateCore()
{
    auto &c = state_.match.core;
    if (c.status == CoreStatus::Carried)
    {
        c.position = state_.fighters[c.carrier].motor.position;
        if (++held_ % kTickRate == 0)
        {
            award(c.carrier, 1);
        }
        if (++c.heat >= core::overheat && state_.match.phase == Phase::Playing)
        {
            detonateCore();
        }
        return;
    }
    if (c.status == CoreStatus::Charging)
    {
        if (--c.timer == 0)
        {
            c.status = CoreStatus::Docked;
            emit({EventType::Core, -1, -1, uint8_t(CoreEvent::Ready), 0, c.position, {}});
        }
        return;
    }
    if (c.status == CoreStatus::Loose)
    {
        c.position.y = std::max(coreFloor_, c.position.y - 22 * kTickDt);
        if (--c.timer == 0)
        {
            placeCore();
            return;
        }
    }
    // Everyone has already moved, so the closest pilot wins a tie, not the
    // lowest slot.
    int taker = -1;
    float nearest = core::reach;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &f = state_.fighters[i];
        Vec3 d = f.motor.position - c.position;
        if (f.alive() && d.y > -2.f && d.y < 3.f && d.flat().length() < nearest)
        {
            nearest = d.flat().length();
            taker = i;
        }
    }
    if (taker >= 0)
    {
        c.status = CoreStatus::Carried;
        c.carrier = int8_t(taker);
        c.timer = c.heat = 0;
        held_ = 0;
        auto &f = state_.fighters[taker];
        f.protection = 0; // same cost as opening fire
        f.health = int16_t(std::min(100, f.health + core::carrierRepair));
        emit({EventType::Core, int8_t(taker), -1, uint8_t(CoreEvent::Taken), 0, c.position, {}});
    }
}

MoveResult World::simulateMovement(const PhysicsWorld &physics, Fighter &f, const Command &c)
{
    // A held command or a packet already in flight can refer to the old
    // side of the portal. Convert it once to the pilot's current frame.
    f.yaw = wrapAngle(c.yaw + (c.portalTurn != f.portalTurn ? kPi : 0.f));
    f.pitch = std::clamp(c.pitch, -1.5f, 1.5f);
    f.lastCommand = c.sequence;
    Vec3 wish = forwardFrom(f.yaw) * float(c.forward) + rightFrom(f.yaw) * float(c.strafe);
    int dashed = 0;
    if (f.vitality != 100)
    {
        // Builds. The dash and the charge are movement, so they are predicted.
        const auto &build = spec(f.build);
        const bool press = c.ability && !f.abilityHeld;
        f.abilityHeld = c.ability;
        const bool barrel = f.holding >= Fighter::kBarrel;
        f.motor.pace = build.pace * (barrel ? kit::barrelPace : f.loaded ? kit::loadedPace : 1.f);
        f.gear = f.loaded || c.use || (c.gear==Gear::Beam && f.build!=Build::Medium) ? Gear::Weapon : c.gear;
        if (f.build != Build::Medium)
        {
            f.energy = std::min(1.f, f.energy + build.recharge * kTickDt);
            // The light one dashes with the loot in its arms too.
            if (press && f.energy >= build.cost - .001f && (!f.loaded || f.build == Build::Light) && f.motor.zip < 0)
            {
                const bool light = f.build == Build::Light;
                f.energy -= build.cost;
                // The light one dashes where the camera looks, up and down too; a
                // side or back step on the keys still dodges that way, level.
                const Vec3 look = f.bot ? forwardFrom(f.yaw) : forwardFrom(f.yaw, std::clamp(f.pitch, -1.2f, 1.2f));
                const bool dodge = light && wish.lengthSq() > .1f && wish.dot(forwardFrom(f.yaw)) < .5f;
                Vec3 dir = !light ? forwardFrom(f.yaw) : dodge ? wish.normalized() : look;
                if (f.motor.grounded && dir.y < 0)
                {
                    dir = forwardFrom(f.yaw); // on the floor, looking down: along it
                }
                f.motor.dash = dir * (light ? kit::dashSpeed : kit::chargeSpeed);
                f.motor.dashTime = light ? kit::dashTime : kit::chargeTime;
                f.motor.launchTime = 0;
                dashed = light ? 1 : 2;
            }
            else if (f.build == Build::Heavy && f.motor.dashTime > 0)
            {
                f.motor.dash = forwardFrom(f.yaw) * kit::chargeSpeed;
            }
        }
    }
    // Both prediction and the server derive sprint from held input. Carried
    // objects retain their weight penalty. Jumps inherit takeoff momentum
    // without gaining speed by tapping Shift during a ballistic flight.
    auto &motor=f.motor;
    motor.sprinting=c.sprint && c.forward>0 && motor.grounded && motor.zip<0 && motor.dashTime<=0 &&
                    motor.launchTime<=0 && !c.aim && !c.fire && !c.use && !c.ability && !c.gadget &&
                    !c.grenade && !c.scan && !c.grab;
    // Hands full with a machine or a pilot: no zipline. The loot rides along.
    const bool grip = c.zip && f.task == Task::None; // a load in the hands rides along
    auto move = physics.move(motor, {wish, c.jump, grip, forwardFrom(f.yaw), !f.bot}, kTickDt);
    if(!motor.grounded || move.transit>=0) motor.sprinting=false;
    move.dashed = dashed;
    if (move.transit >= 0 && physics.transits()[size_t(move.transit)].kind == TransitKind::Portal)
    {
        f.portalTurn = !f.portalTurn;
        f.yaw = wrapAngle(f.yaw + kPi);
    }
    return move;
}

void World::updateFighter(int slot, const Command &c)
{
    auto &f = state_.fighters[slot];
    auto move = simulateMovement(*physics_, f, c);
    if (move.transit >= 0)
    {
        const auto &gate = map_->transits[size_t(move.transit)];
        auto type = gate.kind == TransitKind::Portal ? EventType::Portal : EventType::Launch;
        emit({type, int8_t(slot), -1, 0, 0, gate.entrance, gate.exit});
    }
    if (move.jumped)
    {
        emit({EventType::Jump, int8_t(slot), -1, uint8_t(move.redirected ? 2 : move.airJumped), 0, f.motor.position,
              move.redirected ? f.motor.velocity.flat().normalized() : Vec3{}});
    }
    if (move.dashed)
    {
        rammed_[size_t(slot)] = 0;
        emit({EventType::Kit, int8_t(slot), -1, uint8_t(move.dashed == 1 ? KitEvent::Dash : KitEvent::Charge), 0,
              f.motor.position, f.motor.dash});
    }
    if (move.bounced)
    {
        emit({EventType::Kit, int8_t(slot), -1, uint8_t(KitEvent::Bounce), 0, f.motor.position, {}});
    }
    if (move.landed && move.impactSpeed > 18)
    {
        emit({EventType::Land, int8_t(slot), -1, 0, int16_t(move.impactSpeed), f.motor.position, {}});
    }
    if (f.motor.position.y < physics_->killHeight())
    {
        bool recent = f.lastAttacker >= 0 && time_ - f.lastAttackTime < 6;
        kill(recent ? f.lastAttacker : slot, slot, Weapon::Rocket);
        return;
    }
    f.protection = std::max(0.f, f.protection - kTickDt);
    auto &arsenal = f.arsenal;
    if (c.select >= 0 && c.select < kWeaponCount && arsenal.select(Weapon(c.select)))
    {
        emit({EventType::Reload, int8_t(slot), -1, uint8_t(c.select), 1, {}, {}});
    }
    if (arsenal.tick(kTickDt))
    {
        // reload finished; nothing to announce
    }
    if (c.reload && f.gear==Gear::Weapon && !f.loaded && arsenal.startReload())
    {
        emit({EventType::Reload, int8_t(slot), -1, uint8_t(arsenal.current), 0, {}, {}});
    }
    if (arsenal.loaded() == 0 && arsenal.reloading <= 0 && arsenal.cooldown <= 0)
    {
        if (arsenal.startReload())
        {
            emit({EventType::Reload, int8_t(slot), -1, uint8_t(arsenal.current), 0, {}, {}});
        }
        else if (arsenal.ammo(arsenal.current) == 0)
        {
            arsenal.select(arsenal.next(1));
        }
    }
    f.aiming = c.aim && arsenal.reloading <= 0 && f.gear==Gear::Weapon && !c.use && f.motor.dashTime<=0;
    bool hadCase=state_.match.hauling(slot);
    if (rules_.mode == GameMode::Heist)
    {
        updateKit(slot, c);
        if (!f.alive())
        {
            return;
        }
    }
    else
    {
        collectPickups(slot);
    }
    if (state_.match.hauling(slot))
    {
        // Both hands are busy: fire throws the loot.
        f.aiming = false;
        throwArmed_[size_t(slot)] |= !c.fire;
        if (c.grab && hadCase)
        {
            releaseLoot(state_.match.heist.carriedBy(slot),forwardFrom(f.yaw)*3.f,HeistEvent::Dropped);
            arsenal.cooldown=std::max(arsenal.cooldown,.25f);
        }
        else if (c.fire && throwArmed_[size_t(slot)])
        {
            Vec3 impulse = forwardFrom(f.yaw, f.pitch) * heist::throwSpeed + Vec3{0, 4, 0};
            releaseLoot(state_.match.heist.carriedBy(slot), impulse + f.motor.velocity.flat() * .5f, HeistEvent::Thrown);
            arsenal.cooldown = std::max(arsenal.cooldown, .35f);
        }
        return;
    }
    if (f.holding >= 0)
    {
        f.aiming = false;
        throwArmed_[size_t(slot)] |= !c.fire;
        if (c.fire && throwArmed_[size_t(slot)])
        {
            toss(slot, kit::tossSpeed * (f.holding >= Fighter::kBarrel ? kit::barrelToss : 1.f));
            arsenal.cooldown = std::max(arsenal.cooldown, .35f);
        }
        return;
    }
    // The rest of a burst follows the first round on its own.
    auto &burst = burstLeft_[size_t(slot)];
    if (burst > 0)
    {
        if (arsenal.current != Weapon::Carbine || arsenal.loaded() <= 0 || arsenal.reloading > 0 ||
            f.gear != Gear::Weapon || f.beam >= 0)
        {
            burst = 0;
        }
        else if ((burstClock_[size_t(slot)] -= kTickDt) <= 1e-4f)
        {
            fire(slot);
            burst--;
            burstClock_[size_t(slot)] = burstGap;
        }
        return;
    }
    if (c.fire && arsenal.ready() && f.motor.dashTime <= 0 && f.gear==Gear::Weapon &&
        (rules_.mode!=GameMode::Heist || (!c.grab && !c.gadget && !c.grenade && !c.scan && f.beam<0)))
    {
        fire(slot);
        if (arsenal.current == Weapon::Carbine)
        {
            burst = uint8_t(burstRounds - 1);
            burstClock_[size_t(slot)] = burstGap;
        }
    }
}

void World::fire(int slot)
{
    auto &f = state_.fighters[slot];
    auto &arsenal = f.arsenal;
    const Weapon w = arsenal.current;
    const auto &s = spec(w);
    arsenal.consume();
    f.protection = f.cloak = 0;
    const bool heist = rules_.mode == GameMode::Heist;
    Vec3 eye = f.eye();
    Vec3 forward = forwardFrom(f.yaw, f.pitch);
    if (w == Weapon::Rocket)
    {
        Projectile p;
        p.id = state_.nextProjectile++;
        if (!state_.nextProjectile)
        {
            state_.nextProjectile = 1;
        }
        p.owner = int8_t(slot);
        p.position = eye + forward * .6f;
        p.velocity = forward * rocket::speed;
        state_.projectiles.push_back(p);
        emit({EventType::Shot, int8_t(slot), -1, uint8_t(w), 0, eye, eye + forward * 2});
        return;
    }
    float moving = std::min(1.f, f.motor.velocity.flat().length() / tuning::runSpeed);
    // The sniper is steadier on the move than the rest.
    const float unsteady = w == Weapon::Sniper ? .4f : 1.f;
    float cone = (f.aiming ? s.aimedSpread : s.spread) * (1 + moving * unsteady * (f.motor.grounded ? .6f : 1.5f));
    // Lag compensation: the others are put back where this pilot saw them
    // (players only; bots read the present).
    std::array<Vec3, kMaxPlayers> present{};
    std::array<bool, kMaxPlayers> moved{};
    if (seen_[size_t(slot)] > 0 && !f.bot)
    {
        // A pilot further behind than the limit is put back as far as allowed,
        // not left with no compensation at all.
        const double when = std::max(double(seen_[size_t(slot)]) * .25, double(state_.tick) - kMaxRewind);
        const double back = double(state_.tick) - when;
        if (back > 0)
        {
            for (int i = 0; i < kMaxPlayers; i++)
            {
                Vec3 then;
                auto &o = state_.fighters[size_t(i)];
                if (i != slot && o.active && o.alive() && pastPosition(i, when, then))
                {
                    present[size_t(i)] = o.motor.position;
                    o.motor.position = then;
                    moved[size_t(i)] = true;
                }
            }
        }
    }
    // The pellets of a shotgun add up to a single hit on each victim.
    std::array<int, kMaxPlayers> hurt{};
    std::array<Vec3, kMaxPlayers> where{};
    std::array<bool, kMaxPlayers> heads{};
    std::array<int, kMaxPlayers> pelletHits{};
    std::vector<std::pair<int, int>> pieces;
    int dome = -1, domeDamage = 0, barrel = -1;
    for (int pellet = 0; pellet < s.pellets; pellet++)
    {
        float angle = random_.unit() * 2 * kPi, radius = std::sqrt(random_.unit()) * cone;
        Vec3 dir = (forward + rightFrom(f.yaw) * (std::cos(angle) * radius) +
                    forward.cross(rightFrom(f.yaw)) * (std::sin(angle) * radius))
                       .normalized();
        auto wall = physics_->raycast(eye, eye + dir * s.range);
        float reach = wall.hit ? wall.distance : s.range;
        float hitDistance;
        int victim = hitCapsule(state_, eye, dir, reach, slot, hitDistance);
        if (victim >= 0)
        {
            reach = hitDistance;
        }
        const int drum = heist ? barrelOnRay(eye, dir, reach) : -1;
        Vec3 end = wall.hit && victim < 0 && drum < 0 ? wall.point : eye + dir * reach;
        Vec3 shield;
        const int blocked = heist ? domeAcross(eye, end, &shield, slot) : -1;
        const int power = heist ? s.heistDamage : s.damage;
        const bool solid = wall.hit && victim < 0 && drum < 0 && blocked < 0;
        if (pellet == 0)
        {
            emit({EventType::Shot, int8_t(slot), int8_t(blocked < 0 && drum < 0 ? victim : -1), uint8_t(w),
                  int16_t(solid), eye, blocked >= 0 ? shield : end});
        }
        if (blocked >= 0)
        {
            dome = blocked;
            domeDamage += power;
        }
        else if (drum >= 0)
        {
            barrel = drum;
        }
        else if (victim >= 0)
        {
            float falloff = s.pellets > 1 ? std::clamp(1.3f - reach / 38.f, .4f, 1.f) : 1.f;
            pelletHits[size_t(victim)]++;
            // Above the shoulders. In Atraco it hurts more, as in the arena shows.
            const bool head = end.y > state_.fighters[size_t(victim)].eye().y - .55f;
            const float bonus = head && heist ? (s.pellets > 1 ? 1.25f : 1.5f) : 1.f;
            hurt[size_t(victim)] += std::max(1, int(std::lround(float(power) * falloff * bonus)));
            heads[size_t(victim)] = heads[size_t(victim)] || head;
            if (!head || where[size_t(victim)].lengthSq() == 0)
            {
                where[size_t(victim)] = end;
            }
        }
        else if (wall.panel >= 0)
        {
            pieces.push_back({wall.panel, power});
        }
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        if (moved[size_t(i)])
        {
            state_.fighters[size_t(i)].motor.position = present[size_t(i)];
        }
    }
    if (dome >= 0)
    {
        hurtDome(dome, domeDamage);
    }
    if (barrel >= 0)
    {
        light(barrel, slot);
    }
    for (auto [piece, power] : pieces)
    {
        hitPanel(piece, power);
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        if (hurt[size_t(i)])
        {
            damage(slot, i, hurt[size_t(i)], w, where[size_t(i)], eye, heads[size_t(i)]);
            // A full shotgun blast shoves the victim back.
            auto &o = state_.fighters[size_t(i)];
            if (s.pellets > 1 && o.alive() && pelletHits[size_t(i)] >= s.pellets / 2)
            {
                const Vec3 shove = (o.motor.position - f.motor.position).flat().normalized();
                o.motor.velocity += shove * (1.2f * float(pelletHits[size_t(i)])) + Vec3{0, 2.5f, 0};
                o.motor.grounded = false;
            }
        }
    }
}

void World::damage(int attacker, int victim, int amount, Weapon weapon, Vec3 point, Vec3 origin, bool head)
{
    auto &v = state_.fighters[victim];
    if (!v.alive() || v.protection > 0 || state_.match.phase != Phase::Playing || amount <= 0 ||
        state_.allied(attacker, victim))
    {
        return;
    }
    v.quiet = v.cloak = 0;
    if (state_.match.carrying(victim))
    {
        amount = std::max(1, int(float(amount) * core::carrierArmour));
    }
    v.health = int16_t(std::max(0, v.health - amount));
    if (attacker != victim && attacker >= 0)
    {
        v.lastAttacker = int8_t(attacker);
        v.lastAttackTime = time_;
    }
    // The top bit of the detail marks a shot to the head.
    emit({EventType::Hit, int8_t(attacker), int8_t(victim), uint8_t(uint8_t(weapon) | (head ? 0x80 : 0)),
          int16_t(amount), point, origin});
    if (v.health == 0)
    {
        kill(attacker, victim, weapon);
    }
}

void World::kill(int attacker, int victim, Weapon weapon)
{
    auto &v = state_.fighters[victim];
    v.health = 0;
    v.deaths++;
    v.respawn = rules_.respawnDelay;
    // The cosmetic simulation consumes momentum via the existing event payload.
    // The dead motor stays still on the server and never obstructs living pilots.
    Vec3 velocity = v.motor.velocity;
    if (attacker >= 0 && attacker != victim && weapon < Weapon(kWeaponCount) && weapon != Weapon::Rocket)
    {
        Vec3 away = (v.motor.position - state_.fighters[attacker].motor.position).flat().normalized();
        velocity += away * 3.4f + Vec3{0, 1.3f, 0};
    }
    v.motor.velocity = {};
    v.motor.sprinting=false;
    auto &m = state_.match;
    if (attacker >= 0 && attacker != victim)
    {
        auto &a = state_.fighters[attacker];
        a.kills++;
        if (m.mode == GameMode::Arsenal && a.alive())
        {
            a.arsenal.equipOnly(progressionWeapon(a.kills));
            a.arsenal.switching = rules_.arsenalSwap;
            a.aiming = false;
        }
        if (m.mode == GameMode::Core)
        {
            if (m.carrying(attacker))
            {
                m.core.heat = uint16_t(std::max(0, m.core.heat - core::cooling));
                if (a.alive())
                {
                    a.health = int16_t(std::min(100, a.health + core::carrierRepair));
                }
            }
            award(attacker, m.carrying(attacker) ? core::carrierPoints
                            : m.carrying(victim) ? core::stealPoints
                                                 : core::killPoints);
        }
        else if (m.mode != GameMode::Heist && a.kills >= m.fragLimit && m.phase == Phase::Playing)
        {
            finishRound(attacker);
        }
    }
    else if (attacker == victim)
    {
        v.kills = int16_t(std::max(0, v.kills - 1));
    }
    if (m.carrying(victim))
    {
        dropCore(attacker != victim ? attacker : -1);
    }
    emit({EventType::Kill, int8_t(attacker), int8_t(victim), uint8_t(weapon), 0, v.motor.position, velocity});
    if (m.mode == GameMode::Heist)
    {
        v.motor.velocity = velocity * .35f + Vec3{0, 5, 0}; // the figure pops out
        heistKill(attacker, victim);
    }
}

void World::collectPickups(int slot)
{
    auto &f = state_.fighters[slot];
    for (size_t i = 0; i < map_->pickups.size(); i++)
    {
        const auto &spot = map_->pickups[i];
        auto &state = state_.pickups[i];
        Vec3 d = spot.position - (f.motor.position + Vec3{0, 1, 0});
        if (!state.available() || d.flat().length() > pickupReach || std::abs(d.y) > 3)
        {
            continue;
        }
        if (spot.kind == PickupKind::Health)
        {
            if (f.health >= 100)
            {
                continue;
            }
            f.health = int16_t(std::min(100, f.health + 40)); // LifeComponent::sumarVida
        }
        else
        {
            Weapon w = spot.kind == PickupKind::Assault  ? Weapon::Assault
                       : spot.kind == PickupKind::Sniper ? Weapon::Sniper
                                                         : Weapon::Rocket;
            // In Arsenal every weapon pad is a resupply for the current stage.
            if (rules_.mode == GameMode::Arsenal)
            {
                w = f.arsenal.current;
            }
            if (f.arsenal.full(w))
            {
                continue;
            }
            bool fresh = !f.arsenal.has(w);
            f.arsenal.give(w);
            if (fresh || f.arsenal.loaded() == 0)
            {
                f.arsenal.select(w);
            }
        }
        state.respawn = pickupRespawnTime(spot.kind);
        emit({EventType::Pickup, int8_t(slot), -1, uint8_t(spot.kind), int16_t(i), spot.position, {}});
    }
}

void World::updateProjectiles()
{
    auto &list = state_.projectiles;
    for (size_t i = 0; i < list.size();)
    {
        auto &p = list[i];
        p.age += kTickDt;
        const bool thrown =
            p.kind == Shell::Frag || p.kind == Shell::Gas || p.kind == Shell::Fire || p.kind == Shell::Dome;
        // Bouncing shells fall inside tumble.
        if (thrown && p.kind != Shell::Frag && p.kind != Shell::Dome)
        {
            p.velocity.y -= kit::lobGravity * kTickDt * physics_->environment().gravity;
        }
        Vec3 next = p.position + p.velocity * kTickDt;
        Vec3 shield;
        if (p.kind == Shell::Dome)
        {
            // It rolls a little and opens as soon as it settles on something.
            const bool touched = tumble(p.position, p.velocity, .22f, .25f, kit::lobGravity, .6f);
            if ((touched && p.age > .1f && p.velocity.length() < 7.f) || p.age > 2.5f)
            {
                Projectile copy = p;
                list.erase(list.begin() + std::ptrdiff_t(i));
                burst(copy, copy.position, {});
                continue;
            }
            i++;
            continue;
        }
        if (int dome = domeAcross(p.position, next, &shield, p.owner); dome >= 0)
        {
            hurtDome(dome, thrown ? 60 : 160);
            Projectile copy = p;
            list.erase(list.begin() + std::ptrdiff_t(i));
            burst(copy, shield - p.velocity.normalized() * .3f, {});
            continue;
        }
        if (p.kind == Shell::Frag)
        {
            // It bounces around until the fuse runs out.
            tumble(p.position, p.velocity, .25f, .3f, kit::lobGravity, .45f); // it bites into the floor
            if (p.age > kit::fragFuse)
            {
                Projectile copy = p;
                list.erase(list.begin() + std::ptrdiff_t(i));
                burst(copy, copy.position, {});
                continue;
            }
            i++;
            continue;
        }
        auto wall = physics_->sweepSphere(p.position, next, rocket::collisionRadius);
        float travel = distance(p.position, next);
        float limit = wall.hit ? wall.distance : travel;
        float hitDistance;
        int victim = hitCapsule(state_, p.position, p.velocity.normalized(), limit + rocket::collisionRadius, p.owner,
                                hitDistance);
        if (victim >= 0 || wall.hit || p.age > rocket::lifetime)
        {
            Vec3 at = victim >= 0 ? p.position + p.velocity.normalized() * hitDistance
                      : wall.hit  ? wall.point + wall.normal * .2f
                                  : next;
            Projectile copy = p;
            list.erase(list.begin() + std::ptrdiff_t(i));
            burst(copy, at, victim < 0 && wall.hit ? wall.normal : Vec3{});
            continue;
        }
        p.position = next;
        i++;
    }
}

void World::burst(const Projectile &p, Vec3 at, Vec3 normal)
{
    switch (p.kind)
    {
    case Shell::Rocket: {
        // Atraco: a rocket from afar loses bite. The blast shrinks with the
        // distance it flew, down to a little over half beyond 45 m.
        const bool heist = rules_.mode == GameMode::Heist;
        const float flown = p.age * rocket::speed;
        const float reach = heist ? std::lerp(1.f, rocket::farBlast, std::clamp((flown - 10) / 35, 0.f, 1.f)) : 1.f;
        explode({p.owner, at, normal, rocket::radius * reach, heist ? 165.f * (.7f + .3f * reach) : rocket::fullDamage,
                 panel::rocketRadius, Weapon::Rocket});
        break;
    }
    case Shell::Frag:
        explode({p.owner, at, normal, 7.5f, 150, panel::fragRadius, kFragBlast});
        break;
    case Shell::Meteor:
        explode({-1, at, normal, 7.5f, 130, 4.4f, kMeteorBlast});
        break;
    case Shell::Dome: {
        Device d{DeviceKind::Dome, p.owner};
        d.squad = p.owner >= 0 ? state_.fighters[size_t(p.owner)].squad : uint8_t(0);
        auto floor = physics_->raycast(at + Vec3{0, .3f, 0}, at - Vec3{0, 3.f, 0});
        d.position = (floor.hit ? floor.point : at) + Vec3{0, .5f, 0};
        d.left = kit::domeTime;
        d.health = kit::domeHealth;
        place(d);
        emit({EventType::Kit, p.owner, -1, uint8_t(KitEvent::Dome), 0, d.position, {}});
        break;
    }
    case Shell::Gas:
    case Shell::Fire: {
        const bool fire = p.kind == Shell::Fire;
        Device d{fire ? DeviceKind::Fire : DeviceKind::Gas, p.owner};
        d.squad = p.owner >= 0 ? state_.fighters[size_t(p.owner)].squad : uint8_t(0);
        d.left = fire ? kit::fireTime : kit::gasTime;
        d.position = at + normal * .3f;
        place(d);
        emit({EventType::Kit, p.owner, -1, uint8_t(KitEvent::Burst), int16_t(d.kind), at, normal});
        break;
    }
    }
}

void World::explode(const Blast &b)
{
    const Vec3 at = b.at;
    // b already travels in GameEvent. Clients use the Bullet contact normal
    // to orient the scorch mark. The damage origin stays at the same point.
    emit({EventType::Explosion, int8_t(b.owner), -1, uint8_t(b.cause), 0, at, b.normal});
    // The walls go first, so the blast reaches whoever was behind them.
    breakAround(at, b.breaks);
    if (rules_.mode == GameMode::Heist)
    {
        for (size_t k = 0; k < state_.canisters.size(); k++)
        {
            if (distance(state_.canisters[k].position, at) < b.radius * .8f)
            {
                light(int(k), b.owner);
            }
        }
        for (int k = int(state_.devices.size()) - 1; k >= 0; k--)
        {
            const auto &d = state_.devices[size_t(k)];
            if (d.kind == DeviceKind::Dome && distance(d.position, at) < kit::domeRadius + b.radius * .5f &&
                (b.owner < 0 || d.squad != state_.fighters[size_t(b.owner)].squad))
            {
                hurtDome(k, int(b.damage));
            }
        }
    }
    for (int j = 0; j < kMaxPlayers; j++)
    {
        auto &f = state_.fighters[j];
        if (!f.alive() || state_.allied(b.owner, j))
        {
            continue;
        }
        Vec3 center = f.chest();
        float d = distance(center, at);
        if (d >= b.radius || !physics_->lineOfSight(at, center) || domeAcross(at, center, nullptr, b.owner) >= 0)
        {
            continue;
        }
        // RocketBullet::explosion: full damage within a third of the radius,
        // then a linear falloff to the edge.
        float amount = d < b.radius / 3 ? b.damage : b.damage * (b.radius - d) / (2 * b.radius / 3);
        Vec3 push = (center - at).normalized();
        if (push.lengthSq() < .5f)
        {
            push = {0, 1, 0};
        }
        push.y = std::max(push.y, .35f);
        f.motor.velocity += push.normalized() * (rocket::knockback * (1 - d / b.radius));
        f.motor.dashTime = 0;
        f.motor.zip = -1;
        if (f.motor.velocity.y > 0)
        {
            f.motor.grounded = false;
        }
        bool self = j == b.owner;
        damage(b.owner, j, int(amount * (self ? rocket::selfDamageScale : 1.f)), b.cause, center, at);
    }
}

void World::step()
{
    state_.tick++;
    time_ += kTickDt;
    auto &m = state_.match;
    // Commands are consumed every tick, even between rounds, so the queue
    // never grows stale. Fighters only act while the round is running.
    std::array<Command, kMaxPlayers> commands{};
    for (int i = 0; i < kMaxPlayers; i++)
    {
        auto &box = inbox_[i];
        if (!box.queue.empty())
        {
            box.last = box.queue.front();
            box.queue.pop_front();
            commands[i] = box.last;
        }
        else
        {
            // Repeat held inputs, never one-shot presses.
            commands[i] = box.last;
            commands[i].jump = commands[i].reload = false;
        commands[i].gadget = commands[i].grenade = commands[i].grab = false;
            commands[i].scan = commands[i].ping = false;
            commands[i].select = commands[i].squad = commands[i].build = commands[i].arm = -1;
        }
        seen_[size_t(i)] = commands[i].seen;
    }
    if (m.mode == GameMode::Heist && (m.phase == Phase::Lobby || m.phase == Phase::Countdown))
    {
        for (int i = 0; i < kMaxPlayers; i++)
        {
            if (commands[size_t(i)].squad >= 0)
            {
                changeSquad(i, commands[size_t(i)].squad);
            }
        }
    }
    for (int i = 0; m.mode == GameMode::Heist && i < kMaxPlayers; i++)
    {
        if (commands[size_t(i)].build >= 0 || commands[size_t(i)].arm >= 0)
        {
            auto &f = state_.fighters[size_t(i)];
            if (commands[size_t(i)].arm >= 0)
            {
                f.arm = uint8_t(commands[size_t(i)].arm);
            }
            changeBuild(i, commands[size_t(i)].build >= 0 ? commands[size_t(i)].build : int(f.wanted), true);
        }
    }
    if (m.phase == Phase::Lobby)
    {
        return;
    }
    if (m.phase == Phase::Intermission)
    {
        m.timer -= kTickDt;
        if (m.timer <= 0)
        {
            m.round++;
            restartRound();
        }
        return;
    }
    if (m.phase == Phase::Countdown)
    {
        m.timer -= kTickDt;
        for (int i = 0; i < kMaxPlayers; i++)
        {
            auto &f = state_.fighters[i];
            if (f.alive())
            {
                // Look around while waiting, but stay on the spawn.
                f.yaw = wrapAngle(commands[i].yaw);
                f.pitch = std::clamp(commands[i].pitch, -1.5f, 1.5f);
                f.lastCommand = commands[i].sequence;
            }
        }
        if (m.timer <= 0)
        {
            m.phase = Phase::Playing;
        }
        return;
    }
    if (m.mode == GameMode::Heist)
    {
        physics_->setEnvironment(state_.environment());
    }
    for (auto &p : state_.pickups)
    {
        p.respawn = std::max(0.f, p.respawn - kTickDt);
    }
    for (int i = 0; i < kMaxPlayers && m.phase == Phase::Playing; i++)
    {
        auto &f = state_.fighters[i];
        if (!f.active)
        {
            continue;
        }
        if (!f.alive())
        {
            f.lastCommand = commands[i].sequence;
            f.respawn -= kTickDt;
            if (f.respawn <= 0)
            {
                spawn(i);
            }
            continue;
        }
        updateFighter(i, commands[i]);
    }
    if (m.phase == Phase::Playing)
    {
        updateProjectiles();
    }
    if (m.phase == Phase::Playing && m.mode == GameMode::Core)
    {
        updateCore();
    }
    if (m.phase == Phase::Playing && m.mode == GameMode::Heist)
    {
        updateHeist(commands);
    }
    // Where everyone stood at the end of this tick, for shots fired at what a
    // pilot saw on screen a little earlier.
    auto &trail = trail_[state_.tick % trail_.size()];
    trail.tick = state_.tick;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        trail.position[size_t(i)] = state_.fighters[size_t(i)].motor.position;
    }
}

// Where fighter i stood at tick t (fractional), or false if unknown or it
// teleported in between.
bool World::pastPosition(int i, double t, Vec3 &out) const
{
    const auto lower = uint32_t(std::floor(t));
    const float k = float(t - std::floor(t));
    const auto &a = trail_[lower % trail_.size()];
    if (a.tick != lower || lower >= state_.tick)
    {
        return false;
    }
    const auto &b = trail_[(lower + 1) % trail_.size()];
    const Vec3 to = b.tick == lower + 1 ? b.position[size_t(i)] : state_.fighters[size_t(i)].motor.position;
    const Vec3 from = a.position[size_t(i)];
    if (distance(from, to) > 3.f)
    {
        return false;
    }
    out = from + (to - from) * k;
    return true;
}
} // namespace lb
