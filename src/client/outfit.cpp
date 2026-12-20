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

// The shortest rotation taking direction u onto v.
Mat3 between(Vec3 u, Vec3 v)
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
    const float f = 1 / (1 + c);
    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            r.m[i][j] = (i == j ? 1.f : 0.f) + k.m[i][j] + r.m[i][j] * f;
        }
    }
    return r;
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
} // namespace

OutfitPose dress(const AnimationLibrary &lib, Build build, const LocalPose &locals, float legYaw, float pitch,
                 Vec3 feet, Mat3 facing, const rig::Pose &pose, Mat3 carry, const WeaponFit *gun, float reload)
{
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
    lib.forward(rig, locals, g);
    if (std::abs(legYaw) > 1e-4f)
    {
        // The hips turn with the legs and the spine winds back up over all
        // three vertebrae, so no one joint of the waist twists the clothes.
        lib.turn(g, id.pelvis, Mat3::rotationY(legYaw), g[size_t(id.pelvis)].origin);
        lib.turn(g, id.spine1, Mat3::rotationY(-.4f * legYaw), g[size_t(id.spine1)].origin);
        lib.turn(g, id.spine2, Mat3::rotationY(-.35f * legYaw), g[size_t(id.spine2)].origin);
        lib.turn(g, id.spine3, Mat3::rotationY(-.25f * legYaw), g[size_t(id.spine3)].origin);
    }
    lib.turn(g, id.spine2, Mat3::rotationX(.2f * pitch), g[size_t(id.spine2)].origin);
    lib.turn(g, id.spine3, Mat3::rotationX(.25f * pitch), g[size_t(id.spine3)].origin);
    lib.turn(g, id.neck, Mat3::rotationX(.45f * pitch), g[size_t(id.neck)].origin);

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
        Vec3 pole = turned * (side ? Vec3{s * .45f, -1, .2f} : Vec3{s * .35f, -1, -.1f});
        pole = pole - axis * pole.dot(axis);
        if (pole.lengthSq() < 1e-4f)
        {
            pole = Vec3{s * .4f, -1, .2f};
        }
        pole = pole.normalized();
        Vec3 joint = elbowOf(a, b, pole, l1, l2);
        float worst = 1e9f;
        for (float turn : {0.f, .25f, -.25f, .5f, -.5f, .8f, -.8f, 1.1f, -1.1f})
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
        lib.turn(g, upper, scaled(between(g[size_t(lower)].origin - a, joint - a), k), a);
        const Vec3 elbow = g[size_t(lower)].origin;
        lib.turn(g, lower, between(g[size_t(hand)].origin - elbow, b - elbow), elbow);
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
