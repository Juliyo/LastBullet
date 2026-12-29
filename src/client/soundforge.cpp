#include "client/soundforge.hpp"
#include "client/viewmodel.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>

namespace lb::gfx
{
namespace
{
constexpr int R = kForgeRate;
using Buf = std::vector<float>;

float seconds(size_t i)
{
    return float(i) / float(R);
}
float fall(float t, float rate)
{
    return t < 0 ? 0.f : std::exp(-t * rate);
}
// A strike: a few samples of attack, then an exponential decay.
float strike(float t, float rate, float attack = .0006f)
{
    return t < 0 ? 0.f : std::min(1.f, t / attack) * std::exp(-t * rate);
}
// A swell between two moments, round at both ends.
float swell(float t, float from, float to)
{
    if (t < from || t > to)
    {
        return 0;
    }
    float k = (t - from) / (to - from);
    return std::sin(kPi * k) * std::sin(kPi * k);
}

// State variable filter (topology preserving), happy with a moving cutoff.
struct Filter
{
    float a = 0, b = 0;
    float lp = 0, bp = 0, hp = 0;
    float run(float x, float hz, float q = .707f)
    {
        float g = std::tan(kPi * std::clamp(hz, 12.f, R * .45f) / R), k = 1 / q;
        float a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        float v3 = x - b, v1 = a1 * a + a2 * v3, v2 = b + a2 * a + a3 * v3;
        a = 2 * v1 - a;
        b = 2 * v2 - b;
        lp = v2;
        bp = v1;
        hp = x - k * v1 - v2;
        return lp;
    }
};

Buf blank(float length)
{
    return Buf(size_t(std::max(.01f, length) * R), 0.f);
}

void add(Buf &into, const Buf &from, float at = 0, float gain = 1)
{
    const size_t start = size_t(std::max(0.f, at) * R);
    if (into.size() < start + from.size())
    {
        into.resize(start + from.size(), 0.f);
    }
    for (size_t i = 0; i < from.size(); i++)
    {
        into[start + i] += from[i] * gain;
    }
}

// Modes of a struck metal part: frequency, decay per second and level.
struct Mode
{
    float hz, rate, level;
};
void ring(Buf &b, float at, std::initializer_list<Mode> modes, float gain, float pitch, Random &random)
{
    const size_t start = size_t(at * R);
    for (const auto &m : modes)
    {
        const float hz = m.hz * pitch * random.range(.97f, 1.03f), phase = random.range(0, 2 * kPi);
        const size_t length = std::min(b.size() - std::min(b.size(), start), size_t(R * 6.f / m.rate) + 1);
        for (size_t i = 0; i < length; i++)
        {
            float t = seconds(i);
            b[start + i] += std::sin(phase + 2 * kPi * hz * t) * strike(t, m.rate, .0003f) * m.level * gain;
        }
    }
}

// Filtered noise between two moments, for slides, air and hiss.
void hiss(Buf &b, float from, float to, float hzFrom, float hzTo, float q, float gain, Random &random,
          bool round = true)
{
    Filter f;
    for (size_t i = size_t(from * R); i < std::min(b.size(), size_t(to * R)); i++)
    {
        float k = (seconds(i) - from) / (to - from);
        f.run(random.range(-1, 1), hzFrom + (hzTo - hzFrom) * k, q);
        float env = round ? swell(seconds(i), from, to) : fall(seconds(i) - from, 6 / (to - from));
        b[i] += f.bp * env * gain;
    }
}

// A part of the gun or the suit knocking into place.
void clack(Buf &b, float at, float pitch, float gain, Random &random, float bright = 1)
{
    Filter f;
    const size_t start = size_t(at * R);
    for (size_t i = 0; i < size_t(.09f * R) && start + i < b.size(); i++)
    {
        float t = seconds(i);
        f.run(random.range(-1, 1), 2400 * pitch * bright, 1.1f);
        b[start + i] += (f.bp * 1.4f * strike(t, 170) + std::sin(2 * kPi * 170 * pitch * t) * .5f * strike(t, 70)) * gain;
    }
    ring(b, at, {{820, 55, .22f}, {1930, 85, .18f}, {3150, 120, .12f}, {4720, 160, .07f * bright}}, gain, pitch,
         random);
}

// Freeverb: eight damped combs, then four allpass diffusers.
Buf reverb(const Buf &dry, float room, float damp, float wet, float tail, float width = 1)
{
    constexpr std::array<int, 8> combs{1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
    constexpr std::array<int, 4> passes{556, 441, 341, 225};
    Buf out(dry.size() + size_t(tail * R), 0.f);
    std::array<Buf, 8> cb;
    std::array<float, 8> store{};
    std::array<size_t, 8> ci{};
    for (size_t k = 0; k < 8; k++)
    {
        cb[k].assign(size_t(float(combs[k]) * width), 0.f);
    }
    std::array<Buf, 4> ab;
    std::array<size_t, 4> ai{};
    for (size_t k = 0; k < 4; k++)
    {
        ab[k].assign(size_t(passes[k]), 0.f);
    }
    for (size_t i = 0; i < out.size(); i++)
    {
        const float x = i < dry.size() ? dry[i] : 0.f;
        float sum = 0;
        for (size_t k = 0; k < 8; k++)
        {
            float y = cb[k][ci[k]];
            store[k] = y * (1 - damp) + store[k] * damp;
            cb[k][ci[k]] = x * .12f + store[k] * room;
            ci[k] = (ci[k] + 1) % cb[k].size();
            sum += y;
        }
        for (size_t k = 0; k < 4; k++)
        {
            float y = ab[k][ai[k]];
            ab[k][ai[k]] = sum + y * .5f;
            sum = y - sum;
            ai[k] = (ai[k] + 1) % ab[k].size();
        }
        out[i] = x + sum * wet;
    }
    return out;
}

// The facades of the street answer: a few darker repeats.
Buf echoes(const Buf &dry, std::initializer_list<std::pair<float, float>> repeats, float darkness)
{
    Buf out = dry;
    for (auto [delay, gain] : repeats)
    {
        Filter f;
        const size_t d = size_t(delay * R);
        out.resize(std::max(out.size(), dry.size() + d), 0.f);
        for (size_t i = 0; i < dry.size(); i++)
        {
            out[i + d] += f.run(dry[i], darkness) * gain;
        }
    }
    return out;
}

void lowpass(Buf &b, float hz)
{
    Filter f;
    for (auto &s : b)
    {
        s = f.run(s, hz);
    }
}
void highpass(Buf &b, float hz)
{
    Filter f;
    for (auto &s : b)
    {
        f.run(s, hz);
        s = f.hp;
    }
}

// Soft clipping, the trailing silence cut and the peak set.
Buf finish(Buf b, float level, float drive = 1)
{
    // No DC offset to thump the speakers.
    highpass(b, 22);
    float peak = 0;
    for (float &s : b)
    {
        s = drive > 1 ? std::tanh(s * drive) / std::tanh(drive) : s;
        peak = std::max(peak, std::abs(s));
    }
    if (peak <= 0)
    {
        return b;
    }
    size_t end = b.size();
    while (end > 64 && std::abs(b[end - 1]) < peak * .0012f)
    {
        end--;
    }
    b.resize(std::min(b.size(), end + 32));
    const float k = level / peak;
    const size_t fade = std::min(b.size() / 4, size_t(R / 50));
    for (size_t i = 0; i < b.size(); i++)
    {
        b[i] *= k;
        if (i + fade >= b.size())
        {
            b[i] *= float(b.size() - i) / float(fade + 1);
        }
    }
    return b;
}

// ------------------------------------------------------------------ guns --
struct Gun
{
    float crack, crackHz;          // the supersonic snap
    float body, bodyHz, bodyRate;  // the blast
    float thump, thumpHz, thumpRate; // the punch in the chest
    float mech, mechPitch;         // the action cycling
    float room, wet, tail;         // the street afterwards
    float length, drive;
};

Buf gunshot(const Gun &g, uint32_t seed, bool far)
{
    Random random(seed);
    Buf dry = blank(g.length);
    Filter crack, body, air;
    float phase = 0;
    const float tone = random.range(.94f, 1.06f);
    for (size_t i = 0; i < dry.size(); i++)
    {
        const float t = seconds(i), n = random.range(-1, 1);
        crack.run(n, g.crackHz * tone, .9f);
        body.run(n, g.bodyHz * tone * (1 + 7 * fall(t, 55)), .8f);
        air.run(n, 5200, .6f);
        phase += 2 * kPi * g.thumpHz * tone * (1 + 2.2f * fall(t, 45)) / R;
        float v = crack.hp * g.crack * strike(t, 520, .0002f) + air.hp * .25f * g.crack * strike(t, 160, .0002f);
        v += body.lp * g.body * 2.2f * strike(t, g.bodyRate, .0005f);
        v += std::sin(phase) * g.thump * strike(t, g.thumpRate, .0009f);
        dry[i] = v;
    }
    if (g.mech > 0)
    {
        clack(dry, .004f, g.mechPitch, g.mech * .5f, random, 1.3f);
    }
    if (!far)
    {
        return finish(reverb(dry, g.room, .35f, g.wet, g.tail), .95f, g.drive);
    }
    // From afar: the snap and the highs are gone, the street does the rest.
    lowpass(dry, 950);
    Buf distant = echoes(dry, {{.09f, .5f}, {.21f, .34f}, {.38f, .2f}}, 1400);
    return finish(reverb(distant, std::min(.93f, g.room + .07f), .55f, g.wet * 2.4f, g.tail + .8f, 1.4f), .9f,
                  1.4f);
}

const Gun kGuns[] = {
    // Pistol: dry and snappy.
    {.85f, 3100, .9f, 950, 46, .7f, 125, 36, .9f, 1.25f, .8f, .15f, .9f, .32f, 1.7f},
    // Assault rifle.
    {.95f, 2600, 1.f, 720, 42, .95f, 96, 32, .7f, 1.f, .82f, .14f, 1.f, .36f, 2.f},
    // Sniper: a whip crack, a heavy blast and a long roll down the streets.
    {1.6f, 4200, 1.55f, 540, 15, 1.7f, 54, 10, .4f, .9f, .9f, .26f, 2.4f, 1.3f, 3.4f},
    // Rocket launcher (its whoosh is added on top).
    {.4f, 1800, 1.1f, 420, 15, 1.2f, 58, 12, .5f, .7f, .85f, .18f, 1.4f, .7f, 1.8f},
    // Shotgun: all body.
    {.9f, 2200, 1.4f, 480, 23, 1.25f, 60, 19, .5f, .85f, .85f, .17f, 1.4f, .55f, 2.4f},
    // Machine gun: short so the bursts stay clean.
    {.75f, 2450, .95f, 660, 52, 1.f, 86, 40, .5f, 1.1f, .78f, .13f, .8f, .2f, 2.2f},
    // Submachine gun: tight and bright, quick enough to blur together.
    {1.f, 3300, .85f, 820, 58, .8f, 110, 44, .55f, 1.3f, .76f, .12f, .7f, .22f, 2.1f},
};

Buf shot(Weapon w, uint32_t seed, bool far)
{
    Buf b = gunshot(kGuns[size_t(w)], seed, far);
    if (far)
    {
        return b;
    }
    Random random(seed * 7 + 1);
    if (w == Weapon::Rocket)
    {
        Buf whoosh = blank(1.1f);
        hiss(whoosh, .02f, 1.05f, 500, 2600, 1.6f, 1.1f, random);
        hiss(whoosh, .0f, .5f, 3000, 6000, .8f, .35f, random, false);
        add(b, whoosh, 0, .5f);
        return finish(b, .95f, 1.3f);
    }
    if (w == Weapon::Sniper)
    {
        // A deep boom under the crack that rolls back from the buildings.
        Buf boom = blank(1.2f);
        float phase = 0;
        for (size_t i = 0; i < boom.size(); i++)
        {
            const float t = seconds(i);
            phase += 2 * kPi * (38 + 60 * fall(t, 18)) / R;
            boom[i] = std::sin(phase) * strike(t, 7, .001f) + random.range(-1, 1) * .35f * strike(t, 26, .0005f);
        }
        lowpass(boom, 420);
        add(b, echoes(boom, {{.16f, .45f}, {.34f, .28f}, {.55f, .16f}}, 900), 0, .95f);
        // The bolt, worked in the time between shots: up and back, forward and down.
        clack(b, .34f, .85f, .32f, random);
        hiss(b, .38f, .5f, 1800, 2400, 2.f, .14f, random);
        clack(b, .52f, .7f, .3f, random);
        hiss(b, .62f, .74f, 2400, 1800, 2.f, .12f, random);
        clack(b, .78f, 1.05f, .38f, random);
        return finish(b, .97f, 1.6f);
    }
    if (w == Weapon::Shotgun)
    {
        // A fat boom in the chest under the blast, and the shot rattling off
        // whatever it hit a moment later.
        Buf boom = blank(.7f);
        float phase = 0;
        Filter grit;
        for (size_t i = 0; i < boom.size(); i++)
        {
            const float t = seconds(i);
            phase += 2 * kPi * (46 + 95 * fall(t, 22)) / R;
            grit.run(random.range(-1, 1), 3400, 1.1f);
            float rattle = 0;
            for (int k = 0; k < 7; k++)
            {
                rattle += strike(t - .035f - .011f * float(k) - .004f * float(k * k % 5), 180, .0004f);
            }
            boom[i] = std::sin(phase) * 1.2f * strike(t, 9, .0008f) + grit.bp * .5f * rattle;
        }
        add(b, boom, 0, .9f);
        // The pump: a crisp rack back and forward, and the spent shell.
        hiss(b, .36f, .46f, 1300, 1900, 1.8f, .2f, random);
        clack(b, .37f, .75f, .55f, random, 1.3f);
        clack(b, .5f, 1.f, .6f, random, 1.3f);
        ring(b, .6f, {{3900, 22, .05f}, {6100, 30, .03f}}, .4f, random.range(.95f, 1.05f), random);
        ring(b, .68f, {{4300, 26, .04f}}, .22f, random.range(.95f, 1.05f), random);
        return finish(b, .97f, 1.5f);
    }
    return finish(b, .95f);
}

// ---------------------------------------------------------------- reloads --
Buf reload(Weapon w, uint32_t seed)
{
    Random random(seed);
    Buf b = blank(3);
    switch (w)
    {
    case Weapon::Pistol:
        clack(b, .02f, 1.15f, .7f, random);
        hiss(b, .06f, .16f, 1600, 2200, 1.5f, .25f, random);
        clack(b, .24f, 1.3f, .9f, random);
        clack(b, .4f, 1.05f, 1.f, random, 1.2f);
        break;
    case Weapon::Assault:
        clack(b, .08f, .95f, .8f, random);
        hiss(b, .14f, .34f, 1300, 1900, 1.4f, .3f, random);
        clack(b, .62f, 1.1f, .9f, random);
        clack(b, .7f, 1.25f, .45f, random);
        hiss(b, 1.02f, 1.14f, 1900, 2600, 2.f, .3f, random);
        clack(b, 1.18f, .9f, 1.f, random, 1.2f);
        break;
    case Weapon::Sniper:
        clack(b, .05f, .9f, .6f, random);
        hiss(b, .12f, .26f, 1700, 2300, 2.f, .3f, random);
        clack(b, .44f, 1.2f, .8f, random);
        hiss(b, .6f, .72f, 2300, 1700, 2.f, .3f, random);
        clack(b, .74f, 1.f, .9f, random);
        clack(b, .86f, .85f, .7f, random);
        break;
    case Weapon::Rocket: {
        clack(b, .08f, .6f, 1.f, random);
        Buf servo = blank(1.f);
        float phase = 0;
        for (size_t i = 0; i < servo.size(); i++)
        {
            float t = seconds(i);
            phase += 2 * kPi * (260 + 330 * t) / R;
            float saw = std::fmod(phase / (2 * kPi), 1.f) * 2 - 1;
            servo[i] = (saw * .25f + std::sin(phase) * .3f) * swell(t, 0, .8f);
        }
        lowpass(servo, 2400);
        add(b, servo, .3f, .55f);
        clack(b, 1.22f, .55f, 1.2f, random);
        hiss(b, 1.26f, 1.5f, 5000, 3000, .7f, .35f, random, false);
        break;
    }
    case Weapon::Shotgun:
        for (float at : {.12f, .42f, .72f, 1.02f})
        {
            hiss(b, at - .06f, at, 1500, 2100, 1.8f, .2f, random);
            clack(b, at, random.range(1.1f, 1.25f), .75f, random);
        }
        clack(b, 1.28f, .8f, .9f, random);
        clack(b, 1.42f, .95f, 1.f, random);
        break;
    case Weapon::Smg:
        clack(b, .08f, 1.1f, .8f, random);
        hiss(b, .14f, .26f, 1900, 2500, 2.f, .25f, random);
        clack(b, .3f, 1.3f, .9f, random);
        clack(b, .62f, .95f, 1.f, random, 1.2f);
        break;
    case Weapon::Machine:
        clack(b, .1f, .8f, .9f, random);
        clack(b, .32f, .7f, .8f, random);
        for (int k = 0; k < 14; k++)
        {
            clack(b, .6f + .03f * float(k) + random.range(0, .015f), random.range(1.5f, 1.9f), .18f, random, 1.4f);
        }
        clack(b, 1.5f, .75f, 1.f, random);
        clack(b, 1.92f, .65f, 1.1f, random);
        hiss(b, 2.22f, 2.36f, 1900, 2600, 2.f, .3f, random);
        clack(b, 2.4f, .9f, 1.f, random, 1.2f);
        break;
    }
    return finish(reverb(b, .6f, .5f, .08f, .3f), .8f);
}

// One piece of the weapon in hand, on its own: the reload the pilot sees is
// put together from these as the hands get to each one.
Buf foley(Foley what, uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.5f);
    const float own = random.range(.95f, 1.05f);
    switch (what)
    {
    case Foley::Out: // it lets go and slides down its well
        clack(b, 0, 1.05f * own, .55f, random);
        hiss(b, .012f, .13f, 1500, 2300, 1.6f, .34f, random);
        break;
    case Foley::In: // the catch bites, with the slap of the palm under it
        hiss(b, 0, .02f, 2300, 1500, 1.6f, .2f, random);
        clack(b, .004f, .92f * own, 1.f, random);
        clack(b, .022f, 1.35f * own, .5f, random, 1.2f);
        break;
    case Foley::Click:
        clack(b, 0, 1.7f * own, .5f, random, 1.3f);
        break;
    case Foley::Back:
        hiss(b, 0, .085f, 1700, 2900, 2.f, .4f, random);
        clack(b, .078f, 1.08f * own, .8f, random, 1.2f);
        break;
    case Foley::Home:
        clack(b, 0, .82f * own, 1.1f, random, 1.2f);
        clack(b, .016f, 1.25f * own, .45f, random, 1.3f);
        break;
    case Foley::Shell:
        hiss(b, 0, .03f, 1500, 2100, 1.8f, .25f, random);
        clack(b, .01f, 1.18f * own, .8f, random);
        clack(b, .055f, 1.5f * own, .35f, random);
        break;
    case Foley::Cover: // sheet steel
        clack(b, 0, .72f * own, 1.f, random);
        ring(b, .003f, {{640, 24, .16f}, {1480, 32, .10f}}, .7f, own, random);
        break;
    case Foley::Belt:
        for (int k = 0; k < 6; k++)
        {
            clack(b, .024f * float(k) + random.range(0, .010f), random.range(1.5f, 1.9f), .32f, random, 1.4f);
        }
        break;
    case Foley::Spin: // a ratchet that runs down
        for (float at = 0, step = .018f; at < .38f; at += step, step *= 1.10f)
        {
            clack(b, at, 1.55f * own, .42f * (1 - at), random, 1.3f);
        }
        break;
    case Foley::Count:
        break;
    }
    return finish(reverb(b, .5f, .6f, .06f, .15f), .8f);
}

// ------------------------------------------------------------------ body --
Buf footstep(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.3f);
    Filter heel, grit;
    const float weight = random.range(.8f, 1.2f), scuff = random.range(.4f, 1.f);
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i), n = random.range(-1, 1);
        heel.run(n, 160 * weight, .9f);
        grit.run(n, random.range(2200, 3400), 1.2f);
        b[i] = heel.lp * 3.f * strike(t, 38, .002f) + std::sin(2 * kPi * 72 * weight * t) * .5f * strike(t, 30, .002f) +
               grit.bp * scuff * .7f * (strike(t - .012f, 60, .004f) + .5f * strike(t - .05f, 90, .003f));
    }
    // The armoured boot.
    ring(b, .003f, {{2750, 90, .05f}, {4100, 120, .03f}}, 1, random.range(.9f, 1.1f), random);
    return finish(reverb(b, .55f, .6f, .05f, .2f), .8f);
}

