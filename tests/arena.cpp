// Headless integration checks for Vértice, its navigation and Bullet bodies.
#include "game/session.hpp"
#include "sim/ragdoll.hpp"
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <thread>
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
            check(net::Message(r.u8()) == net::Message::Snapshot && net::decodeSnapshot(r, MapData{}, copy),
                  "failed snapshot");
            auto &predicted = copy.fighters[0].motor;
            if (t.kind == TransitKind::Launch)
            {
                check(!motor.grounded && motor.launchTime > 0 && predicted.canRedirect, "missing boost");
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

void redirects(const MapData &map, PhysicsWorld &physics)
{
    for (const auto &pad : map.transits)
    {
        if (pad.kind != TransitKind::Launch)
        {
            continue;
        }
        for (float progress : {0.f, .55f, .92f})
        {
            MotorState flight{pad.entrance, {}};
            check(physics.move(flight, {}, kTickDt).transit >= 0, "missed takeoff");
            for (int i = 0; i < int(progress * pad.flight * kTickRate); ++i)
            {
                physics.move(flight, {}, kTickDt);
            }
            check(flight.canRedirect && !flight.grounded, "lost redirect before landing");
            Vec3 along = flight.velocity.flat().normalized();
            for (Vec3 wish : {-along, along.cross({0, 1, 0}), Vec3{}})
            {
                MotorState pilot = flight;
                MoveResult redirect = physics.move(pilot, {wish, true}, kTickDt);
                check(redirect.redirected && redirect.airJumped && pilot.airJumpUsed && !pilot.canRedirect &&
                          pilot.launchTime == 0 && redirect.transit < 0,
                      "pad did not release its flight");
                check(pilot.velocity.y >=
                          std::max(flight.velocity.y, tuning::airJumpSpeed) - tuning::gravity * kTickDt - .01f,
                      "redirect cancelled upward momentum");
                Vec3 aim = wish.lengthSq() > .5f ? wish : along;
                check(pilot.velocity.flat().normalized().dot(aim) > .999f, "wrong redirect heading");
                check(!physics.move(pilot, {wish, true}, kTickDt).jumped, "triple jump");
            }
        }
    }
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

void portalTurns(const MapData &map, PhysicsWorld &physics)
{
    for (const auto &gate : map.transits)
    {
        if (gate.kind != TransitKind::Portal)
        {
            continue;
        }
        for (float angle : {-.4f, 0.f, .4f})
        {
            Fighter f;
            f.motor.position = gate.entrance;
            Command held;
            held.forward = 1;
            held.pitch = -.23f;
            held.yaw = wrapAngle(yawTowards(Vec3{0, 0, gate.entrance.z}) + angle);
            auto direction = forwardFrom(held.yaw);
            auto first = World::simulateMovement(physics, f, held);
            check(first.transit >= 0 && f.portalTurn, "missing half-turn");
            // First replay old input (packet latency) then fresh commands
            // sampled after the camera has turned. Both must keep going out.
            for (int tick = 0; tick < 18; ++tick)
            {
                check(forwardFrom(f.yaw).dot(direction) < -.9999f && f.pitch == held.pitch, "wrong exit heading");
                if (tick == 4)
                {
                    held.portalTurn = f.portalTurn;
                    held.yaw = f.yaw;
                }
                check(World::simulateMovement(physics, f, held).transit < 0, "duplicate crossing");
            }
            check((f.motor.position - gate.exit).dot(-direction) > 2.6f, "forward input walked back into portal");
        }
    }
}

// Exercise the actual ENet path. The traveller sees prediction, the other
// client sees interpolation. Neither should see two activations or a flight
// across the map between portal entry and exit.
void remoteRoutes(const std::shared_ptr<const MapData> &map)
{
    net::NetworkSystem network;
    GameSettings match{.bots = 0, .port = 39613, .lobby = true, .mode = GameMode::Arsenal};
    HostSession host(map, match, "Host", true);
    RemoteSession traveller({"127.0.0.1", 39613}, "Traveller");
    RemoteSession observer({"127.0.0.1", 39613}, "Observer");
    auto tick = [&](Command input = {}) {
        host.tick({});
        traveller.tick(input);
        observer.tick({});
        check(traveller.error().empty() && observer.error().empty(), "client disconnected");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    };
    for (int i = 0; i < 300 && (!traveller.ready() || !observer.ready()); ++i)
    {
        tick();
    }
    check(traveller.ready() && observer.ready() && host.players() == 3, "missing guest");
    check(traveller.localSlot() != observer.localSlot() && traveller.localSlot() >= 0 && observer.localSlot() >= 0,
          "invalid guest slots");
    for (auto *peer : {&traveller, &observer})
    {
        check(peer->state().match.phase == Phase::Lobby && peer->state().match.mode == GameMode::Arsenal &&
                  peer->map().arena == Arena::Vertice,
              "wrong lobby, rules or map");
    }
    host.start();
    for (int i = 0; i < kTickRate * 4 && observer.state().match.phase != Phase::Playing; ++i)
    {
        tick();
    }
    check(observer.state().match.phase == Phase::Playing, "countdown never finished");
    size_t slot = size_t(traveller.localSlot());
    auto &player = host.simulation().state().fighters[slot];
    for (const auto &gate : map->transits)
    {
        bool boost = gate.kind == TransitKind::Launch;
        bool expectedTurn = boost ? player.portalTurn : !player.portalTurn;
        player.motor = {gate.entrance + Vec3{0, .02f, 0}, {}};
        std::array<Session *, 3> sessions{&host, &traveller, &observer};
        int activations[3]{};
        bool sawMotion[3]{};
        bool landed = false;
        MotorState reference = player.motor;
        for (int i = 0; i < (boost ? 136 : 48); ++i)
        {
            tick();
            host.physics().move(reference, {}, kTickDt);
            if (player.motor.grounded && !landed)
            {
                landed = true;
                // The pilot still carries horizontal speed on first contact.
                // Measure accuracy here, before ground friction brings it to rest.
                auto delta = player.motor.position - gate.exit;
                check(std::abs(delta.y) < .05f && delta.flat().length() < .5f, "missed landing target");
            }
            for (size_t n = 0; n < sessions.size(); ++n)
            {
                auto &session = *sessions[n];
                for (auto &event : session.takeEvents())
                {
                    if (event.actor != int(slot) ||
                        (event.type != EventType::Portal && event.type != EventType::Launch))
                    {
                        continue;
                    }
                    check(event.type == (boost ? EventType::Launch : EventType::Portal) &&
                              distance(event.a, gate.entrance) < .01f && distance(event.b, gate.exit) < .01f,
                          "bad transit event");
                    ++activations[n];
                }
                const auto &motor = session.state().fighters[slot].motor;
                if (boost)
                {
                    sawMotion[n] |= motor.launchTime > 0 && !motor.grounded && motor.position.y > gate.entrance.y + 3;
                }
                else if (motor.portalTime > 0)
                {
                    check(distance(motor.position, gate.exit) < .35f, "interpolation dragged a pilot through a portal");
                    sawMotion[n] = true;
                }
            }
        }
        check(landed && distance(player.motor.position, reference.position) < .01f,
              "network and offline motion differ");
        for (size_t n = 0; n < sessions.size(); ++n)
        {
            check(activations[n] == 1 && sawMotion[n], "missing or repeated network transit");
            const auto &pilot = sessions[n]->state().fighters[slot];
            check(pilot.portalTurn == expectedTurn &&
                      std::abs(std::cos(pilot.yaw) - (expectedTurn ? -1.f : 1.f)) < .001f,
                  "inconsistent portal yaw");
            const auto &end = pilot.motor;
            check(end.grounded && !end.canRedirect && distance(end.position, player.motor.position) < .05f,
                  "clients disagree at landing");
        }
    }

    auto &pad = *std::find_if(map->transits.begin(), map->transits.end(),
                              [](const Transit &t) { return t.kind == TransitKind::Launch; });
    player.motor = {pad.entrance, {}};
    Vec3 reverse = (pad.entrance - pad.exit).flat().normalized();
    std::array<Session *, 3> sessions{&host, &traveller, &observer};
    int bursts[3]{};
    bool turned[3]{};
    for (int i = 0; i < 53; ++i)
    {
        Command input;
        input.portalTurn = player.portalTurn;
        input.yaw = yawTowards(reverse);
        input.forward = 1;
        input.jump = i == 25 || i == 27;
        tick(input);
        for (size_t n = 0; n < sessions.size(); ++n)
        {
            for (auto &event : sessions[n]->takeEvents())
            {
                if (event.actor == int(slot) && event.type == EventType::Jump && event.detail == 2)
                {
                    check(event.b.dot(reverse) > .999f, "redirect event direction");
                    ++bursts[n];
                }
            }
            const auto &m = sessions[n]->state().fighters[slot].motor;
            turned[n] |= m.airJumpUsed && !m.canRedirect && m.velocity.dot(reverse) > 10;
        }
    }
    for (size_t n = 0; n < sessions.size(); ++n)
    {
        check(turned[n] && bursts[n] == 1, "network redirect was lost or replayed");
    }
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
        redirects(*map, physics);
        std::puts("Routes, prediction and directional launch jumps OK");
        portalTurns(*map, physics);
        remoteRoutes(map);
        std::puts("Host, remote traveller and observer agree on all ten transits");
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
