#include "client/effects.hpp"
#include "client/gl33.hpp"
#include "client/uniforms.hpp"
#include "core/crew.hpp"
#include "client/renderer.hpp"
#include "sim/world.hpp"
#include <algorithm>
#include <cstddef>
#include <raymath.h>
#include <rlgl.h>
#include <utility>

namespace lb::gfx
{
namespace
{
Texture procedural(int size, auto shade)
{
    Image img = GenImageColor(size, size, BLANK);
    auto *px = static_cast<Color *>(img.data);
    for (int y = 0; y < size; y++)
    {
        for (int x = 0; x < size; x++)
        {
            float u = (x + .5f) / size * 2 - 1, v = (y + .5f) / size * 2 - 1;
            px[y * size + x] = shade(u, v);
        }
    }
    Texture t = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    return t;
}
float hash(float x, float y)
{
    float h = std::sin(x * 127.1f + y * 311.7f) * 43758.5453f;
    return h - std::floor(h);
}
float valueNoise(float x, float y)
{
    float ix = std::floor(x), iy = std::floor(y), fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = hash(ix, iy), b = hash(ix + 1, iy), c = hash(ix, iy + 1), d = hash(ix + 1, iy + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

// Submit camera-facing light streaks and rings as one depth-tested batch.
// The same soft radial texture supplies the streak's transverse falloff.
unsigned char opacity(float value)
{
    return static_cast<unsigned char>(std::clamp(value, 0.f, 255.f));
}

// What is to be drawn is written here first, by another thread, while the rest
// of the picture is on its way: see Effects::prepare.
struct Ink
{
    struct Spot
    {
        float x, y, z, u, v;
        Color colour;
    };
    struct Batch
    {
        Texture texture;
        float strength;
        bool additive;
        size_t from, count;
    };
    std::vector<Spot> spots; // four to a quad
    std::vector<Batch> batches;
    Color colour{};
};
thread_local Ink *ink = nullptr;

void tint(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    ink->colour = {r, g, b, a};
}
void corner(Vec3 p, float u, float v)
{
    ink->spots.push_back({p.x, p.y, p.z, u, v, ink->colour});
}

void quad(Vec3 p, Vec3 x, Vec3 y, Color colour)
{
    tint(colour.r, colour.g, colour.b, colour.a);
    corner(p - x - y, 0, 0);
    corner(p + x - y, 1, 0);
    corner(p + x + y, 1, 1);
    corner(p - x + y, 0, 1);
}

void ribbon(Vec3 a, Vec3 b, Vec3 left, Vec3 right, Color colour, float tail = 1)
{
    tint(colour.r, colour.g, colour.b, opacity(colour.a * tail));
    corner(a - left, .5f, 0);
    tint(colour.r, colour.g, colour.b, colour.a);
    corner(b - right, .5f, 0);
    corner(b + right, .5f, 1);
    tint(colour.r, colour.g, colour.b, opacity(colour.a * tail));
    corner(a + left, .5f, 1);
}

void streak(Vec3 eye, Vec3 a, Vec3 b, float radius, Color colour, float tail = .15f)
{
    Vec3 perpendicular = (b - a).cross(eye - a).normalized() * radius;
    ribbon(a, b, perpendicular, perpendicular, colour, tail);
}

void arc(Vec3 p, Vec3 normal, float radius, float width, Color colour, int segments = 40, float start = 0,
         float span = 2 * kPi)
{
    Vec3 x = std::abs(normal.y) > .9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}.cross(normal).normalized();
    Vec3 y = normal.cross(x).normalized();
    x = y.cross(normal);
    auto radial = [&](float angle) { return x * std::cos(angle) + y * std::sin(angle); };
    Vec3 prev = radial(start);
    for (int j = 1; j <= segments; ++j)
    {
        Vec3 next = radial(start + span * float(j) / float(segments));
        ribbon(p + prev * radius, p + next * radius, prev * width, next * width, colour);
        prev = next;
    }
}

void hologram(Vec3 eye, const Pad &pad, float time)
{
    if ((eye - pad.centre).lengthSq() > 2704)
    {
        return;
    }
    Vec3 p = pad.centre;
    Vec3 up{0, 1, 0};
    Color c = pad.light;
    float phase = time * 2.f + p.x * .72f;
    if (pad.charge < 1.f)
    {
        // Clockwise progress is visible during the entire respawn timer.
        arc(p, up, .68f, .046f, {68, 106, 144, 82});
        c.a = 139;
        arc(p, up, .68f, .075f, c, 40, kPi / 2, -pad.charge * 2 * kPi);
        return;
    }
    c.a = opacity(147 + 48 * std::sin(phase));
    arc(p, up, .715f, .048f, c);
    for (int s = 0; s < 3; s++)
    {
        float a = phase + float(s) * (2 * kPi / 3);
        arc(p + up * .044f, up, .88f, .055f, c, 8, a, .99f);
        Vec3 at = p + Vec3{std::cos(a), 0, -std::sin(a)} * .88f;
        streak(eye, at + up * .36f, at, .049f, c);
    }
    for (int i = 0; i < 11; i++)
    {
        float k = time * .742f + i * .2846f;
        k -= std::floor(k);
        float a = float(i) * 2.39996f + phase * .57f;
        Vec3 d{std::sin(a), 0, std::cos(a)};
        Vec3 q = p + d * (.63f + .21f * k) + up * (1.94f * k);
        c.a = opacity(135 * std::sin(k * kPi));
        streak(eye, q - up * .114f, q, .026f, c);
    }
    c.a = 24;
    for (int j = 0; j < 20; j++)
    {
        float a = 2 * kPi * j / 20;
        Vec3 d{std::cos(a), 0, std::sin(a)};
        Vec3 width = up.cross(d) * .089f;
        ribbon(p + d * .72f + up * 1.35f, p + d * .49f, width * 1.36f, width, c, 0.f);
    }
}

void transitField(Vec3 eye, Vec3 right, Vec3 up, const Transit &pad, float time)
{
    const bool warp = pad.kind == TransitKind::Portal;
    Vec3 p = pad.entrance + Vec3{0, .3f, 0}, axis{0, 1, 0};
    if ((eye - p).lengthSq() > 85 * 85)
    {
        return;
    }
    if (warp)
    {
        Vec3 centre = p + axis * 2.34f;
        Vec3 normal{0, 0, 1};
        for (int i = 0; i < 5; i++)
        {
            float a = -time * 1.63f + i * 2 * kPi / 5;
            arc(centre, normal, 1.914f, .044f, {234, 145, 255, 158}, 12, a, .86f);
            Vec3 q = centre + Vec3{std::cos(a), std::sin(a), 0} * 1.914f;
            quad(q, right * .34f, up * .34f, {159, 118, 255, 174});
        }
        float angle = time * 1.08f;
        for (int i = 0; i < 3; i++)
        {
            arc(pad.exit + axis * .163f, axis, 1.57f, .051f, {169, 97, 255, 185}, 16, angle + i * 2.0944f, .92f);
        }
    }
    else
    {
        Vec3 across = (eye - p).flat().normalized().cross(axis);
        for (int i = 0; i < 3; i++)
        {
            float a = time * .96f + i / 3.f;
            a -= std::floor(a);
            Vec3 q = p + axis * (.18f + a * 3.4f);
            Color c{68, 255, 213, opacity(211 * std::sin(kPi * a))};
            for (float side : {-1.f, 1.f})
            {
                streak(eye, q + across * (side * .66f), q + axis * .46f, .106f, c, .67f);
            }
            c.a = opacity(93 * (1.f - a));
            arc(q, axis, 1.92f - .45f * a, .065f, c, 32);
        }
    }
    for (int i = 0; i < 23; i++)
    {
        float k = time * (warp ? .56f : .92f) + i * .38196f;
        k -= std::floor(k);
        float a = float(i) * 2.39996f + time * (warp ? 1.32f : .46f);
        Vec3 outward{std::sin(a), 0, std::cos(a)};
        Vec3 q = p + outward * (1.67f + .25f * std::cos(float(i)) - .47f * k) + axis * (k * (warp ? 4.7f : 5.2f));
        Color c = warp ? Color{200, 121, 255, 255} : Color{51, 245, 238, 255};
        c.a = opacity(158 * std::sin(k * kPi));
        streak(eye, q - axis * (warp ? .17f : .75f), q, .029f, c);
    }
}

// Three gyroscope rings around the cell, quicker and redder with heat. At
// its site a landing ring and a tall beam mark it across the arena.
void coreField(Vec3 eye, Vec3 right, Vec3 up, const CoreGlow &core, float time)
{
    const Vec3 axis{0, 1, 0};
    Color c = coreColor(core.heat);
    Color hot{255, opacity(214.f - 60 * core.heat), opacity(232.f - 150 * core.heat), 255};
    if (core.charge < 1)
    {
        c.a = 90;
        arc(core.floor + axis * .12f, axis, 2.1f, .05f, c);
        c.a = 220;
        arc(core.floor + axis * .12f, axis, 2.1f, .1f, c, 48, kPi / 2, -core.charge * 2 * kPi);
    }
    else
    {
        float beat = 1 + (.06f + .16f * core.heat) * std::sin(time * (5 + 17 * core.heat));
        c.a = opacity(90 + 60 * core.heat);
        quad(core.centre, right * (1.5f * beat), up * (1.5f * beat), c);
        quad(core.centre, right * (.52f * beat), up * (.52f * beat), hot);
        c.a = 235;
        for (int i = 0; i < 3; i++)
        {
            float a = time * (1.3f + 2.6f * core.heat) * (i % 2 ? -1.f : 1.f) + float(i) * 2.0944f;
            Vec3 normal =
                Vec3{std::cos(a) * std::sin(1.f + i), std::cos(1.f + i + .4f * a), std::sin(a) * std::sin(1.f + i)}
                    .normalized();
            arc(core.centre, normal, .72f + .1f * float(i), .035f, c, 36);
        }
        for (int i = 0; i < 12; i++)
        {
            float k = time * (.7f + core.heat) + float(i) * .38196f;
            k -= std::floor(k);
            float a = float(i) * 2.39996f + time;
            Vec3 d = Vec3{std::cos(a), std::sin(float(i) * 1.7f), std::sin(a)}.normalized();
            Vec3 q = core.centre + d * (.5f + 1.1f * k);
            hot.a = opacity(200 * std::sin(k * kPi));
            streak(eye, q - d * .22f, q, .03f, hot);
        }
    }
    if (core.beam)
    {
        Vec3 across = (eye - core.floor).flat().normalized().cross(axis);
        float strength = core.charge < 1 ? .35f * core.charge : 1.f;
        c.a = opacity(92 * strength);
        ribbon(core.floor + axis * 30, core.floor, across * .55f, across * .55f, c, 0);
        hot.a = opacity(120 * strength);
        ribbon(core.floor + axis * 30, core.floor, across * .13f, across * .13f, hot, 0);
        for (int i = 0; i < 3 && core.charge >= 1; i++)
        {
            float k = time * .6f + float(i) / 3.f;
            k -= std::floor(k);
            c.a = opacity(190 * (1 - k));
            arc(core.floor + axis * .12f, axis, .6f + 1.9f * k, .07f, c, 48);
        }
    }
}

constexpr float kScreens = 131.1f; // from the centre to the giant screens, see tools/build_distrito.py

void aura(Vec3 eye, const Aura &a, float time)
{
    Color c = a.colour;
    if (a.kind == Aura::Cone)
    {
        // Two crossed ribbons that widen with the distance.
        Vec3 axis = (a.to - a.from).normalized();
        Vec3 side = axis.cross(eye - a.from).normalized();
        c.a = opacity(34 * a.strength);
        ribbon(a.to, a.from, side * a.radius, side * .5f, c, .12f);
        ribbon(a.to, a.from, side * (a.radius * .45f), side * .25f, c, .2f);
        c.a = opacity(190 * a.strength);
        quad(a.from, side * 2.6f, side.cross(axis) * 2.6f, c);
        return;
    }
    if (a.kind == Aura::Beam)
    {
        Vec3 axis = a.to - a.from, way = axis.normalized();
        Vec3 side = way.cross({0, 1, 0}).normalized(), above = side.cross(way);
        Vec3 last[2];
        for (int j = 0; j <= 20; j++)
        {
            // From one's own hand it starts as a thread, not as a blade before the eye.
            const float k = float(j) / 20, fine = std::clamp((a.from + axis * k - eye).length() / 7, .06f, 1.f);
            const float swell = std::sin(k * kPi) * .22f * fine;
            for (int s = 0; s < 2; s++)
            {
                float turn = k * 15 - time * 12 + float(s) * kPi;
                Vec3 p = a.from + axis * k + side * (std::cos(turn) * swell) + above * (std::sin(turn) * swell);
                if (j)
                {
                    c.a = 210;
                    streak(eye, last[s], p, .05f * fine, c, 1);
                    c.a = 60;
                    streak(eye, last[s], p, .22f * fine, c, 1);
                }
                last[s] = p;
            }
        }
        for (int s = 0; s < 3; s++)
        {
            c.a = opacity(150 - 40 * float(s));
            arc(a.to + Vec3{0, -.9f + std::fmod(time * 1.4f + float(s) * .6f, 1.8f), 0}, {0, 1, 0}, .72f, .05f, c, 24);
        }
        return;
    }
    // A shield: meridians, parallels and a rim that faces the observer.
    const float r = a.radius;
    const float flicker = a.strength < .35f ? .65f + .35f * std::sin(time * 34) : 1.f;
    c.a = opacity(74 * flicker);
    for (int j = 1; j < 5; j++)
    {
        float h = float(j) / 5 * kPi / 2;
        arc(a.from + Vec3{0, r * std::sin(h), 0}, {0, 1, 0}, r * std::cos(h), .035f, c, 48);
    }
    for (int j = 0; j < 8; j++)
    {
        float t = float(j) * kPi / 8 + time * .05f;
        arc(a.from, {std::cos(t), 0, std::sin(t)}, r, .035f, c, 48, 0, 2 * kPi);
    }
    // Overlapping bands of light make up the skin.
    c.a = opacity(34 * flicker);
    constexpr float step = kPi / 2 / 6;
    for (int j = 0; j < 6; j++)
    {
        const float h = (float(j) + .5f) * step;
        auto point = [&](int k, Vec3 &tangent) {
            float t = float(k) * kPi / 16;
            Vec3 ring{std::cos(t), 0, std::sin(t)};
            tangent = (ring * -std::sin(h) + Vec3{0, std::cos(h), 0}) * (r * step * 1.1f);
            return a.from + (ring * std::cos(h) + Vec3{0, std::sin(h), 0}) * r;
        };
        for (int k = 0; k < 32; k++)
        {
            Vec3 left, right;
            Vec3 p = point(k, left), q = point(k + 1, right);
            ribbon(p, q, left, right, c);
        }
    }
    c.a = opacity(190 * flicker);
    arc(a.from + Vec3{0, .08f, 0}, {0, 1, 0}, r, .10f, c, 64);
    Vec3 to = eye - a.from;
    if (to.length() > r * 1.05f)
    {
        c.a = opacity((60 + 60 * a.strength) * flicker);
        arc(a.from, to.normalized(), r, .55f, c, 72);
        c.a = opacity(26 * flicker);
        arc(a.from, to.normalized(), r * .7f, r * .42f, c, 48);
    }
    // A band of energy runs up the dome.
    float k = time * .45f - std::floor(time * .45f);
    c.a = opacity(150 * (1 - k) * flicker);
    arc(a.from + Vec3{0, r * std::sin(k * kPi / 2), 0}, {0, 1, 0}, r * std::cos(k * kPi / 2), .16f, c, 48);
}

void beacon(Vec3 eye, const Beacon &b, float time)
{
    const Vec3 axis{0, 1, 0};
    Color c = b.colour;
    float radius = b.tall ? 1.35f : .95f;
    c.a = 110;
    arc(b.ring + axis * .12f, axis, radius, .06f, c, 40);
    if (b.progress > 0)
    {
        c.a = 240;
        arc(b.ring + axis * .12f, axis, radius, .13f, c, 48, kPi / 2, -std::min(b.progress, .999f) * 2 * kPi);
    }
    float k = time * .7f - std::floor(time * .7f);
    c.a = opacity(170 * (1 - k));
    arc(b.ring + axis * .12f, axis, radius * (.35f + .65f * k), .05f, c, 40);
    if (!b.tall)
    {
        return;
    }
    Vec3 across = (eye - b.floor).flat().normalized().cross(axis);
    // Thinner up close, where it would only get in the way.
    float far = std::clamp((b.floor - eye).length() / 24.f, .22f, 1.f);
    c.a = opacity(74 * far);
    ribbon(b.floor + axis * 42, b.floor, across * .7f, across * .5f, c, 0);
    c = {opacity(c.r * .5f + 127), opacity(c.g * .5f + 127), opacity(c.b * .5f + 127), opacity(96 * far)};
    ribbon(b.floor + axis * 42, b.floor, across * .16f, across * .12f, c, 0);
}

void dust(Vec3 right, Vec3 up, Vec3 eye, const MapData &map, float time)
{
    // Stable positions in world space. Only a few glints pass each lamp.
    for (const auto &light : map.lights)
    {
        if ((light.position - eye).lengthSq() > 1156.f)
        {
            continue;
        }
        for (int i = 0; i < 18; i++)
        {
            float seed = i * 17.73f + light.position.x;
            float age = time * .16f + seed * .191f;
            age -= std::floor(age);
            float a = seed + time * .29f;
            Vec3 p =
                light.position + Vec3{std::cos(a) * (1.f + 1.6f * age), -1.f - 8.5f * age, std::sin(a * 1.7f) * 2.7f};
            float fade = std::sin(kPi * age) * std::min(1.f, (p - eye).lengthSq() * .06f);
            float r = .032f + .018f * std::sin(seed * 20.8f);
            quad(p, right * r, up * r, {204, 229, 255, opacity(fade * 63)});
        }
    }
}

} // namespace

Ferry Ferry::at(float time)
{
    float angle = -.59f + time * .045f;
    Mat3 orbit = Mat3::rotationY(-angle);
    Vec3 centre = Vec3{50, 86, -46} + orbit * Vec3{154, 0, 0};
    return {centre, orbit * Mat3::rotationZ(-.21f)};
}

Color pickupColor(PickupKind kind)
{
    switch (kind)
    {
    case PickupKind::Health:
        return {82, 255, 158, 255};
    case PickupKind::Assault:
        return {61, 218, 255, 255};
    case PickupKind::Sniper:
        return {199, 123, 255, 255};
    case PickupKind::Rocket:
        return {255, 145, 55, 255};
    }
    return WHITE;
}

Color coreColor(float heat)
{
    heat = std::clamp(heat, 0.f, 1.f);
    return {255, opacity(std::lerp(72.f, 96.f, heat)), opacity(std::lerp(188.f, 22.f, heat)), 255};
}

void Effects::coreBlast(Vec3 at)
{
    explosion(at, {});
    pulse({at, {0, 1, 0}, 0, .8f, core::blastRadius, {255, 92, 170, 235}, true});
    pulse({at, Vec3{1, .25f, 0}.normalized(), 0, .65f, core::blastRadius * .8f, {255, 150, 90, 200}});
    pulse({at, Vec3{0, .25f, 1}.normalized(), 0, .65f, core::blastRadius * .8f, {255, 150, 90, 200}});
    lights.push_back({at, {150, 30, 70}, 26, .75f, .75f});
    for (int i = 0; i < 90; i++)
    {
        Vec3 d = Vec3{random.range(-1, 1), random.range(-.4f, 1), random.range(-1, 1)}.normalized();
        emit({at, d * random.range(14, 30), 0, random.range(.5f, 1.1f), .13f, -.05f, 1.6f, 4, 0, 0,
              i % 3 ? Color{255, 90, 176, 255} : Color{255, 214, 190, 255}, true, false});
    }
}

void Effects::collapse(Vec3 at, const Mat3 &basis, Vec3 half, bool floor, bool furnishing)
{
    const Vec3 u = basis.column(0), v = basis.column(1), n = basis.column(2);
    auto inside = [&] {
        return at + u * random.range(-half.x, half.x) + v * random.range(-half.y, half.y) +
               n * random.range(-half.z, half.z);
    };
    for (int i = 0; i < (furnishing ? 3 : floor ? 10 : 7); i++)
    {
        Vec3 out = floor ? Vec3{random.range(-2, 2), random.range(-3, .6f), random.range(-2, 2)}
                         : n * random.range(-3.4f, 3.4f) + Vec3{0, random.range(-.8f, 1.f), 0};
        const float scale = furnishing ? .44f : 1.f;
        emit({inside(), out, 0, random.range(1.f, 2.4f) * scale, random.range(1.2f, 2.5f) * scale, 1.4f, 1.9f, .5f,
              random.range(-1, 1), random.range(0, 6.28f), {198, 188, 170, 140}, false, true});
    }
    // Small dark specks, and the sparks of the cut bars.
    for (int i = 0; i < 12; i++)
    {
        Vec3 d{random.range(-6, 6), random.range(-1, 6), random.range(-6, 6)};
        bool spark = !furnishing && i % 4 == 0;
        emit({inside(), d, 0, random.range(.5f, 1.1f), spark ? .07f : random.range(.12f, .3f), 0, .4f, 24,
              random.range(-9, 9), random.range(0, 6.28f),
              spark ? Color{255, 190, 110, 255} : furnishing ? Color{158, 111, 76, 255} : Color{206, 196, 176, 255},
              spark, !spark});
    }
}

void Effects::rubbleDust(Vec3 at, Vec3 velocity, float size, bool red)
{
    const Color tone = red ? Color{190, 158, 138, 120} : Color{200, 194, 182, 120};
    const int puffs = size > 1.2f ? 3 : size > .7f ? 2 : 1;
    for (int i = 0; i < puffs; i++)
    {
        const Vec3 any{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)};
        emit({at + any * (size * .3f), velocity + any * .9f, 0, random.range(1.8f, 3.f) + size * .8f,
              size * random.range(.9f, 1.5f), 1.3f + size * .45f, 1.5f, .3f, random.range(-.7f, .7f), random.range(0, 6.28f),
              tone, false, true});
    }
    for (int i = 0; i < 3; i++)
    {
        const Vec3 any{random.range(-1, 1), random.range(-.4f, 1), random.range(-1, 1)};
        emit({at, velocity + any * 5.f, 0, random.range(.5f, 1.2f), random.range(.07f, .2f), 0, .3f, 26, random.range(-9, 9),
              random.range(0, 6.28f), red ? Color{150, 88, 66, 255} : Color{176, 170, 160, 255}, false, false});
    }
}

void Effects::shards(Vec3 at, Vec3 velocity)
{
    for (int i = 0; i < 12; i++)
    {
        const Vec3 any{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)};
        emit({at + any * .6f, velocity * random.range(.2f, .9f) + any * 3.5f, 0, random.range(.5f, 1.2f),
              random.range(.06f, .2f), 0, .4f, 24, random.range(-12, 12), random.range(0, 6.28f), {205, 232, 240, 210}, i % 3 == 0,
              false});
    }
}