Buf jump(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.5f);
    Filter push;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i);
        push.run(random.range(-1, 1), 140, .8f);
        b[i] = push.lp * 2.5f * strike(t, 30, .004f) + std::sin(2 * kPi * 85 * t) * .35f * strike(t, 25, .003f);
    }
    hiss(b, .02f, .42f, 420, 1500, 1.2f, .55f, random);
    // The suit's thrusters give a short breath.
    hiss(b, .0f, .18f, 2800, 4200, .9f, .2f, random, false);
    return finish(b, .8f);
}

// The suit powers down and the pilot bursts into coins.
Buf death(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(1.4f);
    float phase = 0;
    const float start = random.range(780, 980);
    Filter thud;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i);
        float hz = start * std::exp(-t * 3.4f) + 70;
        phase += 2 * kPi * hz / R;
        float square = std::sin(phase) > 0 ? 1.f : -1.f;
        // Stepped like a failing circuit.
        float stepped = std::round((std::sin(phase) * .6f + square * .25f) * 6) / 6;
        thud.run(random.range(-1, 1), 120, .8f);
        b[i] = stepped * .32f * swell(t, 0, .75f) + thud.lp * 3.f * strike(t, 18, .002f);
    }
    lowpass(b, 3800);
    for (int k = 0; k < 16; k++)
    {
        float at = .08f + std::pow(random.range(0, 1), 1.4f) * .9f;
        ring(b, at, {{random.range(2600, 4200), 22, .16f}, {random.range(5200, 7400), 35, .09f}}, .7f, 1, random);
    }
    return finish(reverb(b, .75f, .4f, .16f, .6f), .85f);
}

