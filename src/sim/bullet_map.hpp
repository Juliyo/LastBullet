#pragma once
// Identical static collision geometry for the authoritative movement world
// and the separate client-only ragdoll simulation. Own the shapes at least
// as long as their Bullet collision objects.
#include "sim/map.hpp"
#include <btBulletCollisionCommon.h>
#include <memory>
#include <vector>

namespace lb::bullet
{
inline btVector3 vector(Vec3 v)
{
    return {v.x, v.y, v.z};
}
inline Vec3 vector(const btVector3 &v)
{
    return {v.x(), v.y(), v.z()};
}
inline btMatrix3x3 matrix(const Mat3 &m)
{
    return {m.m[0][0], m.m[0][1], m.m[0][2], m.m[1][0], m.m[1][1], m.m[1][2], m.m[2][0], m.m[2][1], m.m[2][2]};
}
inline Mat3 matrix(const btMatrix3x3 &m)
{
    return {{{m[0][0], m[0][1], m[0][2]}, {m[1][0], m[1][1], m[1][2]}, {m[2][0], m[2][1], m[2][2]}}};
}

class Scenery
{
    btCollisionWorld &world;
    std::vector<std::unique_ptr<btBoxShape>> shapes;
    std::vector<std::unique_ptr<btCollisionObject>> bodies;

  public:
    Scenery(btCollisionWorld &world, const MapData &map) : world(world)
    {
        for (const auto &p : map.props)
        {
            if (p.colliderHalf.x < .005f || p.colliderHalf.y < .005f || p.colliderHalf.z < .005f)
            {
                continue;
            }
            auto &shape = shapes.emplace_back(std::make_unique<btBoxShape>(vector(p.colliderHalf)));
            shape->setMargin(0.f);
            auto &body = bodies.emplace_back(std::make_unique<btCollisionObject>());
            body->setWorldTransform(btTransform(matrix(p.basis), vector(p.colliderCenter)));
            body->setCollisionShape(shape.get());
            world.addCollisionObject(body.get(), btBroadphaseProxy::StaticFilter,
                                     btBroadphaseProxy::AllFilter ^ btBroadphaseProxy::StaticFilter);
        }
        world.updateAabbs();
    }
    ~Scenery()
    {
        for (auto &body : bodies)
        {
            world.removeCollisionObject(body.get());
        }
    }
};
} // namespace lb::bullet