void Effects::burn(Vec3 at, float radius, float dt)
{
    auto spot = [&](float share) {
        float a = random.range(0, 6.28f), r = radius * share * std::sqrt(random.range(0, 1));
        return at + Vec3{std::cos(a) * r, .1f, std::sin(a) * r};
    };
    if (random.range(0, 1) < dt * 34)
    {
        emit({spot(.92f), {random.range(-.4f, .4f), random.range(1.2f, 3.4f), random.range(-.4f, .4f)}, 0,
              random.range(.45f, .9f), random.range(1.5f, 2.7f), -.7f, .6f, -1.5f, random.range(-1, 1),
              random.range(0, 6.28f), {255, 190, 110, 210}, true, false});
    }
    if (random.range(0, 1) < dt * 26)
    {
        emit({spot(1), {random.range(-1, 1), random.range(2, 6), random.range(-1, 1)}, 0, random.range(.6f, 1.3f), .07f,
              0, .6f, -1, 0, 0, {255, 168, 74, 255}, true, false});
    }
    if (random.range(0, 1) < dt * 7)
    {
        emit({spot(.8f) + Vec3{0, 1.6f, 0}, {.4f, random.range(1.6f, 2.8f), .2f}, 0, random.range(1.4f, 2.4f), 1.6f,
              1.1f, .3f, -.3f, random.range(-.6f, .6f), random.range(0, 6.28f), {44, 40, 40, 110}, false, true});
    }
    if (random.range(0, 1) < dt * 15)
    {
        lights.push_back({at + Vec3{0, 1.1f, 0}, {26, 10, 2.6f}, radius * 2.1f, .12f, .12f});
    }
}

