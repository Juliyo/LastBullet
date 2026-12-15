#include "client/pilot.hpp"

namespace lb::gfx
{
namespace
{
Mat3 columns(Vec3 x, Vec3 y, Vec3 z)
{
    return {{{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}}};
}

// Preserve the roll measured on the animated mesh, even in a jump.
// Orthonormalise after interpolation to keep all Bullet bases rigid.
Vec3 perpendicular(Vec3 x)
{
    return (std::abs(x.y) < .8f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}).cross(x).normalized();
}
Mat3 alongY(Vec3 up, Vec3 across)
{
    Vec3 y = up.normalized(), z = across.cross(y).normalized();
    if (z.lengthSq() < .5f)
    {
        z = perpendicular(y);
    }
    return columns(y.cross(z), y, z);
}
Mat3 alongZ(Vec3 back, Vec3 up)
{
    Vec3 z = back.normalized(), x = up.cross(z).normalized();
    if (x.lengthSq() < .5f)
    {
        x = perpendicular(z);
    }
    return columns(x, z.cross(x), z);
}

// Fixed hand poses relative to three rigid corners on the carried prop.
// The same corners follow the animation through the idle, run and jump
// clips. The free limbs in the old bakes can drift by up to 10 cm.
struct GlovePose
{
    Vec3 centre, back, up;
};
struct Contact
{
    int triangles;
    int a, b, c;
    GlovePose glove[2];
};
constexpr Contact contacts[] = {{2312,
                                 3342,
                                 3600,
                                 1141,
                                 {{{-3.105f, -5.786f, -13.283f}, {-.740f, -.672f, -.018f}, {-.207f, .203f, .957f}},
                                  {{9.208f, -21.490f, -10.813f}, {.635f, -.756f, .155f}, {-.228f, .009f, .974f}}}},
                                {3564,
                                 419,
                                 2094,
                                 3197,
                                 {{{-9.408f, 20.969f, -14.844f}, {-.845f, -.534f, -.019f}, {.504f, -.809f, .302f}},
                                  {{-2.643f, -5.322f, -22.199f}, {.126f, -.697f, -.706f}, {.301f, -.651f, .697f}}}}};

// Two-link inverse kinematics. Keep the lengths and the bend direction of
// the authored pose, allowing the wrist to follow the palm without popping.
Vec3 fitElbow(Vec3 shoulder, Vec3 elbow, Vec3 oldWrist, Vec3 wrist)
{
    Vec3 axis = wrist - shoulder;
    float d = axis.length();
    if (d < .001f)
    {
        return elbow;
    }
    Vec3 direction = axis / d;
    Vec3 upper = elbow - shoulder;
    Vec3 bend = upper - direction * direction.dot(upper);
    if (bend.lengthSq() < .001f)
    {
        return elbow;
    }
    float along = (upper.lengthSq() - (oldWrist - elbow).lengthSq() + d * d) / (2 * d);
    float height = std::sqrt(std::max(0.f, upper.lengthSq() - along * along));
    return shoulder + direction * along + bend.normalized() * height;
}

struct Corners
{
    const Mesh *mesh = nullptr;
    Vec3 operator()(int i) const
    {
        const float *v = mesh->vertices + 3 * mesh->indices[i];
        return {v[0], v[1], v[2]};
    }
    Vec3 mean(std::initializer_list<int> ids) const
    {
        Vec3 p;
        for (int i : ids)
        {
            p += (*this)(i);
        }
        return p / float(ids.size());
    }
    rig::Segment frame(int left, int right, int top, float length) const
    {
        Vec3 centre = mean({left, right});
        Vec3 x = ((*this)(right) - (*this)(left)).normalized();
        Vec3 z = x.cross((*this)(top)-centre).normalized();
        return {centre, columns(x, z.cross(x), z), {}, length};
    }
};
} // namespace