Buf coins(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(1.2f);
    for (int k = 0; k < 26; k++)
    {
        float at = std::pow(random.range(0, 1), 1.6f) * 1.f;
        ring(b, at, {{random.range(2400, 4100), 20, .14f}, {random.range(5000, 7800), 30, .08f}},
             random.range(.4f, 1.f), 1, random);
    }
    return finish(reverb(b, .7f, .3f, .14f, .5f), .7f);
}

Buf health(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(1.1f);
    constexpr float notes[] = {523.3f, 659.3f, 784.f, 1046.5f};
    for (int k = 0; k < 4; k++)
    {
        const float at = .07f * float(k);
        for (size_t i = size_t(at * R); i < b.size(); i++)
        {
            float t = seconds(i) - at, p = 2 * kPi * notes[k] * t;
            b[i] += (std::sin(p) * .4f + std::sin(2 * p) * .08f) * strike(t, 4.5f, .012f);
        }
    }
    hiss(b, 0, .6f, 6000, 9000, .7f, .07f, random);
    return finish(reverb(b, .8f, .3f, .22f, .7f), .7f);
}

Buf pickup(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.5f);
    clack(b, 0, 1.1f, .8f, random);
    for (auto [at, hz] : {std::pair{.05f, 988.f}, {.11f, 1480.f}})
    {
        for (size_t i = size_t(at * R); i < b.size(); i++)
        {
            float t = seconds(i) - at;
            b[i] += (std::sin(2 * kPi * hz * t) * .35f + std::sin(4 * kPi * hz * t) * .07f) * strike(t, 14, .003f);
        }
    }
    return finish(reverb(b, .7f, .3f, .15f, .4f), .75f);
}

