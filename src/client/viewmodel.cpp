#include "client/viewmodel.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>

namespace lb::gfx
{
namespace
{
constexpr float degrees(float r)
{
    return r * 180.f / kPi;
}
float ease(float t)
{
    t = std::clamp(t, 0.f, 1.f);
    return t * t * t * (t * (6 * t - 15) + 10);
}
Quat axisAngle(Vec3 axis, float degrees)
{
    const float a = radians(degrees) * .5f, s = std::sin(a);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(a)};
}
Quat times(Quat a, Quat b)
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
// Pitch up, yaw to the left, roll to the left, in degrees.
Mat3 tilt(float pitch, float yaw, float roll)
{
    return Mat3::rotationX(-radians(pitch)) * Mat3::rotationY(radians(yaw)) * Mat3::rotationZ(-radians(roll));
}
Vec3 vec3(const nlohmann::json &j)
{
    return {j.at(0).get<float>(), j.at(1).get<float>(), j.at(2).get<float>()};
}
Quat quat(const nlohmann::json &j)
{
    return {j.at(0).get<float>(), j.at(1).get<float>(), j.at(2).get<float>(), j.at(3).get<float>()};
}
template <int N> Track<N> track(const nlohmann::json &j)
{
    Track<N> out;
    for (const auto &row : j)
    {
        std::array<float, N + 1> k{};
        for (size_t i = 0; i < k.size() && i < row.size(); i++)
        {
            k[i] = row[i].get<float>();
        }
        if (row.size() < k.size() && N == 7)
        {
            k[7] = 1; // a piece is there unless it says otherwise
        }
        out.keys.push_back(k);
    }
    return out;
}
constexpr const char *kPartNames[] = {"Frame", "Magazine", "Bolt",   "Slide",    "Lever",   "Hammer", "Rocket", "Shell",
                                      "Vent",  "Handle",   "Trigger", "Selector", "Release", "Cover",  "Belt",   "Pin"};
int partOf(const std::string &name)
{
    for (int i = 0; i < kGunParts; i++)
    {
        if (name == kPartNames[i])
        {
            return i;
        }
    }
    return 0;
}
} // namespace

void Spring::follow(float target, float beats, float damping, float dt)
{
    if (dt <= 0)
    {
        return;
    }
    const float w = 2 * kPi * beats, x = value - target;
    if (damping >= .999f)
    {
        const float e = std::exp(-w * dt), b = speed + w * x;
        value = target + (x + b * dt) * e;
        speed = (speed - w * b * dt) * e;
        return;
    }
    const float wd = w * std::sqrt(1 - damping * damping), e = std::exp(-damping * w * dt);
    const float c = std::cos(wd * dt), s = std::sin(wd * dt), b = (speed + damping * w * x) / wd;
    value = target + e * (x * c + b * s);
    speed = e * (speed * c - (damping * w * b + wd * x) * s);
}

template <int N> std::array<float, N> Track<N>::at(float t) const
{
    std::array<float, N> out{};
    if (keys.empty())
    {
        return out;
    }
    size_t i = 0;
    while (i + 1 < keys.size() && keys[i + 1][0] <= t)
    {
        i++;
    }
    if (i + 1 >= keys.size() || t <= keys[0][0])
    {
        std::copy_n(keys[t <= keys[0][0] ? 0 : i].begin() + 1, N, out.begin());
        return out;
    }
    const auto &a = keys[i], &b = keys[i + 1];
    const float h = b[0] - a[0], k = (t - a[0]) / h;
    for (size_t c = 1; c <= size_t(N); c++)
    {
        // Slopes that never pass over a key (Fritsch and Carlson).
        auto slope = [&](size_t j) {
            if (j == 0 || j + 1 == keys.size())
            {
                return 0.f;
            }
            const float l = (keys[j][c] - keys[j - 1][c]) / (keys[j][0] - keys[j - 1][0]);
            const float r = (keys[j + 1][c] - keys[j][c]) / (keys[j + 1][0] - keys[j][0]);
            return l * r <= 0 ? 0.f : 2 * l * r / (l + r);
        };
        const float m0 = slope(i) * h, m1 = slope(i + 1) * h, k2 = k * k, k3 = k2 * k;
        out[c - 1] = (2 * k3 - 3 * k2 + 1) * a[c] + (k3 - 2 * k2 + k) * m0 + (3 * k2 - 2 * k3) * b[c] + (k3 - k2) * m1;
    }
    return out;
}
template struct Track<6>;
template struct Track<7>;

