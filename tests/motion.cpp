// Sample all six real animation files with the same markers, gait controller
// and two-handed mount as the renderer, offscreen and without a live match.
#include "client/motion.hpp"
#include "client/pilot.hpp"
#include <cstdio>
#include <stdexcept>

using namespace lb;
using namespace lb::gfx;
using namespace lb::rig;
namespace
{
void check(bool ok, const char *msg)
{
    if (!ok)
    {
        throw std::runtime_error(msg);
    }
}
std::vector<Pose> bake(TextureCache &textures, const MaterialCatalog &catalog, const std::string &name)
{
    std::string file = "characters/soldier_" + name + ".lbanim";
    VertexAnimation clip(findAssets() / file, catalog.find(file), textures, {});
    auto inst = clip.instantiate();
    auto keys = bakePoses(clip, *inst);
    check(keys.size() == size_t(clip.frames()) && !keys.empty(), "animation not recognised");
    return keys;
}
void checkFrame(const Pose &pose, Mount mount, const Pose &ref)
{
    for (const auto &bone : pose)
    {
        Vec3 x = bone.basis.column(0), y = bone.basis.column(1), z = bone.basis.column(2);
        check(std::abs(x.cross(y).dot(z) - 1.f) < .001f && std::abs(y.lengthSq() - 1) < .001f,
              "animation introduced a non-rigid transform");
        check(std::isfinite(bone.centre.lengthSq()) && bone.length > .05f && bone.length < 2.f, "degenerate limb");
    }
    for (int s = 0; s < 2; ++s)
    {
        auto &hand = pose[HandL + s];
        check(distance(hand.centre, mount.origin + mount.rotation * ref[HandL + s].centre) < .0001f, "hand slip");
        auto connected = [&](int a, int b) {
            const auto &limb = pose[a + s];
            check(distance(limb.pivot - limb.basis.column(1) * limb.length, pose[b + s].pivot) < .0001f,
                  "detached joint");
        };
        connected(UpperL, LowerL);
        connected(LowerL, HandL);
        connected(ThighL, ShinL);
        connected(ShinL, BootL);
    }
}
void exercise(const PilotTracks &tracks, Weapon item, int hz)
{
    float dt = 1.f / float(hz);
    PilotMotion motion;
    Fighter pilot;
    pilot.arsenal.equipOnly(item);
    auto &m = pilot.motor;
    Pose pose, previous;
    float worst = 0, fastest = 0, longest = 0, low = 100;
    int which = 0, when = 0;
    for (int i = 0; i < hz * 9; i++)
    {
        float t = float(i) * dt;
        bool airborne = t >= 4 && t < 5.6f;
        m.velocity = t < 1 || t >= 7 ? Vec3{} : t < 2 ? Vec3{0, 0, -15} : t < 3 ? Vec3{15, 0, 0} : Vec3{0, 0, 15};
        m.velocity.y = airborne ? (t < 5 ? 22.f - 32.f * (t - 4) : 10.f - 32.f * (t - 5)) : 0.f;
        m.airJumpUsed = airborne && t >= 5.f;
        m.position += m.velocity * dt;
        pilot.yaw = t > 6 ? .45f * std::sin((t - 6.f) * 3.f) : 0.f;
        pilot.pitch = .83f * std::sin(t * 3.f);
        pilot.aiming = t > 6;
        pilot.arsenal.reloading = t < 7 ? 0.f : std::max(0.f, spec(item).reloadTime + 7 - t);
        Mount mount = motion.animate(tracks, pilot, !airborne, false, nullptr, t, dt, 1, pose);
        checkFrame(pose, mount, tracks.idle.front());
        if (i > 0)
        {
            for (int bone = 0; bone < Count; bone++)
            {
                float speed = distance(previous[bone].centre + m.velocity * dt, pose[bone].centre) / dt;
                for (int axis = 0; axis < 3; ++axis)
                {
                    float cosine = pose[bone].basis.column(axis).dot(previous[bone].basis.column(axis));
                    check(cosine > (hz == 144 ? .9f : .05f), "single-frame axis flip");
                }
                if (speed > worst)
                {
                    worst = speed;
                    which = bone;
                    when = i;
                }
                if (bone == Head)
                {
                    fastest = std::max(fastest, speed);
                }
            }
        }
        for (int s = 0; s < 2; s++)
        {
            longest = std::max(longest, pose[ThighL + s].length);
            if (!airborne && t < 4)
            {
                low = std::min(low, pose[BootL + s].pivot.y - m.position.y);
            }
        }
        previous = pose;
    }
    std::printf("item %d @%d Hz: peak %.3f (bone %d, tick %d), head %.3f, thigh %.3f, ankle %.3f\n", int(item), hz,
                worst, which, when, fastest, longest, low);
    check(worst < 34 && fastest < 11 && longest < 1.17f, "popping or stretching limb");
    check(low > .20f && low < .26f, "sole missed the ground");
    // Discontinuous moves must not carry a previous stance through a gate.
    pilot.portalTurn = true;
    m.position = {100, 8, 90};
    pilot.yaw = kPi;
    auto mount = motion.animate(tracks, pilot, true, false, nullptr, 10, dt, 1, pose);
    checkFrame(pose, mount, tracks.idle.front());
    check(distance(pose[Head].centre, m.position + Vec3{0, 3.8f, 0}) < 1.6f, "head did not follow teleport");
}
void slope(const PilotTracks &tracks)
{
    MapData map;
    Prop ramp;
    ramp.basis = Mat3::rotationZ(.39f);
    Vec3 normal = ramp.basis.column(1);
    ramp.colliderCenter = -normal;
    ramp.colliderHalf = {7, 1, 7};
    map.props.push_back(ramp);
    PhysicsWorld physics(map);
    PilotMotion motion;
    Fighter pilot;
    Pose pose;
    for (int i = 0; i < 60; ++i)
    {
        pilot.yaw = .04f * float(i);
        motion.animate(tracks, pilot, true, false, &physics, i * kTickDt, kTickDt, 0, pose);
        for (auto foot : {BootL, BootR})
        {
            check(normal.dot(pose[foot].basis.column(1)) > .998f, "boot did not follow a ramp");
            check(std::abs(normal.dot(pose[foot].pivot) - 9.9f * scale) < .012f, "sole slipped under or over the ramp");
        }
    }
}

void run()
{
    auto root = findAssets();
    TextureCache textures(root);
    MaterialCatalog catalog(root / "models.json");
    for (std::string name : {"rifle", "rocket"})
    {
        auto idle = bake(textures, catalog, name + "_idle");
        auto runKeys = bake(textures, catalog, name + "_run");
        auto jump = bake(textures, catalog, name + "_jump");
        slope({idle, runKeys, jump});
        for (int hz : {30, 60, 144})
        {
            exercise({idle, runKeys, jump}, name == "rifle" ? Weapon::Assault : Weapon::Rocket, hz);
        }
    }
}
} // namespace
int main()
{
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    SetTraceLogLevel(LOG_ERROR);
    InitWindow(96, 96, "LastBullet - pose tests");
    try
    {
        run();
        CloseWindow();
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "%s\n", e.what());
        CloseWindow();
        return 1;
    }
}