Buf aim(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.35f);
    hiss(b, 0, .16f, 1400, 2200, 1.f, .5f, random);
    clack(b, .1f, 1.6f, .35f, random, 1.3f);
    return finish(b, .55f);
}

Buf explosion(uint32_t seed, bool far)
{
    Random random(seed);
    Buf b = blank(2.6f);
    Filter body, crack;
    float phase = 0;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i), n = random.range(-1, 1);
        body.run(n, 180 + 2600 * fall(t, 9), .7f);
        crack.run(n, 3000, .7f);
        phase += 2 * kPi * (38 + 60 * fall(t, 6)) / R;
        b[i] = body.lp * 3.2f * strike(t, 3.2f, .002f) + crack.hp * 1.2f * strike(t, 90, .0003f) +
               std::sin(phase) * 1.1f * strike(t, 3.f, .004f);
    }
    // Debris raining down.
    for (int k = 0; k < 40; k++)
    {
        float at = .15f + std::pow(random.range(0, 1), 1.3f) * 1.8f;
        clack(b, at, random.range(.6f, 1.6f), random.range(.05f, .22f) * (1 - at / 2.2f), random, .8f);
    }
    if (far)
    {
        lowpass(b, 520);
        b = echoes(b, {{.12f, .45f}, {.3f, .3f}, {.55f, .18f}}, 600);
        return finish(reverb(b, .93f, .6f, .6f, 2.5f, 1.4f), .9f, 1.5f);
    }
    return finish(reverb(b, .9f, .45f, .24f, 2.f), .97f, 2.2f);
}

// ------------------------------------------------------------- feedback --
// Hits: a dry, muted thud with a tight tick on top, felt more than heard. No bells:
// the head adds a deeper crack and a short knock of armour.
Buf hit(uint32_t seed, bool head)
{
    Random random(seed);
    Buf b = blank(head ? .3f : .14f);
    Filter body, snap;
    float thump = 0;
    for (size_t i = 0; i < b.size(); i++)
    {
        const float t = seconds(i);
        body.run(random.range(-1, 1), head ? 700 : 950, .9f);
        snap.run(random.range(-1, 1), head ? 2600 : 3800, 1.6f);
        thump += 2 * kPi * ((head ? 150 : 210) * std::exp(-t * 30) + (head ? 70 : 95)) / R;
        b[i] = body.bp * (head ? 1.5f : 1.1f) * strike(t, head ? 55 : 80, .0003f) +
               snap.bp * (head ? .7f : .45f) * strike(t, 260, .0001f) +
               std::sin(thump) * (head ? .9f : .6f) * strike(t, head ? 24 : 38, .0006f);
    }
    if (head)
    {
        // The knock of a helmet: low, damped, gone at once.
        ring(b, .0f, {{620, 38, .35f}, {1390, 55, .16f}}, 1, 1, random);
        return finish(reverb(b, .55f, .5f, .07f, .2f), .92f, 1.5f);
    }
    return finish(b, .85f, 1.4f);
}

Buf elimination(uint32_t seed)
{
    // A body blow, a falling sub drop and a bright two-note "cha-ching" with a shimmer
    // that rises into it: the kill lands in the chest and rings in the ears.
    Random random(seed);
    Buf b = blank(1.4f);
    Filter punch, crack, air;
    float sub = 0;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i);
        punch.run(random.range(-1, 1), 260, .9f);
        crack.run(random.range(-1, 1), 3200, 1.4f);
        sub += 2 * kPi * (95 * std::exp(-t * 7) + 38) / R;
        b[i] = punch.lp * 3.4f * strike(t, 26, .0008f) + crack.bp * .9f * strike(t, 90, .0002f) +
               std::sin(sub) * .85f * strike(t, 5.5f, .003f);
        // The shimmer: filtered noise swelling up to the bell.
        air.run(random.range(-1, 1), 7000, .7f);
        b[i] += air.bp * .16f * swell(t, .0f, .09f) * (t < .09f ? 1.f : std::exp(-(t - .09f) * 18));
    }
    ring(b, .05f, {{1319, 6, .42f}, {2638, 9, .16f}, {3957, 14, .08f}}, 1, 1, random);
    ring(b, .12f, {{1976, 4.5f, .5f}, {3951, 7, .18f}, {5927, 12, .08f}}, 1, 1, random);
    Buf jingle = coins(seed + 3);
    add(b, jingle, .12f, .28f);
    return finish(reverb(b, .8f, .35f, .2f, .8f, 1.6f), .92f, 1.35f);
}

// The arena drops a pilot in: three rising electronic notes, the last one held.
Buf arrive()
{
    Buf b = blank(1.2f);
    const float notes[][3] = {{.0f, 784, .09f}, {.08f, 1175, .09f}, {.16f, 1568, .55f}};
    for (const auto &n : notes)
    {
        for (size_t i = size_t(n[0] * R); i < b.size(); i++)
        {
            const float t = seconds(i) - n[0];
            const float p = 2 * kPi * n[1] * t;
            const float env = std::min(1.f, t * 400) * std::exp(-t / n[2] * 2.2f);
            b[i] += (std::sin(p) * .55f + std::sin(2 * p) * .18f + (std::sin(p) > 0 ? .07f : -.07f)) * env;
        }
    }
    return finish(reverb(b, .75f, .4f, .25f, .7f, 1.6f), .8f);
}

// One second of the final countdown: a dry wooden tock with a short electronic blip.
Buf tick(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.25f);
    Filter wood;
    for (size_t i = 0; i < b.size(); i++)
    {
        const float t = seconds(i);
        wood.run(random.range(-1, 1), 1900, 3.5f);
        b[i] = wood.bp * 1.4f * strike(t, 140, .0002f) + std::sin(2 * kPi * 1046 * t) * .45f * strike(t, 28, .001f);
    }
    return finish(reverb(b, .8f, .3f, .15f, .3f), .75f);
}