std::optional<GunMoves> loadMoves(const std::filesystem::path &file)
{
    std::ifstream in(file);
    if (!in)
    {
        return {};
    }
    const auto j = nlohmann::json::parse(in, nullptr, false);
    if (j.is_discarded())
    {
        return {};
    }
    GunMoves out;
    try
    {
        out.hand = j.value("hand", out.hand);
        out.cycleTime = j.value("cycleTime", out.cycleTime);
        out.holdsOpen = j.value("holdsOpen", out.holdsOpen);
        out.aimAhead = j.value("aimAhead", out.aimAhead);
        if (j.contains("vent"))
        {
            out.vent = vec3(j["vent"]);
        }
        if (j.contains("screen"))
        {
            const auto &s = j["screen"];
            out.screen = GunMoves::Panel{vec3(s.at("at")), s.at("size").at(0).get<float>(), s.at("size").at(1).get<float>(), s.at("lean").get<float>()};
        }
        if (j.contains("further"))
        {
            out.further = vec3(j["further"]);
        }
        if (j.contains("fit"))
        {
            const auto &f = j["fit"];
            out.size = Vec3{f.at("scale").get<float>(), f.at("sight").at(0).get<float>(), f.at("sight").at(1).get<float>()};
        }
        if (j.contains("cycle"))
        {
            out.cycle = vec3(j["cycle"]);
        }
        if (j.contains("muzzle"))
        {
            out.muzzle = vec3(j["muzzle"]);
        }
        if (j.contains("port"))
        {
            out.port = vec3(j["port"]);
        }
        for (const auto &[name, g] : j.at("grips").items())
        {
            Grip grip;
            grip.hand = g.at("hand").get<int>();
            grip.part = GunPart(partOf(g.value("part", "Frame")));
            grip.at = vec3(g.at("at"));
            grip.turn = quat(g.at("turn"));
            for (size_t i = 0; i < grip.fingers.size(); i++)
            {
                grip.fingers[i] = quat(g.at("fingers").at(i));
            }
            out.grips[name] = grip;
        }
        for (const auto &[name, c] : j.at("clips").items())
        {
            GunClip clip;
            if (c.contains("gun"))
            {
                clip.gun = track<6>(c["gun"]);
            }
            if (c.contains("parts"))
            {
                for (const auto &[part, keys] : c["parts"].items())
                {
                    clip.parts[partOf(part)] = track<7>(keys);
                }
            }
            for (int h = 0; h < 2; h++)
            {
                const char *side = h ? "right" : "left";
                if (!c.contains(side))
                {
                    continue;
                }
                for (const auto &k : c[side])
                {
                    Hold hold{k.at(0).get<float>(), k.at(1).get<float>(), k.at(2).get<std::string>()};
                    if (!out.grips.contains(hold.grip))
                    {
                        return {};
                    }
                    clip.hands[size_t(h)].push_back(std::move(hold));
                }
            }
            for (const auto &k : c.value("sounds", nlohmann::json::array()))
            {
                static constexpr const char *names[] = {"out", "in", "click", "back", "home", "shell", "cover", "belt", "spin"};
                static_assert(std::size(names) == size_t(Foley::Count));
                const auto found = std::find(std::begin(names), std::end(names), k.at(1).get<std::string>());
                if (found != std::end(names))
                {
                    clip.sounds.emplace_back(k.at(0).get<float>(), Foley(found - std::begin(names)));
                }
            }
            out.clips[name] = std::move(clip);
        }
    }
    catch (const nlohmann::json::exception &)
    {
        return {};
    }
    return out;
}

