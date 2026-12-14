#include "client/renderer.hpp"
#include "client/pilot.hpp"
#include "client/shaders.hpp"
#include <algorithm>
#include <cstdlib>
#include <raymath.h>
#include <rlgl.h>
#include <stdexcept>

namespace lb::gfx
{
namespace
{
constexpr float kSoldierScale = rig::scale;
// Preserve the original view-model framing while increasing depth precision
// at the opposite end of the courtyard (notably the LCDs and decals).
constexpr float kViewShrink = .425f;
constexpr float kNear = .20f * kViewShrink, kFar = 480;
constexpr float kAdaptKey = .094f;        // average luminance kept at the base exposure
const Vec3 sunDirection = Vec3{-.22f, .81f, .62f}.normalized();
// Original blue, then orange, yellow and green teams, then extra colours.
constexpr float kTeamHues[8] = {.64f, .075f, .14f, .33f, 0, .8f, .5f, .92f};

// Fully saturated colour of a hue in 0..1.
Vec3 hueColor(float h)
{
    auto channel = [&](float o) { return std::clamp(std::abs(std::fmod(h * 6 + o, 6.f) - 3) - 1, 0.f, 1.f); };
    return {channel(0), channel(4), channel(2)};
}
Vector3 rv(Vec3 v)
{
    return {v.x, v.y, v.z};
}
Vec3 vv(Vector3 v)
{
    return {v.x, v.y, v.z};
}

// world = t + r * (s * v)
Matrix compose(Vec3 t, const Mat3 &r, Vec3 s)
{
    Matrix m{};
    m.m0 = r.m[0][0] * s.x;
    m.m4 = r.m[0][1] * s.y;
    m.m8 = r.m[0][2] * s.z;
    m.m1 = r.m[1][0] * s.x;
    m.m5 = r.m[1][1] * s.y;
    m.m9 = r.m[1][2] * s.z;
    m.m2 = r.m[2][0] * s.x;
    m.m6 = r.m[2][1] * s.y;
    m.m10 = r.m[2][2] * s.z;
    m.m12 = t.x;
    m.m13 = t.y;
    m.m14 = t.z;
    m.m15 = 1;
    return m;
}
Mat3 fromColumns(Vec3 a, Vec3 b, Vec3 c)
{
    return {{{a.x, b.x, c.x}, {a.y, b.y, c.y}, {a.z, b.z, c.z}}};
}
Vec3 center(const BoundingBox &b)
{
    return (vv(b.min) + vv(b.max)) * .5f;
}
float extent(const BoundingBox &b)
{
    Vec3 e = vv(b.max) - vv(b.min);
    return std::max({e.x, e.y, e.z, 1e-3f});
}
// Places a model so its bounding box centre sits at `at`, uniformly scaled.
Matrix fitted(const StaticModel *m, Vec3 at, const Mat3 &r, float scale)
{
    Vec3 c = center(m->bounds) * scale;
    return compose(at - r * c, r, {scale, scale, scale});
}

RenderTexture floatTarget(int w, int h, bool withDepth)
{
    RenderTexture rt{};
    rt.id = rlLoadFramebuffer();
    rlEnableFramebuffer(rt.id);
    rt.texture = {rlLoadTexture(nullptr, w, h, RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, 1), w, h, 1,
                  PIXELFORMAT_UNCOMPRESSED_R16G16B16A16};
    rlFramebufferAttach(rt.id, rt.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    if (withDepth)
    {
        rt.depth = {rlLoadTextureDepth(w, h, false), w, h, 1, 19}; // sampled by the SSAO pass
        rlFramebufferAttach(rt.id, rt.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    }
    if (!rlFramebufferComplete(rt.id))
    {
        throw std::runtime_error("El driver no admite render targets HDR (OpenGL 3.3)");
    }
    rlDisableFramebuffer();
    SetTextureFilter(rt.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(rt.texture, TEXTURE_WRAP_CLAMP);
    return rt;
}
void blit(Texture t, int w, int h)
{
    DrawTexturePro(t, {0, 0, float(t.width), -float(t.height)}, {0, 0, float(w), float(h)}, {0, 0}, 0, WHITE);
}

// Each clip of the 2017 soldier is its own mesh (see scripts/import-media.ps1).
constexpr const char *kClipFiles[] = {"characters/soldier_rifle_run.lbanim",   "characters/soldier_rifle_idle.lbanim",
                                      "characters/soldier_rifle_jump.lbanim",  "characters/soldier_rocket_run.lbanim",
                                      "characters/soldier_rocket_idle.lbanim", "characters/soldier_rocket_jump.lbanim",
                                      "characters/soldier_death.lbanim"};

void looped(int frames, float phase, int &a, int &b, float &t)
{
    int n = std::max(1, frames);
    float p = std::fmod(std::max(0.f, phase), float(n));
    a = int(p);
    b = (a + 1) % n;
    t = p - std::floor(p);
}
void clamped(int frames, float progress, int &a, int &b, float &t)
{
    float p = std::clamp(progress, 0.f, 1.f) * float(std::max(0, frames - 1));
    a = int(p);
    b = std::min(frames - 1, a + 1);
    t = p - std::floor(p);
}
} // namespace

Renderer::Renderer(const std::filesystem::path &assets) : root(assets)
{
    lit = LoadShaderFromMemory(gl::litVertex, gl::litFragment);
    depth = LoadShaderFromMemory(gl::depthVertex, gl::depthFragment);
    sprite = LoadShaderFromMemory(nullptr, gl::spriteFragment);
    skyShader = LoadShaderFromMemory(nullptr, gl::sky);
    down = LoadShaderFromMemory(nullptr, gl::downsample);
    up = LoadShaderFromMemory(nullptr, gl::upsample);
    composite = LoadShaderFromMemory(nullptr, gl::composite);
    ssao = LoadShaderFromMemory(nullptr, gl::ssao);
    ssaoBlur = LoadShaderFromMemory(nullptr, gl::ssaoBlur);
    luminance = LoadShaderFromMemory(nullptr, gl::luminance);
    ssr = LoadShaderFromMemory(nullptr, gl::reflections);
    for (Shader s : {lit, depth, sprite, skyShader, down, up, composite, ssao, ssaoBlur, luminance, ssr})
    {
        if (!IsShaderValid(s) || s.id == rlGetShaderIdDefault())
        {
            throw std::runtime_error("No se pudieron compilar los shaders (se necesita OpenGL 3.3)");
        }
    }
    lit.locs[SHADER_LOC_MAP_EMISSION] = GetShaderLocation(lit, "emissionMap");
    lit.locs[SHADER_LOC_MAP_OCCLUSION] = GetShaderLocation(lit, "detailMap");
    depthSurface = GetShaderLocation(depth, "surface");
    lit.locs[SHADER_LOC_MAP_BRDF] = GetShaderLocation(lit, "shadowMap");
    auto L = [&](const char *n) { return GetShaderLocation(lit, n); };
    loc = {L("viewPos"),  L("sunDir"),     L("sunColor"),     L("skyAmbient"),  L("groundAmbient"),
           L("fogColor"), L("fogDensity"), L("emissiveGain"), L("shadowTexel"), L("lightCount"),
           L("lightPos"), L("lightColor"), L("lightDir"),     L("tint"),        L("lightVP"),
           L("teamHue"),  L("rim"), L("surface"), L("time"), L("feet"), L("bodyCount")};

    textures = std::make_unique<TextureCache>(root);
    catalog = std::make_unique<MaterialCatalog>(root / "models.json");
    models = std::make_unique<ModelLibrary>(root, *textures, *catalog, lit);
    for (size_t c = 0; c < kClipCount; c++)
    {
        clips[c] =
            std::make_unique<VertexAnimation>(root / kClipFiles[c], catalog->find(kClipFiles[c]), *textures, lit);
    }
    for (size_t c = 0; c < kClipCount; ++c)
    {
        clips[c]->prepareSuit(*clips[RifleIdle]);
        for (auto &a : actors)
        {
            a.poses[c] = clips[c]->instantiate();
        }
    }
    detail = textures->get("textures/Barrera_Diffuse.png", textures->gray());
    nebula = textures->get("ui/LastBulletBackground.png", textures->black());
    SetTextureWrap(nebula, TEXTURE_WRAP_MIRROR_REPEAT);
    auto orbit = [&](const char *name) {
        auto image = textures->get(std::string("../art/orbit/2k_") + name + ".jpg", {});
        if (!image.id)
        {
            throw std::runtime_error(std::string("Falta la textura orbital ") + name);
        }
        return image;
    };
    earth = orbit("earth_daymap");
    night = orbit("earth_nightmap");
    clouds = orbit("earth_clouds");
    moon = orbit("moon");
    setQuality(2);
}

Renderer::~Renderer()
{
    for (auto &a : actors)
    {
        for (auto &p : a.poses)
        {
            p.reset();
        }
    }
    if (shadowFbo)
    {
        rlUnloadFramebuffer(shadowFbo);
        rlUnloadTexture(shadowColor.id);
        // rlUnloadFramebuffer also releases the attached depth texture.
    }
    if (hdr.id)
    {
        UnloadRenderTexture(hdr);
    }
    for (auto &b : bloom)
    {
        UnloadRenderTexture(b);
    }
    for (RenderTexture *t : {&ao, &aoBlurred, &reflected, &lum})
    {
        if (t->id)
        {
            UnloadRenderTexture(*t);
        }
    }
    models.reset();
    for (Shader s : {lit, depth, sprite, skyShader, down, up, composite, ssao, ssaoBlur, luminance, ssr})
    {
        UnloadShader(s);
    }
}

void Renderer::setQuality(int q)
{
    quality = std::clamp(q, 0, 3);
    int size = quality == 0 ? 1024 : quality == 1 ? 2048 : 4096;
    if (shadowFbo && size == shadowSize)
    {
        return;
    }
    if (shadowFbo)
    {
        rlUnloadFramebuffer(shadowFbo);
        rlUnloadTexture(shadowColor.id);
    }
    shadowSize = size;
    shadowFbo = rlLoadFramebuffer();
    rlEnableFramebuffer(shadowFbo);
    shadowColor = {rlLoadTexture(nullptr, size, size, RL_PIXELFORMAT_UNCOMPRESSED_GRAYSCALE, 1), size, size, 1,
                   PIXELFORMAT_UNCOMPRESSED_GRAYSCALE};
    shadowDepth = {rlLoadTextureDepth(size, size, false), size, size, 1, 19};
    rlFramebufferAttach(shadowFbo, shadowColor.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    rlFramebufferAttach(shadowFbo, shadowDepth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    if (!rlFramebufferComplete(shadowFbo))
    {
        throw std::runtime_error("No se pudo crear el mapa de sombras");
    }
    rlDisableFramebuffer();
    float texel = 1.f / float(size);
    SetShaderValue(lit, loc.shadowTexel, &texel, SHADER_UNIFORM_FLOAT);
}

void Renderer::resize()
{
    int w = std::max(16, GetRenderWidth()), h = std::max(16, GetRenderHeight());
    // Four coverage samples per output pixel on Ultra. Cap the supersampled
    // scene at 4K. The interface and text always stay at display resolution.
    if (quality == 3 && w < 3840 && h < 2160)
    {
        float s = std::min({2.f, 3840.f / float(w), 2160.f / float(h)});
        w = int(std::round(float(w) * s));
        h = int(std::round(float(h) * s));
    }
    if (w == width && h == height && hdr.id && (quality >= 2) == bool(reflected.id))
    {
        return;
    }
    width = w;
    height = h;
    if (hdr.id)
    {
        UnloadRenderTexture(hdr);
    }
    for (auto &b : bloom)
    {
        UnloadRenderTexture(b);
    }
    bloom.clear();
    for (RenderTexture *t : {&ao, &aoBlurred, &reflected})
    {
        if (t->id)
        {
            UnloadRenderTexture(*t);
        }
    }
    hdr = floatTarget(w, h, true);
    reflected = quality >= 2 ? floatTarget(w / 2, h / 2, false) : RenderTexture{};
    ao = LoadRenderTexture(std::max(1, w / 2), std::max(1, h / 2));
    aoBlurred = LoadRenderTexture(std::max(1, w / 2), std::max(1, h / 2));
    for (RenderTexture *t : {&ao, &aoBlurred})
    {
        SetTextureFilter(t->texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(t->texture, TEXTURE_WRAP_CLAMP);
    }
    if (!lum.id)
    {
        lum = floatTarget(1, 1, false);
        BeginTextureMode(lum);
        ClearBackground({40, 40, 40, 255});
        EndTextureMode();
    }
    int bw = w / 2, bh = h / 2;
    for (int i = 0; i < 6 && bw >= 8 && bh >= 8; i++, bw /= 2, bh /= 2)
    {
        bloom.push_back(floatTarget(bw, bh, false));
    }
}

void Renderer::drawStatic(const StaticModel *m, const Matrix &transform, Shader shader)
{
    if (!m)
    {
        return;
    }
    int surface = static_cast<int>(m->surface);
    SetShaderValue(shader, shader.id == lit.id ? loc.surface : depthSurface, &surface, SHADER_UNIFORM_INT);
    for (int i = 0; i < m->model.meshCount; i++)
    {
        Material mat = m->model.materials[m->model.meshMaterial[i]];
        mat.shader = shader;
        mat.maps[MATERIAL_MAP_BRDF].texture.id = shadowBinding;
        mat.maps[MATERIAL_MAP_OCCLUSION].texture = detail;
        DrawMesh(m->model.meshes[i], mat, transform);
    }
}

void Renderer::drawPilot(const rig::Pose &pose,Shader shader)
{
    using namespace rig;
    // Art pivots match the seam which drives each segment. Only the long
    // dimension changes with the distance between the animated markers.
    auto piece = [&](Bone bone,const char *model,float length=0,Vec3 offset={}) {
        auto &part=pose[bone];
        Vec3 s{scale,length>0?part.length/length:scale,scale};
        Vec3 origin=part.centre+part.basis*(s*offset);
        drawStatic(models->get(model),compose(origin,part.basis,s),shader);
    };
    piece(Hips,"art/landing/Belt.glb",0,{0,0,9.6f});
    piece(Chest,"art/landing/Pack.glb",0,{0,0,9.6f});
    piece(Head,"art/landing/Visor.glb");
    for(int side=0;side<2;++side)
    {
        bool left=side==0;
        piece(left?UpperL:UpperR,"art/landing/Shoulder.glb",24,{0,6,0});
        piece(left?LowerL:LowerR,"art/landing/Bracer.glb",21,{0,-10.5f,0});
        piece(left?HandL:HandR,left?"art/landing/HandL.glb":"art/landing/HandR.glb");
        piece(left?ThighL:ThighR,"art/landing/Thigh.glb",40);
        piece(left?ShinL:ShinR,"art/landing/Knee.glb",38,{0,19,0});
        piece(left?BootL:BootR,"art/landing/Boot.glb");
    }
}

void Renderer::drawSkinned(const VertexAnimation &clip,const VertexAnimation::Instance &inst,const Matrix &transform,
                           Shader shader,const rig::Pose *pilot)
{
    if(pilot) drawPilot(*pilot,shader);
    auto &mats=clip.materials();
    for(size_t i=0;i<inst.meshes.size() && i<mats.size();++i)
    {
        // Keep the animated prop, including its original painted material.
        // Fall back to the full 2017 clip for differently ordered art imports.
        using Part=VertexAnimation::Part;
        auto part=clip.part(i);
        if(pilot && part!=Part::Other) continue;
        int surface=static_cast<int>(part==Part::Other ? StaticModel::Surface::Actor :
            part==Part::Helmet ? StaticModel::Surface::Helmet : StaticModel::Surface::Suit);
        SetShaderValue(shader,shader.id==lit.id?loc.surface:depthSurface,&surface,SHADER_UNIFORM_INT);
        Material mat=mats[i];
        mat.shader=shader;
        mat.maps[MATERIAL_MAP_BRDF].texture.id=shadowBinding;
        mat.maps[MATERIAL_MAP_OCCLUSION].texture=detail;
        DrawMesh(inst.meshes[i],mat,transform);
    }
}

void Renderer::drawScene(const Frame &f, Shader shader, bool shadowPass)
{
    rlDisableBackfaceCulling();
    for (const auto &p : f.map->props)
    {
        // The OBJ's local X and Z axes are opposite those of the Unity export.
        drawStatic(models->get("props/" + p.mesh + ".obj"), compose(p.position, p.basis, {-p.scale.x, p.scale.y, -p.scale.z}), shader);
    }
    // Details tied to Landing's world coordinates, shared by both render passes.
    for (auto part : {"art/landing/Gallery.glb", "art/landing/Cargo.glb", "art/landing/Access.glb"})
    {
        drawStatic(models->get(part), MatrixIdentity(), shader);
    }
    if (!shadowPass)
    {
        // Distant silhouettes beyond the playable perimeter.
        drawStatic(models->get("art/landing/Relays.glb"), MatrixIdentity(), shader);
        drawStatic(models->get("art/landing/Solar.glb"), MatrixIdentity(), shader);
        drawStatic(models->get("art/landing/Ferry.glb"), compose(ferry.centre, ferry.basis, {1,1,1}), shader);
    }
    if (f.state)
    {
        drawActors(f, shader, shadowPass);
        drawPickups(f, shader);
        drawProjectiles(f, shader);
    }
    else
    {
        drawMenuHero(f,shader,shadowPass);
    }
    rlEnableBackfaceCulling();
}

void Renderer::resetMatch()
{
    dynamics.reset();
    dynamicMap=nullptr;
    for(auto &a:actors)
    {
        a.wasAlive=a.fitted=false;
        a.pendingFall=a.runPhase=a.idlePhase=0;
        a.deathTime=-1;
        a.lastVelocity={};
    }
    lastForward={};
    lagPitch=lagYaw=lower=recoil=bob=sway=0;
}

void Renderer::fall(int slot,Vec3 velocity)
{
    auto &actor=actors.at(slot);
    actor.fallVelocity=velocity;
    // Reliable events and interpolated positions can arrive in either order.
    actor.pendingFall=.55f;
}

void Renderer::blast(Vec3 point)
{
    if(dynamics) dynamics->impulse(point,8.5f);
}

void Renderer::tickRagdolls()
{
    if(dynamics) dynamics->step(kTickDt);
    for(auto &a:actors) a.pendingFall=std::max(0.f,a.pendingFall-kTickDt);
}

Vec3 Renderer::followBody(int slot,Vec3 fallback) const
{
    if(!dynamics || !dynamics->active(slot)) return fallback;
    return actors.at(slot).rig[rig::Chest].centre;
}

void Renderer::poseActors(const Frame &f)
{
    if (dynamicMap != f.map)
    {
        dynamics=std::make_unique<RagdollWorld>(*f.map);
        dynamicMap=f.map;
    }
    for (int i=0;i<kMaxPlayers;++i)
    {
        const auto &fighter=f.state->fighters[size_t(i)];
        auto &a=actors[size_t(i)];
        if(!fighter.active)
        {
            dynamics->remove(i);
            a.wasAlive=a.fitted=false;
            a.pendingFall=0;
            a.deathTime=-1;
            continue;
        }
        int fa,fb;
        float t;
        if(!fighter.alive())
        {
            if(a.wasAlive || a.deathTime<0)
            {
                a.deathTime=f.time;
                if(!a.wasAlive || !a.fitted)
                {
                    // A client that joined mid-fall has no previous frame.
                    auto &clip=*clips[RifleIdle];
                    auto &inst=*a.poses[RifleIdle];
                    clip.pose(inst,0,0,0);
                    a.fitted=samplePilot(clip,inst,fighter.motor.position,Mat3::rotationY(-fighter.yaw),a.rig);
                }
                if(a.fitted) dynamics->spawn(i,a.rig,a.pendingFall>0?a.fallVelocity:a.lastVelocity);
                a.pendingFall=0;
            }
            a.wasAlive=false;
            if(dynamics->active(i))
            {
                dynamics->read(i,a.rig);
                continue;
            }
            a.clip=Death;
            int n=clips[Death]->frames();
            clamped(n,(f.time-a.deathTime)/(float(n)*.025f),fa,fb,t);
            clips[Death]->pose(*a.poses[Death],fa,fb,t);
            continue;
        }
        dynamics->remove(i);
        a.wasAlive=true;
        a.deathTime=-1;
        a.lastVelocity=fighter.motor.velocity;
        bool rocket = fighter.arsenal.current == Weapon::Rocket;
        const auto &motor = fighter.motor;
        float speed = motor.velocity.flat().length();
        int set = rocket ? RocketRun : RifleRun;
        if (!motor.grounded)
        {
            a.clip = set + 2;
            float progress = .5f - motor.velocity.y / (2 * tuning::jumpSpeed);
            clamped(clips[size_t(a.clip)]->frames(), progress, fa, fb, t);
        }
        else if (speed > 1.5f)
        {
            a.clip = set;
            a.runPhase += f.dt * speed / tuning::runSpeed / .022f;
            looped(clips[size_t(a.clip)]->frames(), a.runPhase, fa, fb, t);
        }
        else
        {
            a.clip = set + 1;
            a.idlePhase += f.dt / .035f;
            looped(clips[size_t(a.clip)]->frames(), a.idlePhase, fa, fb, t);
        }
        auto &clip=*clips[size_t(a.clip)];
        auto &inst=*a.poses[size_t(a.clip)];
        clip.pose(inst,fa,fb,t);
        a.fitted=samplePilot(clip,inst,motor.position,Mat3::rotationY(-fighter.yaw),a.rig);
    }
}

void Renderer::drawMenuHero(const Frame &f, Shader shader, bool shadowPass)
{
    auto &clip = *clips[RifleIdle];
    auto &pose = *actors[0].poses[RifleIdle];
    int a, b;
    float t;
    looped(clip.frames(),f.reducedMotion ? 0.f : f.time*17.f,a,b,t);
    clip.pose(pose,a,b,t);
    Matrix world=compose({48.7f,3.67f,-20.1f}, Mat3::rotationY(1.165f),
                         {kSoldierScale,kSoldierScale,kSoldierScale});
    if(!shadowPass)
    {
        float hue = .051f;
        float edge[4]={.19f,.63f,1.1f,.42f};
        SetShaderValue(lit,loc.teamHue,&hue,SHADER_UNIFORM_FLOAT);
        SetShaderValue(lit,loc.rim,edge,SHADER_UNIFORM_VEC4);
    }
    rig::Pose hero;
    bool ok=samplePilot(clip,pose,{48.7f,3.67f,-20.1f},Mat3::rotationY(1.165f),hero);
    drawSkinned(clip,pose,world,shader,ok?&hero:nullptr);
}

void Renderer::drawActors(const Frame &f, Shader shader, bool shadowPass)
{
    int tintLoc = shadowPass ? -1 : loc.tint;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &fighter = f.state->fighters[size_t(i)];
        if (!fighter.active || (!shadowPass && i == f.local && fighter.alive()))
        {
            continue;
        }
        const auto &a = actors[size_t(i)];
        if (!fighter.alive() && fighter.respawn < .15f)
        {
            continue; // about to respawn: the body vanishes
        }
        Matrix m = compose(fighter.motor.position, Mat3::rotationY(-fighter.yaw),
                           {kSoldierScale, kSoldierScale, kSoldierScale});
        if (tintLoc >= 0)
        {
            float tint[4] = {1, 1, 1, 0};
            float hue = kTeamHues[fighter.skin % kMaxPlayers];
            SetShaderValue(shader, loc.teamHue, &hue, SHADER_UNIFORM_FLOAT);
            Vec3 rc = hueColor(hue);
            float rimColor[4] = {rc.x + .07f, rc.y + .09f, rc.z + .16f, .29f};
            SetShaderValue(shader, loc.rim, rimColor, SHADER_UNIFORM_VEC4);
            if (fighter.protection > 0)
            {
                tint[0] = .6f, tint[1] = .9f, tint[2] = 1.4f;
                tint[3] = .5f + .3f * std::sin(f.time * 18);
            }
            SetShaderValue(shader, tintLoc, tint, SHADER_UNIFORM_VEC4);
        }
        if(!fighter.alive() && dynamics->active(i))
            drawPilot(a.rig,shader);
        else
            drawSkinned(*clips[size_t(a.clip)], *a.poses[size_t(a.clip)], m, shader, a.fitted?&a.rig:nullptr);
    }
    if (tintLoc >= 0)
    {
        float none[4] = {1, 1, 1, 0}, noHue = -1;
        SetShaderValue(shader, tintLoc, none, SHADER_UNIFORM_VEC4);
        float noRim[4] = {0, 0, 0, 0};
        SetShaderValue(shader, loc.rim, noRim, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader, loc.teamHue, &noHue, SHADER_UNIFORM_FLOAT);
    }
}

const StaticModel *Renderer::weaponModel(Weapon w)
{
    static const char *files[] = {"weapons/pistol.obj", "weapons/assault.obj", "weapons/sniper.obj",
                                  "weapons/rocket.obj"};
    return models->get(files[size_t(w)]);
}

void Renderer::drawPickups(const Frame &f, Shader shader)
{
    const auto *platform = models->get("items/platform.obj");
    for (size_t i = 0; i < f.map->pickups.size(); i++)
    {
        const auto &spot = f.map->pickups[i];
        float floor = f.physics ? f.physics->floorBelow(spot.position + Vec3{0, 1, 0}, 6) : spot.position.y;
        if (!std::isfinite(floor) || floor < spot.position.y - 6)
        {
            floor = spot.position.y;
        }
        Vec3 base{spot.position.x, floor, spot.position.z};
        if (platform)
        {
            float s = 1.5f / std::max(platform->bounds.max.x - platform->bounds.min.x,
                                      platform->bounds.max.z - platform->bounds.min.z);
            Vec3 c = center(platform->bounds) * s;
            float h = (platform->bounds.max.y - platform->bounds.min.y) * s;
            drawStatic(platform, compose(base - c + Vec3{0, h * .5f, 0}, {}, {s, s, s}), shader);
        }
        if (i >= f.state->pickups.size()) continue;
        const auto &pickup = f.state->pickups[i];
        bool chargePad = f.state->match.mode == GameMode::Arsenal && spot.kind != PickupKind::Health;
        bool available = pickup.available();
        if (shader.id == lit.id)
        {
            float charge = std::clamp(1.f - pickup.respawn / pickupRespawnTime(spot.kind), 0.f, 1.f);
            pads.push_back({base + Vec3{0,.198f,0}, pickupColor(chargePad ? PickupKind::Assault : spot.kind), charge});
        }
        if (!available)
        {
            continue;
        }
        const StaticModel *item = nullptr;
        float size = 1.1f;
        if (chargePad)
        {
            item = models->get("art/landing/Charge.glb");
            size = .82f;
        }
        else switch (spot.kind)
        {
        case PickupKind::Health:
            item = models->get("items/medkit.obj");
            size = .8f;
            break;
        case PickupKind::Assault:
            item = weaponModel(Weapon::Assault);
            break;
        case PickupKind::Sniper:
            item = weaponModel(Weapon::Sniper);
            size = 1.4f;
            break;
        case PickupKind::Rocket:
            item = weaponModel(Weapon::Rocket);
            size = 1.3f;
            break;
        }
        if (item)
        {
            float spin = f.time * 1.4f + float(i);
            Vec3 at = base + Vec3{0, 1.f + .12f * std::sin(f.time * 2.2f + float(i)), 0};
            drawStatic(item, fitted(item, at, Mat3::rotationY(spin), size / extent(item->bounds)), shader);
        }
    }
}

void Renderer::drawProjectiles(const Frame &f, Shader shader)
{
    const auto *shell = models->get("items/rocket_shell.obj");
    if (!shell)
    {
        return;
    }
    Vec3 e = vv(shell->bounds.max) - vv(shell->bounds.min);
    int axis = e.x >= e.y && e.x >= e.z ? 0 : e.y >= e.z ? 1 : 2;
    for (const auto &p : f.state->projectiles)
    {
        Vec3 fwd = p.velocity.normalized();
        if (fwd.lengthSq() < .5f)
        {
            continue;
        }
        Vec3 side = std::abs(fwd.y) > .95f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}.cross(fwd).normalized();
        Vec3 upv = fwd.cross(side);
        Vec3 cols[3];
        cols[axis] = fwd;
        cols[(axis + 1) % 3] = side;
        cols[(axis + 2) % 3] = upv;
        drawStatic(shell,
                   fitted(shell, p.position, fromColumns(cols[0], cols[1], cols[2]), .9f / extent(shell->bounds)),
                   shader);
    }
}

void Renderer::drawViewModel(const Frame &f)
{
    if (f.local < 0 || !f.viewModel || f.scoped)
    {
        return;
    }
    const auto &me = f.state->fighters[size_t(f.local)];
    if (!me.alive())
    {
        return;
    }
    const auto &arsenal = me.arsenal;
    Weapon w = arsenal.current;
    if (w != shownWeapon)
    {
        shownWeapon = w;
        lower = 1;
    }
    const auto *model = weaponModel(w);
    if (!model)
    {
        return;
    }
    // Procedural motion: walk bob, idle sway, recoil, reload and switch dips.
    float speed = me.motor.grounded ? me.motor.velocity.flat().length() / tuning::runSpeed : 0;
    bob += f.dt * (2 + 9 * speed);
    sway += f.dt;
    recoil = std::max(0.f, recoil - f.dt * 6);
    lower = f.instantExposure ? 0.f : std::max(0.f, lower - f.dt * 4);
    float reload = 0;
    if (arsenal.reloading > 0)
    {
        float k = 1 - arsenal.reloading / spec(w).reloadTime;
        reload = std::sin(std::clamp(k, 0.f, 1.f) * kPi);
    }
    float aimK = f.aimBlend;
    // The 2017 view models face +Z with -X to the right. Each one is fitted
    // to a length and placed by its centre in camera space (right, up, ahead).
    static const float lengths[] = {.34f, .82f, 1.f, 1.05f};
    static const Vec3 hip[] = {{.16f, -.15f, .33f}, {.18f, -.17f, .5f}, {.18f, -.165f, .58f}, {.22f, -.18f, .36f}};
    static const Vec3 aimed[] = {{.012f, -.139f, .338f}, {.05f, -.159f, .475f}, {.05f, -.142f, .5f}, {.17f, -.178f, .371f}};
    float zExtent = std::max(.01f, model->bounds.max.z - model->bounds.min.z);
    float s0 = lengths[size_t(w)] / zExtent;
    Vec3 c = center(model->bounds) * s0;
    Vec3 off = lerp(hip[size_t(w)], aimed[size_t(w)], aimK);
    float bobAmount = f.reducedMotion ? 0.f : (1 - aimK * .8f) * speed;
    off.x += std::sin(bob) * .012f * bobAmount + std::sin(sway * .9f) * .002f;
    off.y += -std::abs(std::cos(bob)) * .014f * bobAmount + std::sin(sway * 1.3f) * .002f;
    off.y -= (reload * .1f + lower * .15f);
    off.z -= recoil * .06f;

    Vec3 eye = vv(f.camera.position);
    Vec3 fwd = (vv(f.camera.target) - eye).normalized();
    Vec3 right = fwd.cross({0, 1, 0}).normalized();
    Vec3 upv = right.cross(fwd);
    // The weapon lags a little behind fast turns.
    if (lastForward.lengthSq() < .5f)
    {
        lastForward = fwd;
    }
    float decay = std::exp(-f.dt * 12);
    lagYaw = std::clamp(lagYaw * decay + (fwd - lastForward).dot(right), -.08f, .08f);
    lagPitch = std::clamp(lagPitch * decay + (fwd - lastForward).dot(upv), -.08f, .08f);
    if (f.reducedMotion) lagYaw = lagPitch = 0;
    lastForward = fwd;
    off.x -= lagYaw * .3f * (1 - aimK * .7f);
    off.y -= lagPitch * .3f * (1 - aimK * .7f);
    float tilt = recoil * .08f - reload * .3f - lower * .4f;
    Vec3 fwd2 = fwd * std::cos(tilt) + upv * std::sin(tilt);
    Vec3 up2 = upv * std::cos(tilt) - fwd * std::sin(tilt);
    Mat3 basis = fromColumns(right * -1.f, up2, fwd2);
    float s = s0 * kViewShrink;
    Vec3 anchor = eye + (right * off.x + upv * off.y + fwd * off.z - basis * c) * kViewShrink;
    // Keep a consistent silhouette when aiming or widening the camera.
    // The local view model is a separate, close-up pass, never replicated.
    Matrix previous = rlGetMatrixProjection();
    float modelFov = std::clamp(f.camera.fovy, 53.f, 68.f);
    // Compress its depth to the nearest slice of the buffer. This avoids
    // slicing the model or letting walls peek through it in a tight corner.
    Matrix close = MatrixPerspective(modelFov * DEG2RAD, double(width) / height, .007, 2.);
    close.m10 = .18f * close.m10 + .82f;
    close.m14 *= .18f;
    rlSetMatrixProjection(close);
    rlDisableBackfaceCulling();
    drawStatic(model, compose(anchor, basis, {s, s, s}), lit);

    // Pose the pilot's glove in the same local animation frame as the prop.
    static constexpr Vec3 sockets[] = {{-.012f,-.044f,-.026f}, {0,-.093f,.212f},
                                       {.011f,-.044f,.122f}, {-.018f,-.087f,.25f}};
    Vec3 handle = sockets[size_t(w)];
    handle.y -= .065f * reload;
    handle.z -= .04f * reload;
    Vec3 hand = anchor + basis * ((handle+c) * kViewShrink);
    float gloveScale = (w == Weapon::Pistol ? .0089f : .0106f) * kViewShrink;
    float hue = kTeamHues[me.skin % kMaxPlayers], noHue = -1;
    SetShaderValue(lit, loc.teamHue, &hue, SHADER_UNIFORM_FLOAT);
    drawStatic(models->get("art/landing/Glove.glb"), compose(hand, basis, {gloveScale, gloveScale, gloveScale}), lit);
    SetShaderValue(lit, loc.teamHue, &noHue, SHADER_UNIFORM_FLOAT);
    rlEnableBackfaceCulling();
    rlSetMatrixProjection(previous);
}

void Renderer::shadowPass(const Frame &f)
{
    Vec3 sun = sunDirection;
    Vec3 mid = (f.map->bounds.min + f.map->bounds.max) * .5f;
    float span = std::max(f.map->bounds.max.x - f.map->bounds.min.x, f.map->bounds.max.z - f.map->bounds.min.z);
    Camera3D light{};
    light.position = rv(mid + sun * 160);
    light.target = rv(mid);
    light.up = {0, 1, 0};
    light.fovy = span * 1.15f;
    light.projection = CAMERA_ORTHOGRAPHIC;
    RenderTexture target{shadowFbo, shadowColor, shadowDepth};
    shadowBinding = 0;
    rlSetClipPlanes(1, 400);
    BeginTextureMode(target);
    ClearBackground(WHITE);
    BeginMode3D(light);
    lightVP = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    drawScene(f, depth, true);
    EndMode3D();
    EndTextureMode();
    SetShaderValueMatrix(lit, loc.lightVP, lightVP);
    shadowBinding = shadowDepth.id;
}

void Renderer::setLights(const Frame &f, const Effects &effects)
{
    Vec3 eye = vv(f.camera.position);
    Vec3 sun = sunDirection;
    float sunColor[3] = {2.35f, 1.77f, 1.34f};
    float skyAmbient[3] = {.162f, .242f, .385f}, groundAmbient[3] = {.064f, .078f, .116f};
    float fogColor[3] = {.065f, .102f, .182f};
    float fogDensity = .0082f, emissive = 2.6f;
    SetShaderValue(lit, loc.viewPos, &eye, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.time, &f.time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.sunDir, &sun, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.sunColor, sunColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.skyAmbient, skyAmbient, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.groundAmbient, groundAmbient, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.fogColor, fogColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.fogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.emissiveGain, &emissive, SHADER_UNIFORM_FLOAT);
    float noHue = -1;
    SetShaderValue(lit, loc.teamHue, &noHue, SHADER_UNIFORM_FLOAT);
    float noRim[4] = {0, 0, 0, 0};
    SetShaderValue(lit, loc.rim, noRim, SHADER_UNIFORM_VEC4);

    std::array<Vector4, kMaxPlayers> feet{};
    int bodies = 0;
    if (f.state && quality > 0)
    {
        for (const auto &actor : f.state->fighters)
        {
            if (!actor.active) continue;
            const auto &p = actor.motor.position;
            feet[size_t(bodies++)] = {p.x, p.y, p.z, actor.alive() ? .64f : .89f};
        }
    }
    SetShaderValue(lit, loc.bodyCount, &bodies, SHADER_UNIFORM_INT);
    if (bodies) SetShaderValueV(lit, loc.feet, feet.data(), SHADER_UNIFORM_VEC4, bodies);

    std::vector<Vector4> pos, color, dir;
    pos.reserve(gl::kMaxLights);
    color.reserve(gl::kMaxLights);
    dir.reserve(gl::kMaxLights);
    for (const auto &l : f.map->lights)
    {
        // The original warm fittings and cool overhead fill lights keep
        // their colours. Restrict their reach so each sector has a distinct pool.
        bool cool = l.color.z > l.color.x;
        pos.push_back({l.position.x, l.position.y, l.position.z, cool ? 19.f : 22.f});
        Vec3 c = (l.color * l.color) * (cool ? 11.6f : 20.5f);
        color.push_back({c.x, c.y, c.z, 0});
        dir.push_back({l.direction.x, l.direction.y, l.direction.z, std::cos(radians(58))});
    }
    if (!f.state)
    {
        pos.push_back({51.7f,7.77f,-20.46f,5.8f});
        color.push_back({.32f,2.38f,6.67f,0});
        dir.push_back({0,-1,0,-2});
        pos.push_back({46.1f,8.f,-21.7f,6.3f});
        color.push_back({3.6f,2.66f,1.74f,0});
        dir.push_back({0,-1,0,-2});
    }
    // Pickups glow softly so they read from afar, as in the original.
    if (f.state)
    {
        for (size_t i = 0; i < f.map->pickups.size() && i < f.state->pickups.size(); i++)
        {
            if (!f.state->pickups[i].available())
            {
                continue;
            }
            Vec3 p = f.map->pickups[i].position + Vec3{0, 1.6f, 0};
            auto kind = f.map->pickups[i].kind;
            if (f.state->match.mode == GameMode::Arsenal && kind != PickupKind::Health) kind = PickupKind::Assault;
            Color tone = pickupColor(kind);
            Vec3 colour{float(tone.r), float(tone.g), float(tone.b)};
            Vec3 c = colour * colour * ((3.85f+.38f*std::sin(f.time*3.f+float(i))) / (255.f*255.f));
            pos.push_back({p.x, p.y, p.z, 5});
            color.push_back({c.x, c.y, c.z, 0});
            dir.push_back({0, -1, 0, -2});
        }
    }
    std::vector<DynamicLight> dynamic;
    effects.collectLights(dynamic);
    std::sort(dynamic.begin(), dynamic.end(), [&](const DynamicLight &a, const DynamicLight &b) {
        return (a.position - eye).lengthSq() < (b.position - eye).lengthSq();
    });
    for (const auto &l : dynamic)
    {
        if (pos.size() >= size_t(gl::kMaxLights))
        {
            break;
        }
        pos.push_back({l.position.x, l.position.y, l.position.z, l.range});
        color.push_back({l.color.x, l.color.y, l.color.z, 0});
        dir.push_back({0, -1, 0, -2});
    }
    // LCD spill comes after event lights, so it never displaces a blast.
    if (quality >= 1)
    {
        for (const auto &panel : f.map->props)
        {
            if (panel.mesh != "Pantalla" || (panel.position - eye).lengthSq() > 2500) continue;
            if (pos.size() >= size_t(gl::kMaxLights)) break;
            Vec3 p = panel.position + panel.basis.column(0) * 1.08f;
            float pulse = 1.f + .18f * std::sin(f.time * 2.6f + p.z);
            pos.push_back({p.x, p.y, p.z, 7.9f});
            color.push_back({.08f, 1.54f * pulse, 4.1f * pulse, 0});
            dir.push_back({0, -1, 0, -2});
        }
    }
    int count = int(std::min(pos.size(), size_t(gl::kMaxLights)));
    SetShaderValue(lit, loc.lightCount, &count, SHADER_UNIFORM_INT);
    if (count > 0)
    {
        SetShaderValueV(lit, loc.lightPos, pos.data(), SHADER_UNIFORM_VEC4, count);
        SetShaderValueV(lit, loc.lightColor, color.data(), SHADER_UNIFORM_VEC4, count);
        SetShaderValueV(lit, loc.lightDir, dir.data(), SHADER_UNIFORM_VEC4, count);
    }
}

void Renderer::drawSky(const Frame &f)
{
    Vec3 eye = vv(f.camera.position);
    Vec3 fwd = (vv(f.camera.target) - eye).normalized();
    float scale = std::tan(f.camera.fovy * DEG2RAD * .5f);
    Vec3 right = fwd.cross(vv(f.camera.up)).normalized();
    Vec3 upv = right.cross(fwd) * scale;
    right = right * (scale * float(width) / float(height));
    SetShaderValue(skyShader, GetShaderLocation(skyShader, "forwardDir"), &fwd, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader, GetShaderLocation(skyShader, "side"), &right, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader, GetShaderLocation(skyShader, "vertical"), &upv, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader, GetShaderLocation(skyShader, "time"), &f.time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(skyShader, GetShaderLocation(skyShader, "sunDir"), &sunDirection, SHADER_UNIFORM_VEC3);
    BeginShaderMode(skyShader);
    SetShaderValueTexture(skyShader, GetShaderLocation(skyShader, "earthDay"), earth);
    SetShaderValueTexture(skyShader, GetShaderLocation(skyShader, "earthNight"), night);
    SetShaderValueTexture(skyShader, GetShaderLocation(skyShader, "clouds"), clouds);
    SetShaderValueTexture(skyShader, GetShaderLocation(skyShader, "moonMap"), moon);
    DrawTexturePro(nebula, {0, 0, float(nebula.width), float(nebula.height)}, {0, 0, float(width), float(height)},
                   {0, 0}, 0, WHITE);
    EndShaderMode();
}

void Renderer::occlusion(const Frame &f)
{
    if (quality == 0)
    {
        return; // the composite ignores the occlusion on low quality
    }
    float t = std::tan(f.camera.fovy * DEG2RAD * .5f);
    float tanHalf[2] = {t * float(width) / float(height), t};
    float clip[2] = {kNear, kFar};
    float texel[2] = {1.f / float(width), 1.f / float(height)};
    float radius = 1.5f;
    SetShaderValue(ssao, GetShaderLocation(ssao, "tanHalf"), tanHalf, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssao, GetShaderLocation(ssao, "clip"), clip, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssao, GetShaderLocation(ssao, "texel"), texel, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssao, GetShaderLocation(ssao, "radius"), &radius, SHADER_UNIFORM_FLOAT);
    int shafts = 0, atmosphere = quality >= 2 ? 1 : 0;
    SetShaderValue(ssao, GetShaderLocation(ssao, "atmosphere"), &atmosphere, SHADER_UNIFORM_INT);
    if (atmosphere)
    {
        auto vec = [&](const char *name, Vec3 v) {
            SetShaderValue(ssao, GetShaderLocation(ssao, name), &v, SHADER_UNIFORM_VEC3);
        };
        Vec3 eye = vv(f.camera.position);
        Vec3 forward = (vv(f.camera.target) - eye).normalized();
        Vec3 right = forward.cross(vv(f.camera.up)).normalized();
        vec("eye", eye);
        vec("forwardDir", forward);
        vec("rightDir", right);
        Vec3 vertical = right.cross(forward);
        vec("upDir", vertical);
        Vec3 upInView{right.y, vertical.y, -forward.y};
        SetShaderValue(ssr, GetShaderLocation(ssr, "upInView"), &upInView, SHADER_UNIFORM_VEC3);
        SetShaderValue(ssr, GetShaderLocation(ssr, "tanHalf"), tanHalf, SHADER_UNIFORM_VEC2);
        SetShaderValue(ssr, GetShaderLocation(ssr, "clip"), clip, SHADER_UNIFORM_VEC2);
        // Use the first bloom target as scratch space until postProcess.
        // A tent resolve removes isolated subpixel hits on the deck.
        const auto &scratch = bloom.front();
        BeginTextureMode(scratch);
        BeginShaderMode(ssr);
        SetShaderValueTexture(ssr, GetShaderLocation(ssr, "depthMap"), hdr.depth);
        blit(hdr.texture, scratch.texture.width, scratch.texture.height);
        EndShaderMode();
        EndTextureMode();

        float step[2] = {1.33f / scratch.texture.width, 1.33f / scratch.texture.height};
        SetShaderValue(up, GetShaderLocation(up, "texel"), step, SHADER_UNIFORM_VEC2);
        BeginTextureMode(reflected);
        BeginShaderMode(up);
        blit(scratch.texture, reflected.texture.width, reflected.texture.height);
        EndShaderMode();
        EndTextureMode();
        vec("sunDir", sunDirection);
        SetShaderValueMatrix(ssao, GetShaderLocation(ssao, "lightVP"), lightVP);
        std::array<Vector4, 12> sources{};
        for (const auto &p : f.map->props)
        {
            if (p.mesh != "LuzTecho" && p.mesh != "Luz") continue;
            if ((p.position - eye).dot(forward) < -5 || (p.position - eye).lengthSq() > 4000) continue;
            Vec3 centre = p.position + Vec3{0, p.mesh == "Luz" ? 3.f : -.14f, 0};
            sources[size_t(shafts++)] = {centre.x, centre.y, centre.z, p.mesh == "Luz" ? 1.f : .53f};
            if (shafts == int(sources.size())) break;
        }
        if (shafts)
            SetShaderValueV(ssao, GetShaderLocation(ssao, "shafts"), sources.data(), SHADER_UNIFORM_VEC4, shafts);
    }
    SetShaderValue(ssao, GetShaderLocation(ssao, "shaftCount"), &shafts, SHADER_UNIFORM_INT);
    BeginTextureMode(ao);
    ClearBackground(WHITE);
    BeginShaderMode(ssao);
    SetShaderValueTexture(ssao, GetShaderLocation(ssao, "occluders"), shadowDepth);
    blit(hdr.depth, ao.texture.width, ao.texture.height);
    EndShaderMode();
    EndTextureMode();

    float aoTexel[2] = {1.f / float(ao.texture.width), 1.f / float(ao.texture.height)};
    SetShaderValue(ssaoBlur, GetShaderLocation(ssaoBlur, "texel"), aoTexel, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssaoBlur, GetShaderLocation(ssaoBlur, "clip"), clip, SHADER_UNIFORM_VEC2);
    BeginTextureMode(aoBlurred);
    ClearBackground(WHITE);
    BeginShaderMode(ssaoBlur);
    SetShaderValueTexture(ssaoBlur, GetShaderLocation(ssaoBlur, "depthMap"), hdr.depth);
    blit(ao.texture, aoBlurred.texture.width, aoBlurred.texture.height);
    EndShaderMode();
    EndTextureMode();
}

void Renderer::adaptExposure(const Frame &f)
{
    // About a second to adapt, like the eye going from a corridor to the open.
    float rate = f.instantExposure ? 1.f : 1 - std::exp(-std::max(0.f, f.dt) * 1.4f);
    SetShaderValue(luminance, GetShaderLocation(luminance, "rate"), &rate, SHADER_UNIFORM_FLOAT);
    BeginTextureMode(lum);
    BeginBlendMode(BLEND_ALPHA);
    BeginShaderMode(luminance);
    blit(hdr.texture, 1, 1);
    EndShaderMode();
    EndBlendMode();
    EndTextureMode();
}

float Renderer::sceneLuminance() const
{
    if (!lum.id)
    {
        return 0;
    }
    auto *pixel = static_cast<unsigned short *>(rlReadTexturePixels(lum.texture.id, 1, 1, lum.texture.format));
    if (!pixel)
    {
        return 0;
    }
    // IEEE half to float.
    unsigned h = pixel[0];
    RL_FREE(pixel);
    int exponent = int(h >> 10 & 31), mantissa = int(h & 1023);
    float value = exponent == 0 ? std::ldexp(float(mantissa), -24) : std::ldexp(float(mantissa | 1024), exponent - 25);
    return h & 0x8000 ? -value : value;
}

void Renderer::postProcess(const Frame &f)
{
    // Bloom pyramid.
    Texture source = hdr.texture;
    for (size_t i = 0; i < bloom.size(); i++)
    {
        float texel[2] = {1.f / float(source.width), 1.f / float(source.height)};
        float threshold = i == 0 ? 1.2f : 0.f;
        SetShaderValue(down, GetShaderLocation(down, "texel"), texel, SHADER_UNIFORM_VEC2);
        SetShaderValue(down, GetShaderLocation(down, "threshold"), &threshold, SHADER_UNIFORM_FLOAT);
        BeginTextureMode(bloom[i]);
        ClearBackground(BLACK);
        BeginShaderMode(down);
        blit(source, bloom[i].texture.width, bloom[i].texture.height);
        EndShaderMode();
        EndTextureMode();
        source = bloom[i].texture;
    }
    for (size_t i = bloom.size(); i-- > 1;)
    {
        Texture small = bloom[i].texture;
        float texel[2] = {1.f / float(small.width), 1.f / float(small.height)};
        SetShaderValue(up, GetShaderLocation(up, "texel"), texel, SHADER_UNIFORM_VEC2);
        BeginTextureMode(bloom[i - 1]);
        BeginBlendMode(BLEND_ADDITIVE);
        BeginShaderMode(up);
        blit(small, bloom[i - 1].texture.width, bloom[i - 1].texture.height);
        EndShaderMode();
        EndBlendMode();
        EndTextureMode();
    }
    float texel[2] = {1.f / float(width), 1.f / float(height)};
    float exposure = 1.15f, strength = .08f;
    SetShaderValue(composite, GetShaderLocation(composite, "texel"), texel, SHADER_UNIFORM_VEC2);
    SetShaderValue(composite, GetShaderLocation(composite, "exposure"), &exposure, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite, GetShaderLocation(composite, "bloomStrength"), &strength, SHADER_UNIFORM_FLOAT);
    float damage = f.damage * (f.reducedMotion ? .28f : 1.f);
    SetShaderValue(composite, GetShaderLocation(composite, "damage"), &damage, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite, GetShaderLocation(composite, "time"), &f.time, SHADER_UNIFORM_FLOAT);
    static const bool aoDebug = std::getenv("LASTBULLET_AO") != nullptr;
    float aoStrength = aoDebug ? -1.f : quality == 0 ? 0.f : 1.f, adaptKey = kAdaptKey;
    SetShaderValue(composite, GetShaderLocation(composite, "aoStrength"), &aoStrength, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite, GetShaderLocation(composite, "adaptKey"), &adaptKey, SHADER_UNIFORM_FLOAT);
    int reflectDeck = reflected.id != 0;
    SetShaderValue(composite, GetShaderLocation(composite, "reflectDeck"), &reflectDeck, SHADER_UNIFORM_INT);
    BeginShaderMode(composite);
    if (reflectDeck)
        SetShaderValueTexture(composite, GetShaderLocation(composite, "radiance"), reflected.texture);
    SetShaderValueTexture(composite, GetShaderLocation(composite, "aoMap"), aoBlurred.texture);
    SetShaderValueTexture(composite, GetShaderLocation(composite, "lumMap"), lum.texture);
    if (!bloom.empty())
    {
        SetShaderValueTexture(composite, GetShaderLocation(composite, "bloomMap"), bloom[0].texture);
    }
    blit(hdr.texture, GetScreenWidth(), GetScreenHeight());
    EndShaderMode();
}

void Renderer::render(const Frame &f, Effects &effects)
{
    resize();
    pads.clear();
    ferry = Ferry::at(f.reducedMotion ? 0.f : f.time);
    if (f.state) poseActors(f);
    shadowPass(f);
    setLights(f, effects);

    BeginTextureMode(hdr);
    ClearBackground(BLACK);
    drawSky(f);
    rlSetClipPlanes(kNear, kFar);
    BeginMode3D(f.camera);
    // Opaque fragments carry the deck's reflectivity in the HDR alpha channel.
    // Cutouts already use discard. Restore blending before the particle pass.
    rlDisableColorBlend();
    drawScene(f, lit, false);
    rlEnableColorBlend();
    if (f.colliders)
    {
        for (const auto &p : f.map->props)
        {
            rlPushMatrix();
            Matrix m = compose(p.colliderCenter, p.basis, {1, 1, 1});
            rlMultMatrixf(MatrixToFloat(m));
            DrawCubeWires({0, 0, 0}, p.colliderHalf.x * 2, p.colliderHalf.y * 2, p.colliderHalf.z * 2, LIME);
            rlPopMatrix();
        }
        for (const auto &n : f.map->nav)
        {
            DrawSphere(rv(n.position), .2f, ORANGE);
        }
    }
    effects.draw(f.camera, sprite, pads, *f.map, f.time, quality, ferry);
    if (f.state)
    {
        drawViewModel(f);
    }
    EndMode3D();
    EndTextureMode();
    shadowBinding = 0;
    occlusion(f);
    adaptExposure(f);
    postProcess(f);
}
} // namespace lb::gfx
