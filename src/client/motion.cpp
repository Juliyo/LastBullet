#include "client/motion.hpp"
#include <cmath>

namespace lb::gfx
{
namespace
{
using namespace rig;
constexpr Vec3 up{0, 1, 0}, forward{0, 0, -1};

float ease(float x)
{
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3 - 2 * x);
}
Mat3 columns(Vec3 x, Vec3 y, Vec3 z)
{
    return {{{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}}};
}
Mat3 inverse(const Mat3 &m)
{
    return columns({m.m[0][0], m.m[0][1], m.m[0][2]}, {m.m[1][0], m.m[1][1], m.m[1][2]},
                   {m.m[2][0], m.m[2][1], m.m[2][2]});
}
Mat3 alignY(Vec3 upAxis, Vec3 across)
{
    Vec3 y = upAxis.normalized();
    Vec3 z = across.cross(y);
    if (z.lengthSq() < 1e-6f)
    {
        z = (std::abs(y.y) < .8f ? up : forward).cross(y);
    }
    z = z.normalized();
    return columns(y.cross(z), y, z);
}
Mat3 rotation(const Mat3 &a, const Mat3 &b, float t)
{
    // Adjacent keys are much less than a half-turn apart. Preserve twist
    // around the limb, never shear or scale a Bullet frame during a blend.
    Vec3 y = lerp(a.column(1), b.column(1), t);
    if (y.lengthSq() < 1e-6f)
    {
        y = a.column(1);
    }
    return alignY(y, lerp(a.column(0), b.column(0), t));
}
Pose mixPoses(const Pose &a, const Pose &b, float t)
{
    if (t <= 0)
    {
        return a;
    }
    if (t >= 1)
    {
        return b;
    }
    Pose out;
    for (size_t i = 0; i < out.size(); ++i)
    {
        out[i] = {lerp(a[i].centre, b[i].centre, t), rotation(a[i].basis, b[i].basis, t),
                  lerp(a[i].pivot, b[i].pivot, t), std::lerp(a[i].length, b[i].length, t)};
    }
    return out;
}
Pose sample(std::span<const Pose> keys, float phase, bool loop)
{
    int n = int(keys.size());
    float p = loop ? (phase - std::floor(phase)) * float(n) : std::clamp(phase, 0.f, 1.f) * float(n - 1);
    int first = std::min(n - 1, int(p));
    auto key = [&](int i) -> const Pose & { return keys[loop ? (i + n) % n : std::clamp(i, 0, n - 1)]; };
    float t = p - float(first);
    const auto &a = key(first), &b = key(first + 1);
    Pose out = mixPoses(a, b, t);
    // Periodic cubic tangents round off the uneven last step of the old run.
    if (loop)
    {
        const auto &prev = key(first - 1), &next = key(first + 2);
        auto cubic = [&](Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3) {
            return lerp(p1, p2, ease(t)) + ((p2 - p0) * (1 - t) - (p3 - p1) * t) * (.5f * t * (1 - t));
        };
        for (size_t i = 0; i < out.size(); ++i)
        {
            out[i].centre = cubic(prev[i].centre, a[i].centre, b[i].centre, next[i].centre);
            out[i].pivot = cubic(prev[i].pivot, a[i].pivot, b[i].pivot, next[i].pivot);
        }
    }
    return out;
}
void transform(Segment &part, const Mat3 &r, Vec3 origin)
{
    part.centre = origin + r * part.centre;
    part.pivot = origin + r * part.pivot;
    part.basis = r * part.basis;
}

// Solve the joint in the plane defined by the target and the bend pole.
// Rebuild both segments from the same joint to avoid gaps at knees/elbows.
void solve(Segment &a, Segment &b, Vec3 root, Vec3 end, Vec3 pole)
{
    Vec3 span = end - root;
    float d = std::max(.001f, span.length());
    Vec3 axis = span / d;
    Vec3 normal = pole - axis * pole.dot(axis);
    if (normal.lengthSq() < 1e-5f)
    {
        normal = axis.cross(a.basis.column(0));
    }
    float along = std::clamp((a.length * a.length - b.length * b.length + d * d) / (2 * d), .12f * d, .88f * d);
    float height = std::sqrt(std::max(.0016f, a.length * a.length - along * along));
    Vec3 mid = root + axis * along + normal.normalized() * height;
    auto spanBone = [](Segment &s, Vec3 start, Vec3 stop) {
        s.pivot = start;
        s.centre = (start + stop) * .5f;
        // Transport the authored roll along the shortest rotation between
        // axes. Projecting the old X onto the new plane can flip a bracer
        // when the forearm flexes past 90 degrees.
        Vec3 from = s.basis.column(1), to = (start - stop).normalized();
        Vec3 x = s.basis.column(0), v = from.cross(to);
        if (float k = 1 + from.dot(to); k > .0001f)
        {
            x += v.cross(x) + v.cross(v.cross(x)) / k;
        }
        s.basis = alignY(to, x);
        s.length = distance(start, stop);
    };
    spanBone(a, root, mid);
    spanBone(b, mid, end);
}

// Raycast at the sole, not the capsule centre. Tilt the planted boot with
// a walkable ramp. Keep toe roll and full lift during the airborne swing.
void contact(Segment &boot, Vec3 feet, Mat3 facing, const PhysicsWorld *physics, float weight)
{
    if (weight <= .001f)
    {
        return;
    }
    Vec3 normal = up;
    float dy = 0;
    if (physics)
    {
        Vec3 at = feet + facing * boot.pivot.flat();
        auto hit = physics->raycast(at + up * .86f, at - up * .98f);
        if (!hit.hit || hit.normal.y < tuning::walkableNormal)
        {
            return;
        }
        normal = inverse(facing) * hit.normal;
        dy = hit.point.y - feet.y;
    }
    float planted = 1 - ease((boot.pivot.y - .245f) / .34f);
    Mat3 level = alignY(normal, boot.basis.column(0).flat());
    boot.basis = rotation(boot.basis, level, weight * planted);
    float ankle = 9.9f * scale / std::max(normal.y, .65f);
    float offset = std::lerp(boot.pivot.y, ankle, planted) + dy;
    boot.pivot.y = std::lerp(boot.pivot.y, offset, weight);
}
} // namespace
rig::Pose blendPoses(const rig::Pose &a, const rig::Pose &b, float t)
{
    return mixPoses(a, b, t);
}