void Effects::poison(Vec3 at, float radius, float dt)
{
    if (random.range(0, 1) < dt * 26)
    {
        float a = random.range(0, 6.28f), r = radius * .9f * std::sqrt(random.range(0, 1));
        emit({at + Vec3{std::cos(a) * r, random.range(.2f, 2.2f), std::sin(a) * r},
              {random.range(-.5f, .5f), random.range(0, .5f), random.range(-.5f, .5f)}, 0, random.range(1.2f, 2.3f),
              random.range(2.2f, 3.6f), .5f, .8f, 0, random.range(-.5f, .5f), random.range(0, 6.28f),
              {138, 214, 62, 105}, false, true});
    }
}

void Effects::shellTrail(Vec3 at, Color colour, float dt)
{
    if (random.range(0, 1) < dt * 70)
    {
        emit({at, {random.range(-.4f, .4f), random.range(-.4f, .4f), random.range(-.4f, .4f)}, 0, .42f, .16f, -.1f, 1,
              0, 0, 0, colour, true, false});
    }
}

void Effects::meteorTrail(Vec3 at, Vec3 velocity, float dt)
{
    const Vec3 back = velocity.normalized() * -1.f;
    for (int i = 0; i < 2; i++)
    {
        if (random.range(0, 1) < dt * 70)
        {
            emit({at + back * random.range(0, 2.4f), back * 6 + Vec3{random.range(-1, 1), 0, random.range(-1, 1)}, 0,
                  random.range(.3f, .6f), random.range(1.8f, 3), -1.2f, .8f, 0, random.range(-2, 2),
                  random.range(0, 6.28f), {255, 178, 90, 230}, true, false});
        }
    }
    if (random.range(0, 1) < dt * 40)
    {
        emit({at + back * 2.2f, {random.range(-.6f, .6f), .4f, random.range(-.6f, .6f)}, 0, random.range(1, 2), 1.6f,
              1.8f, .5f, 0, random.range(-1, 1), random.range(0, 6.28f), {70, 62, 60, 150}, false, true});
    }
    if (random.range(0, 1) < dt * 20)
    {
        lights.push_back({at, {30, 13, 4}, 16, .08f, .08f});
    }
}

