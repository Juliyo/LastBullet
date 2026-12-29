#include "client/skeleton.hpp"
#include "sim/physics.hpp"
#include <algorithm>
#include <cmath>

// How a pilot moves: which clips, how long the stride, where each foot holds.
// Metres here are those of the clothes, model space faces -Z and its origin
// is between the feet.
namespace lb::gfx
{
namespace
{
constexpr float kSwitchBack = 1.95f, kSwitchAhead = 1.5f; // of the travel from the aim, radians
constexpr float kBreak = .92f;                            // how far the feet let the body turn before they step

float ease(float x)
{
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3 - 2 * x);
}
float between01(float a, float b, float x)
{
    return ease((x - a) / (b - a));
}
float wrap01(float x)
{
    return x - std::floor(x);
}
Quat conjugate(Quat q)
{
    return {-q.x, -q.y, -q.z, q.w};
}
Quat times(Quat a, Quat b)
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
// A pose being put together from several clips; the stride and the moments
// each foot holds are mixed like the bones.
struct Mix
{
    LocalPose pose;
    float stride = 1;
    std::array<float, 2> land{}, leave{};
};
float around(float a, float b, float t) // the short way round a cycle
{
    float d = b - a;
    d -= std::round(d);
    return wrap01(a + d * t);
}
Mix blended(const Mix &a, const Mix &b, float t)
{
    if (t <= 0)
    {
        return a;
    }
    Mix out;
    out.pose = blend(a.pose, b.pose, t);
    out.stride = std::lerp(a.stride, b.stride, std::min(t, 1.f));
    for (size_t s = 0; s < 2; s++)
    {
        out.land[s] = around(a.land[s], b.land[s], t);
        out.leave[s] = around(a.leave[s], b.leave[s], t);
    }
    return out;
}
Mix taken(const AnimationLibrary &lib, const Clip &clip, float phase, bool reversed = false)
{
    Mix out;
    out.stride = std::max(.1f, clip.stride);
    float at = phase;
    if (reversed)
    {
        // Played back, a foot lands where it used to leave.
        at = clip.leave[0] - phase;
        for (size_t s = 0; s < 2; s++)
        {
            out.land[s] = wrap01(clip.leave[0] - clip.leave[s]);
            out.leave[s] = wrap01(clip.leave[0] - clip.land[s]);
        }
    }
    else
    {
        out.land = clip.land;
        out.leave = clip.leave;
    }
    out.pose = lib.sample(clip, at, true);
    return out;
}
} // namespace

void AnimationLibrary::stand(const BodyRig &rig, const LocalPose &locals, const Stance &stance, BodyPose &g) const
{
    forward(rig, locals, g);
    if (std::abs(stance.yaw) > 1e-4f)
    {
        // The hips turn with the legs and the spine winds back up over all
        // three vertebrae, so no one joint of the waist twists the clothes.
        turn(g, bones.pelvis, Mat3::rotationY(stance.yaw), g[size_t(bones.pelvis)].origin);
        turn(g, bones.spine1, Mat3::rotationY(-.4f * stance.yaw), g[size_t(bones.spine1)].origin);
        turn(g, bones.spine2, Mat3::rotationY(-.35f * stance.yaw), g[size_t(bones.spine2)].origin);
        turn(g, bones.spine3, Mat3::rotationY(-.25f * stance.yaw), g[size_t(bones.spine3)].origin);
    }
    if (!stance.placed)
    {
        return;
    }
    // Leaning from the ankles: into a start, against a stop, inside a turn.
    const Mat3 lean = Mat3::rotationZ(stance.roll) * Mat3::rotationX(stance.tip);
    for (auto &f : g)
    {
        f.basis = lean * f.basis;
        f.origin = lean * f.origin;
    }
    // The head and the shoulders keep the horizon a little.
    turn(g, bones.spine2, Mat3::rotationZ(-.35f * stance.roll), g[size_t(bones.spine2)].origin);
    turn(g, bones.neck, Mat3::rotationZ(-.45f * stance.roll) * Mat3::rotationX(-.6f * stance.tip), g[size_t(bones.neck)].origin);
    for (auto &f : g)
    {
        f.origin += stance.pelvis;
    }
}