const std::array<Vec3, kArmBones> &armRest()
{
    // tools/personajes/mano.py: ELBOW and FINGERS.
    static const std::array<Vec3, kArmBones> rest{{
        {.012f, -.010f, -.330f}, {.0054f, -.0045f, -.1485f}, {0, 0, 0},
        {-.020f, -.010f, .020f}, {-.0445f, -.0185f, .0540f}, {-.0610f, -.0225f, .0850f},
        {-.0265f, .0015f, .0945f}, {-.0300f, -.0005f, .1385f}, {-.0318f, -.0025f, .1645f},
        {-.0040f, .0030f, .0975f}, {-.0045f, .0015f, .1465f}, {-.0048f, -.0008f, .1760f},
        {.0165f, .0010f, .0930f}, {.0190f, -.0005f, .1375f}, {.0205f, -.0025f, .1650f},
        {.0345f, -.0035f, .0845f}, {.0400f, -.0050f, .1190f}, {.0432f, -.0065f, .1385f},
    }};
    return rest;
}

Fingers curled(float thumb, float index, float middle, float ring, float pinky, float spread)
{
    // The axes the joints turn about, as frame() of tools/personajes/sdf.py.
    const auto &rest = armRest();
    Fingers out{};
    const float bend[5] = {thumb, index, middle, ring, pinky}, away[5] = {0, -1.f, -.25f, .5f, 1.2f};
    for (size_t f = 0; f < 5; f++)
    {
        const Vec3 z = (rest[3 + f * 3 + 1] - rest[3 + f * 3]).normalized();
        const Vec3 up = f == 0 ? Vec3{-.62f, .74f, -.20f} : Vec3{0, 1, 0};
        const Vec3 x = up.cross(z).normalized();
        for (size_t i = 0; i < 3; i++)
        {
            const float share = f == 0 ? (i == 0 ? .35f : i == 1 ? .8f : .9f) : (i == 0 ? .85f : i == 1 ? 1.1f : .7f);
            out[f * 3 + i] = axisAngle(x, bend[f] * share);
        }
        out[f * 3] = times(axisAngle({0, 1, 0}, spread * away[f]), out[f * 3]);
    }
    return out;
}

