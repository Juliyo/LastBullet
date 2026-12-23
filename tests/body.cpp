// The pilots as the others see them: feet hold while they are on the ground,
// nothing jumps from one way of moving to another, and a shouldered weapon
// looks where the pilot aims.
#include "client/outfit.hpp"
#include "client/motion.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>

using namespace lb;
using namespace lb::gfx;

namespace
{
int failures = 0;
bool verbose = false;
const char *traced = nullptr; // an act by its name: prints every frame of its feet
int whose = 1;                // of this build
void check(bool ok, const std::string &what, float value, float limit)
{
    if (!ok || verbose)
    {
        std::printf("%s %s: %.3f (%.3f)\n", ok ? "bien " : "FALLO", what.c_str(), double(value), double(limit));
    }
    failures += !ok;
}

struct Act
{
    const char *name;
    float slide; // allowed mean speed of a foot that holds, metres a second
    std::function<void(Gait &, Vec3 &, float)> play; // what it does at that moment; the velocity
};
Vec3 way(float right, float back, float speed)
{
    return Vec3{right, 0, back}.normalized() * speed;
}

void run(const AnimationLibrary &lib, Build build, const Act &act, int hz)
{
    const float dt = 1.f / float(hz), height = buildShape(build).height;
    BodyMotion body;
    Gait g;
    Vec3 at{3, 0, -5}, velocity;
    BodyPose last{};
    float slid = 0, held = 0, jump = 0, off = 0, stretched = 0, when = 0;
    int jumper = 0;
    const auto &id = lib.ids();
    for (int i = 0; i < hz * 5; i++)
    {
        const float t = float(i) * dt;
        Vec3 want;
        g.lowered = 0;
        g.kick += dt;
        g.landed = 0;
        act.play(g, want, t);
        // As the motor and PilotMotion do, not at once.
        velocity += (want - velocity) * (1 - std::exp(-dt * 9.f));
        g.speed = velocity.flat().length();
        g.velocity = velocity;
        g.run += (std::clamp((g.speed - .65f) / 10.f, 0.f, 1.f) - g.run) * (1 - std::exp(-dt * 14.f));
        if (g.speed > .25f)
        {
            g.travel = lerp(g.travel, velocity.flat() / g.speed, 1 - std::exp(-dt * 15.f));
        }
        const Mat3 facing = Mat3::rotationY(-g.yaw);
        at += facing * velocity * dt;
        const LocalPose locals = body.update(lib, build, g, at, t, dt, 0);
        const auto &gun = weaponFit(Weapon::Carbine);
        const OutfitPose suit = dress(lib, build, locals, body.feet(), g, at, facing, rig::Pose{}, facing, &gun);
        BodyPose now;
        lib.stand(lib.rig(build), locals, body.feet(), now);
        lib.plant(body.feet(), now);
        for (auto &f : now)
        {
            f = {facing * f.basis, at + facing * f.origin * height};
        }
        if (i > 1)
        {
            for (int b = 1; b < kBones; b++)
            {
                const float w = distance(now[size_t(b)].basis.column(1), last[size_t(b)].basis.column(1)) / dt;
                if (w > jump)
                {
                    jump = w, jumper = b, when = t;
                }
            }
            for (int k = 0; k < 2; k++)
            {
                // A foot holds when it is down and hardly rises.
                const Vec3 a = now[size_t(id.ball[k])].origin, b = last[size_t(id.ball[k])].origin;
                const float sole = lib.rig(build).bind[size_t(id.ball[k])].origin.y * height;
                if (a.y < sole + .025f * height && std::abs(a.y - b.y) < .25f * dt * height && t > .5f && g.flight < .1f)
                {
                    slid += (a - b).flat().length() / height;
                    held += dt;
                }
                const Vec3 hip = now[size_t(id.thigh[k])].origin, knee = now[size_t(id.calf[k])].origin;
                stretched = std::max(stretched, std::abs((hip - knee).length() / height / lib.rig(build).offset[size_t(id.calf[k])].length() - 1));
            }
            if (traced && std::string(act.name) == traced && t < 3.4f)
            {
                std::printf("%.3f", double(t));
                for (int k = 0; k < 2; k++)
                {
                    const Vec3 a = now[size_t(id.ball[k])].origin, b = last[size_t(id.ball[k])].origin;
                    const Vec3 own = transpose(facing) * (a - at) * (1 / height);
                    std::printf(" | %5.2f %5.2f %5.2f, %5.2f m/s", double(own.x), double(own.y), double(own.z), double((a - b).flat().length() / height / dt));
                }
                for (int k = 0; k < 2; k++)
                {
                    const auto &pose = now;
                    const Vec3 hip = pose[size_t(id.thigh[k])].origin, knee = pose[size_t(id.calf[k])].origin, ankle = pose[size_t(id.foot[k])].origin;
                    const Vec3 bend = transpose(facing) * (knee - (hip + ankle) * .5f) * (1 / height);
                    std::printf(" | rodilla %5.2f %5.2f pierna %.2f", double(bend.x), double(bend.z), double((hip - ankle).length() / height));
                }
                std::printf(" | cadera %.2f giro %.2f\n", double(body.feet().pelvis.y), double(body.feet().yaw));
            }
            const Vec3 barrel = suit.weapon.basis.column(2).normalized();
            const Vec3 sight = facing * Vec3{0, std::sin(g.pitch), -std::cos(g.pitch)};
            off = std::max(off, std::acos(std::clamp(barrel.dot(sight), -1.f, 1.f)));
        }
        last = now;
    }
    const std::string name = std::string(act.name) + ", " + (build == Build::Light ? "ligera" : build == Build::Medium ? "media" : "pesada");
    const float limit = 46; // a knee in a sprint does half of this
    const float slide = held > 0 ? slid / held : 0;
    check(slide < act.slide, name + ": pies que patinan, m/s", slide, act.slide);
    check(jump < limit, name + ": salto del hueso " + std::to_string(jumper) + " en " + std::to_string(when) + " s, rad/s", jump, limit);
    check(off < .035f, name + ": el arma se aparta de la mira, rad", off, .035f);
    check(stretched < .02f, name + ": hueso estirado", stretched, .02f);
}
} // namespace