void AnimationLibrary::plant(const Stance &stance, BodyPose &g) const
{
    if (!stance.placed)
    {
        return;
    }
    const Vec3 front = Vec3{0, 1, 0}.cross(g[size_t(bones.thigh[1])].origin - g[size_t(bones.thigh[0])].origin).normalized();
    for (size_t s = 0; s < 2; s++)
    {
        const int thigh = bones.thigh[s], calf = bones.calf[s], foot = bones.foot[s];
        const Vec3 hip = g[size_t(thigh)].origin, knee = g[size_t(calf)].origin, ankle = g[size_t(foot)].origin;
        const float a = (knee - hip).length(), b = (ankle - knee).length();
        Vec3 span = stance.ankle[s] - hip;
        const float far = std::clamp(span.length(), (a + b) * .42f, (a + b) * .9985f);
        const Vec3 axis = span.normalized();
        // The knee bends where the clip bends it.
        const Vec3 was = (ankle - hip).normalized();
        Vec3 pole = knee - hip;
        pole = pole - was * pole.dot(was);
        // It goes round with the leg; projected, it could come out behind.
        pole = shortest(was, axis) * pole;
        // Nearly straight, it bends to where the hips face; never backwards.
        const Vec3 fore = front - axis * front.dot(axis);
        pole += fore * std::max(0.f, .09f - pole.dot(fore));
        pole = pole - axis * pole.dot(axis);
        const float along = (a * a - b * b + far * far) / (2 * far);
        const Vec3 joint = hip + axis * along + pole.normalized() * std::sqrt(std::max(0.f, a * a - along * along));
        const Mat3 keep = g[size_t(foot)].basis;
        turn(g, thigh, shortest(knee - hip, joint - hip), hip);
        const Vec3 bent = g[size_t(calf)].origin;
        turn(g, calf, shortest(g[size_t(foot)].origin - bent, hip + axis * far - bent), bent);
        turn(g, foot, stance.tilt[s] * keep * transpose(g[size_t(foot)].basis), g[size_t(foot)].origin);
    }
}

Mat3 shortest(Vec3 u, Vec3 v)
{
    u = u.normalized();
    v = v.normalized();
    const Vec3 w = u.cross(v);
    const float c = u.dot(v);
    if (c < -.9999f)
    {
        return Mat3::rotationY(kPi);
    }
    const Mat3 k{{{0, -w.z, w.y}, {w.z, 0, -w.x}, {-w.y, w.x, 0}}};
    Mat3 r = k * k;
    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            r.m[i][j] = (i == j ? 1.f : 0.f) + k.m[i][j] + r.m[i][j] / (1 + c);
        }
    }
    return r;
}