// --------------------------------------------------------------- objective --
Buf vaultOpen(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(2.2f);
    for (float at : {.0f, .14f, .28f})
    {
        clack(b, at, .5f, 1.3f, random, .7f);
    }
    float phase = 0;
    for (size_t i = size_t(.35f * R); i < size_t(1.3f * R); i++)
    {
        float t = seconds(i);
        phase += 2 * kPi * (90 + 60 * (t - .35f)) / R;
        b[i] += (std::fmod(phase / (2 * kPi), 1.f) - .5f) * .35f * swell(t, .35f, 1.3f);
    }
    hiss(b, 1.25f, 2.1f, 6000, 2500, .6f, .5f, random, false);
    Filter boom;
    for (size_t i = size_t(1.25f * R); i < b.size(); i++)
    {
        float t = seconds(i) - 1.25f;
        boom.run(random.range(-1, 1), 110, .8f);
        b[i] += boom.lp * 3.2f * strike(t, 5, .003f) + std::sin(2 * kPi * 50 * t) * .6f * strike(t, 6, .004f);
    }
    clack(b, 1.25f, .45f, 1.4f, random);
    return finish(reverb(b, .85f, .45f, .25f, 1.2f), .92f, 1.6f);
}

Buf deposit(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(1.8f);
    clack(b, 0, .55f, 1.4f, random, .8f);
    float phase = 0;
    for (size_t i = size_t(.12f * R); i < size_t(1.3f * R); i++)
    {
        float t = seconds(i) - .12f;
        phase += 2 * kPi * (180 + 520 * t * t) / R;
        b[i] += (std::sin(phase) * .3f + std::sin(phase * 2.01f) * .1f) * swell(t, 0, 1.18f);
    }
    for (auto [at, hz] : {std::pair{1.15f, 1318.5f}, {1.27f, 1975.5f}})
    {
        for (size_t i = size_t(at * R); i < b.size(); i++)
        {
            float t = seconds(i) - at;
            b[i] += std::sin(2 * kPi * hz * t) * .35f * strike(t, 9, .003f);
        }
    }
    return finish(reverb(b, .8f, .35f, .2f, .8f), .88f, 1.3f);
}

Buf steal(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(1.2f);
    float phase = 0;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i);
        float hz = (std::fmod(t, .2f) < .1f ? 1180.f : 890.f) * (1 - .25f * t);
        phase += 2 * kPi * hz / R;
        float v = std::sin(phase) > 0 ? .3f : -.3f;
        // Crushed, like a hacked terminal.
        v = std::round(v * 4 + random.range(-.4f, .4f) * (t > .6f)) / 4;
        b[i] = v * swell(t, 0, 1.1f);
    }
    lowpass(b, 4200);
    return finish(reverb(b, .7f, .4f, .15f, .5f), .8f);
}

Buf payout(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(2.6f);
    clack(b, 0, .7f, 1.2f, random);
    ring(b, .05f, {{2093, 3.5f, .45f}, {5230, 6, .22f}, {7840, 10, .1f}}, 1, 1, random);
    ring(b, .2f, {{2637, 3.5f, .4f}, {6590, 6, .18f}}, 1, 1, random);
    Buf rain = coins(seed + 11);
    add(b, rain, .25f, .7f);
    add(b, coins(seed + 12), .55f, .5f);
    hiss(b, .0f, .9f, 900, 5200, 1.f, .3f, random);
    return finish(reverb(b, .85f, .3f, .28f, 1.2f), .92f);
}

Buf revive(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(1.4f);
    float phase = 0;
    for (size_t i = 0; i < size_t(.85f * R); i++)
    {
        float t = seconds(i);
        phase += 2 * kPi * (380 + 2600 * t * t) / R;
        b[i] += std::sin(phase) * .22f * std::min(1.f, t * 6);
    }
    Filter zap;
    for (size_t i = size_t(.85f * R); i < b.size(); i++)
    {
        float t = seconds(i) - .85f;
        zap.run(random.range(-1, 1), 3500, .6f);
        b[i] += (zap.bp * 1.5f + (random.range(0, 1) > .97f ? random.range(-1, 1) : 0.f)) * strike(t, 14, .001f);
    }
    for (auto [at, hz] : {std::pair{.92f, 784.f}, {1.f, 1175.f}})
    {
        for (size_t i = size_t(at * R); i < b.size(); i++)
        {
            float t = seconds(i) - at;
            b[i] += std::sin(2 * kPi * hz * t) * .3f * strike(t, 6, .01f);
        }
    }
    return finish(reverb(b, .75f, .35f, .18f, .6f), .85f);
}

Buf throwing(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.55f);
    hiss(b, 0, .5f, 700, 2200, 1.3f, .9f, random);
    clack(b, .0f, .7f, .3f, random);
    return finish(b, .75f);
}

Buf launch(uint32_t seed, bool portal)
{
    Random random(seed);
    Buf b = blank(1.1f);
    if (portal)
    {
        float phase = 0;
        for (size_t i = 0; i < b.size(); i++)
        {
            float t = seconds(i);
            phase += 2 * kPi * (170 + 520 * fall(t, 9) + 140 * t) / R;
            b[i] = (std::sin(phase) * .3f + std::sin(phase * 1.5f) * .22f + std::sin(phase * 3.02f) * .06f) *
                   strike(t, 4.5f, .004f);
        }
        hiss(b, 0, .8f, 1800, 600, 1.4f, .5f, random);
        return finish(reverb(b, .85f, .25f, .35f, 1.f), .8f);
    }
    Filter kick;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i);
        kick.run(random.range(-1, 1), 150, .8f);
        b[i] = kick.lp * 2.4f * strike(t, 16, .002f) + std::sin(2 * kPi * (55 + 90 * fall(t, 20)) * t) * .6f * strike(t, 12, .002f);
    }
    hiss(b, .0f, .95f, 300, 3200, 1.5f, 1.2f, random);
    return finish(reverb(b, .8f, .4f, .2f, .6f), .88f, 1.3f);
}

Buf crumble(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(1.8f);
    Filter low, lower;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i), n = random.range(-1, 1);
        low.run(n, 900, .8f);
        lower.run(n, 120, .8f);
        b[i] = low.lp * 1.3f * strike(t, 16, .002f) + lower.lp * 4.f * strike(t, 3.8f, .01f);
    }
    for (int k = 0; k < 34; k++)
    {
        float at = std::pow(random.range(0, 1), 1.5f) * 1.3f;
        clack(b, at, random.range(.35f, .9f), random.range(.06f, .25f), random, .5f);
    }
    return finish(reverb(b, .86f, .5f, .3f, 1.f), .92f, 1.6f);
}

Buf ignition(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(1.6f);
    Filter roar;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i), n = random.range(-1, 1);
        roar.run(n, 260 + 900 * fall(t, 3), .7f);
        float crackle = random.range(0, 1) > .996f ? random.range(-1, 1) * .5f : 0.f;
        b[i] = roar.lp * 2.6f * std::min(1.f, t * 18) * std::exp(-t * 2.2f) + crackle * std::exp(-t * 1.4f);
    }
    hiss(b, 0, .35f, 2000, 5000, .7f, .4f, random, false);
    return finish(reverb(b, .8f, .45f, .2f, .8f), .9f, 1.5f);
}

Buf shield(uint32_t seed, bool up)
{
    Random random(seed);
    Buf b = blank(1.f);
    float phase = 0;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i);
        float hz = up ? 130 + 330 * (1 - std::exp(-t * 7)) : 460 * std::exp(-t * 4) + 60;
        phase += 2 * kPi * hz / R;
        float v = std::sin(phase) * .42f + std::sin(phase * 1.5f) * .2f + std::sin(phase * 2.01f) * .14f;
        b[i] = v * (.8f + .2f * std::sin(t * 2 * kPi * 19)) * strike(t, 3.f, .015f);
    }
    if (!up)
    {
        Buf shards = blank(1.f);
        for (int k = 0; k < 18; k++)
        {
            ring(shards, std::pow(random.range(0, 1), 2.f) * .5f,
                 {{random.range(3000, 5600), 30, .12f}, {random.range(6000, 9000), 45, .06f}}, 1, 1, random);
        }
        add(b, shards);
    }
    return finish(reverb(b, .82f, .3f, .3f, .8f), .85f);
}

