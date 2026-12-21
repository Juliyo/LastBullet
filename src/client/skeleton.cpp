#include "client/skeleton.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>

namespace lb::gfx
{
namespace
{
constexpr int kRow = kBones * 4 + 3; // floats per frame: rotations, then the pelvis

std::filesystem::path under(const std::filesystem::path &root, const char *file)
{
    return root.empty() ? std::filesystem::path(file) : root / file;
}
float ease(float x)
{
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3 - 2 * x);
}
float wrap01(float x)
{
    return x - std::floor(x);
}
} // namespace

Mat3 toMat3(Quat q)
{
    const float x = q.x, y = q.y, z = q.z, w = q.w;
    return {{{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
             {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
             {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}}};
}

Quat nlerp(Quat a, Quat b, float t)
{
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0)
    {
        b = {-b.x, -b.y, -b.z, -b.w};
    }
    Quat q{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    const float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return n > 1e-6f ? Quat{q.x / n, q.y / n, q.z / n, q.w / n} : a;
}

Mat3 transpose(const Mat3 &m)
{
    Mat3 r;
    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            r.m[i][j] = m.m[j][i];
        }
    }
    return r;
}

BuildShape buildShape(Build build)
{
    // The 85 and 115 percent variants keep the class silhouettes within a
    // common hull.
    const float bulk = build == Build::Light ? 1.88f : build == Build::Heavy ? 2.56f : 2.17f;
    return {bulk, 2.13f + (bulk - 2.17f) * .17f, 2.15f + (bulk - 2.17f) * .49f, 2.15f + (bulk - 2.17f) * .48f};
}

Frame3 Frame3::inverse() const
{
    const Mat3 t = transpose(basis);
    return {t, t * (origin * -1.f)};
}

LocalPose blend(const LocalPose &a, const LocalPose &b, float t)
{
    if (t <= 0)
    {
        return a;
    }
    if (t >= 1)
    {
        return b;
    }
    LocalPose out;
    for (size_t i = 0; i < out.rotation.size(); i++)
    {
        out.rotation[i] = nlerp(a.rotation[i], b.rotation[i], t);
    }
    out.pelvis = lerp(a.pelvis, b.pelvis, t);
    return out;
}

