#include "client/outfit.hpp"
#include <algorithm>
#include <cmath>

namespace lb::gfx
{
namespace
{
Mat3 columns(Vec3 a, Vec3 b, Vec3 c)
{
    return {{{a.x,b.x,c.x},{a.y,b.y,c.y},{a.z,b.z,c.z}}};
}
Mat3 stretch(Mat3 rotation, Vec3 size)
{
    return columns(rotation.column(0)*size.x,rotation.column(1)*size.y,rotation.column(2)*size.z);
}

SkinTransform fit(Vec3 bind, Vec3 pivot, Mat3 basis)
{
    return {pivot - basis * bind, basis};
}

Mat3 scaled(Mat3 m, float k)
{
    for (auto &row : m.m)
    {
        for (float &v : row)
        {
            v *= k;
        }
    }
    return m;
}

// The elbow of a two-bone arm from shoulder a to wrist b, bent towards pole.
Vec3 elbowOf(Vec3 a, Vec3 b, Vec3 pole, float upper, float lower)
{
    const Vec3 span = b - a;
    const float d = std::clamp(span.length(), .001f, upper + lower - 1e-4f);
    const Vec3 axis = span.normalized();
    Vec3 bend = pole - axis * pole.dot(axis);
    if (bend.lengthSq() < 1e-6f)
    {
        bend = Vec3{0, -1, 0} - axis * -axis.y;
    }
    const float along = (upper * upper - lower * lower + d * d) / (2 * d);
    const float height = std::sqrt(std::max(0.f, upper * upper - along * along));
    return a + axis * along + bend.normalized() * height;
}
// The left hand of a reload, in shares of it: off the handguard to the old
// magazine, down with it, to the belt for another, in, and then the bolt if
// the weapon was empty. How far it is towards each place.
struct Reach
{
    float feed = 0, pull = 0, belt = 0, bolt = 0;
};
Reach reaching(float t, bool dry)
{
    auto ramp = [&](float a, float b) {
        const float x = std::clamp((t - a) / (b - a), 0.f, 1.f);
        return x * x * (3 - 2 * x);
    };
    const float end = dry ? .70f : .80f; // the new one is in
    Reach r;
    r.feed = ramp(.02f, .13f) * (1 - ramp(end + .04f, end + .16f));
    r.pull = ramp(.17f, .27f) * (1 - ramp(end - .12f, end - .02f));
    r.belt = ramp(.26f, .40f) * (1 - ramp(.47f, end - .10f));
    r.bolt = dry ? ramp(.75f, .84f) * (1 - ramp(.90f, .99f)) : 0;
    return r;
}
} // namespace

OutfitPose dress(const AnimationLibrary &lib, Build build, const LocalPose &locals, const Stance &stance, const Gait &gait,
                 Vec3 feet, Mat3 facing, const rig::Pose &pose, Mat3 carry, const WeaponFit *gun, float reload)
{
    const float pitch = gait.pitch, follow = gait.crouch, lowered = gait.lowered;
    OutfitPose result;
    auto &j = result.joint;
    const auto &rig = lib.rig(build);
    const auto &id = lib.ids();
    // The build's width is already in the skeleton's rest pose, so the
    // world scale is the same every way.
    const BuildShape shape = buildShape(build);
    const float height = shape.height, headSize = shape.head, hands = shape.hands;
    const Mat3 place = scaled(facing, height), unplace = scaled(transpose(facing), 1 / height);
    auto toWorld = [&](Vec3 p) { return feet + place * p; };
    auto toModel = [&](Vec3 p) { return unplace * (p - feet); };

    // The body: the clips, the legs turned to where the pilot goes and the
    // spine bent to where it looks.
    BodyPose g;
    lib.stand(rig, locals, stance, g);
    if (follow <= .01f)
    {
        lib.plant(stance, g);
    }
    // A round pushes the shoulders back; a hit, the chest away from it.
    const float jolt = .035f * gait.recoil;
    lib.turn(g, id.spine2, Mat3::rotationZ(-.20f * gait.blow.x) * Mat3::rotationX(-.24f * gait.blow.z),
             g[size_t(id.spine2)].origin);
    lib.turn(g, id.neck, Mat3::rotationZ(-.16f * gait.blow.x) * Mat3::rotationX(-.2f * gait.blow.z + jolt * .5f),
             g[size_t(id.neck)].origin);
    lib.turn(g, id.spine3, Mat3::rotationX(jolt), g[size_t(id.spine3)].origin);
    lib.turn(g, id.spine2, Mat3::rotationX(.2f * pitch), g[size_t(id.spine2)].origin);
    lib.turn(g, id.spine3, Mat3::rotationX(.25f * pitch), g[size_t(id.spine3)].origin);
    lib.turn(g, id.neck, Mat3::rotationX(.45f * pitch), g[size_t(id.neck)].origin);

    if (follow > .01f)
    {
        // At work (a vault, a station) the body takes the gameplay pose the
        // clothes always followed there: the hips where its hips are, each
        // bone of the spine and the legs aimed at its joint, its own length
        // kept. The arms reach the gloves below, like any other time.
        const float t = std::min(follow, 1.f);
        auto at = [&](rig::Bone b) { return toModel(pose[b].pivot); };
        auto aim = [&](int bone, int child, Vec3 goal) {
            const Vec3 o = g[size_t(bone)].origin, u = (g[size_t(child)].origin - o).normalized();
            const Vec3 v = (goal - o).normalized(), want = lerp(u, v, t);
            if (want.lengthSq() > 1e-4f)
            {
                lib.turn(g, bone, shortest(u, want), o);
            }
        };
        const Vec3 hips = (g[size_t(id.thigh[0])].origin + g[size_t(id.thigh[1])].origin) * .5f;
        const Vec3 move = ((at(rig::ThighL) + at(rig::ThighR)) * .5f - hips) * t;
        for (auto &f : g)
        {
            f.origin += move;
        }
        const Vec3 u = g[size_t(id.thigh[1])].origin - g[size_t(id.thigh[0])].origin;
        const Vec3 v = at(rig::ThighR) - at(rig::ThighL);
        const float yaw = std::atan2(u.z * v.x - u.x * v.z, u.x * v.x + u.z * v.z);
        lib.turn(g, id.pelvis, Mat3::rotationY(yaw * t), g[size_t(id.pelvis)].origin);
        aim(id.spine1, id.neck, at(rig::Head));
        for (int side = 0; side < 2; side++)
        {
            aim(id.thigh[side], id.calf[side], at(side ? rig::ShinR : rig::ShinL));
            aim(id.calf[side], id.foot[side], at(side ? rig::BootR : rig::BootL));
        }
    }

    if (gun && follow <= .01f && lib.hasGrip())
    {
        // The armed clips hold the weapon themselves (tools/rifle_clips.py):
        // it hangs from the right hand as they carry or shoulder it, that arm
        // is the clip's own, and only the left reaches a little for this
        // weapon's handguard, its elbow where the clip bends it.
        const float shouldered = 1 - std::clamp(lowered, 0.f, 1.f);
        // The arms take the rest of the aim the spine did not: all of it
        // shouldered, a little of it carried.
        const float rise = pitch * (.15f + .4f * shouldered);
        const Vec3 mid = (g[size_t(id.upper[0])].origin + g[size_t(id.upper[1])].origin) * .5f;
        for (int side = 0; side < 2; side++)
        {
            lib.turn(g, id.clavicle[side], Mat3::rotationX(rise), mid);
        }
        // The clips were made on the library's own slim mannequin; these
        // clothes are deeper and, widened for the build, broader. Measured
        // from the clothes as authored (tools: the trunk's vertices), the
        // trunk reaches about .2 to each side, .17 in front and .22 behind,
        // from the belt to the shoulders. Anything of the arms inside it
        // brings the hands, and the weapon with them, forward and out until
        // it is clear, and an elbow inside the flank swings out. A build
        // with clips of its own was fitted so when they were baked.
        if (!lib.ownClips(build))
        {
            // Into the clothes as authored: the chest's turn undone (its
            // basis is a rotation times the rig's uniform scale), then its
            // rest place.
            const Frame3 &chest = g[size_t(id.spine3)];
            const float grown = chest.basis.column(0).length();
            const Frame3 &rest = rig.bind[size_t(id.spine3)];
            const float across = shape.bulk / shape.height;
            auto inside = [&](Vec3 p, float pad) {
                const Vec3 bone = transpose(chest.basis) * (p - chest.origin) * (1 / (grown * grown));
                Vec3 l = rest.origin + rest.basis * bone;
                l.x /= across;
                l.z /= across;
                // Half width, front and back of the trunk from the belt (.95)
                // to the shoulders (1.45), every ten centimetres.
                static const float wide[] = {.13f, .175f, .205f, .2f, .2f, .19f};
                static const float front[] = {.135f, .145f, .17f, .17f, .16f, .14f};
                static const float back[] = {.2f, .19f, .16f, .25f, .25f, .24f};
                const float y = (l.y - .95f) / .1f;
                if (y < -.5f || y > 5.3f)
                {
                    return 0.f;
                }
                const int k = std::clamp(int(y), 0, 4);
                const float f = std::clamp(y - float(k), 0.f, 1.f);
                auto at = [&](const float *v) { return v[k] + (v[k + 1] - v[k]) * f; };
                const float ex = l.x / (at(wide) + pad), ez = l.z / ((l.z < 0 ? at(front) : at(back)) + pad);
                return std::max(0.f, 1 - std::sqrt(ex * ex + ez * ez));
            };
            auto buried = [&]() {
                float sum = 0;
                for (int side = 0; side < 2; side++)
                {
                    const Vec3 e = g[size_t(id.lower[side])].origin, w = g[size_t(id.hand[side])].origin;
                    for (float t : {.3f, .6f, .9f})
                    {
                        sum += inside(lerp(e, w, t), .03f);
                    }
                }
                return sum;
            };
            // Reaches a wrist to a point, the elbow bent the way it was and
            // the hand keeping its turn.
            auto reach = [&](int side, Vec3 target, Vec3 pole) {
                const int upper = id.upper[side], lower = id.lower[side], hand = id.hand[side];
                // The bases carry the rig's scale, so the hand is turned back
                // by the very turns it took, not by its basis.
                const Vec3 a = g[size_t(upper)].origin;
                const float l1 = (g[size_t(lower)].origin - a).length();
                const float l2 = (g[size_t(hand)].origin - g[size_t(lower)].origin).length();
                const Vec3 joint = elbowOf(a, target, pole, l1, l2);
                const Mat3 r1 = shortest(g[size_t(lower)].origin - a, joint - a);
                lib.turn(g, upper, r1, a);
                const Vec3 elbow = g[size_t(lower)].origin;
                const Mat3 r2 = shortest(g[size_t(hand)].origin - elbow, target - elbow);
                lib.turn(g, lower, r2, elbow);
                lib.turn(g, hand, transpose(r2 * r1), g[size_t(hand)].origin);
            };
            // The clothes face -z as authored; the chest carries that round.
            const Mat3 turned = scaled(chest.basis * transpose(rest.basis), 1 / grown);
            const Vec3 forward = turned * Vec3{0, 0, -1};
            auto outward = [&](int side) {
                const Vec3 out = g[size_t(id.upper[side])].origin - chest.origin;
                return (out - forward * out.dot(forward)).normalized();
            };
            for (int pass = 0; pass < 14 && buried() > 0; pass++)
            {
                for (int side = 0; side < 2; side++)
                {
                    const Vec3 step = (forward * .85f + outward(side) * .25f) * .022f;
                    const Vec3 a = g[size_t(id.upper[side])].origin;
                    const Vec3 pole = g[size_t(id.lower[side])].origin - a;
                    reach(side, g[size_t(id.hand[side])].origin + step, pole);
                }
            }
            for (int side = 0; side < 2; side++)
            {
                // An elbow still in the flank bends out a little, the hand
                // where it is.
                for (int pass = 0; pass < 4 && inside(g[size_t(id.lower[side])].origin, .02f) > 0; pass++)
                {
                    const Vec3 a = g[size_t(id.upper[side])].origin;
                    reach(side, g[size_t(id.hand[side])].origin, g[size_t(id.lower[side])].origin - a + outward(side) * .06f);
                }
            }
        }
        const Frame3 &palm = g[size_t(id.hand[1])];
        const bool loading = gait.reload >= 0;
        const Reach left = loading ? reaching(gait.reload, gait.dry) : Reach{};
        // Shouldered, the barrel looks where the pilot does whatever the legs
        // and the trunk are at; carried, it only follows them.
        if (shouldered > .01f)
        {
            const Vec3 barrel = (palm.basis * lib.grip(build)).column(2);
            const float up = pitch + .05f * gait.recoil;
            const Vec3 sight{0, std::sin(up), -std::cos(up)};
            const Mat3 fix = shortest(barrel, lerp(barrel.normalized(), sight, shouldered));
            for (int side = 0; side < 2; side++)
            {
                lib.turn(g, id.clavicle[side], fix, mid);
            }
        }
        // Tipped to see the magazine while it changes; down and up again with
        // another weapon.
        if (loading || gait.draw > 0)
        {
            const float tilt = std::max(left.feed, left.bolt), low = gait.draw * gait.draw * (3 - 2 * gait.draw);
            const Mat3 dip = Mat3::rotationX(.20f * tilt - .95f * low) * Mat3::rotationY(.16f * tilt - .25f * low);
            for (int side = 0; side < 2; side++)
            {
                lib.turn(g, id.clavicle[side], dip, mid);
            }
            const Vec3 barrel = (palm.basis * lib.grip(build)).column(2).normalized();
            const float angle = -.42f * tilt + .05f * std::sin(gait.reload * 60) * left.pull * (1 - left.belt);
            const float c = std::cos(angle), s = std::sin(angle);
            auto about = [&](Vec3 v) { return v * c + barrel.cross(v) * s + barrel * (barrel.dot(v) * (1 - c)); };
            lib.turn(g, id.hand[1], columns(about({1, 0, 0}), about({0, 1, 0}), about({0, 0, 1})), palm.origin);
        }
        // The kick goes back into the shoulder: both hands with it.
        const Mat3 aim = facing * (palm.basis * lib.grip(build));
        const Vec3 kick = aim * Vec3{0, .12f, -1} * (.035f * height * gait.recoil);
        const float weaponSize = 2.23f * gun->scale;
        const Mat3 trigger = stretch(aim * Mat3::rotationX(radians(gun->rake)), {hands, hands, hands});
        const Vec3 grip = toWorld(palm.origin) + kick - trigger * wrist(HandPose::Trigger);
        result.weapon = fit(gun->grip, grip, stretch(aim, {weaponSize, weaponSize, weaponSize}));
        const Vec3 rest = gun->support.lengthSq() > .0001f ? gun->support : gun->grip + Vec3{.026f, -.043f, .044f};
        Vec3 point = lerp(rest, gun->feed + Vec3{0, -.05f - .16f * left.pull, 0}, left.feed);
        point = lerp(point, gun->grip + Vec3{.05f, .075f, .13f}, left.bolt);
        // The next magazine waits on the left of the belt.
        const Vec3 belt = toWorld(g[size_t(id.thigh[0])].origin + g[size_t(id.pelvis)].basis * transpose(rig.bind[size_t(id.pelvis)].basis) * Vec3{-.10f, .12f, -.13f});
        const float turned = std::max(left.feed, left.bolt);
        j[kGloveR] = {grip, trigger};
        j[kGloveL] = {lerp(result.weapon.point(point), belt, left.belt),
                      stretch(aim * Mat3::rotationX(.09f - .24f * turned - .7f * left.belt) * Mat3::rotationZ(turned * .85f),
                              {hands, hands, hands})};
        const int upper = id.upper[0], lower = id.lower[0], hand = id.hand[0];
        const Vec3 a = g[size_t(upper)].origin;
        const Vec3 b = toModel(j[kGloveL].point(wrist(HandPose::Support)));
        float l1 = rig.offset[size_t(lower)].length(), l2 = rig.offset[size_t(hand)].length();
        const float k = std::clamp((b - a).length() / ((l1 + l2) * .995f), 1.f, 1.12f);
        l1 *= k;
        l2 *= k;
        const Vec3 joint = elbowOf(a, b, g[size_t(lower)].origin - a, l1, l2);
        lib.turn(g, upper, scaled(shortest(g[size_t(lower)].origin - a, joint - a), k), a);
        const Vec3 elbow = g[size_t(lower)].origin;
        lib.turn(g, lower, shortest(g[size_t(hand)].origin - elbow, b - elbow), elbow);
    }
    else if (gait.dance)
    {
        // Free hands: the arms are the clip's own and each glove goes where
        // its hand is, the fingers along its fingers.
        for (int side = 0; side < 2; side++)
        {
            const Vec3 wristAt = g[size_t(id.hand[side])].origin;
            const Vec3 along = (g[size_t(id.middle[side])].origin - wristAt).normalized();
            Vec3 thumb = g[size_t(id.index[side])].origin - g[size_t(id.pinky[side])].origin;
            thumb = (thumb - along * thumb.dot(along)).normalized();
            // The right glove holds a grip, its thumb up; the left one was
            // made under a handguard, its palm up.
            const Vec3 up = side ? thumb : along.cross(thumb);
            const Mat3 basis = stretch(facing * columns(up.cross(along), up, along), {hands, hands, hands});
            j[side ? kGloveR : kGloveL] = {toWorld(wristAt) - basis * wrist(side ? HandPose::Trigger : HandPose::Support), basis};
        }
    }
    else
    {
        // The weapon and gloves where the gameplay pose holds them, moved onto
        // these shoulders.
        Mat3 aim = carry * Mat3::rotationY(kPi);
        Vec3 trigger = pose[rig::HandR].centre + aim * Vec3{-.008f, .137f, -.11f};
        Vec3 support = pose[rig::HandL].centre + aim * Vec3{0, .07f, .04f};
        float rake = .20f;
        if (gun)
        {
            const float weaponSize = 2.23f * gun->scale;
            result.weapon = fit(gun->grip, trigger, stretch(aim, {weaponSize, weaponSize, weaponSize}));
            Vec3 rest = gun->support.lengthSq() > .0001f ? gun->support : gun->grip + Vec3{.026f, -.043f, .044f};
            Vec3 point = lerp(rest, gun->feed, reload);
            point.y -= .10f * reload;
            support = result.weapon.point(point);
            rake = radians(gun->rake);
        }
        j[kGloveL] = {support, stretch(aim * Mat3::rotationX(.09f - .24f * reload) * Mat3::rotationZ(reload * .85f),
                                       {hands, hands, hands})};
        j[kGloveR] = {trigger, stretch(aim * Mat3::rotationX(rake), {hands, hands, hands})};
        const Vec3 was = (pose[rig::UpperL].pivot + pose[rig::UpperR].pivot) * .5f;
        const Vec3 now = toWorld((g[size_t(id.upper[0])].origin + g[size_t(id.upper[1])].origin) * .5f);
        auto shift = [&](Vec3 d) {
            j[kGloveL].origin += d;
            j[kGloveR].origin += d;
            result.weapon.origin += d;
        };
        shift(now - was);
        if (gun && lowered > .01f)
        {
            // On the move the gameplay pose keeps the weapon up where it aims,
            // which leaves the arms reaching out stiff. Carried, it comes down
            // and in: the muzzle tipped down about the trigger shoulder and the
            // whole weapon drawn back against the chest, the elbows bent.
            // Past 1 for a long, heavy tube, carried lower and further across.
            const float t = std::min(lowered, 1.8f);
            const Vec3 forward = facing * Vec3{0, 0, -1}, side = facing * Vec3{1, 0, 0};
            const Vec3 pivot = toWorld(g[size_t(id.upper[1])].origin);
            const float angle = -.27f * t;
            const float co = std::cos(angle), si = std::sin(angle);
            auto turn = [&](Vec3 v) { return v * co + side.cross(v) * si + side * (side.dot(v) * (1 - co)); };
            const Mat3 r = columns(turn({1, 0, 0}), turn({0, 1, 0}), turn({0, 0, 1}));
            for (SkinTransform *f : {&result.weapon, &j[kGloveL], &j[kGloveR]})
            {
                f->origin = pivot + r * (f->origin - pivot);
                f->basis = r * f->basis;
            }
            // Across the body, as a rifle is carried: the muzzle turned in to
            // the left about the trigger hand, and the hand down by the right
            // hip, so that arm hangs straight down to it, the elbow by the ribs.
            {
                const Vec3 grip = j[kGloveR].origin;
                const float across = .38f * t, ca = std::cos(across), sa = std::sin(across);
                const Vec3 up{0, 1, 0};
                auto swing = [&](Vec3 v) { return v * ca + up.cross(v) * sa + up * (up.dot(v) * (1 - ca)); };
                const Mat3 q = columns(swing({1, 0, 0}), swing({0, 1, 0}), swing({0, 0, 1}));
                for (SkinTransform *f : {&result.weapon, &j[kGloveL], &j[kGloveR]})
                {
                    f->origin = grip + q * (f->origin - grip);
                    f->basis = q * f->basis;
                }
            }
            shift((forward * -.02f + side * .07f + Vec3{0, -.11f, 0}) * (height * t));
            // Carried, the weapon rides with the chest as it turns against
            // each stride, instead of staying square while the shoulders swing.
            {
                Vec3 across = toWorld(g[size_t(id.upper[1])].origin) - toWorld(g[size_t(id.upper[0])].origin);
                across.y = 0;
                if (across.lengthSq() > 1e-6f)
                {
                    across = across.normalized();
                    const Vec3 square = side.dot(across) < 0 ? side * -1.f : side;
                    const float twist = std::clamp(std::atan2(square.cross(across).y, square.dot(across)), -.3f, .3f) *
                                        std::min(t, 1.f);
                    const Vec3 centre = (toWorld(g[size_t(id.upper[0])].origin) + toWorld(g[size_t(id.upper[1])].origin)) * .5f;
                    const Mat3 q = Mat3::rotationY(twist);
                    for (SkinTransform *f : {&result.weapon, &j[kGloveL], &j[kGloveR]})
                    {
                        f->origin = centre + q * (f->origin - centre);
                        f->basis = q * f->basis;
                    }
                }
            }
        }
        if (follow > .01f && !gun)
        {
            // At work the hands go out in front of the chest, where the tablet,
            // the paddles or the lock are, a little in from each shoulder; the
            // gameplay pose only gives them their rise and fall (taps, pulses).
            // Its own hands sit by the hips, which would hang the arms back.
            const float t = std::min(follow, 1.f);
            const Mat3 turned = g[size_t(id.spine3)].basis * transpose(rig.bind[size_t(id.spine3)].basis);
            for (int side = 0; side < 2; side++)
            {
                const rig::Bone hand = side ? rig::HandR : rig::HandL, upper = side ? rig::UpperR : rig::UpperL;
                const float drop = std::clamp((pose[hand].pivot.y - pose[upper].pivot.y) / height * .8f, -.5f, -.22f);
                const Vec3 want = g[size_t(id.upper[side])].origin +
                                  turned * Vec3{side ? -.11f : .11f, 0, -.36f} + Vec3{0, drop, 0};
                auto &glove = j[side ? kGloveR : kGloveL];
                glove.origin += (toWorld(want) - (pose[hand].pivot + now - was)) * t;
            }
        }

        // The trunk of the clothes, in their rest space (metres, -Z forward):
        // about .18 to each side and from -.11 in front to .15 behind, from the
        // belt to the shoulders. How deep a model point is inside it.
        const Frame3 chest = rig.bind[size_t(id.spine3)] * g[size_t(id.spine3)].inverse();
        auto depth = [&](Vec3 p, float pad) {
            const Vec3 l = chest.point(p);
            if (l.y < .92f || l.y > 1.6f)
            {
                return 0.f;
            }
            const float ex = l.x / (.172f + pad), ez = (l.z - .02f) / (.13f + pad);
            return std::max(0.f, 1 - std::sqrt(ex * ex + ez * ez));
        };
        auto wristOf = [&](int side) {
            return toModel(j[side ? kGloveR : kGloveL].point(wrist(side ? HandPose::Trigger : HandPose::Support)));
        };
        // A weapon held into the chest goes out towards the trigger shoulder,
        // and a little forward, hands and all, until both hands are clear of
        // the trunk: shouldered on its side, as a rifle is held.
        const Vec3 ahead = facing * Vec3{0, 0, -1}, right = facing * Vec3{1, 0, 0};
        for (int pass = 0; pass < 12; ++pass)
        {
            if (std::max(depth(wristOf(1), .05f), depth(wristOf(0), .05f)) <= 0)
            {
                break;
            }
            shift((ahead * .45f + right * .9f).normalized() * (.035f * height));
        }
        // A wrist out of reach of the arm draws the weapon back towards the
        // shoulder; only the last bit is made up by a longer arm.
        for (int pass = 0; pass < 10; ++pass)
        {
            const Vec3 a = g[size_t(id.upper[1])].origin;
            const float reach = rig.offset[size_t(id.lower[1])].length() + rig.offset[size_t(id.hand[1])].length();
            const Vec3 span = wristOf(1) - a;
            if (span.length() < reach * .97f)
            {
                break;
            }
            shift(place * (span.normalized() * (-.03f)));
        }

        for (int side = 0; side < 2; ++side)
        {
            const float s = side ? 1.f : -1.f;
            const int upper = id.upper[side], lower = id.lower[side], hand = id.hand[side];
            const Vec3 a = g[size_t(upper)].origin, b = wristOf(side);
            float l1 = rig.offset[size_t(lower)].length(), l2 = rig.offset[size_t(hand)].length();
            const float k = std::clamp((b - a).length() / ((l1 + l2) * .995f), 1.f, 1.12f);
            l1 *= k;
            l2 *= k;
            // A rifle is held with the trigger elbow down by the ribs and the
            // support elbow down and a little out, turned with the chest; then
            // swung about the shoulder-wrist line to the first place clear of
            // the trunk.
            const Vec3 axis = (b - a).normalized();
            const Mat3 turned = g[size_t(id.spine3)].basis * transpose(rig.bind[size_t(id.spine3)].basis);
            Vec3 pole = turned * (side ? Vec3{s * .25f, -1, .3f} : Vec3{s * .3f, -1, -.05f});
            pole = pole - axis * pole.dot(axis);
            if (pole.lengthSq() < 1e-4f)
            {
                pole = Vec3{s * .4f, -1, .2f};
            }
            pole = pole.normalized();
            Vec3 joint = elbowOf(a, b, pole, l1, l2);
            float worst = 1e9f;
            // Small swings first, and only so far: an elbow lifted out to the
            // side to clear the cloth reads as a wing.
            for (float turn : {0.f, .2f, -.2f, .4f, -.4f, .6f, -.6f})
            {
                const Vec3 bent = pole * std::cos(turn) + axis.cross(pole) * (s * std::sin(turn)) +
                                  axis * (axis.dot(pole) * (1 - std::cos(turn)));
                const Vec3 e = elbowOf(a, b, bent, l1, l2);
                float inner = 0;
                for (float t : {.45f, .7f, 1.f})
                {
                    inner += depth(lerp(a, e, t), .04f);
                }
                for (float t : {.3f, .6f})
                {
                    inner += depth(lerp(e, b, t), .035f);
                }
                if (inner < worst - 1e-4f)
                {
                    worst = inner;
                    joint = e;
                }
                if (inner <= 0)
                {
                    break;
                }
            }
            lib.turn(g, upper, scaled(shortest(g[size_t(lower)].origin - a, joint - a), k), a);
            const Vec3 elbow = g[size_t(lower)].origin;
            lib.turn(g, lower, shortest(g[size_t(hand)].origin - elbow, b - elbow), elbow);
        }

    }

    for (int b = 0; b < kBones; b++)
    {
        const Frame3 m = g[size_t(b)] * rig.unbind[size_t(b)];
        if (b == id.head)
        {
            // Helmets keep their own, rounder proportions: unwidened, and a
            // uniform scale about the neck.
            const Frame3 &bind = rig.plain[size_t(b)];
            const Mat3 basis = facing * scaled(g[size_t(b)].basis * transpose(bind.basis), headSize);
            j[size_t(b)] = {toWorld(g[size_t(b)].origin) - basis * bind.origin, basis};
            continue;
        }
        j[size_t(b)] = {toWorld(m.origin), place * m.basis};
    }
    return result;
}
} // namespace lb::gfx