Gait PilotMotion::gait(bool armed) const
{
    Gait g;
    g.run = run;
    g.sprint = sprint;
    g.flight = flight;
    g.arc = arc;
    g.crouch = work * (1 - flight);
    g.pitch = pitch;
    g.aim = aim;
    g.lowered = lowered;
    g.travel = travel;
    g.speed = speed;
    g.armed = armed;
    g.yaw = yaw;
    g.turn = turn;
    g.velocity = drift;
    g.rise = velocity.y;
    g.landed = landing;
    g.kick = kickAge;
    g.recoil = kickback;
    g.blow = blow;
    g.kneel = kneel;
    g.reload = loading;
    g.dry = dry;
    g.draw = draw;
    if (kneel)
    {
        g.crouch = 0;
    }
    return g;
}

Mount PilotMotion::animate(const PilotTracks &tracks, const Fighter &pilot, bool onGround, bool hauling,
                           const PhysicsWorld *physics, float time, float dt, int slot, rig::Pose &out)
{
    using namespace rig;
    const auto &m = pilot.motor;
    auto facing = Mat3::rotationY(-pilot.yaw);
    auto local = inverse(facing);
    Vec3 v = local * m.velocity.flat();
    speed = v.length();
    Vec3 displacement = m.position - position;
    bool reset = !started || portal != pilot.portalTurn || displacement.lengthSq() > 36 || dt > .25f;
    dt = std::clamp(dt, 0.f, .1f);
    auto smooth = [&](float &value, float target, float rate) {
        value = reset ? target : std::lerp(value, target, 1 - std::exp(-dt * rate));
        if (std::abs(value - target) < .0001f)
        {
            value = target;
        }
    };
    float seed = float(slot + 1) * 1.655f;
    landAge += dt;
    landing = 0;
    kickAge += dt;
    throwAge += dt;
    if (reset)
    {
        phase = .1f + float(slot) * .19f;
        landAge = kickAge = throwAge = 1;
    }
    else
    {
        if (onGround && !grounded)
        {
            landAge = 0;
            landForce = std::clamp(-velocity.y / 19.f, .23f, 1.f);
            landing = landForce;
        }
        if (!onGround && !usedJump && m.airJumpUsed)
        {
            kickAge = 0;
        }
        if (wasHauling && !hauling && pilot.alive())
        {
            throwAge = 0; // thrown or dropped: the arms follow through
        }
        // A stride tracks distance, including interpolated network motion.
        // Bound corrections so a late snapshot cannot spin through a cycle.
        float step = std::min(displacement.flat().length(), dt * (speed + 3));
        if (onGround)
        {
            phase += step / 5.65f;
        }
        phase -= std::floor(phase);
    }
    Vec3 accel = reset || dt <= .0001f ? Vec3{} : (local * (m.velocity - velocity).flat()) / dt;
    float rate = reset || dt <= .0001f ? 0.f : wrapAngle(pilot.yaw - yaw) / dt;
    smooth(turn, std::clamp(rate * .045f, -.21f, .21f), 11);
    smooth(pitch, std::clamp(pilot.pitch, -1.02f, 1.08f), 18);
    smooth(run, ease((speed - .65f) / 10.f), onGround ? 14.f : 6.f);
    smooth(flight, onGround ? 0.f : 1.f, onGround ? 23.f : 14.f);
    // A redirect reverses vertical velocity in a single simulation tick.
    // Keep progressing through the hanging pose while the new kick plays.
    float airborneKey = .5f - .46f * std::tanh(m.velocity.y / 12.f);
    if (m.airJumpUsed)
    {
        airborneKey = std::max(.49f, airborneKey);
    }
    if (reset || (onGround && flight < .02f))
    {
        arc = onGround ? .08f : airborneKey;
    }
    else if (!onGround)
    {
        arc += std::clamp(airborneKey - arc, -1.13f * dt, 1.36f * dt);
    }
    smooth(aim, pilot.aiming ? 1.f : 0.f, 12.f);
    smooth(ready, pilot.arsenal.switching > 0 ? 1.f : 0.f, 15.f);
    // Walking or running the weapon rides low against the chest; it comes
    // up at once to aim or shoot and settles back a moment after.
    const bool shooting = pilot.aiming || pilot.arsenal.cooldown > 0 || pilot.arsenal.reloading > 0;
    smooth(lowered, shooting ? 0.f : ease((speed - .4f) / 2.6f), shooting ? 16.f : 5.f);
    smooth(bank, std::clamp(-v.x * .0085f - accel.x * .00125f - turn * .4f, -.26f, .26f), 10);
    smooth(lean, std::clamp(v.z * .003f + accel.z * .0015f, -.21f, .15f), 9);
    smooth(sprint, m.sprinting && onGround ? 1.f : 0.f, 8);
    smooth(work, pilot.task != Task::None ? 1.f : 0.f, 9);
    smooth(haul, hauling ? 1.f : 0.f, 10);
    smooth(rush, m.dashTime > 0 ? 1.f : 0.f, 16);
    smooth(gear, pilot.gear != Gear::Weapon && pilot.gear != Gear::Beam && !hauling ? 1.f : 0.f, 12);
    wasHauling = hauling;
    drift = v;
    kneel = pilot.task == Task::Revive;
    // A round leaves when the wait for the next one starts again.
    kickback *= std::exp(-dt * 13.f);
    if (!reset && pilot.arsenal.cooldown > nextShot + .02f && pilot.arsenal.switching <= 0)
    {
        kickback = std::min(1.6f, kickback + 1);
    }
    nextShot = pilot.arsenal.cooldown;
    const auto &held = pilot.arsenal;
    if (held.reloading > 0)
    {
        if (loading < 0)
        {
            dry = held.clip[size_t(held.current)] <= 0;
        }
        loading = std::clamp(1 - held.reloading / spec(held.current).reloadTime, 0.f, 1.f);
    }
    else
    {
        loading = -1;
    }
    draw = std::clamp(held.switching / .25f, 0.f, 1.f);
    blow = blow * std::exp(-dt * 8.f);
    if (speed > .25f)
    {
        travel = lerp(travel, v / speed, reset ? 1.f : 1 - std::exp(-dt * 15.f));
    }
    smooth(twist, std::clamp(-travel.x * .61f * run + turn, -.78f, .78f), 12.f);
    started = true;
    position = m.position;
    velocity = m.velocity;
    grounded = onGround;
    usedJump = m.airJumpUsed;
    portal = pilot.portalTurn;
    yaw = pilot.yaw;

    float jump = ease(flight);
    float running = ease(run);
    float ground = 1 - jump;
    float breath = std::sin(time * 2.7f + seed) * (1 - .8f * running) * (1 - .7f * aim) * ground;
    float land = landForce * std::sin(kPi * ease(landAge / .32f));
    float kick = std::sin(kPi * ease(kickAge / .37f));
    // Overhead, then down past the chest, in a third of a second.
    float swing = throwAge < .34f ? std::sin(kPi * throwAge / .34f) : 0.f;
    float crouch = ease(work) * ground;
    float dig = std::sin(time * 13.f + seed) * crouch; // hands busy on a machine
    Pose idle = sample(tracks.idle, time * .68f + seed, true);
    auto gait = sample(tracks.run, phase, true);
    auto air = sample(tracks.jump, arc, false);
    out = mixPoses(mixPoses(idle, gait, running), air, jump);

    // Take the vertical shock in the pelvis; compensate in the spine and
    // shoulders so the pilot still looks along the sight line when moving.
    Vec3 pelvis = out[Hips].centre;
    Vec3 shift{-.13f * bank, -.32f * land - .055f * running * ground - .06f * kick - .62f * crouch -
                                 .05f * sprint * ground,
               .11f * lean - .12f * sprint - .18f * rush + .10f * crouch};
    shift.y += (2.22f - pelvis.y) * .37f * running * ground;
    Mat3 hips = Mat3::rotationY(twist) * Mat3::rotationZ(bank * .32f);
    transform(out[Hips], hips, pelvis + shift - hips * pelvis);
    float flex = lean - .195f * land - .10f * kick - .2f * sprint * ground - .34f * rush - .42f * crouch +
                 .12f * haul - .2f * swing;
    Mat3 spine = Mat3::rotationZ(bank) * Mat3::rotationY(turn * .56f + twist * .18f) *
                 Mat3::rotationX(flex + .47f * pitch + .021f * breath);
    Vec3 waist = out[Chest].pivot;
    Vec3 chestMove = waist + shift + up * (.032f * breath) - spine * waist;
    for (int i = Chest; i <= HandR; ++i)
    {
        transform(out[i], spine, chestMove);
    }
    auto &head = out[Head];
    Mat3 neck = Mat3::rotationZ(-.64f * bank) * Mat3::rotationY(-turn * .75f - twist * .18f) *
                Mat3::rotationX(.48f * pitch - .72f * flex - .012f * breath);
    transform(head, neck, head.pivot - neck * head.pivot);

    // Keep both gloves in a common rigid frame as we aim, recover, reload
    // or change items. The prop uses this exact transform in both passes.
    const auto &a = pilot.arsenal;
    const auto &weapon = spec(a.current);
    float reload = std::sin(kPi * ease(a.reloading / weapon.reloadTime));
    float elapsed = std::max(0.f, weapon.fireInterval - a.cooldown);
    float recoil = a.cooldown > 0 ? std::exp(-elapsed * 24.f) * std::min(.115f, weapon.recoil * 3.4f) : 0;
    Vec3 shoulder = out[UpperR].pivot;
    // Sprinting carries the weapon low across the chest; working lowers it
    // to the machine; a load goes up over the head and a throw brings it down.
    float low = .62f * sprint * (1 - aim) + .55f * crouch + .3f * gear + .25f * rush;
    float lift = .45f * haul * (1 - crouch) - 1.1f * swing;
    Mat3 arms = Mat3::rotationZ(-bank * .56f - .38f * reload - .32f * sprint * (1 - aim)) *
                Mat3::rotationY(-turn * .56f - twist * .14f + .16f * reload + .42f * sprint * (1 - aim)) *
                Mat3::rotationX(.51f * pitch * (1 - haul) - .68f * flex + recoil - .37f * ready - .26f * reload +
                                .08f * aim - low + lift + .06f * dig);
    Vec3 pull{-.06f * aim - .1f * sprint, .115f * aim + .22f * haul - .2f * crouch,
              .115f * reload + 1.25f * recoil + .09f * aim - .25f * haul + .3f * crouch + .5f * swing};
    transform(out[HandR], arms, shoulder + pull - arms * shoulder);
    auto &ref = tracks.idle.front();
    Mat3 carry = out[HandR].basis * inverse(ref[HandR].basis);
    Vec3 offset = out[HandR].centre - carry * ref[HandR].centre;
    for (int side = 0; side < 2; ++side)
    {
        auto &hand = out[HandL + side], &upper = out[UpperL + side], &lower = out[LowerL + side];
        hand = ref[HandL + side];
        transform(hand, carry, offset);
        Vec3 pole = (lower.pivot - upper.pivot) * .6f + arms * spine * Vec3{side ? .32f : -.27f, -.5f, .22f};
        solve(upper, lower, upper.pivot, hand.pivot, pole);
    }

    for (int side = 0; side < 2; ++side)
    {
        auto &thigh = out[ThighL + side], &shin = out[ShinL + side], &boot = out[BootL + side];
        Vec3 hip = pelvis + shift + hips * (thigh.pivot - pelvis);
        float sign = side ? 1.f : -1.f;
        // The two stance intervals are centred at keys 9 and 1.5 of 17.
        // Project their strides into the direction of travel, including
        // strafes and backpedalling. Never cross the feet on a sidestep.
        float step = -std::sin((phase - (side ? 1.5f : 9.f) / 17.f) * (2 * kPi)) * .9f;
        Vec3 stride = travel * step;
        stride.x = sign * (.295f + std::max(-.135f, sign * stride.x * .72f));
        stride.z += sign * travel.x * .225f;
        Vec3 target = lerp(idle[BootL + side].pivot.flat(), stride, running);
        target.y = boot.pivot.y;
        boot.pivot = lerp(boot.pivot, target, ground);
        boot.pivot += Vec3{sign * .09f, side ? .50f : .16f, side ? -.44f : .29f} * kick;
        boot.basis = Mat3::rotationY(twist) * boot.basis;
        contact(boot, position, facing, physics, ground);
        boot.centre = boot.pivot + boot.basis * (Vec3{0, -4.24f, -5.1f} * scale);
        // A pole is a direction, not the hip-to-knee vector. In a long
        // backward stride the latter can cross the leg axis and flip the knee.
        Vec3 pole = hips * Vec3{sign * .17f, 0, -1.f};
        thigh.basis = hips * thigh.basis;
        shin.basis = hips * shin.basis;
        solve(thigh, shin, hip, boot.pivot, pole);
    }
    for (auto &bone : out)
    {
        transform(bone, facing, position);
    }
    return {position + facing * offset, facing * carry};
}
} // namespace lb::gfx