void Effects::confetti(Vec3 at, int count)
{
    static const Color tones[] = {{90, 225, 255, 255}, {255, 150, 60, 255}, {196, 120, 255, 255}, {255, 224, 120, 255}};
    for (int i = 0; i < count; i++)
    {
        float a = random.range(0, 6.28f), r = random.range(0, 4);
        emit({at + Vec3{std::cos(a) * r, random.range(0, 1.4f), std::sin(a) * r},
              {std::cos(a) * random.range(1, 6), random.range(5, 13), std::sin(a) * random.range(1, 6)}, 0,
              random.range(2, 4), random.range(.10f, .17f), 0, 1.7f, 6, random.range(-9, 9), random.range(0, 6.28f),
              tones[size_t(i) % 4], true, false});
    }
}

void Effects::wave(Vec3 at, Vec3 normal, float radius, Color colour, float time)
{
    pulse({at, normal, 0, time, radius, colour});
}

void Effects::cash(Vec3 at, Color colour)
{
    pulse({at + Vec3{0, .2f, 0}, {0, 1, 0}, 0, .9f, 5.5f, colour});
    lights.push_back(
        {at + Vec3{0, 2.5f, 0}, Vec3{colour.r / 255.f, colour.g / 255.f, colour.b / 255.f} * 46, 14, 1.f, 1.f});
    for (int i = 0; i < 80; i++)
    {
        float a = random.range(0, 6.28f);
        Vec3 d{std::cos(a), 0, std::sin(a)};
        emit({at + d * .8f + Vec3{0, random.range(.6f, 2.8f), 0},
              d * random.range(1, 6) + Vec3{0, random.range(3, 11), 0}, 0, random.range(.7f, 1.5f), .11f, -.04f, 1.1f,
              11, 0, 0, i % 3 ? Color{255, 205, 92, 255} : colour, true, false});
    }
}

void Effects::cashout(Vec3 at, Color colour)
{
    cash(at, colour);
    confetti(at + Vec3{0, 2, 0}, 220);
    addShake(.3f);
    const Color gold{255, 205, 92, 255};
    for (float delay : {0.f, .25f, .5f})
    {
        pulse({at + Vec3{0, .15f + delay, 0}, {0, 1, 0}, -delay, .9f + delay, 9 + delay * 8, delay > 0 ? gold : colour});
    }
    lights.push_back({at + Vec3{0, 4, 0}, Vec3{colour.r / 255.f, colour.g / 255.f, colour.b / 255.f} * 120 +
                                              Vec3{40, 34, 10}, 30, 1.6f, 1.6f});
    // A pillar of light shooting up from the station.
    for (int i = 0; i < 90; i++)
    {
        const float a = random.range(0, 6.28f), r = random.range(0, .7f);
        emit({at + Vec3{std::cos(a) * r, random.range(0, 1.5f), std::sin(a) * r},
              {std::cos(a) * .4f, random.range(14, 30), std::sin(a) * .4f}, 0, random.range(.8f, 1.6f),
              random.range(.18f, .34f), -.06f, .4f, 0, 0, 0, i % 4 ? colour : Color{255, 255, 255, 255}, true, false});
    }
    // Bills raining down around it.
    for (int i = 0; i < 70; i++)
    {
        const float a = random.range(0, 6.28f);
        emit({at + Vec3{0, random.range(2, 5), 0},
              {std::cos(a) * random.range(3, 9), random.range(6, 14), std::sin(a) * random.range(3, 9)}, 0,
              random.range(2.5f, 4.f), random.range(.16f, .24f), 0, 2.2f, 4, random.range(-6, 6), random.range(0, 6.28f),
              i % 2 ? Color{96, 200, 110, 255} : gold, false, false});
    }
    // And fireworks a moment later.
    for (int i = 0; i < 7; i++)
    {
        const float a = random.range(0, 6.28f), out = random.range(1, 5);
        fireworks.push_back({at + Vec3{0, 1, 0}, {std::cos(a) * out, random.range(20, 28), std::sin(a) * out},
                             random.range(.7f, 1.3f) + float(i) * .18f, i % 2 ? gold : colour});
    }
}

void Effects::pulse(Pulse effect)
{
    if (pulses.size() >= 48)
    {
        pulses.erase(pulses.begin());
    }
    pulses.push_back(effect);
}

