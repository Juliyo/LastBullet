// The viewer: one pilot on the map being played, seen through its eyes or
// from an orbiting camera, going through every action with every weapon. The
// match never steps here; each action drives the pilot's state just as the
// simulation would leave it, so what is seen is what a match draws.
// With --character-shots it writes a contact sheet of each action instead.
#include "client/app.hpp"
#include <cmath>
#include <cstdio>
#include <raylib.h>
#include <rlgl.h>
#include <string_view>

namespace lb::client
{
namespace
{
constexpr float kMetre = 3.8f / 1.8f; // world units: the pilots stand 3.8 tall

Vector3 rv(Vec3 v)
{
    return {v.x, v.y, v.z};
}

// What an action works with: the pilot, and what it asks of the viewer.
struct Stage
{
    Fighter &f;
    Vec3 ahead;
    float dt = 0;
    bool shoot = false, inspect = false, won = false;
    float turn = 0; // of the pilot, from the way the stage faces

    // Speeds follow the wish as the motor's do on the ground.
    void go(float forward, float right, float speed)
    {
        const Vec3 way = ahead * forward + ahead.cross({0, 1, 0}) * right;
        const Vec3 wish = way.lengthSq() > .01f ? way.normalized() * speed : Vec3{};
        const Vec3 now = f.motor.velocity.flat();
        const Vec3 next = now + (wish - now) * (1 - std::exp(-tuning::groundResponse * dt));
        f.motor.velocity = {next.x, f.motor.velocity.y, next.z};
    }
    bool at(float t, float moment) const
    {
        return t >= moment && t - dt < moment;
    }
};

constexpr float kRun = tuning::runSpeed, kWalk = tuning::runSpeed * .3f;

struct Act
{
    const char *key, *label;
    float seconds;
    bool eyes, body; // which of the two views it says something in
    void (*play)(Stage &, float t);
};

void toward(Stage &s, float t, float forward, float right, float speed)
{
    // Off from a standstill, a steady stretch and a stop.
    const bool on = t > .25f && t < 1.75f;
    s.go(on ? forward : 0, on ? right : 0, speed);
}

const Act kActs[] = {
    {"idle", "En reposo", 2, true, true, [](Stage &, float) {}},
    {"walk", "Andar", 2.2f, true, true, [](Stage &s, float t) { toward(s, t, 1, 0, kWalk); }},
    {"run", "Correr", 2.2f, true, true, [](Stage &s, float t) { toward(s, t, 1, 0, kRun); }},
    {"run-back", "Correr hacia atrás", 2.2f, false, true, [](Stage &s, float t) { toward(s, t, -1, 0, kRun); }},
    {"run-left", "Correr a la izquierda", 2.2f, true, true, [](Stage &s, float t) { toward(s, t, 0, -1, kRun); }},
    {"run-right", "Correr a la derecha", 2.2f, false, true, [](Stage &s, float t) { toward(s, t, 0, 1, kRun); }},
    {"run-diagonal", "Correr en diagonal", 2.2f, false, true, [](Stage &s, float t) { toward(s, t, 1, 1, kRun); }},
    {"back-diagonal", "Atrás en diagonal", 2.2f, false, true, [](Stage &s, float t) { toward(s, t, -1, -1, kRun); }},
    {"sprint", "Esprintar", 2.2f, true, true,
     [](Stage &s, float t) {
         toward(s, t, 1, 0, kRun * tuning::sprintScale);
         s.f.motor.sprinting = t > .25f && t < 1.75f;
     }},
    {"reverse", "Cambio de sentido", 2.2f, false, true,
     [](Stage &s, float t) { s.go(t < 1.1f ? 1.f : -1.f, 0, kRun); }},
    {"turn", "Girar en el sitio", 2.4f, true, true,
     [](Stage &s, float t) { s.turn = kPi * (.5f - .5f * std::cos(std::min(t / 2.f, 1.f) * 2 * kPi)); }},
    {"look", "Mirar arriba y abajo", 2.4f, true, true,
     [](Stage &s, float t) { s.f.pitch = .95f * std::sin(t / 2.4f * 2 * kPi); }},
    {"jump", "Saltar y aterrizar", 1.6f, true, true,
     [](Stage &s, float t) {
         auto &m = s.f.motor;
         if (s.at(t, .3f))
         {
             m.velocity.y = tuning::jumpSpeed;
             m.grounded = false;
         }
         s.go(1, 0, kWalk);
     }},
    {"air-jump", "Doble salto", 2, false, true,
     [](Stage &s, float t) {
         auto &m = s.f.motor;
         if (s.at(t, .3f) || s.at(t, .75f))
         {
             m.airJumpUsed = !m.grounded;
             m.velocity.y = m.grounded ? tuning::jumpSpeed : tuning::airJumpSpeed;
             m.grounded = false;
         }
     }},
    {"aim", "Apuntar y soltar", 1.6f, true, true, [](Stage &s, float t) { s.f.aiming = t > .3f && t < 1.1f; }},
    {"fire", "Disparar", 1.8f, true, true, [](Stage &s, float t) { s.shoot = t > .25f && t < 1.3f; }},
    {"aim-fire", "Disparar apuntando", 1.8f, true, true,
     [](Stage &s, float t) {
         s.f.aiming = t < 1.6f;
         s.shoot = t > .4f && t < 1.3f;
     }},
    {"reload", "Recarga táctica", 3, true, true,
     [](Stage &s, float t) {
         auto &a = s.f.arsenal;
         if (s.at(t, .2f))
         {
             a.clip[size_t(a.current)] = int16_t(spec(a.current).magazine / 2);
             a.startReload();
         }
     }},
    {"reload-empty", "Recarga en vacío", 3, true, true,
     [](Stage &s, float t) {
         auto &a = s.f.arsenal;
         if (s.at(t, .2f))
         {
             a.clip[size_t(a.current)] = 0;
             a.startReload();
         }
     }},
    {"swap", "Guardar y sacar", 1.4f, true, true,
     [](Stage &s, float t) {
         if (s.at(t, .3f))
         {
             s.f.arsenal.switching = .25f;
         }
     }},
    {"inspect", "Inspeccionar", 4.6f, true, false, [](Stage &s, float t) { s.inspect = s.at(t, .5f); }},
    {"grenade", "Granada", 1.6f, true, true,
     [](Stage &s, float t) { s.f.gear = t > .3f && t < 1.2f ? Gear::Grenade : Gear::Weapon; }},
    {"gadget", "Dispositivo", 1.6f, true, true,
     [](Stage &s, float t) { s.f.gear = t > .3f && t < 1.2f ? Gear::Gadget : Gear::Weapon; }},
    {"haul", "Telequinesis", 2.2f, true, true,
     [](Stage &s, float t) { s.f.holding = t > .3f && t < 1.7f ? Fighter::kBarrel : -1; }},
    {"revive", "Reanimar", 1.8f, true, true,
     [](Stage &s, float t) {
         s.f.task = t > .2f && t < 1.4f ? Task::Revive : Task::None;
         s.f.taskTicks = uint16_t(std::max(0.f, t - .2f) * kTickRate);
     }},
    {"celebrate", "Celebrar", 4, false, true, [](Stage &s, float t) { s.won = t > .3f; }},
};
constexpr int kActCount = int(std::size(kActs));

struct Hold
{
    Build build;
    bool secondary;
    int weapon = -1; // out of the classic modes, that no class carries
    bool beam = false;
};
constexpr Hold kHolds[] = {{Build::Light, false},  {Build::Light, true},  {Build::Medium, false},
                           {Build::Medium, true}, {Build::Heavy, false}, {Build::Heavy, true},
                           {Build::Medium, true, int(Weapon::Pistol)}, {Build::Medium, false, int(Weapon::Assault)},
                           {Build::Medium, false, -1, true}};

// A straight, level stretch that starts in the sun or in the shade: an open
// one to move about in, or the longest there is, to look from afar.
struct Place
{
    Vec3 at, ahead{0, 0, -1};
    float clear = 0;
};
Place find(const MapData &map, const PhysicsWorld &physics, bool lit, bool far)
{
    const Vec3 sun = gfx::Renderer::sunDirection(map);
    Place best;
    for (const auto &node : map.nav)
    {
        const auto floor = physics.raycast(node.position + Vec3{0, 1.5f, 0}, node.position - Vec3{0, 2, 0});
        if (!floor.hit || floor.normal.y < .99f)
        {
            continue;
        }
        const Vec3 at = floor.point;
        if (physics.raycast(at + Vec3{0, 2, 0}, at + Vec3{0, 2, 0} + sun * 400.f).hit == lit)
        {
            continue;
        }
        for (int k = 0; k < 16; k++)
        {
            const Vec3 ahead = forwardFrom(float(k) * kPi / 8);
            float clear = 0;
            const Vec3 side = ahead.cross({0, 1, 0});
            for (float d = 2; d <= 66; d += 2)
            {
                const Vec3 p = at + ahead * d;
                auto walled = [&](float off) {
                    const Vec3 eye = Vec3{0, 2, 0} + side * off;
                    return physics.raycast(at + ahead * (d - 2) + eye, p + eye).hit;
                };
                const auto below = physics.raycast(p + Vec3{0, 3, 0}, p - Vec3{0, 1, 0});
                if (!below.hit || std::abs(below.point.y - at.y) > .12f ||
                    walled(0) || walled(-3) || walled(3))
                {
                    break;
                }
                clear = d;
            }
            // Room to the sides for the camera to go round.
            float round = 12;
            for (int q = 0; q < 8; q++)
            {
                const Vec3 eye = at + Vec3{0, 3, 0};
                const auto wall = physics.raycast(eye, eye + forwardFrom(float(q) * kPi / 4) * 12.f);
                round = std::min(round, wall.hit ? wall.distance : 12.f);
                // And floor that goes on, to walk any way.
                for (float d = 4; d <= 28 && !far; d += 4)
                {
                    const Vec3 p = at + forwardFrom(float(q) * kPi / 4) * d;
                    const auto below = physics.raycast(p + Vec3{0, 3, 0}, p - Vec3{0, 1, 0});
                    if (!below.hit || std::abs(below.point.y - at.y) > .3f)
                    {
                        round = std::min(round, d * .4f);
                        break;
                    }
                }
            }
            if (const float score = far ? clear + round * .1f : clear * .5f + round * 5.f; score > best.clear)
            {
                best = {at, ahead, score};
            }
        }
    }
    return best;
}
} // namespace

void Application::runViewer()
{
    const bool script = !options.characterShots.empty();
    if (options.stage)
    {
        map = std::make_shared<const MapData>(emptyStage());
        menuPhysics = std::make_unique<PhysicsWorld>(*map);
    }
    GameSettings game = settings.game;
    game.mode = heistArena(map->arena) || options.stage ? GameMode::Heist : GameMode::Classic;
    game.bots = 0;
    game.lobby = false;
    session = std::make_unique<HostSession>(map, game, "Modelo", false);
    ui->show(Screen::Match);
    audio->setMusic(false);
    auto &w = static_cast<HostSession &>(*session).simulation().state();
    w.match.phase = Phase::Playing;
    const int me = session->localSlot();
    auto &f = w.fighters[size_t(me)];
    float aside = 0; // turns the pilot from the way the stage runs
    std::array<Place, 4> places; // in the sun and in the shade, then the same from afar
    // On the stage the sun comes from the front and a little from one side.
    const Vec3 sunny = (Mat3::rotationY(.6f) * gfx::Renderer::sunDirection(*map).flat()).normalized();
    for (size_t i = 0; i < (script ? 4 : 2); i++)
    {
        places[i] = options.stage ? Place{{i % 2 ? 75.f : 0.f, 0, i % 2 ? -20.f : 0.f}, sunny, 60}
                                  : find(*map, session->physics(), i % 2 == 0, i > 1);
    }
    int place = 0, act = 0, hold = 2, skin = 0;
    bool eyes = true, paused = false, help = true, hud = false;
    float speed = 1, t = 0, orbit = .55f, tilt = .12f, away = 3.2f * kMetre, floor = 0;
    Vec3 start;

    auto reset = [&]() {
        const Place &p = places[size_t(place)];
        equipPilot(f, kHolds[hold].build, kHolds[hold].secondary);
        if (kHolds[hold].weapon >= 0)
        {
            f.arsenal.loadout(Weapon(kHolds[hold].weapon));
            f.arsenal.switching = 0;
        }
        f.motor = {};
        f.motor.grounded = true;
        f.motor.position = start = p.at;
        floor = p.at.y;
        f.yaw = yaw = yawTowards(p.ahead);
        f.pitch = pitch = 0;
        f.gear = kHolds[hold].beam ? Gear::Beam : Gear::Weapon;
        f.task = Task::None;
        f.aiming = false;
        f.squad = uint8_t(skin % std::max(1, squadCount(map->arena)));
        f.skin = heist::skins[f.squad];
        t = 0;
        aimBlend = viewKick = landDip = roll = 0;
        eyeValid = false;
    };
    // One tick of the action, as the simulation would have left the pilot.
    auto advance = [&](float dt) {
        t += dt;
        time += dt;
        Stage s{f, places[size_t(place)].ahead, dt};
        f.motor.sprinting = false;
        kActs[act].play(s, t);
        w.match.phase = s.won ? Phase::Intermission : Phase::Playing;
        w.match.winner = s.won ? me : -1;
        f.yaw = yaw = yawTowards(s.ahead) + s.turn + aside;
        pitch = f.pitch;
        auto &m = f.motor;
        if (!m.grounded)
        {
            m.velocity.y -= tuning::gravity * dt;
        }
        m.position += m.velocity * dt;
        if (!m.grounded && m.position.y <= floor)
        {
            landDip = std::min(.35f, -m.velocity.y * .012f);
            m.position.y = floor;
            m.velocity.y = 0;
            m.grounded = true;
            m.airJumpUsed = false;
        }
        f.arsenal.tick(dt);
        if (s.inspect)
        {
            matchPresentation.weapon.inspect();
        }
        // The healing beam needs someone to mend: a mate a few steps away.
        const int mate = (me + 1) % kMaxPlayers;
        auto &patient = w.fighters[size_t(mate)];
        patient.active = kHolds[hold].beam && s.shoot;
        f.beam = patient.active ? int8_t(mate) : int8_t(-1);
        if (patient.active)
        {
            equipPilot(patient, Build::Light, 0);
            patient.squad = f.squad;
            patient.skin = f.skin;
            patient.motor.position = start + places[size_t(place)].ahead * (3.6f * kMetre) - rightFrom(yaw) * (1.1f * kMetre);
            patient.motor.grounded = true;
            patient.yaw = yaw + kPi;
        }
        else if (s.shoot && f.arsenal.ready())
        {
            f.arsenal.consume();
            const Vec3 eye = f.eye(), end = eye + forwardFrom(f.yaw, f.pitch) * 60.f;
            const auto hit = session->physics().raycast(eye, end);
            GameEvent e{};
            e.type = EventType::Shot;
            e.actor = int8_t(me);
            e.detail = uint8_t(f.arsenal.current);
            e.value = hit.hit;
            e.a = eye;
            e.b = hit.hit ? hit.point : end;
            present(e);
        }
        aimBlend += ((f.aiming ? 1.f : 0.f) - aimBlend) * std::min(1.f, dt * 14);
        updatePresentation(dt);
    };
    auto orbiting = [&](float distance, float turn, float up, float fov) {
        const Vec3 middle = f.motor.position + Vec3{0, 2.f, 0};
        const Vec3 back = Mat3::rotationY(turn) * places[size_t(place)].ahead;
        const Vec3 from = middle + (back * std::cos(up) + Vec3{0, std::sin(up), 0}) * distance;
        return Camera3D{rv(from), rv(middle), {0, 1, 0}, fov, CAMERA_PERSPECTIVE};
    };
    auto draw = [&](const Camera3D &camera, float dt, bool settle, bool panel) {
        spectator = !eyes;
        BeginDrawing();
        ClearBackground(BLACK);
        HudInfo info = hudFor(camera);
        gfx::Frame frame = frameFor(camera, dt);
        frame.instantExposure = settle;
        if (heistArena(map->arena) || options.stage)
        {
            frame.screen = ui->billboard(&info, time);
            frame.terminal = ui->deviceScreen(info);
        }
        renderFrame(frame);
        if (panel && hud && eyes)
        {
            ui->draw(settings, &info);
        }
    };

    if (script)
    {
        // Every action as a sheet of frames, six to a row; then the pilots
        // at two, ten and thirty metres, in the sun and in the shade.
        std::filesystem::create_directories(options.characterShots);
        const char *only = std::getenv("LASTBULLET_SHOTS");
        const char *held = std::getenv("LASTBULLET_HOLD");
        const auto wanted = [&](const std::string &name) {
            return !only || !*only || (',' + std::string(only) + ',').find(',' + name + ',') != std::string::npos;
        };
        const int width = GetScreenWidth(), height = GetScreenHeight(), across = 6;
        const int cw = width / 2, ch = height / 2;
        auto grab = [&]() {
            rlDrawRenderBatchActive();
            return LoadImageFromScreen();
        };
        auto settle = [&](auto camera) {
            for (int k = 0; k < 4; k++)
            {
                draw(camera(), 0, true, false);
                EndDrawing();
            }
        };
        for (hold = 0; hold < int(std::size(kHolds)); hold++)
        {
            if (held && std::atoi(held) != hold)
            {
                continue;
            }
            const std::string tag = std::to_string(hold);
            for (int view = 0; view < 2; view++)
            {
                eyes = view == 0;
                for (act = 0; act < kActCount; act++)
                {
                    const Act &a = kActs[act];
                    const std::string name = (eyes ? "fp-" : "tp-") + std::string(a.key);
                    if (!(eyes ? a.eyes : a.body) || !wanted(name))
                    {
                        continue;
                    }
                    place = 0;
                    reset();
                    resetPresentation();
                    auto camera = [&]() {
                        return eyes ? matchCamera(1) : orbiting(4.f * kMetre, .8f, .08f, 40);
                    };
                    settle(camera);
                    const int ticks = int(a.seconds * 60), cells = eyes ? 24 : 18, every = std::max(1, ticks / cells);
                    Image sheet = GenImageColor(cw * across, ch * ((cells + across - 1) / across), BLACK);
                    for (int k = 0, n = 0; n < cells && k < ticks; k++)
                    {
                        advance(kTickDt);
                        draw(camera(), kTickDt, false, false);
                        if (k % every == every - 1)
                        {
                            Image shot = grab();
                            ImageResize(&shot, cw, ch);
                            ImageDrawImage(&sheet, shot, n % across * cw, n / across * ch, WHITE);
                            UnloadImage(shot);
                            n++;
                        }
                        EndDrawing();
                    }
                    ExportImage(sheet, (options.characterShots / (name + "-" + tag + ".png")).string().c_str());
                    UnloadImage(sheet);
                }
            }
            // From down the clear stretch, the pilot turned a little.
            eyes = false;
            act = 0;
            aside = .45f;
            for (int shade = 0; shade < 2; shade++)
            {
                for (int metres : {2, 10, 30})
                {
                    place = shade + (metres == 30 ? 2 : 0);
                    const std::string name = (shade ? "shade-" : "sun-") + std::to_string(metres);
                    if (!wanted(name))
                    {
                        continue;
                    }
                    reset();
                    resetPresentation();
                    auto camera = [&]() { return orbiting(float(metres) * kMetre, 0, .03f, metres == 2 ? 62.f : 50.f); };
                    settle(camera);
                    for (int k = 0; k < 20; k++)
                    {
                        advance(kTickDt);
                        draw(camera(), kTickDt, k > 16, false);
                        if (k == 19)
                        {
                            Image shot = grab();
                            ExportImage(shot, (options.characterShots / (name + "-" + tag + ".png")).string().c_str());
                            UnloadImage(shot);
                        }
                        EndDrawing();
                    }
                }
            }
            place = 0;
            aside = 0;
        }
        return;
    }

    reset();
    EnableCursor();
    while (!WindowShouldClose())
    {
        const float dt = std::min(GetFrameTime(), .1f);
        auto step = [](int &value, int by, int count) { value = (value + by + count) % count; };
        bool again = false;
        if (IsKeyPressed(KEY_N) || IsKeyPressed(KEY_B))
        {
            const int by = IsKeyPressed(KEY_N) ? 1 : -1;
            do
            {
                step(act, by, kActCount);
            } while (!(eyes ? kActs[act].eyes : kActs[act].body));
            again = true;
        }
        for (int i = 0; i < int(std::size(kHolds)); i++)
        {
            if (IsKeyPressed(KEY_ONE + i))
            {
                hold = i;
                again = true;
            }
        }
        if (IsKeyPressed(KEY_TAB))
        {
            eyes = !eyes;
            again = true;
        }
        if (IsKeyPressed(KEY_L))
        {
            place ^= 1;
            again = true;
        }
        if (IsKeyPressed(KEY_C))
        {
            step(skin, 1, 4);
            again = true;
        }
        if (IsKeyPressed(KEY_SPACE))
        {
            paused = !paused;
        }
        if (IsKeyPressed(KEY_H))
        {
            help = !help;
        }
        if (IsKeyPressed(KEY_J))
        {
            hud = !hud;
        }
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN))
        {
            speed = std::clamp(speed * (IsKeyPressed(KEY_UP) ? 1.25f : .8f), .05f, 3.f);
        }
        if (again)
        {
            reset();
            resetPresentation();
        }
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !eyes)
        {
            const Vector2 move = GetMouseDelta();
            orbit -= move.x * .008f;
            tilt = std::clamp(tilt + move.y * .006f, -.35f, 1.3f);
        }
        away = std::clamp(away * std::pow(.9f, GetMouseWheelMove()), .8f * kMetre, 40.f * kMetre);
        // Whole steps of a quarter of a tick at least: slow motion stays smooth.
        float gone = paused ? (IsKeyPressed(KEY_PERIOD) || IsKeyPressedRepeat(KEY_PERIOD) ? kTickDt : 0.f) : dt * speed;
        const float drawn = gone;
        while (gone > 1e-5f)
        {
            const float part = std::min(gone, kTickDt);
            advance(part);
            gone -= part;
        }
        if (t > kActs[act].seconds)
        {
            // Around again from the same spot: only the place is put back,
            // so the join between two rounds is a transition like any other.
            f.motor.position = {start.x, f.motor.position.y, start.z};
            t = 0;
        }
        const Camera3D camera = eyes ? matchCamera(1) : orbiting(away, orbit, tilt, 40);
        draw(camera, drawn, false, true);
        if (help)
        {
            char line[96];
            std::snprintf(line, sizeof line, "Flechas  velocidad ×%.2f     Espacio  pausa     .  un paso", double(speed));
            ui->notes({"VISOR DE PERSONAJES",
                       std::string(spec(f.arsenal.current).name) + "  (" + spec(f.build).name + ")     " +
                           (eyes ? "primera persona" : "tercera persona"),
                       "N / B  acción: " + std::string(kActs[act].label), line,
                       "1 a 6  arma     Tab  vista     C  equipo     L  sol o sombra",
                       "Ratón  girar y acercar     J  interfaz     H  ocultar     Esc  salir"},
                      24, 24);
        }
        else
        {
            ui->notes({"VISOR", "H  mostrar la ayuda"}, 24, 24);
        }
        EndDrawing();
    }
}
} // namespace lb::client
