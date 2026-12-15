#include "sim/world.hpp"
#include <stdexcept>

namespace lb
{
namespace
{
constexpr float pickupReach = 2.2f;
constexpr float hitRadius = .65f;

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
} // namespace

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
        resetHeist(true);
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
        releaseLoot({}, HeistEvent::Dropped);
    }
    if (lastHolder_ == slot)
    {
        lastHolder_ = -1;
    }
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
            score = crowd < clearance ? crowd * .1f
                    : opening         ? (s.base == f.squad ? 200.f : 10.f) + noise
                                      : 100 + std::min(nearest, 45.f) * 2 + noise -
                                            .5f * distance(state_.match.heist.position, s.position);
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
        resetHeist(true);
        for (auto &f : state_.fighters)
        {
            f.health = 0; // nobody blocks a base from the place of the last round
        }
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
    auto move = physics.move(f.motor, {wish, c.jump}, kTickDt);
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
        auto type = gate.kind == TransitKind::Launch ? EventType::Launch : EventType::Portal;
        emit({type, int8_t(slot), -1, 0, 0, gate.entrance, gate.exit});
    }
    if (move.jumped)
    {
        emit({EventType::Jump, int8_t(slot), -1, uint8_t(move.redirected ? 2 : move.airJumped), 0, f.motor.position,
              move.redirected ? f.motor.velocity.flat().normalized() : Vec3{}});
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
    if (c.reload && arsenal.startReload())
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
    f.aiming = c.aim && arsenal.reloading <= 0;
    collectPickups(slot);
    if (state_.match.hauling(slot))
    {
        // Both hands are busy: fire throws the loot.
        f.aiming = false;
        throwArmed_ |= !c.fire;
        if (c.fire && throwArmed_)
        {
            Vec3 impulse = forwardFrom(f.yaw, f.pitch) * heist::throwSpeed + Vec3{0, 4, 0};
            releaseLoot(impulse + f.motor.velocity.flat() * .5f, HeistEvent::Thrown);
            arsenal.cooldown = std::max(arsenal.cooldown, .35f);
        }
        return;
    }
    if (c.fire && arsenal.ready())
    {
        fire(slot);
    }
}

void World::fire(int slot)
{
    auto &f = state_.fighters[slot];
    auto &arsenal = f.arsenal;
    const Weapon w = arsenal.current;
    const auto &s = spec(w);
    arsenal.consume();
    f.protection = 0;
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
    float cone = (f.aiming ? s.aimedSpread : s.spread) * (1 + moving * (f.motor.grounded ? .6f : 1.5f));
    float angle = random_.unit() * 2 * kPi, radius = std::sqrt(random_.unit()) * cone;
    Vec3 dir = (forward + rightFrom(f.yaw) * (std::cos(angle) * radius) +
                forward.cross(rightFrom(f.yaw)) * (std::sin(angle) * radius))
                   .normalized();
    auto wall = physics_->raycast(eye, eye + dir * s.range);
    float wallDistance = wall.hit ? wall.distance : s.range;
    float hitDistance;
    int victim = hitCapsule(state_, eye, dir, wallDistance, slot, hitDistance);
    Vec3 end = eye + dir * (victim >= 0 ? hitDistance : wallDistance);
    GameEvent shot{
        EventType::Shot, int8_t(slot), int8_t(victim), uint8_t(w), int16_t(wall.hit && victim < 0), eye, end};
    if (wall.hit && victim < 0)
    {
        shot.b = wall.point;
    }
    emit(shot);
    if (victim >= 0)
    {
        damage(slot, victim, s.damage, w, end, eye);
    }
    else if (wall.panel >= 0)
    {
        hitPanel(wall.panel, s.damage);
    }
}

void World::damage(int attacker, int victim, int amount, Weapon weapon, Vec3 point, Vec3 origin)
{
    auto &v = state_.fighters[victim];
    if (!v.alive() || v.protection > 0 || state_.match.phase != Phase::Playing || amount <= 0 ||
        state_.allied(attacker, victim))
    {
        return;
    }
    if (state_.match.carrying(victim))
    {
        amount = std::max(1, int(float(amount) * core::carrierArmour));
    }
    v.health = int16_t(std::max(0, v.health - amount));
    if (attacker != victim)
    {
        v.lastAttacker = int8_t(attacker);
        v.lastAttackTime = time_;
    }
    emit({EventType::Hit, int8_t(attacker), int8_t(victim), uint8_t(weapon), int16_t(amount), point, origin});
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
    if (attacker >= 0 && attacker != victim && weapon != Weapon::Rocket && weapon != kCoreBlast)
    {
        Vec3 away = (v.motor.position - state_.fighters[attacker].motor.position).flat().normalized();
        velocity += away * 3.4f + Vec3{0, 1.3f, 0};
    }
    v.motor.velocity = {};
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
    else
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
        Vec3 next = p.position + p.velocity * kTickDt;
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
            explode(copy, at, victim < 0 && wall.hit ? wall.normal : Vec3{});
            continue;
        }
        p.position = next;
        i++;
    }
}

void World::explode(const Projectile &p, Vec3 at, Vec3 normal)
{
    // b already travels in GameEvent. Clients use the Bullet contact normal
    // to orient the scorch mark. The damage origin stays at the same point.
    emit({EventType::Explosion, p.owner, -1, uint8_t(Weapon::Rocket), 0, at, normal});
    // The walls go first, so the blast reaches whoever was behind them.
    for (size_t i = 0; i < map_->panels.size(); i++)
    {
        const auto &wall = map_->props[size_t(map_->panels[i])];
        Vec3 d = at - wall.colliderCenter, near = wall.colliderCenter;
        for (int axis = 0; axis < 3; axis++)
        {
            Vec3 u = wall.basis.column(axis);
            float h = axis == 0 ? wall.colliderHalf.x : axis == 1 ? wall.colliderHalf.y : wall.colliderHalf.z;
            near += u * std::clamp(d.dot(u), -h, h);
        }
        if (distance(near, at) < panel::blastRadius)
        {
            hitPanel(int(i), panel::integrity);
        }
    }
    for (int j = 0; j < kMaxPlayers; j++)
    {
        auto &f = state_.fighters[j];
        if (!f.alive() || state_.allied(p.owner, j))
        {
            continue;
        }
        Vec3 center = f.chest();
        float d = distance(center, at);
        if (d >= rocket::radius || !physics_->lineOfSight(at, center))
        {
            continue;
        }
        // RocketBullet::explosion: full damage within a third of the radius,
        // then a linear falloff to the edge.
        float amount = d < rocket::radius / 3 ? rocket::fullDamage
                                              : rocket::fullDamage * (rocket::radius - d) / (2 * rocket::radius / 3);
        Vec3 push = (center - at).normalized();
        if (push.lengthSq() < .5f)
        {
            push = {0, 1, 0};
        }
        push.y = std::max(push.y, .35f);
        f.motor.velocity += push.normalized() * (rocket::knockback * (1 - d / rocket::radius));
        if (f.motor.velocity.y > 0)
        {
            f.motor.grounded = false;
        }
        bool self = j == p.owner;
        damage(p.owner, j, int(amount * (self ? rocket::selfDamageScale : 1.f)), Weapon::Rocket, center, at);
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
            commands[i].select = commands[i].squad = -1;
        }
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
}
} // namespace lb