void Effects::boost(Vec3 at, Vec3 heading)
{
    if (heading.lengthSq() > .5f)
    {
        Vec3 side = heading.cross({0, 1, 0});
        for (float sign : {-1.f, 1.f})
        {
            Vec3 from = at + side * (.28f * sign);
            Vec3 trail = -heading * 2.45f + Vec3{0, -1.35f, 0};
            tracers.push_back({from, from + trail, 0, .22f, .074f, {106, 255, 236, 238}});
            tracers.push_back({from, from + trail * .63f, 0, .14f, .13f, {134, 218, 255, 196}});
        }
        pulse({at, (heading + Vec3{0, .65f, 0}).normalized(), 0, .32f, 2.2f, {88, 255, 210, 218}});
    }
    pulse({at + Vec3{0, .05f, 0}, {0, 1, 0}, 0, .38f, 1.9f, {109, 231, 255, 192}});
    lights.push_back({at, {.5f, 5.f, 9.f}, 5, .16f, .16f});
    for (int i = 0; i < 16; i++)
    {
        float a = random.range(0, 2 * kPi);
        Vec3 d{std::cos(a), 0, std::sin(a)};
        emit({at + d * .32f,
              d * 2.7f + Vec3{0, random.range(-5, -1), 0},
              0,
              random.range(.19f, .44f),
              .084f,
              -.13f,
              1.7f,
              3,
              0,
              0,
              {110, 218, 255, 224},
              true,
              false});
    }
}

void Effects::landing(Vec3 at, float speed)
{
    float scale = std::clamp(speed / 20.f, .35f, 1.f);
    for (int i = 0; i < 8; i++)
    {
        float a = random.range(0, 2 * kPi);
        Vec3 d{std::cos(a), 0, std::sin(a)};
        emit({at + d * .32f + Vec3{0, .13f, 0},
              d * (4.f * scale) + Vec3{0, random.range(.26f, .56f), 0},
              0,
              random.range(.3f, .62f),
              .53f,
              1.4f,
              2.1f,
              0,
              random.range(-1, 1),
              a,
              {128, 146, 153, opacity(95 * scale)},
              false,
              true});
    }
}

struct Effects::Studio
{
    Ink ink;
    unsigned array = 0, points = 0, order = 0;
    size_t room = 0;
    bool begun = false;
    Worker hand; // last: it uses the rest
};

Effects::Effects() : studio(std::make_unique<Studio>())
{
    glow = procedural(64, [](float u, float v) {
        float d = std::sqrt(u * u + v * v);
        float a = std::clamp(std::exp(-d * d * 5.f) - .007f, 0.f, 1.f);
        return Color{255, 255, 255, (unsigned char)(a * 255)};
    });
    smoke = procedural(128, [](float u, float v) {
        float d = std::sqrt(u * u + v * v);
        float n = valueNoise(u * 4 + 9, v * 4 + 3) * .6f + valueNoise(u * 9, v * 9) * .4f;
        float a = std::clamp((1 - d) * 1.4f, 0.f, 1.f) * (.45f + .55f * n);
        return Color{255, 255, 255, (unsigned char)(a * a * 255)};
    });
    flame = procedural(192, [](float u, float v) {
        auto layer = [=](float frequency) {
            float x = (u + 1) * .5f, y = (v + 1) * .5f;
            float a = valueNoise(x * frequency, y * frequency), b = valueNoise((x - 1) * frequency, y * frequency);
            float c = valueNoise(x * frequency, (y - 1) * frequency),
                  d = valueNoise((x - 1) * frequency, (y - 1) * frequency);
            return opacity(
                255 *
                std::clamp(((a * (1 - x) + b * x) * (1 - y) + (c * (1 - x) + d * x) * y - .5f) * 1.6f + .5f, 0.f, 1.f));
        };
        return Color{layer(7), layer(17), layer(38), 255};
    });
    SetTextureWrap(flame, TEXTURE_WRAP_REPEAT);
    hole = procedural(64, [](float u, float v) {
        float d = std::sqrt(u * u + v * v);
        float a = d < .35f ? 1.f : std::clamp(1 - (d - .35f) / .6f, 0.f, 1.f) * .7f;
        unsigned char c = (unsigned char)(d < .3f ? 10 : 40);
        return Color{c, c, c, (unsigned char)(a * 255)};
    });
}

Effects::~Effects()
{
    studio->hand.wait();
    for (unsigned b : {studio->points, studio->order})
    {
        if (b)
        {
            rlUnloadVertexBuffer(b);
        }
    }
    if (studio->array)
    {
        rlUnloadVertexArray(studio->array);
    }
    UnloadTexture(glow);
    UnloadTexture(smoke);
    UnloadTexture(hole);
    UnloadTexture(flame);
}

void Effects::emit(const Particle &p)
{
    if (particles.size() < 2500)
    {
        particles.push_back(p);
    }
}

void Effects::muzzle(Vec3 at, Vec3 dir, bool heavy)
{
    lights.push_back({at + dir * .5f, Vec3{1.f, .72f, .38f} * (heavy ? 60.f : 34.f), heavy ? 14.f : 9.f, .06f, .06f});
    for (int i = 0; i < (heavy ? 10 : 5); i++)
    {
        emit({at + dir * random.range(0, .4f),
              dir * random.range(2, 9) + Vec3{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)},
              0,
              random.range(.04f, .08f),
              random.range(.25f, .5f) * (heavy ? 1.6f : 1.f),
              2,
              6,
              0,
              0,
              random.range(0, 6.28f),
              {255, 190, 110, 255},
              true,
              false});
    }
}

void Effects::tracer(Vec3 from, Vec3 to, bool sniper)
{
    tracers.push_back({from, to, 0, sniper ? .35f : .07f, sniper ? .06f : .025f,
                       sniper ? Color{140, 220, 255, 255} : Color{255, 214, 150, 255}});
}

void Effects::impact(Vec3 at, Vec3 normal)
{
    // Hot sparks fanning out, a flash on the wall, chips of the surface and dust.
    for (int i = 0; i < 14; i++)
    {
        Vec3 d = (normal + Vec3{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)} * .8f).normalized();
        emit({at,
              d * random.range(5, 17),
              0,
              random.range(.12f, .35f),
              random.range(.05f, .09f),
              -.1f,
              1.5f,
              22,
              0,
              0,
              i % 4 ? Color{255, 200, 120, 255} : Color{255, 250, 225, 255},
              true,
              false});
    }
    emit({at + normal * .04f, {}, 0, .07f, .55f, 2.f, 0, 0, 0, random.range(0, 6.28f), {255, 236, 190, 255}, true, false});
    for (int i = 0; i < 5; i++)
    {
        Vec3 d = (normal * 1.3f + Vec3{random.range(-1, 1), random.range(-.2f, 1), random.range(-1, 1)}).normalized();
        emit({at + normal * .05f,
              d * random.range(2.5f, 6.5f),
              0,
              random.range(.5f, .9f),
              random.range(.035f, .06f),
              0,
              .6f,
              14,
              random.range(-14, 14),
              random.range(0, 6.28f),
              {96, 98, 108, 255},
              false,
              false});
    }
    for (int i = 0; i < 3; i++)
    {
        emit({at + normal * .1f,
              normal * random.range(.4f, 1.2f),
              0,
              random.range(.6f, 1.2f),
              .3f,
              1.4f,
              1.5f,
              -.3f,
              random.range(-1, 1),
              random.range(0, 6.28f),
              {150, 145, 140, 110},
              false,
              true});
    }
    lights.push_back({at + normal * .3f, {9, 6, 3}, 4, .05f, .05f});
    if (decals.size() >= 96)
    {
        decals.erase(decals.begin());
    }
    decals.push_back({at + normal * .015f, normal, 0, random.range(.16f, .24f)});
}