bool AnimationLibrary::load(const std::filesystem::path &root)
{
    using nlohmann::json;
    loaded = false;
    std::ifstream metaFile(under(root, "art/anim/ual.json"));
    std::ifstream blobFile(under(root, "art/anim/ual.bin"), std::ios::binary);
    if (!metaFile || !blobFile)
    {
        return false;
    }
    const json meta = json::parse(metaFile, nullptr, false);
    if (meta.is_discarded() || meta.at("bones").size() != size_t(kBones))
    {
        return false;
    }
    std::vector<float> blob;
    blobFile.seekg(0, std::ios::end);
    blob.resize(size_t(blobFile.tellg()) / sizeof(float));
    blobFile.seekg(0);
    blobFile.read(reinterpret_cast<char *>(blob.data()), std::streamsize(blob.size() * sizeof(float)));
    for (int i = 0; i < kBones; i++)
    {
        names[size_t(i)] = meta["bones"][size_t(i)].get<std::string>();
    }
    clips.clear();
    for (const auto &c : meta.at("clips"))
    {
        Clip clip;
        clip.name = c.at("name").get<std::string>();
        clip.frames = c.at("frames").get<int>();
        clip.fps = c.at("fps").get<float>();
        clip.length = c.at("length").get<float>();
        clip.stride = c.at("stride").get<float>();
        const size_t offset = c.at("offset").get<size_t>(), count = size_t(clip.frames) * kRow;
        if (offset + count > blob.size())
        {
            return false;
        }
        clip.data.assign(blob.begin() + std::ptrdiff_t(offset), blob.begin() + std::ptrdiff_t(offset + count));
        clips.push_back(std::move(clip));
    }
    gripped = meta.contains("grip") && meta["grip"].size() == 4;
    if (gripped)
    {
        const auto &q = meta["grip"];
        gripRotation = {q[0].get<float>(), q[1].get<float>(), q[2].get<float>(), q[3].get<float>()};
    }
    static constexpr const char *kBuildNames[kBuildCount] = {"Light", "Medium", "Heavy"};
    for (int b = 0; b < kBuildCount; b++)
    {
        fitted[size_t(b)] = false;
        if (meta.contains("grips") && meta["grips"].contains(kBuildNames[b]))
        {
            const auto &q = meta["grips"][kBuildNames[b]];
            buildGrip[size_t(b)] = {q[0].get<float>(), q[1].get<float>(), q[2].get<float>(), q[3].get<float>()};
            fitted[size_t(b)] = clip(std::string(kBuildNames[b]) + ":Rifle_Walk_Loop") != nullptr;
        }
    }
    for (int b = 0; b < kBuildCount; b++)
    {
        std::ifstream file(under(root, (std::string("art/outfits/") + kBuildNames[b] + ".rig.json").c_str()));
        if (!file)
        {
            return false;
        }
        const json data = json::parse(file, nullptr, false);
        if (data.is_discarded() || data.at("bones").size() != size_t(kBones))
        {
            return false;
        }
        auto &rig = rigs[size_t(b)];
        rig.scale = data.at("scale").get<float>();
        for (int i = 0; i < kBones; i++)
        {
            const auto &bone = data["bones"][size_t(i)];
            if (bone.at("name").get<std::string>() != names[size_t(i)])
            {
                return false;
            }
            rig.parent[size_t(i)] = bone.at("parent").get<int>();
            const auto &o = bone.at("offset"), &r = bone.at("rest"), &m = bone.at("bind");
            rig.offset[size_t(i)] = {o[0].get<float>(), o[1].get<float>(), o[2].get<float>()};
            rig.rest[size_t(i)] = {r[0].get<float>(), r[1].get<float>(), r[2].get<float>()};
            // Column-major 4x4, as glTF writes them.
            Frame3 bind;
            for (int row = 0; row < 3; row++)
            {
                for (int col = 0; col < 3; col++)
                {
                    bind.basis.m[row][col] = m[size_t(col * 4 + row)].get<float>();
                }
            }
            bind.origin = {m[12].get<float>(), m[13].get<float>(), m[14].get<float>()};
            rig.bind[size_t(i)] = bind;
        }
        // The build's width goes into the rest pose: every joint moves out
        // or in with the clothes, and the bones between them stay rigid.
        const BuildShape shape = buildShape(Build(b));
        const float across = shape.bulk / shape.height;
        const Mat3 widen{{{across, 0, 0}, {0, 1, 0}, {0, 0, across}}};
        rig.plain = rig.bind;
        for (auto &bind : rig.bind)
        {
            bind.origin = widen * bind.origin;
        }
        for (int i = 0; i < kBones; i++)
        {
            const int p = rig.parent[size_t(i)];
            if (p >= 0)
            {
                const Frame3 &up = rig.bind[size_t(p)];
                rig.offset[size_t(i)] = transpose(up.basis) * (rig.bind[size_t(i)].origin - up.origin);
            }
            Frame3 unbind = rig.bind[size_t(i)].inverse();
            unbind.basis = unbind.basis * widen;
            rig.unbind[size_t(i)] = unbind;
        }
    }
    const auto &parents = rigs[0].parent;
    for (int b = 0; b < kBones; b++)
    {
        below[size_t(b)].fill(false);
        for (int p = parents[size_t(b)]; p >= 0; p = parents[size_t(p)])
        {
            below[size_t(b)][size_t(p)] = true;
        }
    }
    auto find = [&](std::string_view name) {
        const auto it = std::find(names.begin(), names.end(), name);
        return it == names.end() ? -1 : int(it - names.begin());
    };
    bones.root = find("root");
    bones.pelvis = find("pelvis");
    bones.spine1 = find("spine_01");
    bones.spine2 = find("spine_02");
    bones.spine3 = find("spine_03");
    bones.neck = find("neck_01");
    bones.head = find("Head");
    for (int s = 0; s < 2; s++)
    {
        const std::string side = s ? "_r" : "_l";
        bones.clavicle[s] = find("clavicle" + side);
        bones.upper[s] = find("upperarm" + side);
        bones.lower[s] = find("lowerarm" + side);
        bones.hand[s] = find("hand" + side);
        bones.thigh[s] = find("thigh" + side);
        bones.calf[s] = find("calf" + side);
        bones.foot[s] = find("foot" + side);
    }
    for (int id : {bones.root, bones.pelvis, bones.spine1, bones.spine2, bones.spine3, bones.neck, bones.head})
    {
        if (id < 0)
        {
            return false;
        }
    }
    for (const char *name : {"Idle_Loop", "Pistol_Idle_Loop", "Walk_Loop", "Jog_Fwd_Loop", "Sprint_Loop",
                             "Crouch_Idle_Loop", "Jump_Loop"})
    {
        if (!clip(name))
        {
            return false;
        }
    }
    loaded = true;
    return true;
}