// Thousands of people: filtered noise with many voices drifting in pitch.
Buf crowd(uint32_t seed)
{
    std::array<float, 40> phase{}, pitch{}, start{};
    Random random(seed);
    for (size_t i = 0; i < phase.size(); i++)
    {
        pitch[i] = random.range(240, 760);
        start[i] = random.range(0, .5f);
    }
    Buf b = blank(3.6f);
    Filter low, band;
    for (size_t n = 0; n < b.size(); n++)
    {
        float t = seconds(n);
        low.run(random.range(-1, 1), 2200, .7f);
        band.run(low.lp, 300, .7f);
        float voices = 0;
        for (size_t i = 0; i < phase.size(); i++)
        {
            float since = t - start[i];
            if (since > 0)
            {
                phase[i] += pitch[i] * (1 + .22f * std::min(since * 2.2f, 1.f) - .08f * since) * 2 * kPi / R;
                float s = std::sin(phase[i]);
                voices += s * s * s * std::min(1.f, since * 7) * std::exp(-since * 1.1f);
            }
        }
        float env = std::min(1.f, t * 2.6f) * std::exp(-t * .8f);
        b[n] = (low.lp - band.lp) * 1.5f * env + voices * .045f * env;
    }
    return finish(reverb(b, .92f, .5f, .4f, 1.5f, 1.5f), .8f);
}

// One throat of the crowd: a buzz through two vowel formants.
struct Throat
{
    float phase = 0;
    Filter f1, f2;
    float run(float hz, float formant1, float formant2)
    {
        phase += hz / R;
        phase -= std::floor(phase);
        float saw = 2 * phase - 1;
        f1.run(saw, formant1, 4);
        f2.run(saw, formant2, 5);
        return f1.bp + .6f * f2.bp;
    }
};

// "Ooooh": the whole stand holds its breath at once.
Buf gasp(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(2.2f);
    constexpr size_t count = 30;
    std::array<Throat, count> throats;
    std::array<float, count> pitch{}, late{};
    for (size_t i = 0; i < count; i++)
    {
        pitch[i] = random.range(130, 330);
        late[i] = random.range(0, .12f);
    }
    for (size_t n = 0; n < b.size(); n++)
    {
        const float t = seconds(n);
        float v = 0;
        for (size_t i = 0; i < count; i++)
        {
            const float s = t - late[i];
            if (s > 0)
            {
                // Up a little, then a long fall: an "o" closing into "u".
                const float glide = 1 + .18f * std::min(1.f, s * 6) - .3f * std::max(0.f, s - .3f);
                v += throats[i].run(pitch[i] * glide, 520 - 120 * std::min(1.f, s), 880 - 200 * std::min(1.f, s)) *
                     swell(s, 0, 1.9f);
            }
        }
        b[n] = v * .06f;
    }
    return finish(reverb(b, .9f, .55f, .5f, 1.2f, 1.5f), .75f);
}

Buf stadium(Buf voice)
{
    // The stadium speakers, kept clean: a voice close to the microphone, only the
    // rumble below it taken away, and a soft hall behind it. Discrete echoes and
    // saturation made it sound metallic, like a robot.
    highpass(voice, 80);
    lowpass(voice, 11000); // also above what the 24 kHz takes hold
    return finish(reverb(voice, .72f, .55f, .11f, .7f, 1.6f), .9f);
}

Buf fanfare()
{
    Buf b = blank(1.7f);
    constexpr float notes[][2] = {{0, 293.7f}, {.17f, 370.f}, {.34f, 440.f}, {.51f, 587.3f}};
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i), v = 0;
        for (auto [at, hz] : notes)
        {
            float s = t - at;
            if (s > 0)
            {
                float hold = at > .5f ? 2.6f : 5.5f;
                for (int k = 1; k < 7; k++)
                {
                    v += std::sin(s * 2 * kPi * hz * float(k)) / float(k) * std::min(1.f, s * 60) *
                         std::exp(-s * hold * (1 + .25f * float(k)));
                }
            }
        }
        b[i] = v * .23f;
    }
    return finish(reverb(b, .88f, .4f, .3f, 1.2f, 1.3f), .85f);
}

Buf bounce(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.6f);
    float phase = 0;
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i);
        // A spring: the pitch wobbles as it settles.
        phase += 2 * kPi * (140 + 360 * t + 40 * std::sin(t * 2 * kPi * 14) * fall(t, 5)) / R;
        b[i] = (std::sin(phase) + .4f * std::sin(phase * 2)) * .5f * strike(t, 6.5f, .002f);
    }
    clack(b, 0, .7f, .6f, random);
    return finish(reverb(b, .6f, .4f, .1f, .3f), .85f);
}

Buf scan()
{
    Buf b = blank(1.f);
    for (size_t i = 0; i < b.size(); i++)
    {
        float t = seconds(i), p = 2 * kPi * (380 * t + 840 * t * t);
        b[i] = (std::sin(p) * .36f + std::sin(p * 1.501f) * .16f) * std::min(1.f, t * 90) * std::exp(-3.2f * t);
    }
    return finish(reverb(b, .85f, .25f, .35f, 1.f), .75f);
}

// The heavy pilot's effort as it charges: a short grunt through the teeth,
// mostly breath with a little voice under it, and the first heavy stomp.
// Kept soft and dark so it sits under the gunfire instead of on top of it.
Buf fury(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.7f);
    Filter glottis, f1, f2, f3, air, stomp;
    float phase = 0, jitter = 0;
    const float pitch = random.range(.92f, 1.06f), open = random.range(.92f, 1.02f);
    for (size_t i = 0; i < b.size(); i++)
    {
        const float t = seconds(i);
        // A real throat never holds a pitch: a slow drift and a little jitter.
        if (i % 160 == 0)
        {
            jitter = random.range(-.04f, .04f);
        }
        const float hz = pitch * (96 + 18 * std::exp(-t * 9)) * (1 + jitter + .02f * std::sin(t * 31));
        phase += hz / R;
        // A soft pulse rather than a buzz: the saw rounded off by the throat.
        glottis.run((phase - std::floor(phase)) * 2 - 1, 700, .7f);
        const float noise = random.range(-1, 1);
        const float voice = glottis.lp * 1.6f * (1 + .25f * random.range(-1, 1));
        const float source = voice * .45f + noise * .55f; // more breath than voice
        f1.run(source, 620 * open, 2.6f);
        f2.run(source, 1150 * open, 3.f);
        f3.run(source, 2500, 3.5f);
        air.run(noise, 900, .9f);
        stomp.run(noise, 90, .8f);
        const float level = std::min(1.f, t / .035f) * std::exp(-std::max(0.f, t - .12f) * 6.5f);
        b[i] = (f1.bp + f2.bp * .6f + f3.bp * .2f) * level * .8f + air.bp * .25f * level +
               stomp.lp * 2.f * strike(t - .02f, 16, .003f);
    }
    lowpass(b, 4200);
    return finish(reverb(b, .35f, .55f, .04f, .2f), .55f);
}

