// Builds of Atraco: abilities, gadgets, grenades, and what a pilot can pick
// up and throw.
#include "sim/world.hpp"
#include <algorithm>
#include <utility>

namespace lb
{
namespace
{
Vec3 hands(const Fighter &f)
{
    return f.chest() + forwardFrom(f.yaw) * 1.15f;
}
} // namespace

// ------------------------------------------------------------------ builds --
// The one that the squad is missing.
Build World::missingBuild(int slot) const
{
    std::array<int, kBuildCount> count{};
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &f = state_.fighters[size_t(i)];
        if (i != slot && f.active && f.squad == state_.fighters[size_t(slot)].squad)
        {
            count[size_t(f.wanted)]++;
        }
    }
    Build best = Build::Medium;
    for (Build b : {Build::Heavy, Build::Light})
    {
        best = count[size_t(b)] < count[size_t(best)] ? b : best;
    }
    return best;
}

void World::equip(int slot)
{
    auto &f = state_.fighters[size_t(slot)];
    f.build = f.wanted;
    const auto &s = spec(f.build);
    f.health = f.vitality = s.health;
    f.motor.pace = s.pace;
    // One weapon a life, chosen with the build before coming out.
    if (f.bot)
    {
        f.arm = uint8_t(random_.unit() < .5f ? 0 : 1);
    }
    f.arsenal.loadout(f.arm ? s.secondary : s.primary);
    f.energy = 1;
    f.gadget = f.grenade = f.cloak = f.quiet = f.scanner = f.pingDelay = 0;
    f.gear = Gear::Weapon;
    f.beam = f.holding = -1;
    f.abilityHeld = f.loaded = false;
}

void World::changeBuild(int slot, int build, bool armed)
{
    auto &f = state_.fighters[size_t(slot)];
    if (!f.active || build >= kBuildCount)
    {
        return;
    }
    f.wanted = Build(build);
    // Before the round, what is chosen is what one holds.
    const auto &s = spec(f.wanted);
    const bool other = !f.arsenal.has(f.arm ? s.secondary : s.primary);
    if (state_.match.phase != Phase::Playing && f.alive() && (f.build != f.wanted || (armed && other)))
    {
        equip(slot);
    }
}

// ----------------------------------------------------------------- shields --
// A shot that goes in or out of a dome stops at it.
int World::domeAcross(Vec3 from, Vec3 to, Vec3 *at, int owner) const
{
    // A squad's own shots and shells pass through its domes.
    const int squad = owner >= 0 ? int(state_.fighters[size_t(owner)].squad) : -1;
    int found = -1;
    float nearest = 2;
    for (size_t i = 0; i < state_.devices.size(); i++)
    {
        const auto &d = state_.devices[i];
        if (d.kind != DeviceKind::Dome || int(d.squad) == squad)
        {
            continue;
        }
        Vec3 o = from - d.position, v = to - from;
        float a = v.lengthSq(), b = o.dot(v), c = o.lengthSq() - kit::domeRadius * kit::domeRadius;
        float h = b * b - a * c;
        if (a < 1e-8f || h <= 0)
        {
            continue;
        }
        for (float t : {(-b - std::sqrt(h)) / a, (-b + std::sqrt(h)) / a})
        {
            if (t >= 0 && t <= 1 && t < nearest)
            {
                nearest = t;
                found = int(i);
            }
        }
    }
    if (found >= 0 && at)
    {
        *at = lerp(from, to, nearest);
    }
    return found;
}

void World::hurtDome(int index, int amount)
{
    auto &d = state_.devices[size_t(index)];
    d.health = int16_t(std::max(0, d.health - amount));
    if (!d.health)
    {
        d.left = std::min(d.left, .01f);
    }
}

void World::place(Device d)
{
    if (state_.devices.size() >= 32)
    {
        state_.devices.erase(state_.devices.begin());
    }
    d.position.y = physics_->floorBelow(d.position + Vec3{0, .3f, 0}, 30);
    state_.devices.push_back(d);
}

