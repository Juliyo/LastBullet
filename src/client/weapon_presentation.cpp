#include "client/match_presentation.hpp"
#include "client/renderer.hpp"
#include <utility>

#include <algorithm>
#include <cmath>

namespace lb::client
{
namespace
{
constexpr int kHealer = int(kWeaponCount); // after the weapons, in guns[]
constexpr float kPutAway = .09f;           // the last weapon goes down before the next one comes up
constexpr size_t kCasings = 24;

Vec3 vv(Vector3 v)
{
    return {v.x, v.y, v.z};
}
// Out of the back of the hand and along the fingers, as a rotation of it.
Mat3 facing(Vec3 back, Vec3 fingers)
{
    const Vec3 y = back.normalized(), z = (fingers - y * fingers.dot(y)).normalized();
    return fromColumns(y.cross(z), y, z);
}
} // namespace

void WeaponPresentation::fired(Weapon weapon)
{
    viewModel.shot(weapon);
    ejected++;
}

void WeaponPresentation::inspect()
{
    viewModel.inspect();
}

std::vector<gfx::Foley> WeaponPresentation::foley()
{
    return std::exchange(viewModel.heard, {});
}

void WeaponPresentation::prepare(gfx::Frame &frame, const gfx::ViewFits &fits, presentation::World &world)
{
    tip.reset();
    if (!frame.state || frame.local < 0 || !frame.viewModel || frame.scoped)
    {
        return;
    }
    const auto &me = frame.state->fighters[size_t(frame.local)];
    // With a load in the hands there is no weapon to see: Renderer draws the fist.
    if (!me.alive() || me.holding >= 0 || frame.state->match.hauling(frame.local))
    {
        return;
    }
    const int wanted = me.gear == Gear::Beam ? kHealer : int(me.arsenal.current);
    const auto &fit = fits[size_t(wanted)];
    frame.weaponPose = pose(frame, me, wanted, fit ? *fit : gfx::guns[size_t(wanted)]);
    if (!frame.weaponPose)
    {
        return;
    }
    tip = frame.weaponPose->muzzle;
    if (!frame.weaponPose->visible())
    {
        return; // the shells in flight wait with it
    }
    eject(frame, *frame.weaponPose, world);
    if (casings.empty())
    {
        casings.resize(std::size(gfx::guns));
        for (size_t i = 0; i < casings.size(); i++)
        {
            casings[i].modelPath = gfx::viewModelPath(int(i));
            casings[i].part = int(gfx::GunPart::Shell);
        }
    }
    world.prepareCasings(frame.dt, frame.weaponPose->eye, casings);
    frame.viewModelBatches = casings;
}

// Empty brass, thrown out of the port and falling. It is kept from the eye, in
// the directions of the world: it stays behind a turn, not behind a step.
void WeaponPresentation::eject(const gfx::Frame &f, const gfx::WeaponPose &weapon, presentation::World &world)
{
    constexpr float k = gfx::kViewShrink;
    const auto &port = gfx::movesOf(weapon.held)->port;
    const auto &gun = weapon.pose.gun;
    for (; ejected > 0; ejected--)
    {
        const size_t flying = world.casings();
        if (!port || flying > kCasings)
        {
            continue;
        }
        const float wild = std::sin(f.time * 977.f + float(flying) * 2.3f);
        world.spawnCasing(weapon.camera * (gun.point(*port * weapon.pose.scale) * k),
                          {.velocity = weapon.camera * (gun.basis * Vec3{-2.3f - .4f * wild, 1.5f + .35f * wild, -.35f + .3f * wild}) * k,
                           .spin = Vec3{.3f * wild, 1, .4f}.normalized(),
                           .basis = weapon.camera * gun.basis,
                           .size = weapon.pose.scale * k,
                           .gravity = 9.8f * k,
                           .batch = weapon.held});
    }
}

std::optional<gfx::WeaponPose> WeaponPresentation::pose(const gfx::Frame &f, const Fighter &me, int wanted, const gfx::WeaponFit &fit)
{
    const auto &a = me.arsenal;
    int held = wanted;
    if (!inHands || f.instantExposure || held == *inHands || !gfx::movesOf(*inHands) || putAway + f.dt >= kPutAway)
    {
        inHands = held;
        putAway = 0;
    }
    else
    {
        putAway += f.dt;
        held = *inHands;
    }
    const bool beaming = held == kHealer;
    const gfx::GunMoves *moves = gfx::movesOf(held);
    if (!moves)
    {
        return {};
    }
    const Vec3 eye = vv(f.camera.position), ahead = (vv(f.camera.target) - eye).normalized();
    const Vec3 right = ahead.cross({0, 1, 0}).normalized(), above = right.cross(ahead);
    const Mat3 camera = fromColumns(right * -1.f, above, ahead);

    auto ease = [&](float &value, float target, float rate) {
        value = f.instantExposure ? target : std::lerp(value, target, 1 - std::exp(-f.dt * rate));
    };
    if (me.gear != Gear::Weapon)
    {
        shownGear = me.gear;
    }
    if (me.task != Task::None)
    {
        shownTask = me.task;
    }
    ease(viewDash, me.motor.dashTime > 0 && me.build == Build::Heavy && !f.reducedMotion ? 1.f : 0.f, me.motor.dashTime > 0 ? 12.f : 5.f);
    ease(viewWork, me.task != Task::None ? 1.f : 0.f, 10);
    ease(viewGear, me.gear != Gear::Weapon && me.gear != Gear::Beam ? 1.f : 0.f, 14);

    gfx::ViewInput in;
    in.dt = f.dt;
    in.time = f.time;
    in.weapon = beaming ? a.current : Weapon(held);
    in.leaving = putAway / kPutAway;
    in.build = me.build;
    in.fit = held == wanted ? fit : gfx::guns[size_t(held)];
    in.aim = beaming ? 0.f : f.aimBlend;
    in.reloading = a.reloading > 0 && !beaming;
    in.progress = in.reloading ? std::clamp(1 - a.reloading / spec(a.current).reloadTime, 0.f, 1.f) : 0.f;
    in.empty = !beaming && a.clip[size_t(a.current)] == 0;
    // The emitter gathers speed as it heals, and runs down.
    ease(beamRate, beaming && me.beam >= 0 ? 1.f : 0.f, 7);
    beamTurn = std::fmod(beamTurn + f.dt * (f.reducedMotion ? 0.f : beaming ? .7f + 15.f * beamRate : 0.f), 2 * kPi);
    in.spin = beamTurn;
    in.pull = beaming ? beamRate : 0.f;
    in.switching = a.switching;
    in.sprinting = me.motor.sprinting;
    in.grounded = me.motor.grounded;
    const Vec3 v = me.motor.velocity, flat = Vec3{ahead.x, 0, ahead.z}.normalized();
    in.velocity = {-v.dot(right), v.y, v.dot(flat)};
    in.yaw = std::atan2(-ahead.x, -ahead.z);
    in.pitch = std::asin(std::clamp(ahead.y, -1.f, 1.f));
    in.gear = viewGear * (1 - viewWork);
    in.work = viewWork;
    in.dash = viewDash;
    in.calm = f.reducedMotion;
    in.still = f.instantExposure;

    gfx::WeaponPose out;
    out.held = held;
    out.pose = viewModel.update(in, *moves);
    out.eye = eye;
    out.camera = camera;
    out.work = viewWork;
    out.screen = moves->screen;
    // The flash is drawn in the world, through the camera's own lens.
    const float lens = std::tan(f.camera.fovy * .5f * DEG2RAD) / std::tan(gfx::kViewLens * .5f * DEG2RAD);
    Vec3 muzzle = out.pose.gun.point(moves->muzzle * out.pose.scale);
    muzzle = muzzle * (.95f / std::max(muzzle.z, .2f));
    out.muzzle = camera * Vec3{muzzle.x * lens, muzzle.y * lens, muzzle.z};
    if (in.gear > .02f && (shownGear == Gear::Grenade || shownGear == Gear::Gadget))
    {
        carry(f, me, in.gear, out);
    }
    if (viewWork > .02f)
    {
        work(f, me, in.gear, out);
    }
    return out;
}

// Something in the left hand: a grenade or a device, held up from below.
void WeaponPresentation::carry(const gfx::Frame &f, const Fighter &me, float shown, gfx::WeaponPose &out) const
{
    const auto &device = gfx::deviceFit(me.build, shownGear);
    const float rise = 1 - shown, drift = f.reducedMotion ? 0.f : std::sin(f.time * 2.15f);
    const bool wide = &device == &gfx::pad;
    gfx::ArmPose &arm = out.pose.arm[0];
    arm.shown = true;
    // The palm under it, the fingers round it.
    arm.turn = facing({.42f, -.80f, -.10f}, {-.50f, .18f, .85f}) * Mat3::rotationX(-.5f * rise);
    static const gfx::Fingers ball = gfx::curled(26, 44, 46, 48, 50, 5), flatHand = gfx::curled(10, 18, 18, 20, 24, 6);
    arm.fingers = wide ? flatHand : ball;
    const Vec3 at{.150f, -.135f - .30f * rise + .004f * drift, .400f};
    arm.wrist = at - arm.turn * (Vec3{-.004f, wide ? -.040f : -.052f, .088f} * out.pose.hand);
    arm.elbow = arm.wrist - (arm.turn.column(2) * .45f + Vec3{-.25f, .50f, .62f}).normalized() * .33f;
    out.device = {&device, at, Mat3::rotationZ(-.22f + .4f * rise) * Mat3::rotationY(-.74f) * Mat3::rotationX(wide ? -.55f : .12f)};
}

// Hands on a job: the right one held out, open, its palm to the work.
void WeaponPresentation::work(const gfx::Frame &f, const Fighter &me, float gear, gfx::WeaponPose &out) const
{
    const float rise = 1 - viewWork, phase = f.reducedMotion ? 0.f : float(me.taskTicks) * kTickDt;
    const float beat = std::pow(std::max(0.f, std::sin(phase * (shownTask == Task::Revive ? 9.f : 6.f))), 3.f);
    const auto &s = *f.state;
    Vec3 target = out.eye + out.camera.column(2) * 3.f - out.camera.column(1) * 1.5f;
    if (shownTask == Task::Revive && me.patient >= 0)
    {
        target = s.fighters[size_t(me.patient)].motor.position + Vec3{0, .6f, 0};
    }
    else if (shownTask == Task::Vault)
    {
        target = s.vault(*f.map, me.box).position + Vec3{0, 1.2f, 0};
    }
    else if (shownTask == Task::Station)
    {
        target = s.match.heist.loot[size_t(me.box)].position + Vec3{0, .5f, 0};
    }
    Vec3 way = out.camera.transposed() * (target - out.eye);
    way = way.lengthSq() > 1e-4f ? way.normalized() : Vec3{0, -.6f, .8f};
    way.z = std::max(way.z, .35f);
    way.x = std::clamp(way.x, -.5f, .5f);
    out.palmWay = way.normalized();
    gfx::ArmPose &arm = out.pose.arm[1];
    arm.shown = true;
    arm.turn = facing(out.palmWay * -1.f, {.15f, 1, .25f + .1f * beat});
    arm.fingers = gfx::curled(4 + 6 * beat, 6 + 8 * beat, 5 + 8 * beat, 8 + 8 * beat, 12 + 8 * beat, 7);
    const float drift = f.reducedMotion ? 0.f : std::sin(phase * 1.7f);
    out.palm = {-.140f, -.085f - .34f * rise + .006f * drift, .46f + .022f * beat};
    arm.wrist = out.palm - arm.turn * (Vec3{0, -.02f, .07f} * out.pose.hand);
    arm.elbow = arm.wrist - Vec3{.18f, .72f, .60f}.normalized() * .33f;
    out.pose.arm[0].shown = out.pose.arm[0].shown && gear > .02f;
}
} // namespace lb::client
