#pragma once
// Identical static collision geometry for the authoritative movement world
// and the separate client-only ragdoll simulation. Own the shapes at least
// as long as their Bullet collision objects.
#include "sim/map.hpp"
#include <btBulletCollisionCommon.h>
#include <BulletCollision/CollisionShapes/btHeightfieldTerrainShape.h>
#include <algorithm>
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
    const MapData &map;
    std::vector<std::pair<btCollisionObject *, float>> loose; // and how far each one has fallen
    std::vector<std::unique_ptr<btCollisionShape>> shapes;
    std::vector<std::unique_ptr<btCollisionObject>> bodies;
    std::vector<btCollisionObject *> panels;
    std::vector<bool> standing;

    void insert(btCollisionObject *body)
    {
        world.addCollisionObject(body, btBroadphaseProxy::StaticFilter,
                                 btBroadphaseProxy::AllFilter ^ btBroadphaseProxy::StaticFilter);
    }

  public:
    Scenery(btCollisionWorld &world, const MapData &map) : world(world), map(map)
    {
        // The map outlives both Bullet worlds. No copy of the heightfield,
        // and no second approximation of the slopes for the ragdolls.
        if (const auto &ground = map.terrain)
        {
            const auto [low, high] = std::minmax_element(ground.heights.begin(), ground.heights.end());
            auto &shape = shapes.emplace_back(std::make_unique<btHeightfieldTerrainShape>(
                ground.columns, ground.rows, ground.heights.data(), *low, *high, 1, false));
            shape->setLocalScaling(btVector3(ground.step, 1, ground.step));
            shape->setMargin(0.f);
            auto &body = bodies.emplace_back(std::make_unique<btCollisionObject>());
            body->setWorldTransform(btTransform(btQuaternion::getIdentity(), btVector3(0, (*low + *high) * .5f, 0)));
            body->setCollisionShape(shape.get());
            body->setUserIndex(-1);
            insert(body.get());
        }
        loose.resize(map.loose.size());
        panels.resize(map.panels.size());
        standing.assign(map.panels.size(), true);
        for (size_t i = 0; i < map.props.size(); i++)
        {
            const auto &p = map.props[i];
            if (p.colliderHalf.x < .005f || p.colliderHalf.y < .005f || p.colliderHalf.z < .005f)
            {
                continue;
            }
            auto &shape = shapes.emplace_back(std::make_unique<btBoxShape>(vector(p.colliderHalf)));
            shape->setMargin(0.f);
            auto &body = bodies.emplace_back(std::make_unique<btCollisionObject>());
            body->setWorldTransform(btTransform(matrix(p.basis), vector(p.colliderCenter)));
            body->setCollisionShape(shape.get());
            int panel = map.panelOf(i);
            body->setUserIndex(panel);
            if (panel >= 0)
            {
                panels[size_t(panel)] = body.get();
            }
            for (size_t k = 0; k < map.loose.size(); k++)
            {
                if (map.loose[k].prop == int(i))
                {
                    loose[k] = {body.get(), 0.f};
                }
            }
            insert(body.get());
        }
        // The solid props of the streets: the convex pieces fitted to the mesh,
        // scaled, turned and placed as the client draws the model.
        for (const auto &d : map.dressing)
        {
            const auto found = map.shapes.find(d.model);
            if (!d.solid || found == map.shapes.end())
            {
                continue;
            }
            auto compound = std::make_unique<btCompoundShape>(true, int(found->second.size()));
            for (const auto &piece : found->second)
            {
                auto hull = std::make_unique<btConvexHullShape>();
                for (Vec3 p : piece.points)
                {
                    hull->addPoint(btVector3(p.x * d.scale.x, p.y * d.scale.y, p.z * d.scale.z), false);
                }
                hull->recalcLocalAabb();
                hull->setMargin(0.f);
                compound->addChildShape(btTransform::getIdentity(), hull.get());
                shapes.push_back(std::move(hull));
            }
            auto &body = bodies.emplace_back(std::make_unique<btCollisionObject>());
            body->setWorldTransform(btTransform(matrix(Mat3::fromEulerYXZ({0, d.yaw, 0})), vector(d.position)));
            body->setCollisionShape(compound.get());
            body->setUserIndex(-1);
            shapes.push_back(std::move(compound));
            insert(body.get());
        }
        world.updateAabbs();
    }
    // Removes the walls that have been broken, or puts them back.
    void sync(const std::vector<uint8_t> &integrity, const std::vector<float> &sunk)
    {
        for (size_t i = 0; i < panels.size() && i < integrity.size(); i++)
        {
            bool up = integrity[i] > 0;
            if (up == standing[i] || !panels[i])
            {
                continue;
            }
            standing[i] = up;
            if (up)
            {
                insert(panels[i]);
                world.updateSingleAabb(panels[i]);
            }
            else
            {
                world.removeCollisionObject(panels[i]);
            }
        }
        for (size_t k = 0; k < loose.size(); k++)
        {
            auto &[body, fallen] = loose[k];
            float now = map.drop(int(k), integrity, sunk);
            if (body && std::abs(now - fallen) > .01f)
            {
                btTransform t = body->getWorldTransform();
                t.setOrigin(t.getOrigin() + btVector3(0, fallen - now, 0));
                body->setWorldTransform(t);
                fallen = now;
                world.updateSingleAabb(body);
            }
        }
    }
    ~Scenery()
    {
        for (auto &body : bodies)
        {
            if (int i = body->getUserIndex(); i < 0 || standing[size_t(i)])
            {
                world.removeCollisionObject(body.get());
            }
        }
    }
};
} // namespace lb::bullet