const Clip *AnimationLibrary::clip(std::string_view name) const
{
    for (const auto &c : clips)
    {
        if (c.name == name)
        {
            return &c;
        }
    }
    return nullptr;
}

LocalPose AnimationLibrary::sample(const Clip &clip, float phase, bool loop) const
{
    const int last = std::max(1, clip.frames - 1);
    const float p = loop ? wrap01(phase) * float(last) : std::clamp(phase, 0.f, 1.f) * float(last);
    const int a = std::min(int(p), last - 1), b = a + 1;
    const float t = p - float(a);
    const float *ra = clip.data.data() + size_t(a) * kRow, *rb = clip.data.data() + size_t(b) * kRow;
    LocalPose out;
    for (int i = 0; i < kBones; i++)
    {
        const float *qa = ra + i * 4, *qb = rb + i * 4;
        out.rotation[size_t(i)] = nlerp({qa[0], qa[1], qa[2], qa[3]}, {qb[0], qb[1], qb[2], qb[3]}, t);
    }
    const float *pa = ra + kBones * 4, *pb = rb + kBones * 4;
    out.pelvis = lerp({pa[0], pa[1], pa[2]}, {pb[0], pb[1], pb[2]}, t);
    return out;
}

void AnimationLibrary::forward(const BodyRig &rig, const LocalPose &pose, BodyPose &out) const
{
    // The library faces +Z; the clothes face -Z: half a turn at the root.
    static const Frame3 flip{{{{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}}}, {}};
    for (int i = 0; i < kBones; i++)
    {
        Frame3 local{toMat3(pose.rotation[size_t(i)]), rig.offset[size_t(i)]};
        if (i == bones.pelvis)
        {
            local.origin += (pose.pelvis - rig.rest[size_t(i)]) * rig.scale;
        }
        const int parent = rig.parent[size_t(i)];
        out[size_t(i)] = parent < 0 ? flip * Frame3{local.basis, {}} : out[size_t(parent)] * local;
    }
}

void AnimationLibrary::turn(BodyPose &pose, int bone, const Mat3 &r, Vec3 pivot) const
{
    for (int i = 0; i < kBones; i++)
    {
        if (i == bone || below[size_t(i)][size_t(bone)])
        {
            auto &f = pose[size_t(i)];
            f.basis = r * f.basis;
            f.origin = pivot + r * (f.origin - pivot);
        }
    }
}