void World::updateDevices()
{
    auto &list = state_.devices;
    for (size_t i = 0; i < list.size(); i++)
    {
        auto &d = list[i];
        d.left -= kTickDt;
        if (state_.tick % 6 == i % 6)
        {
            d.position.y = physics_->floorBelow(d.position, 40);
        }
        const bool fire = d.kind == DeviceKind::Fire;
        if ((!fire && d.kind != DeviceKind::Gas) || state_.tick % 12 != 0)
        {
            continue;
        }
        const float radius = fire ? kit::fireRadius : kit::gasRadius;
        const Device zone = d;
        for (int k = 0; k < kMaxPlayers; k++)
        {
            const auto &f = state_.fighters[size_t(k)];
            Vec3 to = f.motor.position - zone.position;
            if (f.alive() && to.flat().length() < radius && to.y > -2.5f && to.y < (fire ? 2.f : 4.5f))
            {
                damage(zone.owner, k, fire ? kit::fireDamage : kit::gasDamage, fire ? kFlames : kToxic, f.chest(),
                       zone.position);
            }
        }
    }
    for (const auto &d : list)
    {
        if (d.left <= 0 && d.kind == DeviceKind::Dome)
        {
            emit({EventType::Kit, d.owner, -1, uint8_t(KitEvent::DomeDown), 0, d.position, {}});
        }
    }
    std::erase_if(list, [](const Device &d) { return d.left <= 0; });
}

// --------------------------------------------------------------- each tick --
int WorldState::healTarget(int slot,const PhysicsWorld &physics) const
{
    const auto &f=fighters[size_t(slot)];
    Vec3 eye=f.eye(),view=forwardFrom(f.yaw,f.pitch);
    // Generous like picking things up: about 40 degrees off the sight still
    // counts, and the mate already on the beam keeps it.
    float best=.76f;
    int target=-1;
    for(int i=0;i<kMaxPlayers;++i)
    {
        const auto &o=fighters[size_t(i)];
        if(!o.alive() || !allied(slot,i)) continue;
        Vec3 to=o.chest()-eye;
        float facing=to.normalized().dot(view)+(i==f.beam?.15f:0.f);
        // Any part of the mate in sight is enough: the head over a crate,
        // the legs under a rail, a shoulder past a corner.
        auto seen=[&]{
            const Vec3 right=forwardFrom(o.yaw).cross({0,1,0}).normalized()*.4f;
            for(Vec3 part:{o.chest(),o.eye(),o.motor.position+Vec3{0,.35f,0},o.chest()+right,o.chest()-right})
                if(physics.lineOfSight(eye,part)) return true;
            return false;
        };
        if(to.lengthSq()<kit::beamReach*kit::beamReach && facing>best && seen())
        {
            best=facing;
            target=i;
        }
    }
    return target;
}

// A scan is a one-off reading, never a live position feed. Moving after
// the pulse breaks contact; active camouflage masks the signal entirely.
void World::scan(int slot)
{
    auto &f=state_.fighters[size_t(slot)];
    f.scanner=kit::scannerDelay;
    f.cloak=f.protection=0;
    int count=0;
    for(int i=0;i<kMaxPlayers;++i)
    {
        const auto &other=state_.fighters[size_t(i)];
        Vec3 d=other.chest()-f.chest();
        if(i==slot || !other.alive() || other.squad==f.squad || other.cloak>0 ||
           d.lengthSq()>kit::scannerRange*kit::scannerRange) continue;
        ++count;
        emit({EventType::Kit,int8_t(slot),int8_t(i),uint8_t(KitEvent::Contact),f.squad,other.chest(),{}});
    }
    emit({EventType::Kit,int8_t(slot),-1,uint8_t(KitEvent::Scan),int16_t(count),f.chest(),{}});
}

