// The arms and weapons in first person: nothing jumps between one frame and
// the next, hands stay on what they hold and the sight stays where shots go.
#include "client/viewmodel.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace lb;
using namespace lb::gfx;

namespace
{
int failures = 0;
void check(bool ok, const char *what, const char *weapon, float value = 0)
{
    if (!ok)
    {
        std::printf("FALLO %s: %s (%.4f)\n", weapon, what, double(value));
        failures++;
    }
}
constexpr const char *kFiles[] = {"Pistol", "Rifle", "Sniper", "Rocket", "Shotgun", "Machine", "Smg", "Carbine"};

// The furthest a wrist or the weapon goes in a frame, in metres a second.
struct Pace
{
    std::optional<ViewPose> last;
    float hand = 0, gun = 0, turn = 0;
    void see(const ViewPose &p, float dt)
    {
        if (last)
        {
            for (size_t h = 0; h < 2; h++)
            {
                hand = std::max(hand, distance(p.arm[h].wrist, last->arm[h].wrist) / dt);
            }
            gun = std::max(gun, distance(p.gun.origin, last->gun.origin) / dt);
            turn = std::max(turn, distance(p.gun.basis.column(2), last->gun.basis.column(2)) / dt);
        }
        last = p;
    }
};

// How far inside the picture (50 degrees, 16:9) an elbow comes: there the sleeve ends.
float exposed(const ViewPose &p)
{
    float worst = -1;
    for (const ArmPose &a : p.arm)
    {
        if (a.shown && a.elbow.z > .02f)
        {
            worst = std::max(worst, std::min(.829f * a.elbow.z - std::fabs(a.elbow.x), .466f * a.elbow.z + a.elbow.y));
        }
    }
    return worst;
}

void weapon(int index)
{
    const char *name = kFiles[index];
    const auto moves = loadMoves(std::filesystem::path("art/fp") / (std::string(name) + ".json"));
    if (!moves)
    {
        return; // still with its old model
    }
    std::printf("%s\n", name);
    const float dt = 1 / 120.f;
    ViewInput in;
    in.dt = dt;
    in.weapon = Weapon(index);
    in.fit = moves->fitted(weaponFit(in.weapon));
    auto settled = [&](ViewModel &v) {
        ViewPose p;
        for (int i = 0; i < 240; i++)
        {
            p = v.update(in, *moves);
        }
        return p;
    };
    for (const char *clip : {"reload", "draw", "inspect"})
    {
        check(moves->clips.contains(clip), clip, name);
    }

    // Looked over, neither sleeve shows where it ends.
    {
        ViewModel v;
        settled(v);
        v.inspect();
        Pace pace;
        float worst = -1, when = 0;
        for (int i = 0; i < 480; i++)
        {
            const ViewPose p = v.update(in, *moves);
            pace.see(p, dt);
            if (exposed(p) > worst)
            {
                worst = exposed(p);
                when = float(i) * dt;
            }
        }
        check(worst < .0f, "se ve el final de la manga al inspeccionar", name, worst);
        check(worst < .0f, "  en el segundo", name, when);
        check(pace.hand < 8, "mano a saltos al inspeccionar", name, pace.hand);
    }

    // Reloading, with rounds left and without.
    for (bool empty : {false, true})
    {
        ViewModel v;
        in.empty = empty;
        const ViewPose before = settled(v);
        Pace pace;
        float worst = -1, when = 0;
        in.reloading = true;
        const float whole = spec(in.weapon).reloadTime;
        for (float t = 0; t < whole; t += dt)
        {
            in.progress = t / whole;
            const ViewPose p = v.update(in, *moves);
            pace.see(p, dt);
            const float seen = exposed(p);
            if (seen > worst)
            {
                worst = seen;
                when = in.progress;
            }
        }
        check(worst < .0f, empty ? "se ve el final de la manga al recargar en vacio" : "se ve el final de la manga al recargar", name, worst);
        check(worst < .0f, "  en el momento", name, when);
        in.reloading = in.empty = false;
        in.progress = 0;
        for (int i = 0; i < 60; i++)
        {
            pace.see(v.update(in, *moves), dt);
        }
        const ViewPose after = settled(v);
        check(pace.hand < 11, empty ? "mano a saltos al recargar en vacio" : "mano a saltos al recargar", name, pace.hand);
        check(pace.gun < 4.5f, "arma a saltos al recargar", name, pace.gun);
        check(distance(before.gun.origin, after.gun.origin) < .01f, "no vuelve a su sitio", name);
    }

    // Aimed, what is looked through stays before the eye, whatever goes on.
    {
        ViewModel v;
        in.aim = 1;
        settled(v);
        float off = 0;
        for (int i = 0; i < 240; i++)
        {
            if (i % 24 == 0 && i < 120)
            {
                v.shot(in.weapon);
            }
            in.velocity = {.4f * tuning::runSpeed, 0, .4f * tuning::runSpeed};
            const ViewPose p = v.update(in, *moves);
            const Vec3 sight = p.gun.point(Vec3{in.fit.sight.x, in.fit.sight.y, 0} * p.scale);
            off = std::max(off, Vec3{sight.x, sight.y, 0}.length());
        }
        check(off < .03f, "la mira se va al disparar apuntando", name, off);
        in.aim = 0;
        in.velocity = {};
    }

    // Every piece of a reload is heard once and in order, though the server
    // sets the reload back a little half way.
    for (const bool dry : {false, true})
    {
        const auto clip = moves->clips.find(dry ? "empty" : "reload");
        if (clip == moves->clips.end())
        {
            continue;
        }
        ViewModel v;
        in.empty = dry;
        settled(v);
        in.reloading = true;
        std::vector<Foley> heard;
        for (int i = 0; i <= 200; i++)
        {
            in.progress = float(i > 100 && i < 110 ? i - 6 : i) / 200;
            v.update(in, *moves);
            heard.insert(heard.end(), v.heard.begin(), v.heard.end());
            v.heard.clear();
        }
        std::vector<Foley> wanted;
        for (const auto &[at, what] : clip->second.sounds)
        {
            wanted.push_back(what);
        }
        check(!wanted.empty() && heard == wanted, "la recarga no suena pieza a pieza", name, float(heard.size()));
        in.reloading = in.empty = false;
        in.progress = 0;
    }

    // Any frame rate gives the same recoil.
    {
        float peak[2];
        for (int k = 0; k < 2; k++)
        {
            ViewModel v;
            in.dt = k ? 1 / 240.f : 1 / 60.f;
            const ViewPose rest = settled(v);
            v.shot(in.weapon);
            peak[k] = 0;
            for (int i = 0; i < (k ? 120 : 30); i++)
            {
                peak[k] = std::max(peak[k], rest.gun.origin.z - v.update(in, *moves).gun.origin.z);
            }
        }
        in.dt = dt;
        check(std::fabs(peak[0] - peak[1]) < .15f * peak[1], "el retroceso cambia con los fotogramas", name, peak[0] / peak[1]);
        check(peak[1] > .004f && peak[1] < .12f, "retroceso fuera de medida", name, peak[1]);
    }

    // Calmed, it does not sway.
    {
        ViewModel v;
        in.calm = true;
        const ViewPose rest = settled(v);
        in.velocity = {0, 0, tuning::runSpeed};
        in.grounded = true;
        Pace pace;
        for (int i = 0; i < 120; i++)
        {
            pace.see(v.update(in, *moves), dt);
        }
        check(pace.gun < .01f, "se mueve con el movimiento reducido", name, pace.gun);
        in.calm = false;
        in.velocity = {};
        (void)rest;
    }

    // The hands close round the weapon in both arms, and no bone is lost.
    {
        ViewModel v;
        const ViewPose p = settled(v);
        std::array<ArmBone, 2 * kArmBones> bones;
        armBones(p, bones);
        for (size_t side = 0; side < 2; side++)
        {
            check(p.arm[side].shown, "falta un brazo", name);
            for (size_t b = 0; b < size_t(kArmBones); b++)
            {
                const ArmBone &bone = bones[side * size_t(kArmBones) + b];
                const float size = bone.basis.column(0).length();
                check(std::fabs(size - p.hand) < .01f, "hueso deformado", name, size);
            }
            // The wrist joins the hand and the forearm.
            Vec3 rest = armRest()[2];
            const ArmBone &hand = bones[side * size_t(kArmBones) + 2], &fore = bones[side * size_t(kArmBones)];
            check(distance(hand.basis * rest + hand.origin, fore.basis * rest + fore.origin) < .002f, "muneca suelta", name);
        }
    }
}
} // namespace

int main()
{
    Spring s;
    s.follow(1, 3, .5f, 1e-7f);
    for (int i = 0; i < 400; i++)
    {
        s.follow(1, 3, .5f, .01f);
    }
    check(std::fabs(s.value - 1) < 1e-3f, "el muelle no llega", "Spring", s.value);
    for (int i = 0; i < kWeaponCount; i++)
    {
        weapon(i);
    }
    std::puts(failures ? "Primera persona: con fallos" : "Primera persona: bien");
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