LocalPose BodyMotion::update(const AnimationLibrary &lib, Build build, const Gait &gait, Vec3 position, float time,
                             float dt, int slot)
{
    const auto &rig = lib.rig(build);
    const Clip &walk = *lib.clip("Walk_Loop"), &jog = *lib.clip("Jog_Fwd_Loop"), &dash = *lib.clip("Sprint_Loop");
    // World units in a metre of the clothes: the same height dress gives them.
    const float units = buildShape(build).height * rig.scale;
    const Vec3 step = position - last;
    const bool reset = !started || step.lengthSq() > 36 || dt > .25f;
    started = true;
    last = position;
    dt = std::clamp(dt, 0.f, .1f);
    // Strides land where the feet are: the phase follows the ground covered.
    // A step a little shorter than the clips' own, so the feet turn over
    // quickly enough to carry the weight at game speeds; a full run leans
    // into the sprint's drive.
    const float pace = std::clamp((gait.speed - 4.f) / 7.f, 0.f, 1.f);
    const float drive = std::max(gait.sprint, .2f * std::clamp((gait.speed - 11.f) / 4.f, 0.f, 1.f));
    float stride = std::lerp(walk.stride, jog.stride, pace);
    // The library's run reaches far; the legs swing a little less (the heavy
    // shorter still) and the steps shorten to match, so the feet hold.
    const float reach = build == Build::Heavy ? .3f : .15f;
    stride = std::lerp(stride, dash.stride, drive) * units / 1.18f * (1 - .8f * reach);
    // Legs run along the travel, never more than a right angle from the aim;
    // backwards they play in reverse.
    float heading = std::atan2(gait.travel.x, -gait.travel.z);
    const bool backwards = std::cos(heading) < -.26f;
    if (backwards)
    {
        heading = wrapAngle(heading - kPi);
    }
    const float target = -std::clamp(heading, -1.05f, 1.05f) * ease(gait.run * 3);
    legs = reset ? target : std::lerp(legs, target, 1 - std::exp(-dt * 10.f));
    back = reset ? float(backwards) : std::lerp(back, float(backwards), 1 - std::exp(-dt * 10.f));
    if (reset)
    {
        walkPhase = .13f * float(slot);
    }
    else if (gait.flight < .5f && stride > .01f)
    {
        walkPhase = wrap01(walkPhase + (backwards ? -1.f : 1.f) * std::min(step.flat().length(), dt * 40.f) / stride);
    }
    const float seed = float(slot) * .37f;
    const auto &id = lib.ids();
    // The stride takes over from the idle as soon as the feet travel: at a
    // walk the legs step instead of the standing pose sliding along.
    // (gait.run is slower to fill; at a run both are whole.)
    const float going = std::max(ease(gait.run), ease(std::clamp((gait.speed - .3f) / 1.8f, 0.f, 1.f)));
    // The whole mix from one set of clips: the library's own, or the same
    // clips with arms that carry (Rifle_) or shoulder (Aim_) a weapon.
    static constexpr const char *kOwn[kBuildCount] = {"Light:", "Medium:", "Heavy:"};
    auto mix = [&](std::string_view prefix) {
        auto pick = [&](const char *name) -> const Clip & {
            const Clip *armed = nullptr;
            if (!prefix.empty() && lib.ownClips(build))
            {
                armed = lib.clip(kOwn[size_t(build)] + std::string(prefix) + name);
            }
            if (!armed && !prefix.empty())
            {
                armed = lib.clip(std::string(prefix) + name);
            }
            return armed ? *armed : *lib.clip(name);
        };
        // The pistol stance stands side on; a rifle is held square, so the
        // plain idle carries the body.
        const Clip &rest = pick("Idle_Loop");
        const LocalPose idle = lib.sample(rest, time / std::max(.5f, rest.length) + seed, true);
        LocalPose moving =
            blend(lib.sample(pick("Walk_Loop"), walkPhase, true), lib.sample(pick("Jog_Fwd_Loop"), walkPhase, true), pace);
        moving = blend(moving, lib.sample(pick("Sprint_Loop"), walkPhase, true), drive);
        for (int side = 0; side < 2; side++)
        {
            for (int bone : {id.thigh[side], id.calf[side], id.foot[side]})
            {
                moving.rotation[size_t(bone)] = nlerp(moving.rotation[size_t(bone)], idle.rotation[size_t(bone)], reach);
            }
        }
        LocalPose out = blend(idle, moving, going);
        const Clip &low = pick("Crouch_Idle_Loop");
        out = blend(out, lib.sample(low, time / std::max(.5f, low.length) + seed, true), ease(gait.crouch));
        const Clip &air = pick("Jump_Loop");
        return blend(out, lib.sample(air, time / std::max(.5f, air.length) + seed, true), ease(gait.flight));
    };
    LocalPose out = mix({});
    if (gait.armed && lib.hasGrip())
    {
        // Armed, the arms come from the clips that hold the weapon: carried
        // low on the move, shouldered to aim or shoot, blended between.
        const LocalPose held = blend(mix("Aim_"), mix("Rifle_"), std::clamp(gait.lowered, 0.f, 1.f));

        for (int b = 0; b < kBones; b++)
        {
            for (int side = 0; side < 2; side++)
            {
                if (b == id.clavicle[side] || lib.descends(b, id.clavicle[side]))
                {
                    out.rotation[size_t(b)] = held.rotation[size_t(b)];
                }
            }
        }
    }
    return out;
}
} // namespace lb::gfx