// The healing beam: a soft, warm swell with a little shimmer on top, round
// enough to listen to for seconds on end.
Buf mend(float root)
{
    Buf b = blank(.9f);
    for (size_t i = 0; i < b.size(); i++)
    {
        const float t = seconds(i);
        const float glide = 1 + .03f * (1 - std::exp(-t * 8));
        auto voice = [&](float hz, float level) {
            const float p = 2 * kPi * hz * glide * t;
            return (std::sin(p) + .18f * std::sin(2 * p) + .05f * std::sin(3 * p)) * level;
        };
        const float body = voice(root, .5f) + voice(root * 1.5f, .3f) + voice(root * 2, .16f);
        const float shimmer = std::sin(2 * kPi * root * 4 * t + 2 * std::sin(2 * kPi * 6 * t)) * .06f;
        const float envelope = std::min(1.f, t / .09f) * std::exp(-std::max(0.f, t - .09f) * 3.6f);
        b[i] = (body + shimmer * std::min(1.f, t / .2f)) * envelope;
    }
    return finish(reverb(b, .75f, .35f, .25f, .6f), .6f);
}

// A station being robbed: a police siren wailing. The tone sweeps up and
// sags back down in two seconds, falling silent at the bottom; a square-ish wave pushed through a horn
// speaker, a little overdriven, with the street bouncing it back. Each copy
// fades in and out over a few hundredths so they chain without a click.
Buf alarm()
{
    Buf b = blank(kAlarmCycle + .06f);
    Filter horn, body;
    float phase = 0;
    for (size_t i = 0; i < b.size(); i++)
    {
        const float t = seconds(i);
        const float u = std::fmod(t, kAlarmCycle) / kAlarmCycle;
        // Quick to climb, slow to fall, like the motor of a real one.
        const float sweep = u < .4f ? std::sin(u / .4f * kPi * .5f) : std::cos((u - .4f) / .6f * kPi * .5f);
        const float hz = 470 + 560 * sweep;
        // It dies away as it sinks and is silent at the bottom of the wail.
        const float rise = std::clamp((sweep - .42f) / .33f, 0.f, 1.f);
        const float voice = rise * rise * (3 - 2 * rise);
        phase += hz / R;
        float x = 0;
        for (int k = 1; k <= 9; k += 2)
        {
            x += std::sin(2 * kPi * phase * float(k)) / float(k); // odd harmonics: a square
        }
        x += .3f * std::sin(2 * kPi * phase * 2); // the horn is never symmetric
        horn.run(x, 1700, .7f);
        body.run(x, 900, 1.1f);
        float y = std::tanh((horn.bp * 1.3f + body.bp * .7f) * 1.8f);
        const float edge = std::min(1.f, t / .03f) * std::min(1.f, std::max(0.f, (float(b.size()) / R - t) / .06f));
        b[i] = y * edge * voice * .7f;
    }
    lowpass(b, 7000);
    return finish(reverb(b, .5f, .5f, .1f, .3f), .7f);
}

// A bullet glancing off the dome: a bright glassy ping and the whine of
// the round flying off.
Buf ricochet(uint32_t seed)
{
    Random random(seed);
    Buf b = blank(.5f);
    ring(b, 0, {{2900, 26, .5f}, {4300, 34, .35f}, {6100, 40, .2f}}, 1.f, random.range(.9f, 1.12f), random);
    float phase = 0;
    const float from = random.range(3200, 4200);
    for (size_t i = 0; i < b.size(); i++)
    {
        const float t = seconds(i);
        phase += from * (1 - .55f * std::min(1.f, t / .3f)) / R;
        b[i] += std::sin(2 * kPi * phase) * .22f * std::min(1.f, t / .01f) * std::exp(-t * 9);
    }
    hiss(b, 0, .05f, 4000, 7000, 1.f, .4f, random, false);
    return finish(b, .6f);
}

Buf motif(float first, float second, float length)
{
    Buf b = blank(length);
    for (size_t i = 0; i < b.size(); i++)
    {
        auto note = [](float hz, float age) {
            if (age < 0)
            {
                return 0.f;
            }
            float phase = 2 * kPi * hz * age;
            return (.55f * std::sin(phase) + .115f * std::sin(phase * 2.01f)) * std::min(age * 180.f, 1.f) *
                   std::exp(-age * 13.f);
        };
        float t = seconds(i);
        b[i] = note(first, t) + note(second, t - .105f);
    }
    return finish(reverb(b, .7f, .3f, .15f, .4f), .7f);
}
} // namespace

void forgeSounds(const std::function<void(Forged &&)> &sink)
{
    auto put = [&](Cue cue, Buf b, int voices, bool far = false) { sink({cue, far, voices, std::move(b)}); };
    constexpr Cue shots[] = {Cue::ShootPistol, Cue::ShootAssault, Cue::ShootSniper,
                             Cue::ShootRocket, Cue::ShootShotgun, Cue::ShootMachine, Cue::ShootBurst};
    constexpr Cue reloads[] = {Cue::ReloadPistol, Cue::ReloadAssault, Cue::ReloadSniper, Cue::ReloadRocket,
                               Cue::ReloadShotgun, Cue::ReloadMachine, Cue::ReloadBurst};
    constexpr int shotVoices[] = {6, 10, 4, 4, 5, 12, 9};
    for (int w = 0; w < int(Weapon::Carbine); w++) // the burst rifle sounds like the assault rifle
    {
        for (uint32_t v = 0; v < 3; v++)
        {
            put(shots[w], shot(Weapon(w), 100 * uint32_t(w) + v, false), shotVoices[w]);
        }
        for (uint32_t v = 0; v < 2; v++)
        {
            put(shots[w], shot(Weapon(w), 100 * uint32_t(w) + 50 + v, true), 4, true);
        }
        put(reloads[w], reload(Weapon(w), 900 + uint32_t(w)), 3);
    }
    for (uint32_t k = 0; k < uint32_t(Foley::Count); k++)
    {
        for (uint32_t v = 0; v < 3; v++)
        {
            put(Cue(uint32_t(Cue::FoleyOut) + k), foley(Foley(k), 950 + 10 * k + v), 2);
        }
    }
    for (uint32_t v = 0; v < 8; v++)
    {
        put(Cue::Footstep, footstep(200 + v), 6);
    }
    for (uint32_t v = 0; v < 3; v++)
    {
        put(Cue::Jump, jump(300 + v), 4);
        put(Cue::Death, death(400 + v), 3);
        put(Cue::HitMarker, hit(500 + v, false), 4);
        put(Cue::HitHead, hit(520 + v, true), 3);
        put(Cue::Explosion, explosion(600 + v, false), 4);
        put(Cue::Crumble, crumble(700 + v), 5);
        put(Cue::Footstep, footstep(210 + v), 6);
    }
    for (uint32_t v = 0; v < 2; v++)
    {
        put(Cue::Explosion, explosion(650 + v, true), 3, true);
        put(Cue::Coins, coins(800 + v), 3);
        put(Cue::Elimination, elimination(820 + v), 2);
    }
    put(Cue::Health, health(1), 2);
    put(Cue::Pickup, pickup(2), 3);
    put(Cue::Aim, aim(3), 2);
    put(Cue::Launch, launch(4, false), 4);
    put(Cue::Portal, launch(5, true), 4);
    put(Cue::Ignition, ignition(6), 3);
    put(Cue::ShieldUp, shield(7, true), 3);
    put(Cue::ShieldDown, shield(8, false), 3);
    put(Cue::Crowd, crowd(17), 2);
    put(Cue::Gasp, gasp(21), 2);
    put(Cue::Arrive, arrive(), 2);
    put(Cue::Tick, tick(23), 3);
    put(Cue::Gasp, gasp(22), 2);
    put(Cue::Fanfare, fanfare(), 2);
    put(Cue::Bounce, bounce(9), 3);
    put(Cue::Scan, scan(), 2);
    put(Cue::Ping, motif(880, 1320, .39f), 3);
    put(Cue::Alert, motif(830, 622, .42f), 3);
    put(Cue::Aid, motif(392, 587, .34f), 3);
    for (float root : {261.6f, 293.7f, 329.6f})
    {
        put(Cue::Mend, mend(root), 3);
    }
    for (uint32_t v = 0; v < 3; v++)
    {
        put(Cue::Fury, fury(1700 + v), 3);
        put(Cue::Ricochet, ricochet(2100 + v), 3);
    }
    put(Cue::Alarm, alarm(), 1);
    put(Cue::Cancel, motif(297, 196, .29f), 3);
    put(Cue::Ready, motif(659, 988, .35f), 3);
    put(Cue::VaultOpen, vaultOpen(31), 2);
    put(Cue::Deposit, deposit(32), 2);
    put(Cue::Steal, steal(33), 2);
    put(Cue::Payout, payout(34), 2);
    put(Cue::Revive, revive(35), 2);
    put(Cue::Throw, throwing(36), 2);
    // Objective countdowns: a short electronic blip, unlike any hit.
    put(Cue::Beep, finish(reverb([] {
                              Buf b = blank(.09f);
                              for (size_t i = 0; i < b.size(); i++)
                              {
                                  float t = seconds(i), p = 2 * kPi * 1480 * t;
                                  b[i] = (std::sin(p) * .5f + (std::sin(p) > 0 ? .12f : -.12f)) * strike(t, 30, .002f);
                              }
                              return b;
                          }(),
                                 .7f, .3f, .2f, .35f),
                          .6f),
        6);
}

