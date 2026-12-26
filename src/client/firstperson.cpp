// Draws what WeaponPresentation works out: the arms and the weapon of the local pilot,
// lit like everything else, with a lens of their own.
#include "client/uniforms.hpp"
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

// The arms and what they hold, with a lens and a shadow map of their own.
void Renderer::drawOwn(const Frame &f, const ViewPose &pose, const StaticModel *gun, const std::function<void()> &more)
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
        rlSetUniformMatrices(uniformAt(shader, "joints[0]"), joints.data(), int(joints.size()));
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
    SetShaderValue(lit, uniformAt(lit, "ownShadow"), &unit, SHADER_UNIFORM_INT);
    SetShaderValueMatrix(lit, uniformAt(lit, "ownVP"), ownVP);
    SetShaderValue(lit, uniformAt(lit, "ownSun"), &ownSun, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, uniformAt(lit, "ownView"), &one, SHADER_UNIFORM_FLOAT);

    Matrix close = MatrixPerspective(kViewLens * DEG2RAD, double(width) / height, .007, 2.);
    close.m10 = .18f * close.m10 + .82f;
    close.m14 *= .18f;
    rlSetMatrixProjection(close);
    const float see = me.cloak > 0 ? .58f : 0.f, solid = 0, noHue = -1, hue = kTeamHues[me.skin % std::size(kTeamHues)];
    const Vector3 aimWay = rv(ahead);
    SetShaderValue(lit, loc.ghost, &see, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.teamHue, &hue, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, uniformAt(lit, "aimWay"), &aimWay, SHADER_UNIFORM_VEC3);

    bend(lit);
    if (armed)
    {
        drawHero(gun, place, &pose, &place, false, lit);
    }
    drawHero(arms, MatrixIdentity(), nullptr, nullptr, false, lit);
    for (const ModelBatch &batch : f.viewModelBatches)
    {
        const StaticModel *model = batch.instances.empty() ? nullptr : models->get(batch.modelPath);
        ViewPose only;
        only.shown.fill(batch.part < 0);
        if (batch.part >= 0)
        {
            only.shown[size_t(batch.part)] = true;
        }
        for (const ModelInstance &i : batch.instances)
        {
            const Matrix at = matrix(fromColumns(i.basis.column(0) * i.scale.x, i.basis.column(1) * i.scale.y, i.basis.column(2) * i.scale.z), i.position);
            drawHero(model, at, &only, &at, false, lit);
        }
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
    SetShaderValue(lit, uniformAt(lit, "ownView"), &zero, SHADER_UNIFORM_FLOAT);
    rlEnableBackfaceCulling();
    rlSetMatrixProjection(previous);
}

// Reading one of these takes a tenth of a second or more: never in the middle
// of a match, the first time a weapon is drawn.
void Renderer::warmHands()
{
    for (int i = 0; i < int(std::size(guns)); i++)
    {
        models->get(viewModelPath(i));
        movesOf(i);
    }
    for (const char *arms : kArms)
    {
        models->get(arms);
    }
}

void Renderer::drawWeapon(const Frame &f, const WeaponPose &w)
{
    const auto &me = f.state->fighters[size_t(f.local)];
    const StaticModel *gun = models->get(viewModelPath(w.held));
    if (!gun || !models->get(kArms[size_t(me.build)]))
    {
        return;
    }
    const float k = kViewShrink;
    drawOwn(f, w.pose, w.visible() ? gun : nullptr, [&] {
        if (w.device)
        {
            const float size = w.device->fit->handheld * k;
            const Mat3 hold = w.camera * w.device->turn;
            drawStatic(models->get(w.device->fit->path), matrix(fromColumns(hold.column(0) * size, hold.column(1) * size, hold.column(2) * size),
                       w.eye + w.camera * (w.device->at * k) - hold * (w.device->fit->centre * size)), lit);
        }
        if (w.visible() && w.screen && f.terminal.id)
        {
            const auto &p = *w.screen;
            const Mat3 turned = w.camera * w.pose.gun.basis * Mat3::rotationX(radians(p.lean));
            const Vec3 middle = w.eye + w.camera * (w.pose.gun.point(p.at * w.pose.scale) * k);
            const Vec3 across = turned.column(0) * (p.width * .5f * w.pose.scale * k), up = turned.column(1) * (p.height * .5f * w.pose.scale * k);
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
        if (w.work > .02f)
        {
            const Color tone = skinColor(me.skin);
            BeginBlendMode(BLEND_ADDITIVE);
            const float t = f.reducedMotion ? 0.f : f.time;
            for (int i = 0; i < 10; i++)
            {
                const float age = std::fmod(t * .9f + float(i) * .1f, 1.f), turn = float(i) * 2.4f + t * 1.3f;
                const Vec3 mote = w.palm + w.palmWay * (.02f + .24f * age) + Vec3{.03f * std::cos(turn), .03f * std::sin(turn), 0} * (1 + age);
                DrawSphereEx(rv(w.eye + w.camera * (mote * k)), .0035f * (1.2f - age), 4, 4, Fade(tone, .7f * (1 - age) * w.work));
            }
            EndBlendMode();
        }
    });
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
    drawOwn(f, pose, nullptr, [] {});
}
} // namespace lb::gfx