void armBones(const ViewPose &pose, std::array<ArmBone, 2 * kArmBones> &out)
{
    const auto &rest = armRest();
    for (size_t side = 0; side < 2; side++)
    {
        const ArmPose &arm = pose.arm[side];
        const float s = arm.shown ? pose.hand : 1e-4f;
        // Solved as a left arm: the right one is its mirror image.
        const float flip = side ? -1.f : 1.f;
        auto mirrored = [&](Vec3 v) { return Vec3{v.x * flip, v.y, v.z}; };
        auto image = [&](const Mat3 &m) {
            Mat3 r = m;
            if (side)
            {
                r.m[0][1] *= -1;
                r.m[0][2] *= -1;
                r.m[1][0] *= -1;
                r.m[2][0] *= -1;
            }
            return r;
        };
        auto put = [&](size_t bone, const Mat3 &turn, Vec3 joint) {
            // turn and joint in the space of the left arm, seen in a mirror
            const Mat3 r = image(turn);
            const Vec3 from = mirrored(rest[bone]);
            ArmBone &b = out[side * kArmBones + bone];
            b.basis = fromColumns(r.column(0) * s, r.column(1) * s, r.column(2) * s);
            b.origin = mirrored(joint) - b.basis * from;
        };
        const Vec3 wrist = mirrored(arm.wrist), elbow = mirrored(arm.elbow);
        const Mat3 hand = image(arm.turn);
        put(2, hand, wrist);
        // The forearm looks from the elbow to the wrist and turns half as much
        // as the hand does; the bone near the wrist, nearly all of it.
        const Vec3 along = (wrist - elbow).normalized(), was = (rest[2] - rest[0]).normalized();
        auto facing = [&](Vec3 up) {
            const Vec3 y = (up - along * up.dot(along)).normalized();
            const Mat3 now = fromColumns(y.cross(along), y, along);
            const Vec3 y0 = (Vec3{0, 1, 0} - was * was.y).normalized();
            return now * fromColumns(y0.cross(was), y0, was).transposed();
        };
        const Vec3 up = hand.column(1);
        Vec3 calm = Vec3{.35f, 1, -.1f};
        if (up.dot(calm) < 0)
        {
            calm = up.cross(along).normalized() * (up.cross(along).dot({1, 0, 0}) > 0 ? 1.f : -1.f) + Vec3{0, .15f, 0};
        }
        const Mat3 roll0 = facing((up.normalized() * .45f + calm.normalized() * .55f)), roll1 = facing((up * .85f + calm.normalized() * .15f));
        const float reach = (rest[2] - rest[0]).length() * s;
        const Vec3 start = wrist - along * reach;
        put(0, roll0, start);
        put(1, roll1, start + along * ((rest[1] - rest[0]).length() * s));
        for (size_t f = 0; f < 5; f++)
        {
            Mat3 r = hand;
            Vec3 at = wrist + hand * (rest[3 + f * 3] * s);
            for (size_t i = 0; i < 3; i++)
            {
                const size_t bone = 3 + f * 3 + i;
                r = r * toMat3(arm.fingers[f * 3 + i]);
                put(bone, r, at);
                if (i < 2)
                {
                    at += r * ((rest[bone + 1] - rest[bone]) * s);
                }
            }
        }
    }
}

namespace
{
constexpr const char *kFiles[] = {"Pistol", "Rifle", "Sniper", "Rocket", "Shotgun", "Machine", "Smg", "Carbine", "Healer"};
static_assert(std::size(kFiles) == std::size(guns));
} // namespace

const GunMoves *movesOf(int held)
{
    static std::array<std::unique_ptr<std::optional<GunMoves>>, std::size(guns)> read;
    auto &slot = read[size_t(held)];
    if (!slot)
    {
        slot = std::make_unique<std::optional<GunMoves>>(loadMoves(std::string("art/fp/") + kFiles[size_t(held)] + ".json"));
    }
    return slot->has_value() ? &**slot : nullptr;
}

std::string viewModelPath(int held)
{
    return std::string("art/fp/") + kFiles[size_t(held)] + ".glb";
}

void ViewModel::reset()
{
    *this = {};
}

WeaponFit GunMoves::fitted(WeaponFit fit) const
{
    if (size)
    {
        fit.scale = size->x;
        fit.sight = {size->y, size->z, fit.sight.z};
    }
    return fit;
}

void ViewModel::inspect()
{
    if (look < 0 && drawn > .4f)
    {
        look = 0;
    }
}

void ViewModel::shot(Weapon weapon)
{
    since = 0;
    look = -1;
    dice = dice * 1664525u + 1013904223u;
    const float a = float(dice >> 16 & 255) / 127.5f - 1, b = float(dice >> 8 & 255) / 127.5f - 1;
    // Back and up at once; to the sides, never twice the same.
    struct Kick
    {
        float back, up, side, roll;
    };
    static constexpr Kick kicks[kWeaponCount] = {
        {1.5f, 330, 60, 90}, {1.25f, 95, 45, 90}, {3.0f, 420, 60, 120}, {2.6f, 260, 60, 160},
        {3.2f, 430, 70, 140}, {1.35f, 80, 55, 110}, {1.7f, 125, 70, 130}, {2.5f, 165, 70, 130},
    };
    const Kick &k = kicks[size_t(weapon)];
    kick.push({k.side * .0016f * a, .10f * k.back, -k.back});
    twist.push({k.up * (1 + .15f * b), k.side * a, k.roll * b});
}

