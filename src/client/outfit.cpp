#include "client/outfit.hpp"
#include <algorithm>
#include <cmath>

namespace lb::gfx
{
namespace
{
Mat3 columns(Vec3 a, Vec3 b, Vec3 c)
{
    return {{{a.x,b.x,c.x},{a.y,b.y,c.y},{a.z,b.z,c.z}}};
}
Mat3 stretch(Mat3 rotation, Vec3 size)
{
    return columns(rotation.column(0)*size.x,rotation.column(1)*size.y,rotation.column(2)*size.z);
}

SkinTransform fit(Vec3 bind, Vec3 pivot, Mat3 basis)
{
    return {pivot - basis * bind, basis};
}

// Transport the sleeve/leg from the A pose, retaining roll from the torso
// or knee. Stretch only along the limb so both ends meet their joints.
SkinTransform limb(Vec3 a, Vec3 b, Vec3 start, Vec3 end, Mat3 parent, float breadth)
{
    Vec3 src = (b-a).normalized(), dst = (end-start).normalized();
    Vec3 from = parent * src;
    Vec3 v = from.cross(dst);
    float d = from.dot(dst);
    Vec3 fallback = from.cross(parent.column(2)).normalized();
    if (fallback.lengthSq() < .5f) fallback = from.cross(parent.column(0)).normalized();
    auto turn = [&](Vec3 p) {
        Vec3 q = parent * (p - src * src.dot(p));
        Vec3 r = d < -.999f ? fallback * (2 * q.dot(fallback)) - q
                               : q + v.cross(q) + v.cross(v.cross(q))/(1+d);
        return r * breadth + (end-start) * (src.dot(p) / (b-a).length());
    };
    return fit(a, start, columns(turn({1,0,0}), turn({0,1,0}), turn({0,0,1})));
}

// The pole comes from the live animation. Projecting it on the new
// shoulder-wrist axis keeps the elbow on the same side during a reload.
Vec3 hinge(Vec3 root, Vec3 wrist, Vec3 pole, Vec3 backup, float size)
{
    Vec3 axis = wrist-root;
    float length = axis.length();
    if (length < .005f) return root + backup.normalized() * (.28f * size);
    axis = axis / length;
    Vec3 bend = pole - axis * pole.dot(axis);
    if(bend.lengthSq() < .001f) bend = backup - axis * backup.dot(axis);
    float along = .5f * length + .0047f * size * size / length;
    float height = std::sqrt(std::max(.0009f,.082f * size * size - along * along));
    return root + axis*along + bend.normalized() * height;
}
} // namespace

OutfitPose dress(const rig::Pose &pose, Build build, Mat3 carry, const WeaponFit *gun, float reload)
{
    using namespace rig;
    OutfitPose result;
    auto &j = result.joint;
    // The clothes were authored on a 1.85 m reference, with variants at
    // 85 and 115 percent. Preserve class silhouettes within a common hull.
    float bulk = build == Build::Light ? 1.88f : build == Build::Heavy ? 2.56f : 2.17f;
    float height = 2.13f + (bulk - 2.17f) * .17f;
    float headSize = 2.15f + (bulk - 2.17f) * .49f;
    float hands = 2.15f + (bulk - 2.17f) * .48f;
    const auto &h = pose[Hips], &c = pose[Chest], &head = pose[Head];
    Vec3 pelvis = (pose[ThighL].pivot + pose[ThighR].pivot) * .5f;
    Vec3 shoulders = (pose[UpperL].pivot + pose[UpperR].pivot) * .5f + c.basis * Vec3{0,.052f,-.015f};
    j[Hips] = fit({0,.975f,.0325f},pelvis,stretch(h.basis,{bulk,height,bulk}));
    j[Chest] = fit({0,1.4964f,.0765f},shoulders,stretch(c.basis,{bulk,height,bulk}));
    j[Head] = fit({0,1.721f,.0355f},head.centre + head.basis * Vec3{0,-.166f,-.048f},
                  stretch(head.basis,{headSize,headSize,headSize}));

    Mat3 aim = carry * Mat3::rotationY(kPi);
    Vec3 trigger = pose[HandR].centre + aim * Vec3{-.008f,.137f,-.11f};
    Vec3 support = pose[HandL].centre + aim * Vec3{0,.07f,.04f};
    float rake = .20f;
    if(gun)
    {
        const float weaponSize = 2.23f * gun->scale;
        result.weapon = fit(gun->grip,trigger,stretch(aim,{weaponSize,weaponSize,weaponSize}));
        Vec3 rest = gun->support.lengthSq() > .0001f ? gun->support : gun->grip + Vec3{.026f,-.043f,.044f};
        Vec3 point = lerp(rest,gun->feed,reload);
        point.y -= .10f * reload;
        support = result.weapon.point(point);
        rake = radians(gun->rake);
    }
    j[HandL] = {support,stretch(aim * Mat3::rotationX(.09f-.24f*reload) * Mat3::rotationZ(reload*.85f),
                              {hands,hands,hands})};
    j[HandR] = {trigger,stretch(aim * Mat3::rotationX(rake),{hands,hands,hands})};
    for(int side=0;side<2;++side)
    {
        float s = side ? 1.f : -1.f;
        Vec3 shoulder{.1699f*s,1.4964f,.0765f}, elbow{.3664f*s,1.2936f,.1001f},
             palm{.5702f*s,1.1355f,.0331f};
        Vec3 a = j[Chest].point(shoulder);
        Vec3 b = j[HandL+side].point(wrist(side?HandPose::Trigger:HandPose::Support));
        // The clips hold the upper arm out to the side, which would bend the
        // elbow sideways like a wing. The trigger elbow hangs down by the ribs;
        // the support elbow goes out and forward, so the forearm passes in
        // front of the chest rather than through it.
        Vec3 pole = c.basis*(side ? Vec3{s*.45f,-1,.25f} : Vec3{s*.8f,-.7f,-.5f});
        // The clips were made for longer arms than these clothes: rather than
        // pull the weapon into the chest, let a far hand lengthen the arm a
        // little so the elbow still bends.
        const float reach = .5558f*height, need = (b-a).length()/(.86f*reach);
        Vec3 joint = hinge(a,b,pole,pole,height*std::clamp(need,1.f,1.3f));
        j[UpperL+side] = limb(shoulder,elbow,a,joint,c.basis,bulk);
        j[LowerL+side] = limb(elbow,palm,joint,b,c.basis,bulk);

        Vec3 hip{.1308f*s,.975f,.0325f},knee{.1315f*s,.5232f,.0408f},ankle{.1328f*s,.0834f,.1021f};
        const auto &thigh=pose[ThighL+side], &shin=pose[ShinL+side], &boot=pose[BootL+side];
        // A wide, staggered stance in idle eases out during the authored
        // stride and in flight so planted feet keep their ground contacts.
        Vec3 feet = pose[BootL].pivot-pose[BootR].pivot;
        float idle = std::clamp(1.0f-1.6f*std::abs(feet.dot(h.basis.column(2)))-2.5f*std::abs(feet.y),0.f,1.f);
        Vec3 shoe = boot.pivot + h.basis*Vec3{s*(bulk-1.5f)*.124f,0,s*.164f}*idle;
        shoe.y = boot.pivot.y;
        Vec3 mid=shin.pivot + h.basis * Vec3{s*(bulk-1.6f)*.095f,0,(s*.078f-.057f)*idle};
        j[ThighL+side] = limb(hip,knee,j[Hips].point(hip),mid,thigh.basis,bulk);
        j[ShinL+side] = limb(knee,ankle,mid,shoe,shin.basis,bulk);
        j[BootL+side] = fit(ankle,shoe,stretch(boot.basis,{hands,2.44f,hands}));
    }
    return result;
}
} // namespace lb::gfx