void Effects::hit(Vec3 at, Vec3 from, bool head)
{
    // Armour, not blood: a white flash and sparks thrown back at the shooter.
    Vec3 back = (from - at).lengthSq() > .01f ? (from - at).normalized() : Vec3{0, 1, 0};
    const Color tone = head ? Color{255, 196, 70, 255} : Color{255, 255, 255, 255};
    emit({at, {}, 0, .08f, head ? .9f : .6f, 2.5f, 0, 0, 0, random.range(0, 6.28f), tone, true, false});
    for (int i = 0; i < (head ? 22 : 14); i++)
    {
        Vec3 d = (back * .6f + Vec3{random.range(-1, 1), random.range(-.4f, 1), random.range(-1, 1)}).normalized();
        emit({at,
              d * random.range(3, head ? 11.f : 8.f),
              0,
              random.range(.15f, .35f),
              random.range(.05f, .1f),
              -.1f,
              2,
              14,
              0,
              0,
              i % 3 ? tone : Color{255, 120, 70, 255},
              true,
              false});
    }
    lights.push_back({at, head ? Vec3{9, 7, 3} : Vec3{6, 6, 6}, 3, .06f, .06f});
}

void Effects::eliminate(Vec3 at, Color colour)
{
    // The body comes apart into blocks of its colour, with a column of light
    // where it stood and a flash that reaches the walls around.
    const Vec3 chest = at + Vec3{0, 1.2f, 0};
    pulse({at + Vec3{0, .1f, 0}, {0, 1, 0}, 0, .45f, 3.2f, {255, 255, 255, 230}});
    pulse({chest, {0, 1, 0}, 0, .6f, 4.5f, colour});
    lights.push_back({chest, Vec3{colour.r / 255.f, colour.g / 255.f, colour.b / 255.f} * 70 + Vec3{20, 20, 20}, 16,
                      .5f, .5f});
    for (int i = 0; i < 46; i++)
    {
        Vec3 d{random.range(-1, 1), random.range(-.2f, 1.2f), random.range(-1, 1)};
        const bool white = i % 5 == 0;
        emit({chest + Vec3{random.range(-.3f, .3f), random.range(-.9f, .7f), random.range(-.3f, .3f)},
              d * random.range(2, 7) + Vec3{0, 2, 0},
              0,
              random.range(.7f, 1.4f),
              random.range(.07f, .16f),
              -.05f,
              1.2f,
              9,
              random.range(-12, 12),
              random.range(0, 6.28f),
              white ? Color{255, 255, 255, 255} : colour,
              white,
              false});
    }
    for (int i = 0; i < 24; i++)
    {
        // Light rising in a narrow column.
        emit({at + Vec3{random.range(-.35f, .35f), random.range(0, 2.2f), random.range(-.35f, .35f)},
              {0, random.range(4, 12), 0},
              0,
              random.range(.35f, .7f),
              random.range(.08f, .14f),
              -.06f,
              .4f,
              -2,
              0,
              0,
              Color{uint8_t(std::min(255, colour.r + 90)), uint8_t(std::min(255, colour.g + 90)),
                    uint8_t(std::min(255, colour.b + 90)), 255},
              true,
              false});
    }
}

void Effects::explosion(Vec3 at, Vec3 normal)
{
    bool contact = normal.lengthSq() > .5f;
    normal = contact ? normal.normalized() : Vec3{0, 1, 0};
    pulse({at, normal, 0, .49f, 6.45f, {255, 176, 77, 215}, true});
    lights.push_back({at + normal * 1.35f, {113, 42, 9}, 16, .43f, .43f});
    for (int i = 0; i < 26; i++)
    {
        Vec3 d = Vec3{random.range(-1, 1), random.range(.12f, 1), random.range(-1, 1)}.normalized();
        if (contact && d.dot(normal) < 0)
        {
            d = d - normal * (1.55f * d.dot(normal));
        }
        emit({at + d * .36f,
              d * random.range(6, 18) + normal * random.range(1, 7),
              0,
              random.range(.42f, .8f),
              random.range(2.4f, 3.9f),
              2.45f,
              3.2f,
              -2,
              0,
              random.range(0, 6.28f),
              {255, (unsigned char)random.range(120, 200), 70, 255},
              true,
              false});
    }
    for (int i = 0; i < 70; i++)
    {
        Vec3 d{random.range(-1, 1), random.range(-.3f, 1), random.range(-1, 1)};
        d += normal * .33f;
        emit({at,
              d * random.range(12, 34),
              0,
              random.range(.4f, 1.f),
              .1f,
              0,
              .5f,
              18,
              0,
              0,
              {255, 220, 150, 255},
              true,
              false});
    }
    for (int i = 0; i < 26; i++)
    {
        Vec3 d = Vec3{random.range(-1, 1), random.range(0, 1), random.range(-1, 1)}.normalized();
        emit({at + d,
              d * random.range(1, 5),
              0,
              random.range(1.6f, 3.2f),
              random.range(2.f, 3.5f),
              2.2f,
              1.1f,
              -.6f,
              random.range(-.8f, .8f),
              random.range(0, 6.28f),
              {70, 66, 64, 150},
              false,
              true});
    }
    if (contact)
    {
        // The impact centre comes from a sphere sweep plus a small push out.
        if (decals.size() >= 96)
        {
            decals.erase(decals.begin());
        }
        decals.push_back({at - normal * (rocket::collisionRadius + .18f), normal, -3, 2.6f});
    }
}

void Effects::rocketTrail(Vec3 at, Vec3 velocity, float dt)
{
    Vec3 back = velocity.normalized() * -1;
    int n = std::clamp(int(std::ceil(dt * 90)), 1, 8);
    for (int i = 0; i < n; i++)
    {
        emit({at + back * random.range(.4f, 1.f) - velocity * (dt * float(i) / float(n)),
              back * 3 + Vec3{random.range(-.5f, .5f), random.range(-.2f, .8f), random.range(-.5f, .5f)},
              0,
              random.range(.9f, 1.6f),
              .35f,
              1.6f,
              1.2f,
              -.4f,
              random.range(-1, 1),
              random.range(0, 6.28f),
              {190, 185, 180, 120},
              false,
              true});
    }
    emit({at + back * .6f, back * 6, 0, .08f, .55f, -2, 2, 0, 0, 0, {255, 170, 80, 255}, true, false});
    lights.push_back({at + back * .5f, {40, 18, 5}, 9, dt * 1.5f, dt * 1.5f});
}

void Effects::spawnFlash(Vec3 at, Color team)
{
    // Teleport in: a ring on the floor, a spiral of motes climbing the body,
    // a brief column of light and a burst of sparks at chest height.
    Color white{235, 250, 255, 255};
    pulse({at + Vec3{0, .14f, 0}, {0, 1, 0}, 0, .8f, 2.3f, {team.r, team.g, team.b, 210}});
    lights.push_back({at + Vec3{0, 2, 0}, Vec3{team.r / 255.f, team.g / 255.f, team.b / 255.f} * 34, 11, .9f, .9f});
    for (int i = 0; i < 70; i++)
    {
        float a = random.range(0, 6.28f), r = random.range(.55f, .95f);
        Vec3 out{std::cos(a), 0, std::sin(a)};
        Vec3 swirl = Vec3{-out.z, 0, out.x} * random.range(1.5f, 3.f);
        emit({at + out * r + Vec3{0, random.range(0, 1.7f), 0},
              swirl + Vec3{0, random.range(1.5f, 3.5f), 0} - out * .6f, 0, random.range(.7f, 1.3f),
              random.range(.07f, .12f), -.05f, 1.2f, 0, 0, 0, i % 4 ? team : white, true, false});
    }
    for (int i = 0; i < 9; i++)
    {
        emit({at + Vec3{0, .25f * float(i), 0},
              {0, .6f, 0},
              0,
              .6f,
              .6f,
              .9f,
              2,
              0,
              0,
              0,
              {team.r, team.g, team.b, 170},
              true,
              false});
    }
    for (int i = 0; i < 24; i++)
    {
        float a = random.range(0, 6.28f);
        emit({at + Vec3{0, 1.2f, 0}, Vec3{std::cos(a), random.range(-.3f, .8f), std::sin(a)} * random.range(4.f, 7.f),
              0, random.range(.25f, .45f), .05f, -.05f, 3, 6, 0, 0, white, true, false});
    }
}