ViewPose ViewModel::update(const ViewInput &in, const GunMoves &moves)
{
    const float dt = std::min(in.dt, .1f);
    if (!started || in.still)
    {
        const float keep = look;
        const float shotAgo = since;
        reset();
        look = keep;
        since = shotAgo;
        started = true;
        lastYaw = in.yaw;
        lastPitch = in.pitch;
        lastVelocity = in.velocity;
        shown = in.weapon;
        wasReloading = in.reloading;
        dropped = in.empty ? 1.f : 0.f;
        stride = std::min(1.4f, Vec3{in.velocity.x, 0, in.velocity.z}.length() / tuning::runSpeed);
        phase = in.time * kPi * 2.2f;
        sprint.value = in.sprinting ? 1.f : 0.f;
    }
    if (in.weapon != shown || (in.switching > lastSwitch + .05f && !in.still))
    {
        shown = in.weapon;
        drawn = 0;
        look = -1;
        kick = twist = {};
        since = 9;
    }
    lastSwitch = in.switching;
    since += dt;
    drawn += dt;
    breath += dt;
    if (look >= 0)
    {
        look += dt;
    }
    if (in.reloading && !wasReloading)
    {
        dropped = in.empty ? 1.f : 0.f; // how it began decides how it goes
        heardTo = -1;
    }
    else if (!in.reloading)
    {
        dropped = in.empty ? 1.f : 0.f;
    }
    wasReloading = in.reloading;
    if (in.reloading || in.aim > .15f || in.gear > .1f || in.work > .1f || in.sprinting || in.switching > 0)
    {
        look = -1;
    }

    // -- what the feet and the eyes do ---------------------------------------
    const float loose = in.calm ? 0.f : 1.f, hip = 1 - in.aim, soft = loose * (hip * .88f + .12f);
    float yaw = in.yaw - lastYaw, pitch = in.pitch - lastPitch;
    yaw = std::remainder(yaw, 2 * kPi);
    lastYaw = in.yaw;
    lastPitch = in.pitch;
    if (std::fabs(yaw) > .6f || std::fabs(pitch) > .6f)
    {
        yaw = pitch = 0; // carried somewhere else, not a turn
    }
    const float rate = dt > 1e-5f ? 1 / dt : 0;
    const Vec3 push = (in.velocity - lastVelocity) * rate;
    lastVelocity = in.velocity;
    auto held = [](float v, float most) { return std::clamp(v, -most, most); };
    // It stays behind a turn and arrives a little late.
    const float turnYaw = held(yaw * rate, 9), turnPitch = held(pitch * rate, 9);
    const Vec3 shove{held(push.x, 120) * .00022f, 0, held(push.z, 120) * .00020f};
    place.follow(Vec3{-turnYaw * .0052f - shove.x, -turnPitch * .0050f, -shove.z} * soft, 3.6f, .62f, dt);
    turn.follow(Vec3{-turnPitch * 1.05f, -turnYaw * 1.25f, turnYaw * 1.5f + held(push.x, 120) * .012f} * soft, 3.2f, .60f, dt);
    const float flat = Vec3{in.velocity.x, 0, in.velocity.z}.length() / tuning::runSpeed;
    const float gait = in.grounded ? std::min(flat, 1.4f) : 0.f;
    stride += (gait - stride) * (1 - std::exp(-dt * 8));
    if (gait > .03f)
    {
        phase = std::fmod(phase + dt * kPi * (1.35f + 1.45f * gait), 2 * kPi);
    }
    lean.follow(held(in.velocity.x / tuning::runSpeed, 1.2f) * soft, 2.6f, .85f, dt);
    // In the air it floats up as the body drops; landing drives it down.
    if (!in.grounded)
    {
        flying = true;
        fall.follow(held(-in.velocity.y * .0021f, .05f) * soft, 2.4f, .9f, dt);
    }
    else
    {
        if (flying)
        {
            flying = false;
            const float hard = std::clamp(-lastVelocity.y, 0.f, 30.f);
            const float hit = std::clamp(.35f + std::max(hard, fall.value / .0021f) * .055f, .35f, 1.5f);
            fall.speed -= hit * soft;
            turn.push(Vec3{-55 * hit, 0, 18 * hit} * soft);
        }
        fall.follow(0, 3.4f, .55f, dt);
    }
    sprint.follow(in.sprinting && in.grounded ? 1.f : 0.f, 2.6f, .88f, dt);
    const float run = std::clamp(sprint.value, -.1f, 1.15f) * hip * loose + (in.calm && in.sprinting ? hip : 0.f);
    // -- recoil: two weights, a quick one for the blow and what it leaves.
    kick.follow({}, 5.6f, .50f, dt);
    twist.follow({}, 5.0f, .46f, dt);

    // -- the clip that plays -------------------------------------------------
    const GunClip *clip = nullptr;
    float t = 0, carried = 1;
    auto find = [&](const char *name) {
        const auto it = moves.clips.find(name);
        return it == moves.clips.end() ? nullptr : &it->second;
    };
    if (in.reloading)
    {
        clip = dropped > .5f ? find("empty") : nullptr;
        clip = clip ? clip : find("reload");
        t = in.progress;
        // Forward only: a correction from the server does not repeat any.
        if (clip && !in.still)
        {
            for (const auto &[at, what] : clip->sounds)
            {
                if (at > heardTo && at <= t)
                {
                    heard.push_back(what);
                }
            }
        }
        heardTo = std::max(heardTo, t);
    }
    else if (drawn < .7f && !in.still)
    {
        clip = find("draw");
        t = drawn;
    }
    else if (look >= 0)
    {
        clip = find("inspect");
        t = look;
        if (!clip || clip->gun.keys.empty() || t > clip->gun.keys.back()[0])
        {
            clip = nullptr;
            look = -1;
        }
    }
    else if (const GunClip *cycle = find("cycle"); cycle && since < cycle->gun.keys.back()[0])
    {
        clip = cycle; // a bolt or a lever worked by hand after each shot
        t = since;
        carried = 1 - .88f * in.aim; // aiming, what is looked through stays put
    }
    std::array<float, 6> g{};
    if (clip)
    {
        g = clip->gun.at(t);
        for (float &v : g)
        {
            v *= carried;
        }
    }

    // -- the weapon ---------------------------------------------------------
    const WeaponFit fit = moves.fitted(in.fit);
    ViewPose out;
    out.scale = fit.scale * 1.3f;
    out.hand = moves.hand;
    const Vec3 rest = Vec3{-fit.hip.x, fit.hip.y, fit.hip.z} + moves.further;
    const Vec3 aimed{-fit.sight.x * out.scale, -fit.sight.y * out.scale, std::min(fit.sight.z, fit.hip.z) + moves.aimAhead};
    Vec3 at = lerp(rest, aimed, in.aim);
    const float walk = stride * soft * (1 - .55f * run), foot = .5f - .5f * std::cos(2 * phase), swing = std::sin(phase);
    // Heel, weight, push: the drop comes a little before the sway.
    const float late = std::sin(phase - .5f), early = .5f - .5f * std::cos(2 * phase + .7f);
    at.x -= swing * .0100f * walk;
    at.y -= foot * .0125f * walk;
    at.z -= early * .0060f * walk;
    const float air = std::sin(breath * 1.55f) * .55f + std::sin(breath * .83f + 1) * .45f, slow = std::sin(breath * .61f + 2);
    at.x += slow * .0014f * soft;
    at.y += air * .0022f * soft;
    at += place.at() + Vec3{0, fall.value, 0};
    const Vec3 blow = kick.at() * (1 - .30f * in.aim) * loose, spin = twist.at() * (1 - .72f * in.aim) * loose;
    at += blow;
    at.x -= lean.value * .010f;
    // Running, across the chest and with the whole arm.
    const float beat = std::sin(phase), beat2 = .5f - .5f * std::cos(2 * phase);
    at += Vec3{.030f, .012f, -.020f} * run + Vec3{beat * .020f, -beat2 * .024f, -beat2 * .010f} * (run * stride);
    at += Vec3{-.05f, -.12f, -.12f} * in.dash + Vec3{-.02f, -.55f, -.1f} * in.work + Vec3{-.075f, -.150f, -.050f} * in.gear;
    at += Vec3{g[0], g[1], g[2]} + Vec3{.02f, -.32f, -.08f} * (in.leaving * in.leaving);
    const Vec3 way = turn.at();
    const float pitchUp = way.x + spin.x + g[3] + (air * .16f - foot * .55f * walk) * soft + 9 * run + beat2 * 4 * run - 26 * in.dash - 50 * in.work - 30 * in.leaving -
                          10 * in.gear + fall.value * 40;
    const float yawLeft = way.y + spin.y + g[4] + degrees(fit.toe) * hip + late * .75f * walk + 25 * run + beat * 5 * run + slow * .10f * soft;
    const float rollLeft = way.z + spin.z + g[5] + degrees(fit.cant) * hip + swing * 1.6f * walk - lean.value * 3.2f + 16 * run + 34 * in.dash -
                           16 * in.gear;
    const Mat3 basis = tilt(pitchUp, yawLeft, rollLeft);
    // It turns about the shoulder and the grip; aimed, about what is looked through.
    const Vec3 hinge = lerp(Vec3{0, .05f, -.04f}, fit.sight.lengthSq() > 0 ? Vec3{0, fit.sight.y, -.05f} : Vec3{}, in.aim) * out.scale;
    out.gun = {basis, at + hinge - basis * hinge};

    // -- its pieces ----------------------------------------------------------
    out.shown.fill(true);
    out.shown[size_t(GunPart::Shell)] = false; // only as it flies, or in a clip
    auto piece = [&](GunPart p) -> Frame3 & { return out.part[size_t(p)]; };
    const float shotPhase = std::clamp(since / moves.cycleTime, 0.f, 1.f);
    const float cycled = in.calm ? 0.f : std::sin(kPi * std::pow(shotPhase, .75f));
    const bool open = moves.holdsOpen && dropped > .5f && (!in.reloading || !clip || !clip->parts.contains(int(GunPart::Bolt)));
    piece(GunPart::Bolt).origin = moves.cycle * std::max(cycled, open ? 1.f : 0.f);
    piece(GunPart::Slide).origin = piece(GunPart::Bolt).origin;
    const float squeeze = std::max(in.pull, std::clamp(1 - (since - .05f) / .10f, 0.f, 1.f));
    const Mat3 round = Mat3::rotationZ(in.spin);
    piece(GunPart::Vent) = {round, moves.vent - round * moves.vent};
    piece(GunPart::Trigger) = {Mat3::rotationX(radians(14) * squeeze), Vec3{0, 0, -.0035f} * squeeze};
    if (clip)
    {
        for (const auto &[which, keys] : clip->parts)
        {
            const auto k = keys.at(t);
            out.part[size_t(which)] = {tilt(k[3], k[4], k[5]), {k[0], k[1], k[2]}};
            out.shown[size_t(which)] = k[6] > .5f;
        }
    }

    // -- the hands -----------------------------------------------------------
    const auto name = [&](const char *a) { return moves.grips.contains(a) ? &moves.grips.at(a) : nullptr; };
    struct Placed
    {
        Vec3 at;
        Mat3 turn;
        Fingers fingers;
    };
    auto hold = [&](const Grip &grip) {
        const Frame3 &p = out.part[size_t(grip.part)];
        Vec3 where = grip.at;
        Mat3 r = toMat3(grip.turn);
        if (grip.hand)
        {
            where.x *= -1;
            r = toMat3({grip.turn.x, -grip.turn.y, -grip.turn.z, grip.turn.w});
        }
        return Placed{out.gun.origin + out.gun.basis * (p.point(where) * out.scale), out.gun.basis * p.basis * r, grip.fingers};
    };
    auto mixed = [](const Placed &a, const Placed &b, float k) {
        Placed r;
        r.at = lerp(a.at, b.at, k);
        auto lean_ = [&](int c) { return (a.turn.column(c) * (1 - k) + b.turn.column(c) * k); };
        Vec3 z = lean_(2), y = lean_(1);
        z = z.lengthSq() > 1e-6f ? z.normalized() : b.turn.column(2);
        y = y - z * y.dot(z);
        y = y.lengthSq() > 1e-6f ? y.normalized() : b.turn.column(1);
        r.turn = fromColumns(y.cross(z), y, z);
        for (size_t i = 0; i < r.fingers.size(); i++)
        {
            r.fingers[i] = nlerp(a.fingers[i], b.fingers[i], k);
        }
        return r;
    };
    static const Fingers relaxed = curled(8, 16, 22, 28, 32, 3);
    for (size_t h = 0; h < 2; h++)
    {
        const Grip *usual = h ? name(run > .55f || since > 2.5f ? "ready" : "trigger") : name("support");
        usual = usual ? usual : h ? name("trigger") : nullptr;
        ArmPose &arm = out.arm[h];
        if (!usual)
        {
            continue;
        }
        Placed p = hold(*usual);
        const std::vector<Hold> *holds = clip && !clip->hands[h].empty() ? &clip->hands[h] : nullptr;
        if (holds)
        {
            size_t i = 0;
            while (i + 1 < holds->size() && (*holds)[i].leave < t)
            {
                i++;
            }
            const Hold &to = (*holds)[i];
            p = hold(moves.grips.at(to.grip));
            if (t < to.arrive && i > 0)
            {
                const Hold &from = (*holds)[i - 1];
                const float raw = (t - from.leave) / std::max(1e-4f, to.arrive - from.leave), k = ease(raw);
                p = mixed(hold(moves.grips.at(from.grip)), p, k);
                // The fingers let go first and close last; the hand swings out.
                const float away = std::sin(kPi * std::clamp(raw, 0.f, 1.f));
                for (size_t j = 0; j < p.fingers.size(); j++)
                {
                    p.fingers[j] = nlerp(p.fingers[j], relaxed[j], away * .65f);
                }
                p.at += Vec3{h ? -.014f : .014f, -.010f, -.012f} * away;
            }
        }
        else if (h && usual->hand)
        {
            // The finger follows the trigger.
            for (size_t j = 3; j < 6; j++)
            {
                p.fingers[j] = nlerp(p.fingers[j], times(p.fingers[j], axisAngle({1, 0, 0}, 9)), squeeze);
            }
        }
        arm.shown = in.work < .9f;
        arm.wrist = p.at;
        arm.turn = p.turn;
        arm.fingers = p.fingers;
        // The elbow hangs from the shoulder, but a wrist only bends so much.
        const Vec3 shoulder{h ? -.250f : .290f, -.430f, h ? -.060f : .000f};
        const Vec3 pull = (p.at - shoulder).normalized();
        const Vec3 straight = p.turn.column(2);
        Vec3 along = (pull * .62f + straight * .38f).normalized();
        // Never above the wrist: it would cross in front of the eye.
        along.y = std::max(along.y, .34f);
        along = along.normalized();
        arm.elbow = p.at - along * .33f;
    }
    if (in.gear > .45f)
    {
        out.arm[0].shown = false; // busy with something else
    }
    return out;
}
} // namespace lb::gfx