void World::updateKit(int slot, const Command &c)
{
    auto &f = state_.fighters[size_t(slot)];
    const auto &build = spec(f.build);
    f.gadget = std::max(0.f, f.gadget - kTickDt);
    f.grenade = std::max(0.f, f.grenade - kTickDt);
    f.cloak = std::max(0.f, f.cloak - kTickDt);
    f.scanner=std::max(0.f,f.scanner-kTickDt);
    f.pingDelay=std::max(0.f,f.pingDelay-kTickDt);
    if(c.ping && f.pingDelay<=0)
    {
        f.pingDelay=kit::pingDelay;
        Vec3 end=f.eye()+forwardFrom(f.yaw,f.pitch)*85.f;
        auto hit=physics_->raycast(f.eye(),end);
        emit({EventType::Kit,int8_t(slot),-1,uint8_t(KitEvent::Ping),f.squad,hit.hit?hit.point:end,{}});
    }
    f.quiet = std::min(60.f, f.quiet + kTickDt);
    if (f.quiet > kit::regenDelay && f.health < f.vitality)
    {
        f.health++;
    }
    const bool busy = state_.match.hauling(slot) || f.holding >= 0;
    f.loaded = busy;

    if (f.build == Build::Medium)
    {
        int best = -1;
        if (c.ability && !c.use && !busy && f.energy > (f.beam >= 0 ? 0.f : kit::beamStart)) // on a zipline too
        {
            // A mate at full health stays on the beam; the health just tops out.
            best=state_.healTarget(slot,*physics_);
        }
        f.beam = int8_t(best);
        if (best >= 0)
        {
            auto &o = state_.fighters[size_t(best)];
            o.health = int16_t(std::min<int>(o.vitality, o.health + int(kit::beamHeal * kTickDt + .5f)));
            const bool full = o.health >= o.vitality;
            f.energy = std::max(0.f, f.energy - build.cost * kTickDt * (full ? .5f : 1.f));
            f.protection = 0;
        }
        else
        {
            f.energy = std::min(1.f, f.energy + build.recharge * kTickDt);
        }
    }
    if (f.build == Build::Heavy && f.motor.dashTime > 0)
    {
        updateCharge(slot);
    }
    if (c.grab)
    {
        f.holding >= 0 ? toss(slot, 3.f) : grab(slot);
    }
    if (busy || f.holding >= 0 || f.motor.zip >= 0 || c.grab || c.use || f.beam>=0 || f.motor.dashTime>0)
    {
        return;
    }
    if (c.gadget && f.gadget <= 0)
    {
        useGadget(slot);
    }
    else if (c.grenade && f.grenade <= 0)
    {
        lob(slot);
    }

}

void World::useGadget(int slot)
{
    auto &f = state_.fighters[size_t(slot)];
    f.gadget = spec(f.build).gadgetDelay;
    Device d{DeviceKind::Pad, int8_t(slot), f.squad};
    KitEvent what = KitEvent::Cloak;
    if (f.build == Build::Light)
    {
        f.cloak = kit::cloakTime;
    }
    else if (f.build == Build::Medium)
    {
        what = KitEvent::Pad;
        // Two steps ahead, or at the feet against a wall or a ledge.
        Vec3 from = f.motor.position + Vec3{0, 1, 0}, ahead = from + forwardFrom(f.yaw) * 2.6f;
        const bool room =
            physics_->lineOfSight(from, ahead) && physics_->raycast(ahead, ahead - Vec3{0, 2.2f, 0}).hit;
        d.position = room ? ahead : from;
        d.left = kit::padTime;
        std::erase_if(state_.devices, [&](const Device &o) { return o.kind == DeviceKind::Pad && o.owner == slot; });
        place(d);
    }
    else
    {
        // Thrown like a grenade: it opens where it comes to rest.
        launch(slot, Shell::Dome, kit::domeToss, 4.5f);
        return;
    }
    emit({EventType::Kit, int8_t(slot), -1, uint8_t(what), 0, f.build == Build::Light ? f.motor.position : d.position,
          {}});
}

void World::launch(int slot, Shell kind, float speed, float lift)
{
    auto &f = state_.fighters[size_t(slot)];
    f.protection = f.cloak = 0;
    Vec3 eye = f.eye(), dir = forwardFrom(f.yaw, f.pitch);
    Projectile p;
    p.id = state_.nextProjectile++;
    state_.nextProjectile += !state_.nextProjectile;
    p.owner = int8_t(slot);
    p.kind = kind;
    auto wall = physics_->sweepSphere(eye, eye + dir * .9f, .25f);
    p.position = wall.hit ? lerp(eye, wall.point, .7f) : eye + dir * .9f;
    p.velocity = dir * speed + Vec3{0, lift, 0} + f.motor.velocity.flat() * .35f;
    state_.projectiles.push_back(p);
    emit({EventType::Kit, int8_t(slot), -1, uint8_t(KitEvent::Lob), int16_t(p.kind), p.position, p.velocity});
}