void Effects::pickup(Vec3 at, Color color)
{
    pulse({at, {0, 1, 0}, 0, .37f, 1.59f, color});
    lights.push_back({at, Vec3{color.r / 255.f, color.g / 255.f, color.b / 255.f} * 18, 7, .3f, .3f});
    for (int i = 0; i < 24; i++)
    {
        float a = random.range(0, 6.28f);
        emit({at, Vec3{std::cos(a), random.range(.5f, 2), std::sin(a)} * 3, 0, random.range(.3f, .6f), .1f, -.1f, 2, 4,
              0, 0, color, true, false});
    }
}

void Effects::clear()
{
    particles.clear();
    tracers.clear();
    decals.clear();
    lights.clear();
    pulses.clear();
    fireworks.clear();
    shake = 0;
}

void Effects::update(float dt)
{
    for (auto &wave : pulses)
    {
        wave.age += dt;
    }
    std::erase_if(pulses, [](const Pulse &p) { return p.age >= p.duration; });
    shake = std::max(0.f, shake - dt * 1.8f);
    for (auto &f : fireworks)
    {
        f.fuse -= dt;
        f.velocity.y -= 14 * dt;
        f.position += f.velocity * dt;
        // A spark trail on the way up.
        emit({f.position, {random.range(-.5f, .5f), -1, random.range(-.5f, .5f)}, 0, .35f, .1f, -.1f, 1, 2, 0, 0,
              {255, 230, 170, 255}, true, false});
        if (f.fuse <= 0)
        {
            lights.push_back({f.position, Vec3{f.colour.r / 255.f, f.colour.g / 255.f, f.colour.b / 255.f} * 90, 26,
                              .7f, .7f});
            for (int i = 0; i < 70; i++)
            {
                Vec3 d{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)};
                d = d.normalized();
                emit({f.position, d * random.range(9, 14), 0, random.range(1.f, 1.6f), random.range(.12f, .2f), -.06f,
                      1.6f, 4, 0, 0, i % 6 ? f.colour : Color{255, 255, 255, 255}, true, false});
            }
        }
    }
    std::erase_if(fireworks, [](const Firework &f) { return f.fuse <= 0; });
    for (auto &p : particles)
    {
        p.life += dt;
        p.velocity *= std::exp(-p.drag * dt);
        p.velocity.y -= p.gravity * dt;
        p.position += p.velocity * dt;
        p.size = std::max(.01f, p.size + p.grow * dt);
        p.angle += p.spin * dt;
    }
    std::erase_if(particles, [](const Particle &p) { return p.life >= p.duration; });
    for (auto &t : tracers)
    {
        t.life += dt;
    }
    std::erase_if(tracers, [](const Tracer &t) { return t.life >= t.duration; });
    for (auto &d : decals)
    {
        d.life += dt;
    }
    std::erase_if(decals, [](const Decal &d) { return d.life > 20; });
    for (auto &l : lights)
    {
        l.life -= dt;
    }
    std::erase_if(lights, [](const DynamicLight &l) { return l.life <= 0; });
}

void Effects::collectLights(std::vector<DynamicLight> &out) const
{
    for (const auto &l : lights)
    {
        DynamicLight copy = l;
        float k = l.duration > 0 ? l.life / l.duration : 1;
        copy.color = l.color * std::sqrt(std::clamp(k, 0.f, 1.f));
        out.push_back(copy);
    }
}

void Effects::prepare(const Camera3D &camera, std::span<const Pad> pads, const MapData &map, float time, int quality,
                      const Ferry &ferry, const CoreGlow &core, std::span<const Beacon> beacons, std::span<const Aura> auras,
                      Texture screen, const PhysicsWorld *physics)
{
    studio->hand.wait();
    studio->begun = true;
    studio->hand.start([=, this, &map] { write(*studio, camera, pads, map, time, quality, ferry, core, beacons, auras, screen, physics); });
}

void Effects::write(Studio &room, const Camera3D &camera, std::span<const Pad> pads, const MapData &map, float time, int quality,
                    const Ferry &ferry, const CoreGlow &core, std::span<const Beacon> beacons, std::span<const Aura> auras,
                    Texture screen, const PhysicsWorld *physics) const
{
    Ink &on = room.ink;
    ink = &on;
    on.spots.clear();
    on.batches.clear();
    Vec3 eye{camera.position.x, camera.position.y, camera.position.z};
    Vec3 front = (Vec3{camera.target.x, camera.target.y, camera.target.z} - eye).normalized();
    Vec3 right = front.cross({camera.up.x, camera.up.y, camera.up.z}).normalized();
    Vec3 up = right.cross(front);
    bool additive = false;
    auto batch = [&](Texture tex, float strength) { on.batches.push_back({tex, strength, additive, on.spots.size(), 0}); };
    auto flush = [&] { on.batches.back().count = on.spots.size() - on.batches.back().from; };
    if (!map.transits.empty())
    {
        batch(flame, -2.f);
        for (const auto &t : map.transits)
        {
            if (t.kind == TransitKind::Portal)
            {
                quad(t.entrance + Vec3{0, 2.64f, 0}, {2.32f, 0, 0}, {0, 2.44f, 0}, WHITE);
            }
        }
        flush();
    }
    if (screen.id && map.arena == Arena::Distrito)
    {
        // The giant screens over three of the stands.
        batch(screen, 1.9f);
        for (int i = 1; i < 6; i += 2)
        {
            float a = float(i) * kPi / 3;
            Vec3 side{std::cos(a), 0, -std::sin(a)}, out{std::sin(a), 0, std::cos(a)};
            for (float shift : {-32.f, 32.f})
            {
                quad(out * kScreens + side * shift + Vec3{0, 18.2f, 0}, side * -13.9f, {0, 4.4f, 0}, WHITE);
            }
        }
        flush();
    }
    batch(hole, 1.f);
    for (const auto &d : decals)
    {
        if ((eye - d.position).dot(d.normal) < 0)
        {
            continue;
        }
        Vec3 x = (std::abs(d.normal.y) > .9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}).cross(d.normal).normalized();
        Vec3 y = d.normal.cross(x);
        float fade = std::clamp((20 - d.life) / 4.f, 0.f, 1.f);
        quad(d.position, x * d.size, y * d.size, {255, 255, 255, opacity(fade * (d.size > 1 ? 164 : 218))});
    }
    flush();
    std::vector<const Particle *> order;
    for (const auto &p : particles)
    {
        if (p.smoke && front.dot(p.position - eye) > 0)
        {
            order.push_back(&p);
        }
    }
    std::sort(order.begin(), order.end(),
              [&](auto *a, auto *b) { return front.dot(a->position) > front.dot(b->position); });
    batch(smoke, .71f);
    for (const auto *p : order)
    {
        float k = p->life / p->duration;
        Color c = p->color;
        float nearFade = std::clamp((p->position - eye).length() * .65f, 0.f, 1.f);
        c.a = opacity(c.a * std::min(1.f, k * 8) * (1 - k) * nearFade);
        Vec3 x = right * (std::cos(p->angle) * p->size * .5f);
        Vec3 y = up * (std::sin(p->angle) * p->size * .5f);
        quad(p->position, x + y, (up * std::cos(p->angle) - right * std::sin(p->angle)) * (p->size * .5f), c);
    }
    flush();
    batch(flame, -1.f);
    for (const auto &p : particles)
    {
        if (!p.additive || p.size < 1.28f)
        {
            continue;
        }
        float k = p.life / p.duration;
        float angle = p.angle + k;
        float a = std::cos(angle) * p.size * .62f, b = std::sin(angle) * p.size * .62f;
        Color c = p.color;
        c.b = opacity(255 * k);
        quad(p.position, right * a + up * b, up * a - right * b, c);
    }
    flush();

    additive = true;
    batch(glow, 5.f);
    for (const auto &p : particles)
    {
        if (!p.additive || p.size >= 1.28f)
        {
            continue;
        }
        float k = p.life / p.duration;
        Color c = p.color;
        c.a = opacity(c.a * (1 - k));
        if (p.size < .2f && p.velocity.lengthSq() > 5.f)
        {
            float trail = std::min(.053f, p.life + .011f);
            streak(eye, p.position - p.velocity * trail, p.position, p.size * .51f, c);
            c.a = opacity(c.a * .56f);
        }
        quad(p.position, right * (p.size * .6f), up * (p.size * .6f), c);
    }
    for (const auto &t : tracers)
    {
        float k = t.life / t.duration;
        Vec3 axis = t.b - t.a;
        // A sniper round is there at once, end to end, and then fades from
        // the muzzle out; other rounds race along their path.
        const bool beam = t.duration > .3f;
        float head = beam ? 1.f : std::min(1.f, .14f + k * 1.72f);
        Vec3 a = t.a + axis * (beam ? k * k * .85f : std::max(0.f, k * 1.2f - .2f)), b = t.a + axis * head;
        Color c = t.color;
        c.a = opacity(88 * (1 - k));
        streak(eye, a, b, t.width * 3.1f, c);
        c.a = opacity(249 * (1 - k));
        streak(eye, a, b, t.width, c, .48f);
    }
    for (const auto &wave : pulses)
    {
        if (wave.age < 0)
        {
            continue; // waiting for its turn
        }
        float t = wave.age / wave.duration, left = 1 - t;
        float r = .08f + wave.radius * (1 - left * left);
        float width = wave.blast ? .105f : .064f;
        Color c = wave.colour;
        c.a = opacity(c.a * left);
        arc(wave.centre, wave.normal, r, width, c, 64);
        if (wave.blast)
        {
            // Bright plane along the impacted surface and a thinner spherical
            // shock front. Its silhouette always faces the observer.
            c.a = opacity(76 * left * left);
            arc(wave.centre, (eye - wave.centre).normalized(), r * .86f, width * 1.4f, c, 64);
            c.a = opacity(49 * left);
            arc(wave.centre, wave.normal, r, width * 5.2f, c, 64);
            quad(wave.centre, right * (12.f * left), up * (.68f * left), {255, 185, 104, opacity(146 * left * left)});
        }
    }
    flush();
    batch(glow, 2.38f);
    for (const Pad &p : pads)
    {
        hologram(eye, p, time);
    }
    for (size_t i = 0; i < map.transits.size(); i++)
    {
        const auto &t = map.transits[i];
        if (physics && physics->severed(int(i)))
        {
            continue;
        }
        if ((t.entrance - eye).dot(front) > -3 || (t.exit - eye).dot(front) > -3)
        {
            transitField(eye, right, up, t, time);
        }
    }
    if (core.visible)
    {
        coreField(eye, right, up, core, time);
    }
    for (const auto &b : beacons)
    {
        beacon(eye, b, time);
    }
    for (const auto &a : auras)
    {
        aura(eye, a, time);
    }
    if (quality > 0)
    {
        dust(right, up, eye, map, time);
    }
    if ((ferry.centre - eye).dot(front) > 0)
    {
        for (float side : {-1.f, 1.f})
        {
            Vec3 p = ferry.centre + ferry.basis * Vec3{6.34f * side, .2f, -16.84f};
            Vec3 aft = ferry.basis.column(2) * -1.f;
            float length = 17.f + .73f * std::sin(7.f * time + side);
            Vec3 edge = aft.cross(eye - p).normalized();
            ribbon(p + aft * length, p, edge * .67f, edge * 2.85f, {56, 156, 255, 140}, 0);
            ribbon(p + aft * (length * .39f), p, edge * .36f, edge * 1.6f, {156, 241, 255, 220}, 0);
            quad(p, right * 4.3f, up * 4.3f, {64, 176, 255, 113});
        }
    }
    flush();
}