bool samplePilot(const VertexAnimation &clip, const VertexAnimation::Instance &pose, Vec3 feet, const Mat3 &facing,
                 rig::Pose &out)
{
    using namespace rig;
    Corners body, legs, head;
    const Contact *contact = nullptr;
    rig::Segment carrier{};
    for (size_t i = 0; i < pose.meshes.size(); ++i)
    {
        const Mesh &m = pose.meshes[i];
        if (!m.indices || !m.vertices)
        {
            continue;
        }
        using Part = VertexAnimation::Part;
        if (clip.part(i) == Part::Other)
        {
            for (const auto &candidate : contacts)
            {
                if (m.triangleCount == candidate.triangles)
                {
                    carrier = Corners{&m}.frame(candidate.a, candidate.b, candidate.c, 1);
                    if (carrier.basis.column(2).lengthSq() > .5f)
                    {
                        contact = &candidate;
                    }
                }
            }
        }
        if (clip.part(i) == Part::Helmet && m.triangleCount == 1930)
        {
            head.mesh = &m;
        }
        if (clip.part(i) == Part::Chest && m.triangleCount == 2512)
        {
            body.mesh = &m;
        }
        if (clip.part(i) == Part::Legs && m.triangleCount == 1204)
        {
            legs.mesh = &m;
        }
    }
    if (!body.mesh || !legs.mesh || !head.mesh)
    {
        return false;
    }

    auto &hips = out[Hips], &chest = out[Chest], &helmet = out[Head];
    hips = body.frame(6853, 6487, 6644, 22);
    hips.centre += hips.basis * Vec3{0, 0, -9.6f};
    hips.pivot = hips.centre;
    chest = body.frame(5930, 6589, 6697, 39);
    chest.centre += chest.basis * Vec3{0, 0, -9.6f};
    chest.pivot = lerp(hips.centre, chest.centre, .34f);
    helmet = head.frame(772, 3723, 1076, 24);
    helmet.pivot = helmet.centre - helmet.basis.column(1) * 12.3f;

    auto span = [&](Bone bone, Vec3 a, Vec3 b, Vec3 across) {
        out[bone] = {(a + b) * .5f, alongY(a - b, across), a, (a - b).length()};
    };
    for (int side = 0; side < 2; ++side)
    {
        bool left = side == 0;
        // The elbow and wrist rings are asymmetric in the original art.
        // Averaging opposite edges gives stable hinge centres in every clip.
        auto cap = left ? body.frame(5998, 5957, 6065, 0) : body.frame(5, 24, 2800, 0);
        Vec3 shoulder = cap.centre + cap.basis.column(1) * 3.1f;
        Vec3 elbow = left ? body.mean({3454, 3459, 3514, 3472, 3494}) : body.mean({260, 311, 305, 389, 380});
        Vec3 wrist = left ? body.mean({3800, 3794, 3789, 3814}) : body.mean({605, 596, 593, 626});
        Vec3 lateral = left ? body(3615) - body(3602) : body(467) - body(449);

        Vec3 grip = left ? body.mean({4149, 4832, 5378, 4109}) : body.mean({2068, 742, 1895, 2197});
        Vec3 palmNormal = left ? body(5476) - body(5378) : body(742) - body(1895);
        Mat3 palm = alongZ(wrist - grip, palmNormal);
        if (contact)
        {
            const GlovePose &pose = contact->glove[side];
            palm = carrier.basis * alongZ(pose.back, pose.up);
            Vec3 to = carrier.centre + carrier.basis * pose.centre + palm.column(2) * 8.2f;
            elbow = fitElbow(shoulder, elbow, wrist, to);
            wrist = to;
        }
        span(left ? UpperL : UpperR, shoulder, elbow, cap.basis.column(0) * (left ? -1.f : 1.f));
        span(left ? LowerL : LowerR, elbow, wrist, lateral);
        out[left ? HandL : HandR] = {wrist - palm.column(2) * 8.2f, palm, wrist, 16.4f};

        // Orient the feet from sole and toe markers rather than thigh yaw.
        // This preserves the toe roll on take-off and the authored stance.
        Vec3 hip = hips.centre + hips.basis * Vec3{left ? -8.1f : 8.1f, -8.25f, 0};
        auto pad = left ? legs.frame(2905, 2926, 2989, 0) : legs.frame(1141, 1114, 1198, 0);
        Vec3 knee = pad.centre;
        Vec3 ankle = left ? legs.mean({2138, 2088}) : legs.mean({234, 680});
        Vec3 toes = left ? legs.mean({1868, 1916, 1974}) : legs.mean({164, 128, 200});
        Vec3 heel = left ? legs(2243) : legs(410);
        span(left ? ThighL : ThighR, hip, knee, pad.basis.column(0));
        span(left ? ShinL : ShinR, knee, ankle, pad.basis.column(0));
        Vec3 forward = (toes - heel).normalized();
        Mat3 foot = alongZ(-forward, ankle - heel);
        out[left ? BootL : BootR] = {ankle + foot * Vec3{0, -4.24f, -5.1f}, foot, ankle, 22.4f};
    }

    for (auto &bone : out)
    {
        if (bone.length < .5f || bone.basis.column(2).lengthSq() < .5f)
        {
            return false;
        }
        bone.centre = feet + facing * (bone.centre * scale);
        bone.pivot = feet + facing * (bone.pivot * scale);
        bone.basis = facing * bone.basis;
        bone.length *= scale;
    }
    return true;
}

std::vector<rig::Pose> bakePoses(const VertexAnimation &clip, VertexAnimation::Instance &inst)
{
    std::vector<rig::Pose> frames(size_t(clip.frames()));
    for (int i = 0; i < clip.frames(); ++i)
    {
        clip.pose(inst, i, i, 0);
        if (!samplePilot(clip, inst, {}, {}, frames[size_t(i)]))
        {
            frames.clear();
            break;
        }
    }
    clip.pose(inst, 0, 0, 0);
    return frames;
}
} // namespace lb::gfx