std::vector<float> publicAddress(std::vector<float> voice)
{
    return stadium(std::move(voice));
}

void exportSounds(const std::filesystem::path &folder)
{
    std::filesystem::create_directories(folder);
    // A few lines of the announcer as the stadium plays them.
    for (const char *line : {"paid", "win0", "start"})
    {
        Wave w = LoadWave(("art/sounds/announcer/" + std::string(line) + ".wav").c_str());
        if (!IsWaveValid(w))
        {
            continue;
        }
        WaveFormat(&w, int(R), 32, 1);
        const auto *data = static_cast<const float *>(w.data);
        const auto voice = publicAddress(std::vector<float>(data, data + w.frameCount));
        UnloadWave(w);
        std::vector<short> pcm(voice.size());
        for (size_t k = 0; k < pcm.size(); k++)
        {
            pcm[k] = short(std::clamp(voice[k], -1.f, 1.f) * 32000);
        }
        ExportWave(Wave{unsigned(pcm.size()), unsigned(R), 16, 1, pcm.data()},
                   (folder / ("announcer-" + std::string(line) + ".wav")).string().c_str());
    }
    {
        const auto start = std::chrono::steady_clock::now();
        size_t total = 0;
        forgeSounds([&](Forged &&f) { total += f.samples.size(); });
        std::printf("forge: %.2f s of audio in %.0f ms\n", double(total) / R, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    std::array<int, size_t(Cue::Count)> count{};
    std::array<std::array<Buf, 2>, size_t(Cue::Count)> first;
    forgeSounds([&](Forged &&f) {
        const int index = count[size_t(f.cue)]++;
        if (first[size_t(f.cue)][f.far].empty())
        {
            first[size_t(f.cue)][f.far] = f.samples;
        }
        const std::string name = "cue" + std::to_string(int(f.cue)) + (f.far ? "-far" : "") + "-" +
                                 std::to_string(index);
        std::vector<short> pcm(f.samples.size());
        float peak = 0, energy = 0, head = 0;
        for (size_t i = 0; i < std::min(f.samples.size(), size_t(R * .15f)); i++)
        {
            head += f.samples[i] * f.samples[i];
        }
        for (size_t i = 0; i < pcm.size(); i++)
        {
            pcm[i] = short(std::clamp(f.samples[i], -1.f, 1.f) * 32000);
            peak = std::max(peak, std::abs(f.samples[i]));
            energy += f.samples[i] * f.samples[i];
        }
        Wave w{unsigned(pcm.size()), unsigned(R), 16, 1, pcm.data()};
        ExportWave(w, (folder / (name + ".wav")).string().c_str());
        // Spectrogram: time to the right, 0 to 11 kHz upwards on a log scale.
        constexpr int width = 256, height = 128, window = 1024;
        Image image = GenImageColor(width, height, BLACK);
        const size_t step = std::max<size_t>(1, f.samples.size() / width);
        for (int x = 0; x < width; x++)
        {
            const size_t at = size_t(x) * step;
            for (int y = 0; y < height; y++)
            {
                float hz = 40 * std::pow(11000.f / 40, float(y) / height);
                float re = 0, im = 0;
                for (int k = 0; k < window && at + k < f.samples.size(); k += 2)
                {
                    float hann = .5f - .5f * std::cos(2 * kPi * k / window);
                    float s = f.samples[at + k] * hann, p = 2 * kPi * hz * k / R;
                    re += s * std::cos(p);
                    im += s * std::sin(p);
                }
                float db = 20 * std::log10(std::sqrt(re * re + im * im) + 1e-6f);
                float v = std::clamp((db + 20) / 50, 0.f, 1.f);
                ImageDrawPixel(&image, x, height - 1 - y,
                               ColorFromHSV(260 - 220 * v, .85f, std::min(1.f, v * 1.4f)));
            }
        }
        ExportImage(image, (folder / (name + ".png")).string().c_str());
        UnloadImage(image);
        std::printf("%-16s %.2f s peak %.2f rms %.3f tail %+.1f dB\n", name.c_str(), float(f.samples.size()) / R,
                    peak, std::sqrt(energy / float(std::max<size_t>(1, f.samples.size()))),
                    10 * std::log10(std::max(1e-9f, energy - head) / std::max(1e-9f, head)));
    });
    // One reel to listen to: each sound, then its distant version if any.
    Buf reel;
    float at = .3f;
    auto play = [&](Cue cue, bool far, float gain = 1, float gap = .35f) {
        const Buf &b = first[size_t(cue)][far];
        add(reel, b, at, gain);
        at += float(b.size()) / R * (far ? .8f : .6f) + gap;
    };
    for (Cue c : {Cue::ShootPistol, Cue::ShootAssault, Cue::ShootMachine, Cue::ShootShotgun, Cue::ShootSniper,
                  Cue::ShootRocket})
    {
        play(c, false);
        play(c, true, .45f);
    }
    // A burst of the rifle.
    for (int k = 0; k < 6; k++)
    {
        add(reel, first[size_t(Cue::ShootAssault)][0], at + .08f * float(k), .7f);
    }
    at += 1.2f;
    for (Cue c : {Cue::ReloadAssault, Cue::Explosion})
    {
        play(c, false);
    }
    play(Cue::Explosion, true, .5f);
    for (Cue c : {Cue::HitMarker, Cue::HitMarker, Cue::HitHead, Cue::Elimination, Cue::Footstep, Cue::Jump,
                  Cue::Death, Cue::VaultOpen, Cue::Beep, Cue::Deposit, Cue::Steal, Cue::Payout, Cue::Revive,
                  Cue::Throw})
    {
        play(c, false, .8f, .45f);
    }
    std::vector<short> pcm(reel.size());
    for (size_t i = 0; i < reel.size(); i++)
    {
        pcm[i] = short(std::tanh(reel[i] * .9f) * 30000);
    }
    Wave w{unsigned(pcm.size()), unsigned(R), 16, 1, pcm.data()};
    ExportWave(w, (folder / "muestra.wav").string().c_str());
}
} // namespace lb::gfx
