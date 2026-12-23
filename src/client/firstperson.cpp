// Draws what ViewModel works out: the arms and the weapon of the local pilot,
// lit like everything else, with a lens of their own.
#include "client/renderer.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <raymath.h>
#include <rlgl.h>

namespace lb::gfx
{
namespace
{
constexpr int kOwnShadowUnit = 30; // clear of DayScene's
constexpr const char *kArms[] = {"art/fp/ArmsLight.glb", "art/fp/ArmsMedium.glb", "art/fp/ArmsHeavy.glb"};
constexpr const char *kFiles[] = {"Pistol", "Rifle", "Sniper", "Rocket", "Shotgun", "Machine", "Smg", "Carbine", "Healer"};
static_assert(std::size(kFiles) == std::size(guns));

Vector3 rv(Vec3 v)
{
    return {v.x, v.y, v.z};
}
Vec3 vv(Vector3 v)
{
    return {v.x, v.y, v.z};
}
Matrix matrix(const Mat3 &b, Vec3 o)
{
    return {b.m[0][0], b.m[0][1], b.m[0][2], o.x, b.m[1][0], b.m[1][1], b.m[1][2], o.y,
            b.m[2][0], b.m[2][1], b.m[2][2], o.z, 0,         0,         0,         1};
}
// Out of the back of the hand and along the fingers, as a rotation of it.
Mat3 facing(Vec3 back, Vec3 fingers)
{
    const Vec3 y = back.normalized(), z = (fingers - y * fingers.dot(y)).normalized();
    return fromColumns(y.cross(z), y, z);
}
} // namespace

const GunMoves *Renderer::movesOf(int held)
{
    auto &slot = gunMoves[size_t(held)];
    if (!slot)
    {
        slot = std::make_unique<std::optional<GunMoves>>(
            loadMoves(root.parent_path() / "art" / "fp" / (std::string(kFiles[size_t(held)]) + ".json")));
    }
    return slot->has_value() ? &**slot : nullptr;
}

void Renderer::drawHero(const StaticModel *m, const Matrix &transform, const ViewPose *pose, const Matrix *place, bool glass, Shader shader)
{
    if (!m)
    {
        return;
    }
    const int surface = int(m->surface);
    SetShaderValue(shader, shader.id == lit.id ? loc.surface : depthSurface, &surface, SHADER_UNIFORM_INT);
    for (int i = 0; i < m->model.meshCount; i++)
    {
        const Mesh &mesh = m->model.meshes[i];
        const size_t part = pose && mesh.colors ? size_t(255 - mesh.colors[3]) % kGunParts : 0;
        const bool pane = pose && mesh.colors && mesh.colors[2] == 0;
        if (pane != glass || (pose && !pose->shown[part]))
        {
            continue;
        }
        Material mat = m->model.materials[m->model.meshMaterial[i]];
        mat.shader = shader;
        mat.maps[MATERIAL_MAP_BRDF].texture.id = shadowBinding;
        mat.maps[MATERIAL_MAP_OCCLUSION].texture = detail;
        Matrix at = transform;
        if (pose)
        {
            const Frame3 &p = pose->part[part];
            at = MatrixMultiply(matrix(p.basis, p.origin), *place);
        }
        DrawMesh(mesh, mat, at);
    }
}

// Empty brass, thrown out of the port and falling. It is kept from the eye, in
// the directions of the world: it stays behind a turn, not behind a step.
void Renderer::drawCases(const Frame &f, const StaticModel *gun, const Mat3 &camera, const ViewPose &pose, const GunMoves &moves)
{
    constexpr float k = kViewShrink;
    for (; ejected > 0; ejected--)
    {
        if (!moves.port || casings.size() > 24)
        {
            continue;
        }
        const float wild = std::sin(f.time * 977.f + float(casings.size()) * 2.3f);
        Casing c;
        c.at = camera * (pose.gun.point(*moves.port * pose.scale) * k);
        c.velocity = camera * (pose.gun.basis * Vec3{-2.3f - .4f * wild, 1.5f + .35f * wild, -.35f + .3f * wild}) * k;
        c.spin = Vec3{.3f * wild, 1, .4f}.normalized();
        c.basis = camera * pose.gun.basis;
        c.size = pose.scale * k;
        casings.push_back(c);
    }
    for (Casing &c : casings)
    {
        c.age += f.dt;
        c.velocity.y -= 9.8f * k * f.dt;
        c.at += c.velocity * f.dt;
        c.angle += f.dt * 26;
        const Mat3 turned = aboutAxis(c.spin, c.angle, c.basis);
        const Matrix place = matrix(fromColumns(turned.column(0) * c.size, turned.column(1) * c.size, turned.column(2) * c.size),
                                    vv(f.camera.position) + c.at);
        ViewPose only;
        only.shown.fill(false);
        only.shown[size_t(GunPart::Shell)] = true;
        drawHero(gun, place, &only, &place, false, lit);
    }
    std::erase_if(casings, [](const Casing &c) { return c.age > .8f; });
}

// The arms and what they hold, with a lens and a shadow map of their own.
void Renderer::drawOwn(const Frame &f, const ViewPose &pose, const StaticModel *gun, const GunMoves *moves,
                       const std::function<void()> &more)
{
    const auto &me = f.state->fighters[size_t(f.local)];
    const StaticModel *arms = models->get(kArms[size_t(me.build)]);
    const Vec3 eye = vv(f.camera.position), ahead = (vv(f.camera.target) - eye).normalized();
    const Vec3 right = ahead.cross({0, 1, 0}).normalized(), above = right.cross(ahead);
    const Mat3 camera = fromColumns(right * -1.f, above, ahead);
    const bool armed = gun != nullptr;
    auto ease = [&](float &value, float target, float rate) {
        value = f.instantExposure ? target : std::lerp(value, target, 1 - std::exp(-f.dt * rate));
    };
    const float k = kViewShrink;
    const float s = pose.scale * k;
    const Mat3 turned = camera * pose.gun.basis;
    const Matrix place = matrix(fromColumns(turned.column(0) * s, turned.column(1) * s, turned.column(2) * s), eye + camera * (pose.gun.origin * k));
    std::array<ArmBone, 2 * kArmBones> bones;
    armBones(pose, bones);
    std::array<Matrix, kSkinJoints> joints;
    joints.fill(MatrixIdentity());
    for (size_t i = 0; i < bones.size(); i++)
    {
        const Mat3 b = camera * bones[i].basis;
        joints[i] = matrix(fromColumns(b.column(0) * k, b.column(1) * k, b.column(2) * k), eye + camera * (bones[i].origin * k));
    }
    auto bend = [&](Shader shader) {
        rlEnableShader(shader.id);
        rlSetUniformMatrices(GetShaderLocation(shader, "joints[0]"), joints.data(), int(joints.size()));
    };

    // Whether the sun gets to the face: the shadow maps hold the pilot's own
    // head, so the shader asks them from a little further on.
    const Vec3 sun = sunDirection(*f.map);
    const float open = f.physics && f.physics->raycast(eye, eye + sun * 2.6f).hit ? 0.f : 1.f;
    ease(ownSun, open, 9);
    const Matrix previous = rlGetMatrixProjection(), looking = rlGetMatrixModelview();
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    Matrix ownVP = MatrixIdentity();
    if (ownSun > .01f)
    {
        // Their own small map, to shade one another.
        constexpr float kReach = .46f;
        const Vec3 centre = eye + ahead * .26f - above * .06f;
        const Matrix from = MatrixLookAt(rv(centre + sun * .8f), rv(centre), std::fabs(sun.y) > .95f ? Vector3{1, 0, 0} : Vector3{0, 1, 0});
        const Matrix flat_ = MatrixOrtho(-kReach, kReach, -kReach, kReach, .05, 1.6);
        ownVP = MatrixMultiply(from, flat_);
        const unsigned before = rlGetActiveFramebuffer();
        rlEnableFramebuffer(ownShadowFbo);
        rlViewport(0, 0, ownShadowDepth.width, ownShadowDepth.height);
        rlClearScreenBuffers();
        rlSetMatrixProjection(flat_);
        rlSetMatrixModelview(from);
        bend(depth);
        if (armed)
        {
            drawHero(gun, place, &pose, &place, false, depth);
        }
        drawHero(arms, MatrixIdentity(), nullptr, nullptr, false, depth);
        rlEnableFramebuffer(before);
        rlViewport(0, 0, width, height);
        rlSetMatrixModelview(looking);
    }
    rlActiveTextureSlot(kOwnShadowUnit);
    rlEnableTexture(ownShadowDepth.id);
    rlActiveTextureSlot(0);
    const int unit = kOwnShadowUnit;
    const float one = 1, zero = 0;
    SetShaderValue(lit, GetShaderLocation(lit, "ownShadow"), &unit, SHADER_UNIFORM_INT);
    SetShaderValueMatrix(lit, GetShaderLocation(lit, "ownVP"), ownVP);
    SetShaderValue(lit, GetShaderLocation(lit, "ownSun"), &ownSun, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, GetShaderLocation(lit, "ownView"), &one, SHADER_UNIFORM_FLOAT);

    Matrix close = MatrixPerspective(50.f * DEG2RAD, double(width) / height, .007, 2.);
    close.m10 = .18f * close.m10 + .82f;
    close.m14 *= .18f;
    rlSetMatrixProjection(close);
    const float see = me.cloak > 0 ? .58f : 0.f, solid = 0, noHue = -1, hue = kTeamHues[me.skin % std::size(kTeamHues)];
    const Vector3 aimWay = rv(ahead);
    SetShaderValue(lit, loc.ghost, &see, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.teamHue, &hue, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, GetShaderLocation(lit, "aimWay"), &aimWay, SHADER_UNIFORM_VEC3);

    bend(lit);
    if (armed)
    {
        drawHero(gun, place, &pose, &place, false, lit);
    }
    drawHero(arms, MatrixIdentity(), nullptr, nullptr, false, lit);
    if (gun)
    {
        drawCases(f, gun, camera, pose, *moves);
    }
    more();
    if (armed)
    {
        BeginBlendMode(BLEND_ALPHA);
        rlDisableDepthMask();
        drawHero(gun, place, &pose, &place, true, lit);
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
        EndBlendMode();
    }
    SetShaderValue(lit, loc.teamHue, &noHue, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.ghost, &solid, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, GetShaderLocation(lit, "ownView"), &zero, SHADER_UNIFORM_FLOAT);
    rlEnableBackfaceCulling();
    rlSetMatrixProjection(previous);
}

bool Renderer::drawFirstPerson(const Frame &f, const WeaponFit &fit, bool healer)
{
    const auto &me = f.state->fighters[size_t(f.local)];
    const auto &a = me.arsenal;
    // The last weapon goes down before the next one comes up.
    constexpr float kPutAway = .09f;
    const int wanted = healer ? int(kWeaponCount) : int(a.current);
    int weapon = wanted;
    if (!inHands || f.instantExposure || weapon == *inHands || !movesOf(*inHands) || putAway + f.dt >= kPutAway)
    {
        inHands = weapon;
        putAway = 0;
    }
    else
    {
        putAway += f.dt;
        weapon = *inHands;
    }
    const bool beaming = weapon == int(kWeaponCount);
    const GunMoves *moves = movesOf(weapon);
    const StaticModel *gun = moves ? models->get(std::string("art/fp/") + kFiles[size_t(weapon)] + ".glb") : nullptr;
    const StaticModel *arms = models->get(kArms[size_t(me.build)]);
    if (!moves || !gun || !arms)
    {
        return false;
    }
    const Vec3 eye = vv(f.camera.position), ahead = (vv(f.camera.target) - eye).normalized();
    const Vec3 right = ahead.cross({0, 1, 0}).normalized(), above = right.cross(ahead);
    const Mat3 camera = fromColumns(right * -1.f, above, ahead);

    auto ease = [&](float &value, float target, float rate) {
        value = f.instantExposure ? target : std::lerp(value, target, 1 - std::exp(-f.dt * rate));
    };
    if (me.gear != Gear::Weapon)
    {
        shownGear = me.gear;
    }
    if (me.task != Task::None)
    {
        shownTask = me.task;
    }
    ease(viewDash, me.motor.dashTime > 0 && me.build == Build::Heavy && !f.reducedMotion ? 1.f : 0.f, me.motor.dashTime > 0 ? 12.f : 5.f);
    ease(viewWork, me.task != Task::None ? 1.f : 0.f, 10);
    ease(viewGear, me.gear != Gear::Weapon && me.gear != Gear::Beam ? 1.f : 0.f, 14);

    ViewInput in;
    in.dt = f.dt;
    in.time = f.time;
    in.weapon = beaming ? a.current : Weapon(weapon);
    in.leaving = putAway / kPutAway;
    in.build = me.build;
    in.fit = weapon == wanted ? fit : weaponFit(in.weapon, beaming);
    in.aim = beaming ? 0.f : f.aimBlend;
    in.reloading = a.reloading > 0 && !beaming;
    in.progress = in.reloading ? std::clamp(1 - a.reloading / spec(a.current).reloadTime, 0.f, 1.f) : 0.f;
    in.empty = !beaming && a.clip[size_t(a.current)] == 0;
    // The emitter gathers speed as it heals, and runs down.
    ease(beamRate, beaming && me.beam >= 0 ? 1.f : 0.f, 7);
    beamTurn = std::fmod(beamTurn + f.dt * (f.reducedMotion ? 0.f : beaming ? .7f + 15.f * beamRate : 0.f), 2 * kPi);
    in.spin = beamTurn;
    in.pull = beaming ? beamRate : 0.f;
    in.switching = a.switching;
    in.sprinting = me.motor.sprinting;
    in.grounded = me.motor.grounded;
    const Vec3 v = me.motor.velocity, flat = Vec3{ahead.x, 0, ahead.z}.normalized();
    in.velocity = {-v.dot(right), v.y, v.dot(flat)};
    in.yaw = std::atan2(-ahead.x, -ahead.z);
    in.pitch = std::asin(std::clamp(ahead.y, -1.f, 1.f));
    in.gear = viewGear * (1 - viewWork);
    in.work = viewWork;
    in.dash = viewDash;
    in.calm = f.reducedMotion;
    in.still = f.instantExposure;
    ViewPose pose = viewModel.update(in, *moves);

    // Something in the left hand: a grenade or a device, held up from below.
    const float gearK = in.gear;
    const DeviceFit *device = nullptr;
    Vec3 deviceAt;
    Mat3 deviceTurn;
    if (gearK > .02f && (shownGear == Gear::Grenade || shownGear == Gear::Gadget))
    {
        device = &deviceFit(me.build, shownGear);
        const float rise = 1 - gearK, drift = f.reducedMotion ? 0.f : std::sin(f.time * 2.15f);
        const bool wide = device == &pad;
        ArmPose &arm = pose.arm[0];
        arm.shown = true;
        // The palm under it, the fingers round it.
        arm.turn = facing({.42f, -.80f, -.10f}, {-.50f, .18f, .85f}) * Mat3::rotationX(-.5f * rise);
        static const Fingers ball = curled(26, 44, 46, 48, 50, 5), flatHand = curled(10, 18, 18, 20, 24, 6);
        arm.fingers = wide ? flatHand : ball;
        deviceAt = {.150f, -.135f - .30f * rise + .004f * drift, .400f};
        arm.wrist = deviceAt - arm.turn * (Vec3{-.004f, wide ? -.040f : -.052f, .088f} * pose.hand);
        arm.elbow = arm.wrist - (arm.turn.column(2) * .45f + Vec3{-.25f, .50f, .62f}).normalized() * .33f;
        deviceTurn = Mat3::rotationZ(-.22f + .4f * rise) * Mat3::rotationY(-.74f) * Mat3::rotationX(wide ? -.55f : .12f);
    }
    // Hands on a job: the right one held out, open, its palm to the work.
    Vec3 palm, palmWay;
    float beat = 0;
    if (viewWork > .02f)
    {
        const float rise = 1 - viewWork, phase = f.reducedMotion ? 0.f : float(me.taskTicks) * kTickDt;
        beat = std::pow(std::max(0.f, std::sin(phase * (shownTask == Task::Revive ? 9.f : 6.f))), 3.f);
        const auto &s = *f.state;
        Vec3 target = eye + ahead * 3.f - above * 1.5f;
        if (shownTask == Task::Revive && me.patient >= 0)
        {
            target = s.fighters[size_t(me.patient)].motor.position + Vec3{0, .6f, 0};
        }
        else if (shownTask == Task::Vault)
        {
            target = s.vault(*f.map, me.box).position + Vec3{0, 1.2f, 0};
        }
        else if (shownTask == Task::Station)
        {
            target = s.match.heist.loot[size_t(me.box)].position + Vec3{0, .5f, 0};
        }
        Vec3 way = camera.transposed() * (target - eye);
        way = way.lengthSq() > 1e-4f ? way.normalized() : Vec3{0, -.6f, .8f};
        way.z = std::max(way.z, .35f);
        way.x = std::clamp(way.x, -.5f, .5f);
        palmWay = way.normalized();
        ArmPose &arm = pose.arm[1];
        arm.shown = true;
        arm.turn = facing(palmWay * -1.f, {.15f, 1, .25f + .1f * beat});
        arm.fingers = curled(4 + 6 * beat, 6 + 8 * beat, 5 + 8 * beat, 8 + 8 * beat, 12 + 8 * beat, 7);
        const float drift = f.reducedMotion ? 0.f : std::sin(phase * 1.7f);
        palm = {-.140f, -.085f - .34f * rise + .006f * drift, .46f + .022f * beat};
        arm.wrist = palm - arm.turn * (Vec3{0, -.02f, .07f} * pose.hand);
        arm.elbow = arm.wrist - (Vec3{.18f, .72f, .60f}).normalized() * .33f;
        pose.arm[0].shown = pose.arm[0].shown && gearK > .02f;
    }

    const float k = kViewShrink;
    const bool armed = viewWork < .88f;
    // The flash is drawn in the world, through the camera's own lens.
    const float lens_ = std::tan(f.camera.fovy * .5f * DEG2RAD) / std::tan(25.f * DEG2RAD);
    Vec3 tip = pose.gun.point(moves->muzzle * pose.scale);
    tip = tip * (.95f / std::max(tip.z, .2f));
    gunMuzzle = camera * Vec3{tip.x * lens_, tip.y * lens_, tip.z};
    drawOwn(f, pose, armed ? gun : nullptr, moves, [&] {
        if (device)
        {
            const float size = device->handheld * k;
            const Mat3 hold = camera * deviceTurn;
            drawStatic(models->get(device->path), matrix(fromColumns(hold.column(0) * size, hold.column(1) * size, hold.column(2) * size),
                       eye + camera * (deviceAt * k) - hold * (device->centre * size)), lit);
        }
        if (armed && moves->screen && f.terminal.id)
        {
            const auto &p = *moves->screen;
            const Mat3 turned = camera * pose.gun.basis * Mat3::rotationX(radians(p.lean));
            const Vec3 middle = eye + camera * (pose.gun.point(p.at * pose.scale) * k);
            const Vec3 across = turned.column(0) * (p.width * .5f * pose.scale * k), up = turned.column(1) * (p.height * .5f * pose.scale * k);
            rlSetTexture(f.terminal.id);
            rlBegin(RL_QUADS);
            rlColor4ub(255, 255, 255, 255);
            for (const auto &[u, v] : {std::pair{0.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}, {1.f, 0.f}})
            {
                const Vec3 corner = middle + across * (1 - 2 * u) + up * (2 * v - 1);
                rlTexCoord2f(u, v);
                rlVertex3f(corner.x, corner.y, corner.z);
            }
            rlEnd();
            rlSetTexture(0);
            rlDrawRenderBatchActive();
        }
        if (viewWork > .02f)
        {
            const Color tone = skinColor(me.skin);
            BeginBlendMode(BLEND_ADDITIVE);
            const float t = f.reducedMotion ? 0.f : f.time;
            for (int i = 0; i < 10; i++)
            {
                const float age = std::fmod(t * .9f + float(i) * .1f, 1.f), turn = float(i) * 2.4f + t * 1.3f;
                const Vec3 mote = palm + palmWay * (.02f + .24f * age) + Vec3{.03f * std::cos(turn), .03f * std::sin(turn), 0} * (1 + age);
                DrawSphereEx(rv(eye + camera * (mote * k)), .0035f * (1.2f - age), 4, 4, Fade(tone, .7f * (1 - age) * viewWork));
            }
            EndBlendMode();
        }
    });
    return true;
}

void Renderer::drawFist(const Frame &f, Vec3 off, float rise, float roll)
{
    if (!models->get(kArms[size_t(f.state->fighters[size_t(f.local)].build)]))
    {
        return;
    }
    ViewPose pose;
    ArmPose &arm = pose.arm[1];
    arm.shown = true;
    arm.turn = Mat3::rotationZ(roll) * facing({-.42f, .10f, -.80f}, {.18f, .96f, .20f});
    static const Fingers fist = curled(30, 78, 82, 84, 84, 1), loose = curled(12, 30, 34, 38, 42, 4);
    for (size_t i = 0; i < arm.fingers.size(); i++)
    {
        arm.fingers[i] = nlerp(loose[i], fist[i], rise);
    }
    arm.wrist = Vec3{-.150f, -.200f - .30f * (1 - rise), .430f} + off;
    arm.elbow = arm.wrist - Vec3{.16f, .85f, .42f}.normalized() * .33f;
    drawOwn(f, pose, nullptr, nullptr, [] {});
}
} // namespace lb::gfx