LocalPose BodyMotion::update(const AnimationLibrary &lib, Build build, const Gait &gait, Vec3 position, float time,
                             float dt, int slot, const PhysicsWorld *physics)
{
    const auto &rig = lib.rig(build);
    const auto &id = lib.ids();
    const float height = buildShape(build).height, units = height * rig.scale; // world units in a metre
    const Vec3 step = position - last;
    const bool reset = !started || step.lengthSq() > 36 || dt > .25f;
    started = true;
    last = position;
    dt = std::clamp(dt, 0.f, .1f);
    if (reset)
    {
        *this = BodyMotion{};
        started = true;
        last = position;
        phase = .13f * float(slot);
        hips = gait.yaw;
    }
    auto follow = [&](float &value, float target, float rate) {
        value = reset ? target : std::lerp(value, target, 1 - std::exp(-dt * rate));
    };
    const float seed = float(slot) * .37f;
    // Metres a second of the library; the legs take a moment to change pace.
    follow(pace, gait.speed / units, pace < gait.speed / units ? 14.f : 9.f);
    const float speed = pace;

    // -- which way the legs go: to the left of the aim is positive -----------
    const float travel = -std::atan2(gait.travel.x, -gait.travel.z);
    // From standing to moving in a tenth of a second, however fast it goes.
    const float goes = std::max(ease(gait.run), ease(std::clamp((gait.speed - .3f) / 1.8f, 0.f, 1.f)));
    moving = reset ? goes : moving + std::clamp(goes - moving, -7.5f * dt, 9.5f * dt);
    const float going = ease(moving);
    const bool was = back;
    if (going > .1f)
    {
        back = std::abs(travel) > (back ? kSwitchAhead : kSwitchBack);
    }
    const float ahead = back ? wrapAngle(travel - kPi) : travel;
    // Slowly the feet cross and step aside; running, the hips turn to it.
    follow(aside, back ? 0.f : between01(.5f, 1.15f, std::abs(travel)) * (1 - between01(2.f, 3.4f, speed)), 9);
    const float want = std::clamp(ahead, -1.12f, 1.12f) * (1 - aside);

    // -- the clips ------------------------------------------------------------
    const bool heavy = build == Build::Heavy;
    auto clip = [&](const char *name) -> const Clip * {
        const Clip *own = heavy ? lib.clip(std::string("Heavy") + name) : nullptr;
        return own ? own : lib.clip(name);
    };
    const Clip *walk = clip("WalkF"), *run = clip("RunF"), *jog = lib.clip("Jog"), *dash = lib.clip("Sprint");
    const float drive = std::max(gait.sprint, .35f * between01(6.2f, 8.4f, speed));
    Mix legs;
    if (!back)
    {
        legs = taken(lib, *walk, phase);
        legs = blended(legs, taken(lib, *run, phase), between01(1.1f, 2.4f, speed));
        legs = blended(legs, taken(lib, *jog, phase), between01(2.6f, 5.f, speed));
        legs = blended(legs, taken(lib, *dash, phase), drive);
        if (aside > .01f)
        {
            const bool left = travel > 0;
            const Mix over = blended(taken(lib, *clip(left ? "WalkL" : "WalkR"), phase),
                                     taken(lib, *clip(left ? "RunL" : "RunR"), phase), between01(.6f, 1.8f, speed));
            legs = blended(legs, over, aside);
        }
    }
    else
    {
        const Mix pedal = taken(lib, *clip("RunB"), phase);
        legs = blended(taken(lib, *clip("WalkB"), phase), pedal, between01(.8f, 1.8f, speed));
        // Past what anyone runs backwards the thighs swing further.
        Mix wide = taken(lib, *jog, phase, true);
        for (int b : {id.pelvis, id.spine1, id.spine2, id.spine3, id.neck, id.head})
        {
            wide.pose.rotation[size_t(b)] = pedal.pose.rotation[size_t(b)];
        }
        legs = blended(legs, wide, .72f * between01(1.8f, 5.f, speed));
    }
    // As people do, faster is both longer and quicker steps.
    // The library swings the chest of its runners wide, arms and all; with a
    // weapon in both hands it hardly turns. The trunk is the captured one.
    if (!back)
    {
        const LocalPose trunk = lib.sample(*run, phase, true);
        const float take = between01(2.6f, 5.f, speed) * (gait.armed ? 1.f : .6f);
        for (int b : {id.spine1, id.spine2, id.spine3, id.neck, id.head})
        {
            legs.pose.rotation[size_t(b)] = nlerp(legs.pose.rotation[size_t(b)], trunk.rotation[size_t(b)], take);
        }
    }
    const float natural = std::max(speed, .3f) / (.82f + .165f * std::max(speed, .3f));
    const float stride = std::clamp(natural, .45f * legs.stride, 1.55f * legs.stride);
    const float warp = stride / legs.stride;
    if (going < .04f)
    {
        // It starts with the foot of the side it goes to.
        phase = wrap01(legs.leave[travel < -.4f && travel > -2.6f ? 1 : 0] - .03f);
    }
    else if (!reset && gait.flight < .5f)
    {
        phase = wrap01(phase + std::min(step.flat().length(), dt * 40.f) / (stride * units));
    }

    // -- the whole body ---------------------------------------------------------
    const Clip &rest = *clip("Idle");
    const LocalPose idle = lib.sample(rest, time / std::max(.5f, rest.length) + seed, true);
    LocalPose out = blend(idle, legs.pose, going);
    if (gait.aim > 0)
    {
        // Aiming, the trunk keeps still over the legs.
        for (int b : {id.spine1, id.spine2, id.spine3, id.neck, id.head})
        {
            out.rotation[size_t(b)] = nlerp(out.rotation[size_t(b)], idle.rotation[size_t(b)], .6f * gait.aim * going);
        }
    }
    const Clip &low = *lib.clip("Low");
    out = blend(out, lib.sample(low, time / low.length + seed, true), ease(gait.crouch));
    // In the air: the push of the jump, then the hang.
    if (gait.flight > .01f)
    {
        airborne = flying ? airborne + dt : 0;
        flying = true;
        if (gait.kick < kicked)
        {
            airborne = .06f; // the second jump
        }
        const Clip &push = *lib.clip("JumpStart"), &fall = *lib.clip("Fall");
        const float u = airborne / .55f;
        LocalPose air = lib.sample(push, (.28f + .72f * std::min(u, 1.f)), false);
        air = blend(air, lib.sample(fall, time / fall.length + seed, true), between01(.5f, 1.f, u));
        // The knees gather going up and reach for the ground coming down.
        const float gather = .55f * std::clamp(gait.rise / 14.f, -.3f, 1.f);
        for (int s = 0; s < 2; s++)
        {
            const Quat lift{std::sin(-gather * (s ? .55f : .3f)), 0, 0, std::cos(-gather * (s ? .55f : .3f))};
            air.rotation[size_t(id.thigh[s])] = times(air.rotation[size_t(id.thigh[s])], lift);
            const Quat fold{std::sin(gather * (s ? .75f : .45f)), 0, 0, std::cos(gather * (s ? .75f : .45f))};
            air.rotation[size_t(id.calf[s])] = times(air.rotation[size_t(id.calf[s])], fold);
        }
        out = blend(out, air, ease(gait.flight));
    }
    else
    {
        flying = false;
    }
    kicked = gait.kick;
    follow(kneeling, gait.kneel ? 1.f : 0.f, 9);
    if (kneeling > .01f)
    {
        // Down beside whoever is being revived: the clip kneels in its first
        // second and works until its fourth.
        const Clip &kneel = *lib.clip("Kneel");
        knelt = gait.kneel ? knelt + dt : knelt;
        const float t = 1.f + std::abs(std::fmod(knelt, 5.6f) - 2.8f);
        out = blend(out, lib.sample(kneel, t / kneel.length, false), ease(kneeling));
    }
    else
    {
        knelt = 0;
    }
    if (gait.dance)
    {
        const Clip &dance = *lib.clip("Dance");
        out = lib.sample(dance, time / dance.length + seed, true);
    }

    // -- arms: the clips that hold a weapon, against the chest -----------------
    if (gait.armed && lib.hasGrip() && !gait.dance)
    {
        static constexpr const char *kOwn[kBuildCount] = {"Light:", "Medium:", "Heavy:"};
        auto held = [&](const char *prefix) {
            const std::string name = std::string(prefix) + "Idle_Loop";
            const Clip *c = lib.ownClips(build) ? lib.clip(kOwn[size_t(build)] + name) : nullptr;
            c = c ? c : lib.clip(name);
            c = c ? c : lib.clip("Idle_Loop");
            return lib.sample(*c, time / c->length + seed, true);
        };
        const LocalPose arms = blend(held("Aim_"), held("Rifle_"), std::clamp(gait.lowered, 0.f, 1.f));
        for (int b = 0; b < kBones; b++)
        {
            for (int side = 0; side < 2; side++)
            {
                if (b == id.clavicle[side] || lib.descends(b, id.clavicle[side]))
                {
                    out.rotation[size_t(b)] = arms.rotation[size_t(b)];
                }
            }
        }
    }

    // -- from one way of moving to another without a jump ------------------------
    const int state = (back ? 1 : 0) + (gait.flight > .5f ? 2 : 0) + (gait.kneel ? 4 : 0) + (gait.dance ? 8 : 0) +
                      (gait.armed ? 16 : 0);
    const bool switched = !reset && state != mode;
    if (switched)
    {
        for (size_t b = 0; b < kBones; b++)
        {
            carried[b] = times(shown.rotation[b], conjugate(out.rotation[b]));
        }
        carriedPelvis = shown.pelvis - out.pelvis;
        since = 0;
        fade = was != back ? .22f : (state ^ mode) & 2 ? .13f : .2f;
    }
    mode = state;
    since += dt;
    if (since < fade)
    {
        const float left = 1 - ease(since / fade);
        for (size_t b = 0; b < kBones; b++)
        {
            out.rotation[b] = times(nlerp(Quat{}, carried[b], left), out.rotation[b]);
        }
        out.pelvis += carriedPelvis * left;
    }
    shown = out;

    // -- weight: what the speed did since the last frame tips the body ----------
    const Vec3 v = gait.velocity * (1 / units);
    const Vec3 push = reset || dt < 1e-4f ? Vec3{} : (v - lastVelocity) / dt;
    lastVelocity = v;
    heave += (push - heave) * (1 - std::exp(-dt * 9.f));
    const float grounded = 1 - ease(gait.flight);
    tip.follow(std::clamp(heave.z * .011f, -.17f, .17f) * grounded - .035f * going * (back ? -1.f : 1.f), 2.6f, .8f, dt);
    roll.follow(std::clamp(-heave.x * .011f - gait.turn * .35f * going, -.16f, .16f) * grounded, 2.6f, .8f, dt);
    if (gait.landed > 0 && !reset)
    {
        dip.speed -= 2.3f * gait.landed;
    }
    dip.follow(0, 2.9f, .72f, dt);

    // -- the hips: with the travel, or still while the aim looks around ------------
    const float swivel = (want - legsYaw) * (reset ? 1.f : 1 - std::exp(-dt * 11.f));
    legsYaw += reset ? swivel : std::clamp(swivel, -8.5f * dt, 8.5f * dt);
    const float lacking = std::clamp(wrapAngle(ahead - legsYaw), -.9f, .9f) * (1 - aside);
    residue += reset ? lacking - residue : std::clamp((lacking - residue) * (1 - std::exp(-dt * 14.f)), -9.f * dt, 9.f * dt);
    const float behind = wrapAngle(hips - gait.yaw);
    if (going > .25f || gait.flight > .3f || gait.crouch > .3f)
    {
        hips = gait.yaw;
        stepping = 1;
        turned = 0;
    }
    else if (stepping < 1)
    {
        stepping = std::min(1.f, stepping + dt / .42f);
        turned = stepFrom + (stepTo - stepFrom) * between01(0, .6f, stepping);
        turned = turned + wrapAngle(stepYaw - gait.yaw);
        hips = gait.yaw + turned;
    }
    else
    {
        turned = behind;
        // Past what a waist gives, or a while after, the feet step round.
        idleFor = std::abs(behind) > .35f ? idleFor + dt : 0;
        if (std::abs(behind) > kBreak || idleFor > .7f)
        {
            stepping = 0;
            idleFor = 0;
            stepFrom = behind;
            stepTo = std::clamp(-behind * .12f, -.12f, .12f);
            stepYaw = gait.yaw;
        }
    }
    Stance &s = stance;
    s.placed = true;
    s.yaw = legsYaw * going - turned * (1 - going);
    s.tip = tip.value;
    s.roll = roll.value;
    s.pelvis = {0, std::clamp(dip.value, -.34f, .05f), 0};

    // -- the feet ----------------------------------------------------------------
    BodyPose g;
    lib.stand(rig, out, s, g);
    const Vec3 way = gait.travel.flat(); // shorter than one while it turns round
    const Mat3 facing = Mat3::rotationY(-gait.yaw);
    const Mat3 local = transpose(facing);
    const Vec3 centre = (g[size_t(id.thigh[0])].origin + g[size_t(id.thigh[1])].origin) * .5f;
    const float still = (1 - going) * grounded * (1 - ease(gait.crouch)) * (1 - ease(kneeling)) * (gait.dance ? 0.f : 1.f);
    float lowest = 0, highest = 0, need = 0;
    std::array<float, 2> rise{};
    for (size_t k = 0; k < 2; k++)
    {
        Vec3 at = g[size_t(id.foot[k])].origin;
        // Standing armed, the left foot goes ahead and the right one takes the
        // weight behind it, a little apart.
        const float ready = still * (gait.armed ? 1.f : .35f);
        const float across = k ? 1.f : -1.f;
        at += Mat3::rotationY(s.yaw) * Vec3{.055f * across, 0, (k ? .15f : -.13f) + .02f} * ready;
        // The hips do not turn all the way to where it goes: the steps do.
        if (const float rest = residue * going * grounded; std::abs(rest) > .001f)
        {
            const Vec3 turnedOut = Mat3::rotationY(rest) * (at - centre).flat();
            at = {centre.x + turnedOut.x, at.y, centre.z + turnedOut.z};
        }
        // The stride as long as this speed asks for, about the hips.
        const float reach = (at - centre).dot(way) * (warp - 1) * going * grounded; // of the clip's own
        at += way * reach;
        const float sole = rig.bind[size_t(id.foot[k])].origin.y;
        if (warp < 1)
        {
            at.y = sole + (at.y - sole) * std::lerp(1.f, .45f + .55f * warp, going * grounded);
        }
        const float held = wrap01(phase - legs.land[k]), span = std::max(.05f, wrap01(legs.leave[k] - legs.land[k]));
        // What holds is the ball of the foot; the ankle rolls over it.
        const Vec3 toe = g[size_t(id.ball[k])].origin - g[size_t(id.foot[k])].origin;
        const float floor = rig.bind[size_t(id.ball[k])].origin.y, clear = at.y + toe.y - floor;
        // Never under the floor; and between two steps, clear of it.
        const float swing = held > span ? (held - span) / (1 - span) : 0.f;
        const float over = .085f * std::sqrt(std::sin(kPi * swing)) * going * std::min(1.f, speed);
        at.y += grounded * std::max(0.f, over - clear);
        // Where it came down it stays until it leaves.
        // By its phase, unless a change of gait still has it in the air.
        const bool down = (held < span && clear < .14f) || (locked[k] && clear < .03f && held < span + .12f);
        const bool holds = grounded > .7f && !gait.dance && (going > .5f ? down : still > .5f);
        Vec3 world = position + facing * ((at + toe) * height);
        const bool steps = stepping < 1 && going < .5f;
        if (switched)
        {
            slack[k] = placed[k] - world;
            const float far = slack[k].length() / (.7f * height);
            slack[k] = slack[k] * (1 / std::max(1.f, far));
            locked[k] = locked[k] && holds;
        }
        const float lift = steps ? (k == size_t(stepFrom > 0 ? 0 : 1) ? between01(0, .55f, stepping) : between01(.45f, 1.f, stepping)) : 1.f;
        if (steps && lift > 0 && lift < 1)
        {
            // From where it was to where it goes, one foot and then the other.
            slack[k] = (from[k] - world).flat() * (1 - lift);
            world.y += .08f * std::sin(kPi * lift) * height;
            spot[k] = world + slack[k];
            locked[k] = true;
        }
        else if (holds)
        {
            if (!locked[k])
            {
                locked[k] = true;
                spot[k] = world + slack[k];
            }
            from[k] = spot[k];
            const Vec3 off = (spot[k] - world).flat() + Vec3{0, slack[k].y * std::exp(-dt * 14.f), 0};
            if (off.flat().length() > .34f * height)
            {
                locked[k] = false;
            }
            else
            {
                slack[k] = off;
            }
        }
        else
        {
            locked[k] = false;
        }
        if (!locked[k])
        {
            slack[k] = slack[k] * std::exp(-dt * 14.f);
        }
        world += slack[k];
        placed[k] = world;
        at = local * (world - position) * (1 / height) - toe;
        // On the step or the ramp that is under it.
        float under = 0;
        Mat3 tilt{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
        if (physics && grounded > .3f)
        {
            const Vec3 from{world.x, position.y, world.z};
            const auto hit = physics->raycast(from + Vec3{0, 1.05f, 0}, from - Vec3{0, 1.15f, 0});
            if (hit.hit && hit.normal.y > .62f)
            {
                under = (hit.point.y - position.y) / height;
                const Vec3 n = local * hit.normal;
                tilt = shortest({0, 1, 0}, lerp(Vec3{0, 1, 0}, n, .85f));
            }
        }
        follow(ground[k], under * grounded, 22);
        rise[k] = ground[k];
        const float near = 1 - between01(sole + .03f, sole + .2f, at.y);
        at.y += rise[k];
        s.ankle[k] = at;
        s.tilt[k] = near > .01f ? shortest({0, 1, 0}, lerp(Vec3{0, 1, 0}, tilt * Vec3{0, 1, 0}, near * grounded)) : Mat3{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
        lowest = std::min(lowest, rise[k]);
        highest = std::max(highest, rise[k]);
        // The hips come down to let a leg get there.
        const Vec3 hip = g[size_t(id.thigh[k])].origin;
        const float leg = (g[size_t(id.calf[k])].origin - hip).length() + (g[size_t(id.foot[k])].origin - g[size_t(id.calf[k])].origin).length();
        const float away = (at - hip).flat().length();
        const float drop = hip.y - at.y - std::sqrt(std::max(.01f, leg * leg * .985f - away * away));
        need = std::max(need, drop * (holds || steps ? 1.f : .3f));
    }
    follow(sunk, std::clamp(need * grounded, 0.f, .3f), 26);
    s.pelvis.y -= sunk;
    return out;
}
} // namespace lb::gfx