void World::lob(int slot)
{
    auto &f = state_.fighters[size_t(slot)];
    const auto &build = spec(f.build);
    f.grenade = build.grenadeDelay;
    launch(slot, build.shell, kit::lobSpeed, kit::lobLift);
}

// The charge of the heavy build goes through walls and whoever is there.
void World::updateCharge(int slot)
{
    auto &f = state_.fighters[size_t(slot)];
    const Vec3 ahead = f.motor.dash.normalized();
    f.protection = f.cloak = 0;
    if (state_.tick % 2 == 0)
    {
        for (float height : {1.1f, 3.f})
        {
            breakAround(f.motor.position + Vec3{0, height, 0} + ahead * 1.5f, 1.45f, false);
        }
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        auto &o = state_.fighters[size_t(i)];
        Vec3 to = o.motor.position - f.motor.position;
        if (i == slot || !o.alive() || state_.allied(slot, i) || (rammed_[size_t(slot)] >> i & 1) ||
            std::abs(to.y) > 3 || to.flat().length() > 2.9f || to.flat().dot(ahead) < -.3f)
        {
            continue;
        }
        rammed_[size_t(slot)] |= uint16_t(1u << i);
        o.motor.velocity = ahead * 21.f + Vec3{0, 11, 0};
        o.motor.grounded = false;
        o.motor.dashTime = 0;
        o.motor.zip = -1;
        emit({EventType::Kit, int8_t(slot), int8_t(i), uint8_t(KitEvent::Ram), 0, o.chest(), ahead});
        damage(slot, i, kit::chargeDamage, kCharged, o.chest(), f.eye());
    }
}

// ------------------------------------------------------- pick up and throw --
int WorldState::grabbable(int slot,const PhysicsWorld &physics) const
{
    const auto &f = fighters[size_t(slot)];
    if (match.hauling(slot) || f.holding>=0 || !f.alive() || f.motor.zip>=0 || f.motor.dashTime>0)
    {
        return -1;
    }
    // Whatever lies roughly where the pilot looks: nearer and more central
    // wins, but the sight need not be right on it.
    const Vec3 view = forwardFrom(f.yaw, f.pitch), eye = f.eye();
    float best = 1e9f;
    int found = -1;
    auto consider = [&](Vec3 at, int id) {
        Vec3 to = at - f.motor.position;
        float d = to.flat().length();
        const Vec3 aim = at + Vec3{0, id < Fighter::kBarrel ? .65f : .3f, 0};
        const float facing = (aim - eye).normalized().dot(view), flatFacing = to.flat().normalized().dot(forwardFrom(f.yaw));
        if (std::abs(to.y) > 3.4f || d > kit::grabReach || (d > 1.6f && facing < .55f && flatFacing < .75f))
        {
            return;
        }
        // Nearest to the sight in the horizontal plane; distance only breaks
        // ties (and anything at the pilot's feet counts as straight ahead).
        const float off = d < .8f ? 0.f : std::acos(std::clamp(flatFacing, -1.f, 1.f));
        const float score = off + d * .02f;
        if (score < best && (physics.lineOfSight(f.chest(), aim) || physics.lineOfSight(eye, aim)))
        {
            best = score;
            found = id;
        }
    };
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &o = fighters[size_t(i)];
        const bool taken = std::any_of(fighters.begin(), fighters.end(),
                                       [&](const Fighter &p) { return p.holding == i; });
        if (o.active && !o.alive() && allied(slot, i) && !taken)
        {
            consider(o.motor.position, i);
        }
    }
    {
        for(int i=0;i<heist::loots;++i)
        {
            const auto &loot=match.heist.loot[size_t(i)];
            if(loot.status==LootStatus::Loose) consider(loot.position,Fighter::kLoot+i);
        }
    }
    for (size_t i = 0; i < canisters.size(); i++)
    {
        const auto &b = canisters[i];
        if (b.status == CanisterStatus::Resting || b.status == CanisterStatus::Flying)
        {
            consider(b.position, Fighter::kBarrel + int(i));
        }
    }
    return found;
}