int main(int argc, char **argv)
{
    verbose = argc > 1;
    traced = argc > 1 ? argv[1] : nullptr;
    whose = argc > 2 ? std::atoi(argv[2]) : 1;
    AnimationLibrary lib;
    if (!lib.load())
    {
        std::puts("FALLO: no se puede leer art/anim, art/tp o art/outfits");
        return 1;
    }
    const float full = tuning::runSpeed;
    const Act acts[] = {
        {"parado", .02f, [](Gait &, Vec3 &, float) {}},
        {"andar", .16f, [](Gait &, Vec3 &v, float) { v = way(0, -1, 3); }},
        {"correr", .5f, [=](Gait &, Vec3 &v, float) { v = way(0, -1, full); }},
        {"correr a la izquierda", .5f, [=](Gait &, Vec3 &v, float) { v = way(-1, 0, full); }},
        {"correr en diagonal", .5f, [=](Gait &, Vec3 &v, float) { v = way(1, -1, full); }},
        {"correr hacia atrás", .5f, [=](Gait &, Vec3 &v, float) { v = way(0, 1, full); }},
        {"andar a la derecha", .2f, [](Gait &, Vec3 &v, float) { v = way(1, 0, 3); }},
        {"andar hacia atrás", .2f, [](Gait &, Vec3 &v, float) { v = way(0, 1, 3); }},
        {"arrancar y frenar", .5f, [=](Gait &, Vec3 &v, float t) { v = std::fmod(t, 1.6f) < .8f ? way(0, -1, full) : Vec3{}; }},
        {"cambiar de sentido", .6f, [=](Gait &, Vec3 &v, float t) { v = way(0, std::fmod(t, 1.6f) < .8f ? -1.f : 1.f, full); }},
        {"dar vueltas a todo", .6f, [=](Gait &, Vec3 &v, float t) { v = way(std::sin(t * 2), std::cos(t * 2), full); }},
        {"mirar alrededor", .25f, [](Gait &g, Vec3 &, float t) { g.yaw = 1.8f * std::sin(t * 1.4f); g.pitch = .6f * std::sin(t); }},
        {"saltar", .6f, [=](Gait &g, Vec3 &v, float t) {
             v = way(0, -1, full * .7f);
             const float u = std::fmod(t, 1.4f);
             const bool air = u > .5f && u < 1.2f;
             g.landed = g.flight > .5f && !air ? .6f * (g.flight > .9f) : 0.f;
             g.flight += ((air ? 1.f : 0.f) - g.flight) * .15f;
             g.rise = air ? (.85f - u) * 40 : 0;
         }},
    };
    for (Build b : {Build::Light, Build::Medium, Build::Heavy})
    {
        for (const Act &a : acts)
        {
            if (traced && *traced && (std::string(a.name) != traced || int(b) != whose))
            {
                continue;
            }
            run(lib, b, a, 60);
        }
    }
    run(lib, Build::Medium, acts[8], 144);
    std::printf("%d fallos\n", failures);
    return failures > 0;
}
