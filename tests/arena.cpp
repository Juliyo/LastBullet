// Headless integration checks for Vértice, its navigation and Bullet bodies.
#include "game/session.hpp"
#include "sim/ragdoll.hpp"
#include <cstdio>
#include <stdexcept>
using namespace lb;

namespace
{
void check(bool ok, const char *message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}

void routes(const MapData &map, PhysicsWorld &physics)
{
    ai::NavGraph graph(map);
    check(map.nav.size() > 100 && map.spawns.size() == 8 && map.transits.size() == 10, "incomplete map");
    for (auto &s : map.spawns)
    {
        MotorState motor{s.position, {}};
        for (int i = 0; i < 12; i++)
        {
            physics.move(motor, {}, kTickDt);
        }
        check(motor.grounded && distance(motor.position, s.position) < .05f, "invalid spawn");
        auto costs = graph.costsFrom(graph.closestNode(physics, motor.position));
        for (float cost : costs)
        {
            check(cost < 1e6f, "unreachable node");
        }
    }
    for (const auto &spot : map.pickups)
    {
        auto hit = physics.raycast(spot.position + Vec3{0, 4, 0}, spot.position - Vec3{0, .5f, 0});
        check(hit.hit && std::abs(hit.point.y - spot.position.y) < .05f, "invalid pickup");
    }
    int errors = 0;
    // Approach the edge of each pad from eight directions. Even a player
    // holding movement during the launch must arrive safely on the new deck.
    for (const auto &t : map.transits)
    {
        auto path = graph.search(t.from, t.to);
        check(path.size() == 2, "missing directed edge");
        for (int i = 0; i < 9; i++)
        {
            Vec3 dir = forwardFrom(float(i) * kPi / 4);
            MotorState motor{t.entrance + Vec3{0, .02f, 0} + dir * (i == 8 ? 0.f : t.radius - .05f), {}};
            auto move = physics.move(motor, {}, kTickDt);
            check(move.transit >= 0 && &map.transits[size_t(move.transit)] == &t, "missed entrance");

            WorldState state;
            state.fighters[0].active = true;
            state.fighters[0].name = "Pilot";
            state.fighters[0].motor = motor;
            auto packet = net::encodeSnapshot(state);
            net::Reader r(packet);
            WorldState copy;
            check(net::Message(r.u8()) == net::Message::Snapshot && net::decodeSnapshot(r, 0, copy), "failed snapshot");
            auto &predicted = copy.fighters[0].motor;
            if (t.kind == TransitKind::Launch)
            {
                check(!motor.grounded && motor.launchTime > 0, "missing boost");
                for (int tick = 0; tick < 130 && !motor.grounded; tick++)
                {
                    MoveIntent input{i == 8 ? Vec3{} : dir, false};
                    physics.move(motor, input, kTickDt);
                    physics.move(predicted, input, kTickDt);
                    check(distance(motor.position, predicted.position) < .001f, "prediction drift");
                }
            }
            else
            {
                check(predicted.portalTime == motor.portalTime && motor.portalTime > 0, "portal cooldown lost");
                for (int tick = 0; tick < 60; tick++)
                {
                    check(physics.move(motor, {}, kTickDt).transit < 0, "portal loop");
                }
            }
            if (!motor.grounded || std::abs(motor.position.y - t.exit.y) > .07f ||
                distance(motor.position, t.exit) > 2.35f)
            {
                std::fprintf(stderr, "From (%g,%g,%g) side %d to (%g,%g,%g), expected (%g,%g,%g)\n", t.entrance.x,
                             t.entrance.y, t.entrance.z, i, motor.position.x, motor.position.y, motor.position.z,
                             t.exit.x, t.exit.y, t.exit.z);
                ++errors;
            }
        }
    }
    check(!errors, "failed landings");
}

void verticalMatch(const std::shared_ptr<const MapData> &map, GameMode mode)
{
    GameSettings settings;
    settings.bots = 7;
    settings.fragLimit = 8;
    settings.mode = mode;
    settings.difficulty = ai::Difficulty(2);
    HostSession session(map, settings, "", false);
    int boosts = 0, gates = 0, falls = 0, kills = 0;
    for (int t = 0; t < kTickRate * 240 && session.state().match.winner < 0; t++)
    {
        session.tick({});
        for (const auto &e : session.takeEvents())
        {
            boosts += e.type == EventType::Launch;
            gates += e.type == EventType::Portal;
            falls += e.type == EventType::Kill && e.a.y < -20;
            kills += e.type == EventType::Kill;
        }
    }
    std::printf("Vertice mode %d, boosts %d, portals %d, falls %d / %d, winner %d\n", int(mode), boosts, gates, falls,
                kills, session.state().match.winner);
    check(session.state().match.winner >= 0 && boosts > 0 && gates > 0 && falls * 4 < kills, "bot navigation failed");
}

void ragdoll()
{
    using namespace rig;
    MapData map;
    Prop ground;
    ground.colliderCenter = {0, -1, 0};
    ground.colliderHalf = {50, 1, 50};
    map.props.push_back(ground);
    RagdollWorld world(map);
    Pose source{};
    auto segment = [&](int id, float x, float y, float length, float joint) {
        source[id] = {{x, y + 3, 0}, {}, {x, joint + 3, 0}, length};
    };
    segment(Hips, 0, 1.9f, .46f, 1.9f);
    segment(Chest, 0, 2.65f, 1.1f, 2.11f);
    segment(Head, 0, 3.54f, .6f, 3.23f);
    for (int i = 0; i < 2; i++)
    {
        float a = i == 0 ? -.51f : .51f;
        segment(UpperL + i, a, 2.75f, .63f, 3.06f);
        segment(LowerL + i, a, 2.15f, .57f, 2.435f);
        segment(HandL + i, a, 1.73f, .27f, 1.865f);
        segment(ThighL + i, a * .4f, 1.32f, .82f, 1.73f);
        segment(ShinL + i, a * .4f, .55f, .72f, .91f);
        segment(BootL + i, a * .4f, .12f, .25f, .19f);
    }
    world.spawn(1, source, {6, -3, 1});
    check(world.active(1) && !world.active(0), "ragdoll slots");
    Pose pose{};
    for (int i = 0; i < 210; i++)
    {
        world.step(kTickDt);
        world.read(1, pose);
        for (auto &s : pose)
        {
            check(s.centre.y > -.1f && s.centre.y < 8.f && s.centre.length() < 30.f, "unstable ragdoll");
            check(std::abs(s.basis.column(1).length() - 1.f) < .001f, "invalid bone orientation");
        }
        check(distance(pose[Head].pivot, pose[Chest].centre) < .73f, "detached head");
        check(distance(pose[ShinR].pivot, pose[ThighR].centre) < .63f, "detached knee");
    }
    Vec3 at = pose[Chest].centre;
    check(at.y < 1.5f && at.x > 1.f, "ragdoll did not fall with momentum");
    world.impulse(at - Vec3{1, 1, 0}, 10.f);
    for (int i = 0; i < 12; i++)
    {
        world.step(kTickDt);
    }
    world.read(1, pose);
    check(distance(at, pose[Chest].centre) > .5f, "body ignored impulse");
    world.remove(1);
    check(!world.active(1), "ragdoll not removed");
}
} // namespace

int main()
{
    try
    {
        ragdoll();
        std::puts("Ragdoll OK");
        auto map = std::make_shared<const MapData>(MapData::loadArena(findAssets(), Arena::Vertice));
        PhysicsWorld physics(*map);
        routes(*map, physics);
        std::puts("Routes and prediction OK");
        verticalMatch(map, GameMode::Classic);
        verticalMatch(map, GameMode::Arsenal);
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
