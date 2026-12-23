#include "client/match_presentation.hpp"
#include "client/renderer.hpp"

#include <algorithm>
#include <cmath>

namespace lb::client
{
void WeaponPresentation::kick(float amount)
{
    recoil = std::clamp(recoil + amount, 0.f, 1.f);
}

void WeaponPresentation::prepare(gfx::Frame& frame, const gfx::ViewFits& fits, presentation::World& world)
{
    if (!frame.state || frame.local < 0 || !frame.viewModel || frame.scoped)
    {
        return;
    }
    const auto& me = frame.state->fighters[size_t(frame.local)];
    if (!me.alive())
    {
        return;
    }
    if (me.holding >= 0 || frame.state->match.hauling(frame.local))
    {
        lower = 1;
        return;
    }

    const bool healer = me.gear == Gear::Beam;
    const auto& base = gfx::weaponFit(me.arsenal.current, healer);
    const auto& fit = fits[size_t(&base - gfx::guns)];
    frame.weaponPose = pose(frame, me, fit ? *fit : base);
    auto& weapon = *frame.weaponPose;
    if (!weapon.visible())
    {
        return;
    }

    if (weapon.action.weapon == Weapon::Shotgun && !healer)
    {
        if (weapon.pump > .55f && !shellOut)
        {
            shellOut = true;
            // Eject from the animated receiver, scaled for the close-up lens.
            const Vec3 port = weapon.anchor + weapon.basis * (Vec3{0, .072f, .05f} * weapon.scale);
            world.spawnCasing(port, {
                .velocity = (weapon.right * .5f + weapon.up * .22f) * gfx::kViewShrink,
                .spin = (weapon.forward * .3f + weapon.up).normalized(),
                .basis = weapon.basis,
                .size = .6f * weapon.scale,
                .gravity = 2.4f * gfx::kViewShrink
            });
        }
        else if (weapon.pump < .03f)
        {
            shellOut = false;
        }
        weapon.action.spent = shellOut;
        weapon.action.closed = true;
    }
    world.prepareCasings(frame.dt, casingBatch);
    frame.viewModelBatches = {&casingBatch, 1};
}

gfx::WeaponPose WeaponPresentation::pose(const gfx::Frame& f, const Fighter& me, const gfx::WeaponFit& gun)
{
    const auto &arsenal = me.arsenal;
    const Weapon w = arsenal.current;
    const bool healer = me.gear == Gear::Beam;
    if (w != shownWeapon || healer != shownHealer)
    {
        shownWeapon = w;
        shownHealer = healer;
        lower = 1;
    }
    // The footsteps keep a real cadence, about 1.7 a second walking and 2.8
    // running; one cycle of bob is two steps.
    const float speed = me.motor.grounded ? me.motor.velocity.flat().length() / tuning::runSpeed : 0;
    const float gaitTarget = std::min(speed, 1.4f);
    viewStride = f.instantExposure ? gaitTarget : std::lerp(viewStride, gaitTarget, 1 - std::exp(-f.dt * 7));
    if (speed > .03f)
    {
        bob = std::fmod(bob + f.dt * kPi * (1.35f + 1.45f * gaitTarget), 2 * kPi);
    }
    sway += f.dt;
    recoil = std::max(0.f, recoil - f.dt * 6);
    lower = f.instantExposure ? 0.f : std::max(0.f, lower - f.dt * 4);
    if (!f.instantExposure)
    {
        lower = std::max(lower, std::min(1.f, arsenal.switching * 4));
    }
    const auto smooth = [](float from, float to, float t) {
        float x = std::clamp((t-from)/(to-from),0.f,1.f);
        return x*x*(3-2*x);
    };
    float progress = arsenal.reloading > 0 && !healer ? std::clamp(1-arsenal.reloading/spec(w).reloadTime,0.f,1.f) : 0.f;
    float reload = smooth(0, .27f, progress) * (1-smooth(.71f, 1, progress));
    const float elapsed = std::max(0.f, spec(w).fireInterval - arsenal.cooldown);
    const float shot = !healer && arsenal.cooldown > 0 && arsenal.switching <= 0 && !f.reducedMotion
                        ? std::sin(kPi*std::min(1.f, elapsed/.076f)) : 0.f;
    const float t = elapsed/spec(w).fireInterval;
    const float cycle = !healer && arsenal.reloading<=0 && !f.reducedMotion ?
                         smooth(.25f,.51f,t)*(1-smooth(.55f,.81f,t)) : 0.f;
    const float bolt = w == Weapon::Sniper ? cycle : 0.f;
    const float pump = w == Weapon::Shotgun ? cycle : 0.f;
    const float remove = smooth(.23f,.47f,progress)*(1-smooth(.52f,.73f,progress));
    const float rack = smooth(.73f,.82f,progress)*(1-smooth(.82f,.91f,progress));
    gfx::Mechanism action;
    action.weapon = w;
    action.cycle = std::max(shot, rack);
    action.rack = rack;
    if (w == Weapon::Sniper || w == Weapon::Shotgun)
    {
        action.cycle = std::max(rack,cycle);
        action.rack = std::max(rack, smooth(.18f,.31f,t)*(1-smooth(.74f,.86f,t)));
    }
    action.reload = remove;
    action.magazine = (w == Weapon::Machine ? Vec3{.095f,-.21f,-.06f}
                         : w == Weapon::Pistol ? Vec3{.015f,-.18f,-.045f} : Vec3{.044f,-.245f,-.034f}) * remove;
    action.vent = healer && me.beam >= 0 && !f.reducedMotion ? f.time*14 : 0;
    const float blast = w == Weapon::Shotgun && !f.reducedMotion ? recoil * recoil : 0.f;
    float aimK = f.aimBlend;
    auto ease = [&](float &value, float target, float rate) {
        value = f.instantExposure ? target : std::lerp(value, target, 1 - std::exp(-f.dt * rate));
    };
    if (me.gear != Gear::Weapon)
    {
        shownGear = me.gear;
    }
    ease(viewSprint, me.motor.sprinting && me.motor.grounded ? 1.f : 0.f, 9);
    ease(viewDash, me.motor.dashTime > 0 && me.build == Build::Heavy && !f.reducedMotion ? 1.f : 0.f,
         me.motor.dashTime > 0 ? 12.f : 5.f);
    if (me.task != Task::None)
    {
        shownTask = me.task;
    }
    ease(viewWork, me.task != Task::None ? 1.f : 0.f, 10);
    ease(viewGear, me.gear != Gear::Weapon && me.gear != Gear::Beam ? 1.f : 0.f, 14);
    const float sprintK = viewSprint * (1 - aimK), workK = viewWork, gearK = viewGear * (1 - workK);
    // The view models face +Z with -X to the right, in camera space (right, up, ahead).
    const float s0 = gun.scale * 1.3f;
    const Vec3 aim{gun.sight.x * s0, -s0 * gun.sight.y, std::min(gun.sight.z, gun.hip.z)};
    Vec3 off = lerp(gun.hip, aim, aimK);
    const float bobAmount = f.reducedMotion ? 0.f : (1 - aimK * .85f) * viewStride;
    const float footfall = .5f - .5f * std::cos(2 * bob), swing = std::sin(bob);
    off.x += swing * .011f * bobAmount + std::sin(sway * .9f) * .002f*(1-aimK);
    off.y += -footfall * .013f * bobAmount + std::sin(sway * 1.3f) * .002f*(1-aimK);
    off.z -= footfall * .005f * bobAmount;
    off += Vec3{-.01f,.035f,.07f} * reload;
    off.y -= lower * .17f;
    off.z -= recoil * .053f + pump * .03f + blast * .09f;
    off += Vec3{.05f, -.12f, -.12f} * viewDash;
    off.y += blast * .045f;
    off += Vec3{-.05f, -.05f, -.03f} * bolt + Vec3{-.02f, .02f, 0} * pump;
    off += Vec3{-.01f, -.035f, .02f} * sprintK + Vec3{.02f, -.55f, -.1f} * workK + Vec3{.06f, -.31f, -.02f} * gearK;
    off.y -= footfall * .016f * sprintK * (f.reducedMotion ? 0.f : 1.f);

    const Vec3 eye{f.camera.position.x, f.camera.position.y, f.camera.position.z};
    const Vec3 target{f.camera.target.x, f.camera.target.y, f.camera.target.z};
    Vec3 fwd = (target - eye).normalized();
    Vec3 right = fwd.cross({0, 1, 0}).normalized();
    Vec3 upv = right.cross(fwd);
    // The weapon lags a little behind fast turns.
    if (lastForward.lengthSq() < .5f)
    {
        lastForward = fwd;
    }
    float decay = std::exp(-f.dt * 12);
    lagYaw = std::clamp(lagYaw * decay + (fwd - lastForward).dot(right), -.08f, .08f);
    lagPitch = std::clamp(lagPitch * decay + (fwd - lastForward).dot(upv), -.08f, .08f);
    if (f.reducedMotion)
    {
        lagYaw = lagPitch = 0;
    }
    lastForward = fwd;
    off.x -= lagYaw * .3f * (1 - aimK * .7f);
    off.y -= lagPitch * .3f * (1 - aimK * .7f);
    float tilt = recoil * .08f + reload * .09f - footfall * .03f * bobAmount - lower * .4f - .25f * sprintK - .9f * workK - .25f * gearK +
                 .12f * pump + .1f * bolt + .34f * blast - .45f * viewDash;
    Vec3 fwd2 = fwd * std::cos(tilt) + upv * std::sin(tilt);
    Vec3 up2 = upv * std::cos(tilt) - fwd * std::sin(tilt);
    const float yawIn = gun.toe * (1 - aimK) + .22f * sprintK + .2f * bolt + .1f * pump + .26f*reload + swing * .025f * bobAmount,
                roll = gun.cant * (1 - aimK) + swing * .04f * bobAmount + .42f * sprintK + .2f * gearK + .52f * bolt - .3f * pump + .08f * blast + .6f * viewDash
                       + .62f*reload;
    Vec3 right2 = right * std::cos(yawIn) + fwd2 * std::sin(yawIn);
    fwd2 = fwd2 * std::cos(yawIn) - right * std::sin(yawIn);
    Vec3 right3 = right2 * std::cos(roll) + up2 * std::sin(roll);
    up2 = up2 * std::cos(roll) - right2 * std::sin(roll);
    return {
        .gun = gun, .action = action,
        .eye = eye, .right = right, .up = upv, .forward = fwd,
        .anchor = eye + (right * off.x + upv * off.y + fwd * off.z) * gfx::kViewShrink,
        .basis = fromColumns(right3 * -1.f, up2, fwd2),
        .scale = s0 * gfx::kViewShrink, .pump = pump, .bolt = bolt,
        .reach = smooth(.06f,.23f,progress)*(1-smooth(.74f,.97f,progress)),
        .work = workK, .gear = gearK, .sway = sway,
        .shownGear = shownGear, .shownTask = shownTask
    };
}
} // namespace lb::client