void Effects::draw(Shader sprite, float time)
{
    if (!std::exchange(studio->begun, false))
    {
        return;
    }
    studio->hand.wait();
    const Ink &on = studio->ink;
    if (on.spots.empty())
    {
        return;
    }
    const auto &gl = *gl33::functions();
    using Spot = Ink::Spot;
    if (!studio->array)
    {
        studio->array = rlLoadVertexArray();
    }
    rlDrawRenderBatchActive();
    rlEnableVertexArray(studio->array);
    if (on.spots.size() > studio->room)
    {
        for (unsigned *b : {&studio->points, &studio->order})
        {
            if (*b)
            {
                rlUnloadVertexBuffer(*b);
            }
        }
        studio->room = on.spots.size() * 3 / 2 / 4 * 4 + 16384;
        studio->points = rlLoadVertexBuffer(nullptr, int(studio->room * sizeof(Spot)), true);
        const auto place = [](int slot, int size, int kind, bool unit, size_t at) {
            rlEnableVertexAttribute(unsigned(slot));
            rlSetVertexAttribute(unsigned(slot), size, kind, unit, int(sizeof(Spot)), int(at));
        };
        place(sprite.locs[SHADER_LOC_VERTEX_POSITION], 3, RL_FLOAT, false, offsetof(Spot, x));
        place(sprite.locs[SHADER_LOC_VERTEX_TEXCOORD01], 2, RL_FLOAT, false, offsetof(Spot, u));
        place(sprite.locs[SHADER_LOC_VERTEX_COLOR], 4, RL_UNSIGNED_BYTE, true, offsetof(Spot, colour));
        std::vector<unsigned> order;
        for (unsigned q = 0; q < unsigned(studio->room); q += 4)
        {
            order.insert(order.end(), {q, q + 1, q + 2, q, q + 2, q + 3});
        }
        studio->order = rlLoadVertexBufferElement(order.data(), int(order.size() * sizeof(unsigned)), false);
    }
    rlEnableVertexBuffer(studio->points);
    // All anew, so as not to wait for the frame that is still using the last ones.
    gl.bufferData(gl33::ArrayBuffer, std::ptrdiff_t(studio->room * sizeof(Spot)), nullptr, gl33::StreamDraw);
    rlUpdateVertexBuffer(studio->points, on.spots.data(), int(on.spots.size() * sizeof(Spot)), 0);
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlEnableShader(sprite.id);
    rlSetUniformMatrix(sprite.locs[SHADER_LOC_MATRIX_MVP], MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
    const float white[4] = {1, 1, 1, 1};
    if (sprite.locs[SHADER_LOC_COLOR_DIFFUSE] >= 0)
    {
        rlSetUniform(sprite.locs[SHADER_LOC_COLOR_DIFFUSE], white, RL_SHADER_UNIFORM_VEC4, 1);
    }
    const int unit = 0;
    rlSetUniform(sprite.locs[SHADER_LOC_MAP_DIFFUSE], &unit, RL_SHADER_UNIFORM_INT, 1);
    rlSetUniform(uniformAt(sprite, "phase"), &time, RL_SHADER_UNIFORM_FLOAT, 1);
    rlActiveTextureSlot(0);
    for (const auto &b : on.batches)
    {
        if (!b.count)
        {
            continue;
        }
        // Changing it sends off what raylib had in store, that lets go of these two.
        rlSetBlendMode(b.additive ? RL_BLEND_ADDITIVE : RL_BLEND_ALPHA);
        rlEnableShader(sprite.id);
        rlEnableVertexArray(studio->array);
        rlEnableTexture(b.texture.id);
        rlSetUniform(uniformAt(sprite, "intensity"), &b.strength, RL_SHADER_UNIFORM_FLOAT, 1);
        gl.drawElements(gl33::Triangles, int(b.count / 4 * 6), gl33::UnsignedInt, reinterpret_cast<const void *>(b.from / 4 * 6 * sizeof(unsigned)));
    }
    rlDisableTexture();
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    rlDisableShader();
    rlSetBlendMode(RL_BLEND_ALPHA);
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}
} // namespace lb::gfx