void World::grab(int slot)
{
    auto &f=state_.fighters[size_t(slot)];
    int found=state_.grabbable(slot,*physics_);
    if (found < 0)
    {
        return;
    }
    if(found>=Fighter::kLoot && found<Fighter::kBarrel)
    {
        int box=found-Fighter::kLoot;
        if(lastHolder_[box]!=slot || !holderDelay_[box]) takeLoot(box,slot);
        return;
    }
    f.holding = int8_t(found);
    f.gear = Gear::Weapon;
    f.loaded = true;
    f.protection = f.cloak = 0;
    f.beam = -1;
    throwArmed_[size_t(slot)] = false;
    if (found >= Fighter::kBarrel)
    {
        auto &b = state_.canisters[size_t(found - Fighter::kBarrel)];
        b.status = CanisterStatus::Held;
        b.velocity = {};
        b.culprit = int8_t(slot);
    }
    emit({EventType::Kit, int8_t(slot), found < Fighter::kBarrel ? int8_t(found) : int8_t(-1), uint8_t(KitEvent::Grab),
          int16_t(found), f.chest(), {}});
}

void World::toss(int slot, float speed)
{
    auto &f = state_.fighters[size_t(slot)];
    const int what = std::exchange(f.holding, int8_t(-1));
    f.loaded = false;
    if (what < 0)
    {
        return;
    }
    Vec3 chest = f.chest(), out = hands(f);
    auto wall = physics_->sweepSphere(chest, out, canister::radius);
    Vec3 from = wall.hit ? lerp(chest, wall.point, .8f) : out;
    Vec3 velocity;
    if (speed > 0)
    {
        velocity = forwardFrom(f.yaw, f.pitch) * speed + Vec3{0, speed > 5 ? 4.f : 0.f, 0} +
                   f.motor.velocity.flat() * .5f;
    }
    if (what < Fighter::kBarrel)
    {
        auto &o = state_.fighters[size_t(what)];
        o.motor.position = from - Vec3{0, .7f, 0};
        o.motor.velocity = velocity;
    }
    else
    {
        auto &b = state_.canisters[size_t(what - Fighter::kBarrel)];
        b.status = CanisterStatus::Flying;
        b.position = from;
        b.velocity = velocity;
        b.culprit = int8_t(speed > 5 ? slot : -1);
    }
    emit({EventType::Kit, int8_t(slot), what < Fighter::kBarrel ? int8_t(what) : int8_t(-1), uint8_t(KitEvent::Toss),
          int16_t(what), from, velocity});
}

// The figures of the fallen, and everything in somebody's hands.
void World::updateFallen()
{
    for (int i = 0; i < kMaxPlayers; i++)
    {
        auto &f = state_.fighters[size_t(i)];
        if (f.holding < 0)
        {
            continue;
        }
        const bool figure = f.holding < Fighter::kBarrel;
        if (figure && state_.fighters[size_t(f.holding)].alive())
        {
            f.holding = -1; // back on their own feet
            f.loaded = false;
        }
        else if (!f.alive())
        {
            toss(i, 0);
        }
        else if (figure)
        {
            auto &o = state_.fighters[size_t(f.holding)];
            o.motor.position = hands(f) - Vec3{0, .9f, 0};
            o.motor.velocity = {};
        }
        else
        {
            state_.canisters[size_t(f.holding - Fighter::kBarrel)].position = hands(f) + Vec3{0, .25f, 0};
        }
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        auto &f = state_.fighters[size_t(i)];
        const bool carried = std::any_of(state_.fighters.begin(), state_.fighters.end(),
                                         [&](const Fighter &p) { return p.holding == i; });
        if (!f.active || f.alive() || carried || f.motor.position.y < physics_->killHeight())
        {
            continue;
        }
        Vec3 centre = f.motor.position + Vec3{0, .55f, 0};
        tumble(centre, f.motor.velocity, .5f, .25f);
        f.motor.position = centre - Vec3{0, .55f, 0};
    }
}
} // namespace lb
