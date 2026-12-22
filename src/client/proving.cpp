// The demolition test: the proving ground with nobody else in it, every
// weapon, charges to plant, and a few keys to look at the simulation.
#include "client/app.hpp"
#include "sim/scout.hpp"
#include <fstream>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <numeric>
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

namespace lb::client
{
namespace
{
constexpr float kChargeRadius = 5.4f;
constexpr size_t kMostCharges = 24;
Vector3 rv(Vec3 v)
{
    return {v.x, v.y, v.z};
}
} // namespace

namespace
{
// The three sizes of the plan: metres to one of its units.
constexpr float kPlanScales[3] = {.22f, .25f, .29f};
constexpr const char *kPlanNames[3] = {"PEQUEÑO", "MEDIO", "GRANDE"};
struct Place
{
    const char *name;
    float x, y, height, towards, along; // in units of the plan
};
constexpr Place kPlaces[] = {
    {"Calle norte", 560, 253, 0, 800, 420},        {"Centro comercial", 640, 620, 0, 575, 290},
    {"Vestíbulo del bloque central", 990, 1350, 0, 850, 1200}, {"Patio de cristal", 860, 456, 0, 720, 456},
    {"Cubierta de las galerías", 530, 420, 114, 860, 850}, {"Jardín del oeste", 215, 900, 0, 440, 820},
    {"Calle junto a la obra", 600, 720, 0, 600, 1000}, {"Bloque de viviendas", 476, 790, 0, 476, 836},
    {"Explanada del este", 1290, 540, 0, 1330, 700}, {"Cubierta del este", 1210, 780, 38, 1400, 700},
    {"Clínica", 600, 1140, 0, 800, 1250},           {"Puente ancho", 750, 1420, 0, 750, 1700},
    {"Terraza del sur", 990, 1840, 0, 850, 1750},   {"Cubierta del sur", 660, 1850, 152, 850, 900},
    {"Obra central, planta baja", 930, 720, 284, 760, 860}, {"Obra central, arriba", 800, 985, 360, 760, 780},
};
} // namespace

void Application::walkPlan(int size, Vec3 at)
{
    session.reset();
    proving.plans[size_t(proving.scale)] = map; // the drawing knows a map by its address
    proving.scale = size;
    haneulFolder = std::string("maqueta/") + "sml"[size];
    auto &data = proving.plans[size_t(size)];
    maps[size_t(Arena::Haneul)] = data;
    map.reset();
    const auto plans = proving.plans;
    startProving();
    proving.plans = plans;
    proving.plans[size_t(size)] = map;
    proving.scale = size;
    auto &self = static_cast<HostSession &>(*session).simulation().state().fighters[size_t(session->localSlot())];
    self.motor.position = proving.at = at;
    blended = eyeValid = false;
}

void Application::visit(int place)
{
    const Place &p = kPlaces[place];
    const float s = kPlanScales[proving.scale];
    auto &self = static_cast<HostSession &>(*session).simulation().state().fighters[size_t(session->localSlot())];
    self.motor = {};
    self.motor.position = proving.at = Vec3{(p.x - 780) * s, p.height * s + .1f, (p.y - 1080) * s};
    self.yaw = yaw = yawTowards({p.towards - p.x, 0, p.along - p.y});
    pitch = 0;
    blended = eyeValid = false;
    proving.place = place;
}

// Developer check: the views of a file, one to a line: name, eye, target and
// field of view. Saves a clean picture of each and prints what it costs.
void Application::views(const char *list)
{
    std::ifstream in(list);
    std::string name;
    Vector3 from{}, to{};
    float fov = 0;
    spectator = true;
    while (in >> name >> from.x >> from.y >> from.z >> to.x >> to.y >> to.z >> fov)
    {
        const Camera3D camera{from, to, {0, 1, 0}, fov, CAMERA_PERSPECTIVE};
        heard = {from.x, from.y, from.z};
        std::vector<double> took;
        for (int i = 0; i < 60; i++)
        {
            time += kTickDt;
            const double began = GetTime();
            BeginDrawing();
            ClearBackground(BLACK);
            gfx::Frame f = frameFor(camera, kTickDt);
            f.instantExposure = true;
            f.viewModel = false;
            renderer->render(f, *effects);
            rlDrawRenderBatchActive();
            MemFree(rlReadScreenPixels(1, 1)); // waits for the card
            took.push_back((GetTime() - began) * 1000);
            if (i == 59)
            {
                Image image = LoadImageFromScreen();
                ExportImage(image, (options.provingShots / (name + ".png")).string().c_str());
                UnloadImage(image);
            }
            EndDrawing();
        }
        std::sort(took.begin() + 10, took.end());
        std::printf("%-14s %.2f ms\n", name.c_str(), took[35]);
        std::fflush(stdout);
    }
}

// Developer check: a picture of each place in the three sizes, and every
// flight of stairs climbed and every cable taken.
void Application::tourPlan()
{
    if (const char *list = std::getenv("LB_VIEWS"))
    {
        views(list);
        return;
    }
    uint32_t sequence = 0;
    auto pilot = [&]() -> Fighter & {
        return static_cast<HostSession &>(*session).simulation().state().fighters[size_t(session->localSlot())];
    };
    auto run = [&](const Command &c) {
        proving.script = &c;
        step(true);
        proving.script = nullptr;
    };
    for (int size : {1})
    {
        if (size != proving.scale)
        {
            walkPlan(size, {});
        }
        for (int k = 0; k < int(std::size(kPlaces)); k++)
        {
            visit(k);
            for (int i = 0; i < 40; i++)
            {
                Command c;
                c.sequence = ++sequence;
                c.yaw = yaw;
                run(c);
            }
            const float fell = kPlaces[k].height * kPlanScales[size] - pilot().motor.position.y;
            if (std::abs(fell) > .4f || !pilot().alive())
            {
                std::printf("%s: %.1f below its place\n", kPlaces[k].name, double(fell));
            }
            BeginDrawing();
            ClearBackground(BLACK);
            blendView(1);
            const Camera3D camera = matchCamera(1);
            gfx::Frame f = frameFor(camera, kTickDt);
            f.instantExposure = true;
            renderer->render(f, *effects);
            HudInfo info = hudFor(camera);
            ui->draw(settings, &info);
            drawProving();
            rlDrawRenderBatchActive();
            Image image = LoadImageFromScreen();
            ExportImage(image, (options.provingShots / (std::string(1, "sml"[size]) + std::to_string(k) + ".png")).string().c_str());
            UnloadImage(image);
            EndDrawing();
        }
        int good = 0, all = 0;
        for (const auto &s : map->building.slabs)
        {
            const Vec3 n = s.u.cross(s.v);
            if (s.stuff != Stuff::Concrete || s.v.y < .3f || s.v.y > .8f || n.y < .5f)
            {
                continue;
            }
            const Vec3 foot = s.corner + s.u * (s.width / 2) + n * s.depth, head = foot + s.v * s.height;
            const Vec3 ahead = s.v.flat().normalized();
            all++;
            pilot().motor = {};
            pilot().motor.position = foot - ahead * 2.f + Vec3{0, .2f, 0};
            bool there = false;
            for (int i = 0; i < 60 * 6 && !there; i++)
            {
                Command c;
                c.sequence = ++sequence;
                c.yaw = yawTowards(ahead);
                c.forward = 1;
                run(c);
                there = (pilot().motor.position - head).dot(ahead) > 1.f && std::abs(pilot().motor.position.y - head.y) < .5f;
            }
            good += there;
            if (!there)
            {
                const Vec3 p = pilot().motor.position;
                std::printf("stairs at %.0f %.0f %.0f: stopped at %.1f %.1f %.1f\n", double(foot.x / kPlanScales[size] + 780), double(foot.y / kPlanScales[size]),
                            double(foot.z / kPlanScales[size] + 1080), double(p.x), double(p.y), double(p.z));
            }
        }
        std::printf("%s: %d of %d stairs climbed\n", kPlanNames[size], good, all);
        good = all = 0;
        for (const auto &t : map->transits)
        {
            all++;
            pilot().motor = {};
            pilot().motor.position = t.entrance + Vec3{0, .1f, 0};
            for (int i = 0; i < 60 * 12; i++)
            {
                Command c;
                c.sequence = ++sequence;
                c.yaw = yawTowards(t.exit - t.entrance);
                c.zip = i == 10;
                run(c);
                if (i > 60 && pilot().motor.grounded && pilot().motor.zip < 0)
                {
                    break;
                }
            }
            const Vec3 p = pilot().motor.position;
            const bool there = distance(p, t.exit) < 5;
            good += there;
            if (!there)
            {
                std::printf("cable or jump to %.0f %.0f %.0f: ended %.1f %.1f %.1f, %.1f away\n", double(t.exit.x), double(t.exit.y), double(t.exit.z),
                            double(p.x), double(p.y), double(p.z), double(distance(p, t.exit)));
            }
        }
        std::printf("%s: %d of %d cables and jumps\n", kPlanNames[size], good, all);
        std::fflush(stdout);
    }
}

void Application::startProving()
{
    // Or Distrito, with nobody else in it.
    const bool district = options.arena == Arena::Distrito || options.arena == Arena::Haneul;
    selectArena(district ? *options.arena : Arena::Proving);
    GameSettings game = settings.game;
    game.mode = GameMode::Heist;
    game.bots = 0;
    game.lobby = false;
    session = std::make_unique<HostSession>(map, game, settings.name.empty() ? "Piloto" : settings.name, false);
    auto &w = static_cast<HostSession &>(*session).simulation().state();
    w.match.phase = Phase::Playing;
    auto &self = w.fighters[size_t(session->localSlot())];
    equipPilot(self, options.maquette ? Build::Light : Build::Heavy, !options.maquette);
    self.squad = 0;
    self.motor = {};
    self.motor.position = provingStart();
    self.yaw = 0;
    proving = {};
    proving.on = true;
    yaw = pitch = 0;
    eyeValid = false;
    ui->show(Screen::Match);
    if (options.provingShots.empty())
    {
        DisableCursor();
    }
    audio->setMusic(false);
}

Vec3 Application::provingStart() const
{
    if (options.maquette)
    {
        const Place &p = kPlaces[0];
        const float s = kPlanScales[proving.scale];
        return {(p.x - 780) * s, .1f, (p.y - 1080) * s};
    }
    return map->arena == Arena::Haneul     ? Vec3{-10, .1f, -104}
           : map->arena == Arena::Distrito ? Vec3{0, .1f, 62} : Vec3{0, .1f, 40};
}

Vec3 Application::chargeAt(const Proving::Charge &c) const
{
    const auto &building = *session->physics().structure();
    if (c.chunk < 0 || building.state(c.chunk) == Structure::Gone)
    {
        return c.offset;
    }
    const auto pose = building.pose(c.chunk);
    return pose.position + pose.basis * c.offset;
}

void Application::detonate(Vec3 at)
{
    session->physics().structure()->blast(at, kChargeRadius);
    effects->explosion(at, {0, 1, 0});
    renderer->blast(at);
    audio->play(gfx::Cue::Explosion, at, 1);
    effects->addShake(std::clamp(1.1f - distance(at, heard) / 45, 0.f, .8f));
}

void Application::provingInput()
{
    auto &world = static_cast<HostSession &>(*session).simulation();
    auto &self = world.state().fighters[size_t(session->localSlot())];
    auto &building = *world.physics().structure();
    if (options.maquette)
    {
        if (IsKeyPressed(KEY_F))
        {
            proving.flying = !proving.flying;
            proving.at = self.motor.position;
        }
        constexpr int places = int(std::size(kPlaces));
        if (IsKeyPressed(KEY_N))
        {
            visit((proving.place + 1) % places);
        }
    }
    for (int i = 0; i < 6; i++)
    {
        if (IsKeyPressed(KEY_FOUR + i))
        {
            const auto motor = self.motor;
            equipPilot(self, Build(i / 2), i % 2 == 1);
            self.motor = motor;
        }
    }
    if (IsKeyPressed(KEY_C) && proving.charges.size() < kMostCharges)
    {
        const Vec3 eye = self.eye();
        if (const auto hit = world.physics().raycast(eye, eye + forwardFrom(yaw, pitch) * 14.f); hit.hit)
        {
            Proving::Charge c{hit.chunk, hit.point + hit.normal * .25f};
            if (c.chunk >= 0)
            {
                const auto pose = building.pose(c.chunk);
                const Vec3 d = c.offset - pose.position;
                c.offset = {d.dot(pose.basis.column(0)), d.dot(pose.basis.column(1)), d.dot(pose.basis.column(2))};
            }
            proving.charges.push_back(c);
            audio->play2D(gfx::Cue::Beep, .5f);
        }
    }
    if (IsKeyPressed(KEY_V))
    {
        // All at once, but heard as a quick run of bangs.
        proving.firing = true;
    }
    if (IsKeyPressed(KEY_B))
    {
        building.rebuild();
        proving.charges.clear();
        proving.firing = false;
        renderer->ruins().clear();
        effects->clear();
        if (Vec3 p = self.motor.position; map->arena != Arena::Proving || (std::abs(p.x) < 21 && std::abs(p.z) < 20))
        {
            // Not inside a wall that has just come back.
            self.motor = {};
            self.motor.position = provingStart();
            eyeValid = false;
        }
    }
    if (IsKeyPressed(KEY_G))
    {
        renderer->ruins().strainView = !renderer->ruins().strainView;
    }
    if (IsKeyPressed(KEY_T))
    {
        proving.slow = !proving.slow;
    }
    if (IsKeyPressed(KEY_H))
    {
        proving.help = !proving.help;
    }
}

// Each tick: no end to the round, nothing in short supply, and what the
// building does is heard and felt.
void Application::provingKeep()
{
    auto &w = static_cast<HostSession &>(*session).simulation().state();
    w.match.heist.clock = heist::roundTicks;
    w.match.heist.show = Show::None;
    auto &self = w.fighters[size_t(session->localSlot())];
    if (self.alive())
    {
        self.health = self.vitality;
        self.energy = 1;
        self.gadget = std::min(self.gadget, .5f);
        self.grenade = std::min(self.grenade, .5f);
    }
    if (proving.flying && self.alive())
    {
        const Vec3 ahead = forwardFrom(yaw, pitch), side = rightFrom(yaw);
        const Vec3 way = ahead * float(IsKeyDown(KEY_W) - IsKeyDown(KEY_S)) + side * float(IsKeyDown(KEY_D) - IsKeyDown(KEY_A)) +
                         Vec3{0, float(IsKeyDown(KEY_SPACE) - IsKeyDown(KEY_LEFT_CONTROL)), 0};
        proving.at += way * (kTickDt * (IsKeyDown(KEY_LEFT_SHIFT) ? 90.f : 32.f));
        self.motor = {};
        self.motor.position = proving.at;
    }
    if (proving.firing && ++proving.clock % 4 == 0)
    {
        if (proving.charges.empty())
        {
            proving.firing = false;
        }
        else
        {
            const Vec3 at = chargeAt(proving.charges.front());
            proving.charges.erase(proving.charges.begin());
            detonate(at);
        }
    }
    auto &shown = renderer->ruins().charges;
    shown.clear();
    for (const auto &c : proving.charges)
    {
        shown.push_back(chargeAt(c));
    }
}

// What the buildings do, heard and felt, on any map that can come down.
void Application::hearRuins()
{
    const Structure *building = session->physics().structure();
    if (building != proving.heard)
    {
        proving.heard = building;
        proving.seen = 0;
        if (building)
        {
            building->eventsSince(proving.seen);
        }
    }
    if (!building)
    {
        return;
    }
    float loudest = 0, weight = 0;
    Vec3 at;
    int groans = 0;
    Vec3 groan;
    for (const auto &e : building->eventsSince(proving.seen))
    {
        const float far = distance(e.at, heard);
        float level = 0;
        switch (e.kind)
        {
        case Structure::Happening::Crumble:
            level = e.stuff == Stuff::Glass ? .22f : .5f;
            break;
        case Structure::Happening::Impact:
            level = std::min(1.f, .12f + e.size / 900.f);
            weight = std::max(weight, std::min(.75f, e.size / 1600.f) * std::max(0.f, 1 - far / 45));
            break;
        case Structure::Happening::Release:
            level = std::min(1.f, .2f + e.size / 90.f);
            break;
        case Structure::Happening::Groan:
            groans++;
            groan = e.at;
            break;
        case Structure::Happening::Tear:
            level = .15f;
            break;
        }
        if (level / (1 + far * .03f) > loudest)
        {
            loudest = level / (1 + far * .03f);
            proving.size = level;
            at = e.at;
        }
    }
    proving.quiet = std::max(0.f, proving.quiet - kTickDt);
    if (loudest > 0 && proving.quiet <= 0)
    {
        audio->play(gfx::Cue::Crumble, at, .3f + .7f * proving.size, 1.3f - .6f * proving.size);
        proving.quiet = .05f + .09f * proving.size;
    }
    proving.creak = std::max(0.f, proving.creak - kTickDt);
    if (groans && proving.creak <= 0)
    {
        audio->play(gfx::Cue::Crumble, groan, .35f, .48f);
        proving.creak = .4f;
    }
    if (weight > .04f)
    {
        effects->addShake(weight);
    }
}

void Application::drawProving()
{
    if (options.maquette)
    {
        const float s = kPlanScales[proving.scale];
        char size[120];
        std::snprintf(size, sizeof size, "Mapa de %.0f x %.0f m, plantas de %.1f m", double(1418 * s),
                      double(1703 * s), double(38 * s));
        if (proving.help)
        {
            ui->notes({"MAQUETA DE HANEUL", std::string("N  siguiente lugar: ") + kPlaces[proving.place].name, size,
                       std::string("F  volar") + (proving.flying ? " (activo): Espacio sube, Ctrl baja, Mayús corre" : ""),
                       "E  subir a un cable     C V  poner y detonar cargas     B  reconstruir", "H  ocultar la ayuda     Esc  menú"},
                      24, 24);
        }
        else
        {
            ui->notes({"MAQUETA DE HANEUL", "H  mostrar la ayuda"}, 24, 24);
        }
        return;
    }
    if (!proving.help)
    {
        ui->notes({"ZONA DE DEMOLICIÓN", "H  mostrar la ayuda"}, 24, 24);
        return;
    }
    const auto s = session->physics().structure()->stats();
    const int all = int(session->physics().structure()->chunks().size());
    char state[160], cost[160];
    std::snprintf(state, sizeof state, "En pie %d %%     Cuerpos sueltos %d     Armaduras colgando %d",
                  100 * s.standing / std::max(1, all), s.bodies, s.bars);
    std::snprintf(cost, sizeof cost, "Física %.1f ms     Esfuerzos %.1f ms     %d FPS", double(s.physicsMs),
                  double(s.analysisMs), GetFPS());
    ui->notes({"ZONA DE DEMOLICIÓN", "4 5  ligero     6 7  mediano     8 9  pesado (9: lanzacohetes)",
               "C  poner una carga (" + std::to_string(proving.charges.size()) + ")     V  detonarlas",
               "B  reconstruir el edificio",
               std::string("G  ver los esfuerzos") + (renderer->ruins().strainView ? " (activo)" : ""),
               std::string("T  cámara lenta") + (proving.slow ? " (activa)" : ""), state, cost,
               "H  ocultar la ayuda     Esc  menú"},
              24, 24);
}

// Developer check: a script brings the building down in several ways and
// saves the frames, thirty to the second.
void Application::renderProving()
{
    std::filesystem::create_directories(options.provingShots);
    startProving();
    if (options.maquette)
    {
        tourPlan();
        return;
    }
    spectator = true;
    auto &building = *session->physics().structure();
    struct Act
    {
        float at;
        Vec3 blast;
    };
    struct Scene
    {
        const char *name;
        float seconds;
        Vector3 from, to, look;
        bool strain;
        std::vector<Act> acts;
    };
    std::vector<Act> legs, ring, tower, market, walkway;
    // The front corner of the first skyscraper, pillar by pillar.
    for (Vec3 p : {Vec3{10, 3, 72.4f}, Vec3{4.4f, 3, 72.4f}, Vec3{12.6f, 3, 77}, Vec3{12.6f, 3, 83}, Vec3{4.4f, 3, 80.4f}, Vec3{-2, 3, 72.4f},
                   Vec3{4.4f, 3, 88.7f}, Vec3{12.6f, 3, 89}, Vec3{-4.4f, 3, 80.4f}, Vec3{-8, 3, 72.4f}})
    {
        tower.push_back({1.f + .5f * float(tower.size()), p});
    }
    const Mat3 side = Mat3::rotationY(kPi / 3);
    for (Vec3 p : {Vec3{-17.2f, 19, 83.8f}, Vec3{-6.8f, 19, 83.8f}, Vec3{6.8f, 19, 83.8f}, Vec3{-6.8f, 19, 92}, Vec3{6.8f, 19, 92}})
    {
        market.push_back({1.f + .6f * float(market.size()), side * p});
    }
    for (Vec3 p : {Vec3{8.75f, 4, 51.6f}, Vec3{8.75f, 4, 60}, Vec3{8.75f, 4, 68.4f}})
    {
        walkway.push_back({1.f + .9f * float(walkway.size()), p});
    }
    const Vec3 crane = side * Vec3{-30, 34, 50}, site = side * Vec3{-4, 22, 90};
    for (Vec3 p : {Vec3{18, 3, 12}, Vec3{11, 3, 13}, Vec3{18.6f, 3, 4}, Vec3{6.2f, 3, 4.6f}, Vec3{4, 3, 12.6f}, Vec3{18.6f, 3, -3}})
    {
        legs.push_back({1.f + .55f * float(legs.size()), p});
    }
    for (int k = 0; k < 22; k++)
    {
        const float a = float(k) / 22 * 4, s = (a - std::floor(a)) * 2 - 1;
        ring.push_back({1.f + .07f * float(k), a < 1   ? Vec3{s * 18, 3, 12.7f}
                                               : a < 2 ? Vec3{18.7f, 3, -s * 12}
                                               : a < 3 ? Vec3{-s * 18, 3, -12.7f}
                                                       : Vec3{-18.7f, 3, s * 12}});
    }
    for (float x : {-6.2f, 6.2f})
    {
        for (float z : {-4.6f, 4.6f})
        {
            ring.push_back({2.7f, {x, 3, z}});
        }
    }
    const std::vector<Scene> district = {
        {"fachada", 7, {-13, 5, 54}, {-9, 6, 57}, {0, 9, 72}, false, {{1, {-3, 11, 72.4f}}, {2.4f, {5, 4, 72.4f}}, {3.8f, {-8, 12, 72.4f}}}},
        {"torre", 20, {52, 20, 42}, {44, 27, 50}, {0, 17, 86}, false, tower},
        {"obra", 13, rv(crane), rv(crane + side * Vec3{6, -4, 4}), rv(site), false, market},
        {"pasarela", 9, {-10, 9, 46}, {-7, 7, 50}, {9, 10, 62}, false, walkway},
        {"jugar", 14, {}, {}, {}, false, {}},
    };
    const std::vector<Scene> ground = {
        {"jugar", 16, {}, {}, {}, false, {}},
        {"muro", 6, {13, 7, 36}, {9, 9, 31}, {2, 10, 13}, false, {{1, {0, 11, 13.6f}}, {2.6f, {6, 12, 13.6f}}, {4, {-4, 5, 13.6f}}}},
        {"techo", 8, {-13, 4, 8}, {-13, 4, 8}, {4, 5.5f, 0}, false, {{1, {0, 7.4f, 0}}, {2.2f, {6.2f, 3.5f, 4.6f}}, {3.4f, {5.6f, 7.4f, -1}}}},
        {"esquina", 19, {42, 13, 40}, {34, 17, 25}, {8, 9, 4}, false, legs},
        // The same ruins climbed on foot, seen by the pilot and from behind.
        {"subir", 34, {}, {}, {}, false, legs},
        {"seguir", 34, {}, {}, {}, false, legs},
        {"esfuerzos", 11, {42, 13, 40}, {47, 11, 34}, {8, 9, 4}, true, legs},
        {"entero", 11, {-34, 15, 46}, {-40, 12, 42}, {0, 8, 0}, false, ring},
    };
    // Up on the roofs of Haneul: some flights over it, and what falls into the void.
    std::vector<Act> hall, summit, bridge, toll;
    for (Vec3 p : {Vec3{29, 3, -124}, Vec3{35.6f, 3, -124}, Vec3{22.7f, 3, -128.3f}, Vec3{17.6f, 3, -133.4f}, Vec3{29, 3, -134.6f},
                   Vec3{35.6f, 3, -132}, Vec3{10, 3, -128.3f}, Vec3{24, 3, -118.3f}, Vec3{22.7f, 3, -140}, Vec3{2.4f, 3, -133.4f}})
    {
        hall.push_back({1.f + .45f * float(hall.size()), p});
    }
    for (Vec3 p : {Vec3{46, 51, -27}, Vec3{36, 51, -27}, Vec3{46, 51, -37}, Vec3{36, 51, -37}, Vec3{25, 51, -27}, Vec3{46, 51, -46},
                   Vec3{36, 51, -46}, Vec3{25, 51, -37}, Vec3{14, 51, -27}, Vec3{14, 51, -37}})
    {
        summit.push_back({1.5f + .5f * float(summit.size()), p});
    }
    for (Vec3 p : {Vec3{60, 4, -46.4f}, Vec3{71, 4, -46.4f}, Vec3{82, 4, -46.4f}, Vec3{66, 8, -46.4f}})
    {
        bridge.push_back({1.f + .8f * float(bridge.size()), p});
    }
    for (Vec3 p : {Vec3{-19, 3, 91.6f}, Vec3{-7, 3, 91.6f}, Vec3{5, 3, 91.6f}, Vec3{-7, 3, 97}, Vec3{5, 3, 102.6f}, Vec3{-19, 3, 102.6f}, Vec3{-7, 3, 102.6f}})
    {
        toll.push_back({1.f + .5f * float(toll.size()), p});
    }
    // The model of the new Haneul: pillars, one by one.
    std::vector<Act> one, block, tops, roof;
    one.push_back({1.5f, {34.5f, 3, 57.6f}});
    one.push_back({3.f, {34.5f, 3, 54.f}});
    for (Vec3 p : {Vec3{34.5f, 3, 75}, Vec3{56.5f, 3, 75}, Vec3{34.5f, 3, 55.7f}, Vec3{56.5f, 3, 55.7f}, Vec3{10.5f, 3, 75}, Vec3{10.5f, 3, 55.7f}})
    {
        block.push_back({1.5f + 1.2f * float(block.size() / 2), p + Vec3{1.7f, 0, 0}});
        block.push_back({1.6f + 1.2f * float(block.size() / 2), p - Vec3{1.7f, 0, 0}});
    }
    for (Vec3 p : {Vec3{76.3f, 74, 1.7f}, Vec3{59.5f, 74, 1.7f}, Vec3{76.3f, 74, -15.2f}, Vec3{51, 74, -28.5f}})
    {
        tops.push_back({1.5f + 1.2f * float(tops.size()), p});
    }
    for (Vec3 p : {Vec3{4, 3, -166.5f}, Vec3{25, 3, -166.5f}, Vec3{4.7f, 3, -181.5f}, Vec3{28.2f, 3, -181.5f}, Vec3{4, 3, -145.5f}, Vec3{25, 3, -145.5f}})
    {
        roof.push_back({1.5f + .8f * float(roof.size()), p});
    }
    std::vector<Act> hall3;
    for (Vec3 p : {Vec3{18.75f, 3, 169.25f}, Vec3{-5.5f, 3, 169.25f}, Vec3{18.75f, 3, 190}, Vec3{-5.5f, 3, 190}})
    {
        hall3.push_back({1.5f + 1.f * float(hall3.size()), p + Vec3{1.6f, 0, 0}});
        hall3.push_back({1.6f + 1.f * float(hall3.size() / 2), p - Vec3{1.6f, 0, 0}});
    }
    const std::vector<Scene> plan = {
        {"pilar", 12, {16, 5, 42}, {17, 5, 43}, {36, 7, 60}, false, one},
        {"bloque", 26, {-20, 24, 128}, {-14, 20, 122}, {30, 13, 68}, false, block},
        {"obra", 15, {112, 92, 42}, {106, 90, 40}, {62, 80, -14}, false, tops},
        {"cristal", 18, {37, 4, -135}, {34, 5, -137}, {6, 15, -166}, false, roof},
        // Its rooms, seen from the height of a pilot.
        {"tiendas", 8, {-35.5f, 4, -112.5f}, {-35.5f, 4, -165}, {-36, 4.5f, -215}, false, {}},
        {"vestibulo", 7, {48.7f, 4, 51.2f}, {34, 4, 48}, {12, 8, 32}, false, {}},
        {"planta", 7, {-66, 13.5f, -183}, {-62, 13.5f, -191}, {-35, 11, -194}, false, {}},
        {"taller", 7, {-2, 4, 174}, {14, 5, 176}, {42, 11, 183}, false, {}},
        {"nave", 20, {38, 4, 206}, {35, 5, 203}, {8, 10, 176}, false, hall3},
        {"exterior", 22, {78, 50, 246}, {70, 44, 238}, {8, 12, 178}, false, hall3},
    };
    const std::vector<Scene> heights = {
        {"vuelo", 10, {-190, 96, 150}, {-96, 74, 84}, {10, 26, -40}, false, {}},
        {"mercado", 7, {-66, 6, -100}, {-26, 6, -108}, {26, 7, -112}, false, {}},
        {"jardin", 7, {-150, 8, -20}, {-122, 7, -30}, {-84, 9, -50}, false, {}},
        {"hotel", 7, {78, 10, -26}, {86, 12, -34}, {122, 11, -62}, false, {}},
        {"patio", 7, {57, 9, 14}, {44, 8, 20}, {-18, 7, 38}, false, {}},
        {"puente", 8, {-52, 30, 62}, {-44, 26, 72}, {-2, 4, 108}, false, {}},
        {"sala", 15, {64, 20, -92}, {58, 24, -98}, {18, 8, -134}, false, hall},
        {"cima", 15, {86, 68, 0}, {74, 64, 6}, {28, 50, -44}, false, summit},
        {"vacio", 9, {60, 12, -76}, {66, 14, -74}, {71, 2, -46}, false, bridge},
        {"peaje", 11, {24, 12, 72}, {20, 15, 70}, {-7, 5, 97}, false, toll},
        {"jugar", 13, {}, {}, {}, false, {}},
    };
    const bool above = map->arena == Arena::Haneul, away = map->arena != Arena::Proving;
    const auto &scenes = haneulFolder != "haneul" ? plan : above ? heights : away ? district : ground;
    const char *only = std::getenv("LASTBULLET_SCENE");
    // With LASTBULLET_BENCH nothing is saved: a frame per tick, as when
    // playing, and what each one takes until the card has finished it.
    const bool bench = std::getenv("LASTBULLET_BENCH") != nullptr;
    std::vector<double> times;
    // LASTBULLET_PIPE: a video encoder that takes raw RGBA frames, far
    // quicker than thousands of PNG files.
    const char *encoder = std::getenv("LASTBULLET_PIPE");
    FILE *pipe = encoder ? _popen(encoder, "wb") : nullptr;
    int frame = 0;
    float worst = 0, sum = 0;
    for (const auto &scene : scenes)
    {
        if (only && std::string_view(only).find(scene.name) == std::string_view::npos)
        {
            continue;
        }
        building.rebuild();
        effects->clear();
        renderer->ruins().clear();
        renderer->ruins().strainView = scene.strain;
        size_t next = 0;
        auto acts = scene.acts;
        std::sort(acts.begin(), acts.end(), [](const Act &a, const Act &b) { return a.at < b.at; });
        // "jugar" is played by the local pilot, seen through its eyes: walk
        // up, five rockets, in through the hole and three charges.
        const bool played = !std::strcmp(scene.name, "jugar");
        auto &self = static_cast<HostSession &>(*session).simulation().state().fighters[size_t(session->localSlot())];
        if (played)
        {
            proving.help = !above;
            equipPilot(self, above ? Build::Medium : Build::Heavy, true);
            self.motor = {};
            self.motor.position = above ? Vec3{35.2f, 16.1f, -130} : away ? Vec3{-24, .1f, 62} : Vec3{-3, .1f, 40};
            yaw = above ? 3.1f : away ? .9f : 0.f;
            pitch = 0;
        }
        const bool climbs = !std::strcmp(scene.name, "subir") || !std::strcmp(scene.name, "seguir");
        const bool behind = !std::strcmp(scene.name, "seguir");
        constexpr int kSettled = 60 * 20; // until then nothing is saved
        Climb way;
        size_t leg = 0;
        int legTick = 0, since = 0;
        float facing = 0, chase = 0;
        if (climbs)
        {
            equipPilot(self, Build::Medium, true);
            self.motor = {};
            self.motor.position = {30, .1f, 26};
            yaw = pitch = 0;
        }
        const int first = frame;
        times.clear();
        for (int tick = 0; tick < int(scene.seconds * 60); tick++)
        {
            const double began = GetTime();
            time += kTickDt;
            while (next < acts.size() && acts[next].at <= float(tick) / 60)
            {
                detonate(acts[next++].blast);
            }
            if (played && above)
            {
                // Up to the skyscraper on one cable, across its top and
                // down to the press on another.
                static constexpr std::array<Vec3, 7> stops = {Vec3{35, 16, -119}, Vec3{32.5f, 48, -60}, Vec3{34, 48, -56.5f}, Vec3{38.6f, 48, -51},
                                                              Vec3{38.4f, 48, -34}, Vec3{40.6f, 48, -27.4f}, Vec3{16.5f, 24, 150}};
                Command c;
                c.sequence = ++sequence;
                const Vec3 at = self.motor.position;
                const bool foot = leg == 0 || leg == 5;
                if (self.motor.zip < 0 && self.motor.grounded && leg + 1 < stops.size() && (stops[leg] - at).flat().length() < (foot ? 1.2f : 1.7f) &&
                    std::abs(stops[leg].y - at.y) < 2)
                {
                    c.zip = foot;
                    leg++;
                }
                const bool riding = self.motor.zip >= 0;
                const Vec3 to = (riding ? leg == 1 ? Vec3{30.6f, 51, -58} : Vec3{16.5f, 27, 141} : stops[leg] + Vec3{0, 3.4f, 0}) - self.eye();
                yaw += wrapAngle(std::atan2(to.x, -to.z) - yaw) * .13f;
                pitch += (std::atan2(to.y, std::max(4.f, std::hypot(to.x, to.z))) - pitch) * .06f;
                c.yaw = yaw;
                c.pitch = pitch;
                c.forward = int8_t(!riding && tick > 30 && leg < 6 ? 1 : 0);
                if (c.zip)
                {
                    const Vec3 far = leg == 1 ? Vec3{30.6f, 48, -65} : Vec3{16.5f, 24, 141};
                    c.yaw = std::atan2(far.x - at.x, at.z - far.z);
                }
                proving.script = &c;
                step(true);
                proving.script = nullptr;
            }
            else if (played)
            {
                const float s = float(tick) / 60;
                Command c;
                c.sequence = ++sequence;
                const Vec3 mark = away    ? s < 3.4f   ? Vec3{-6, 5, 72.4f}
                                            : s < 8.5f ? Vec3{-9, 12, 72.4f}
                                                       : Vec3{-3, 10, 76}
                                  : s < 4 ? Vec3{-3, 5.5f, 13}
                                  : s < 8 ? Vec3{7.5f, 4.5f, 13}
                                          : Vec3{2, 8 - std::min(3.f, std::max(0.f, s - 10)), 6};
                const Vec3 to = mark - self.eye();
                yaw += wrapAngle(std::atan2(to.x, -to.z) - yaw) * .1f;
                pitch += (std::atan2(to.y, std::hypot(to.x, to.z)) - pitch) * .1f;
                c.yaw = yaw;
                c.pitch = pitch;
                c.forward = int8_t(s > .4f && s < 1.6f ? 1 : s > 6.6f && s < 9.2f ? -1 : 0);
                c.fire = s > 1.8f && s < 6.4f;
                c.reload = self.arsenal.clip[size_t(self.arsenal.current)] == 0;
                if (tick == 60 * 8 && !away)
                {
                    for (Vec3 p : {Vec3{6.2f, 3, 4.6f}, Vec3{-6.2f, 3, 4.6f}, Vec3{18, 3, 12}, Vec3{11, 3, 13}, Vec3{-10, 3, 13}})
                    {
                        const auto hit = session->physics().raycast(self.eye(), p);
                        proving.charges.push_back({-1, hit.hit && distance(hit.point, p) < 2 ? hit.point : p});
                    }
                }
                proving.firing = proving.firing || tick == 60 * 10;
                proving.script = &c;
                step(true);
                proving.script = nullptr;
            }
            else if (climbs && tick >= kSettled)
            {
                if (tick == kSettled || (leg < way.legs.size() && legTick == 0 && leg > 0 &&
                                         distance(self.motor.position, way.legs[leg - 1].end.position) > .6f))
                {
                    way = scout(session->physics(), self.motor, 21, [](Vec3 p) { return p.x > -3.5f || p.z > -7.5f; });
                    leg = 0;
                    legTick = 0;
                }
                Command c;
                c.sequence = ++sequence;
                if (leg < way.legs.size())
                {
                    const Leg &now = way.legs[leg];
                    c.yaw = facing = std::atan2(now.heading.x, -now.heading.z);
                    c.forward = 1;
                    c.jump = now.jump && (legTick == 0 || legTick == 24);
                    if (++legTick >= now.ticks)
                    {
                        leg++;
                        legTick = 0;
                    }
                }
                else
                {
                    c.yaw = facing;
                    since++;
                }
                const float seen = yaw;
                yaw = c.yaw;
                pitch = 0;
                proving.script = &c;
                step(true);
                proving.script = nullptr;
                yaw = seen + wrapAngle(facing - seen) * .09f;
                pitch = -.12f;
                if (since > 90)
                {
                    break;
                }
            }
            else
            {
                step(false);
            }
            accumulator = 0;
            effects->update(kTickDt);
            blendView(1);
            const auto s = building.stats();
            worst = std::max(worst, s.physicsMs + s.analysisMs);
            sum += s.physicsMs + s.analysisMs;
            if (!bench && tick % 2)
            {
                continue;
            }
            const float t = float(tick) / (scene.seconds * 60);
            const bool own = played || (climbs && !behind);
            spectator = !own;
            if (own)
            {
                eyeValid = false;
                viewKick *= .85f; // nobody else lets it fade here
            }
            Camera3D following{};
            if (behind)
            {
                chase = tick <= kSettled ? facing : chase + wrapAngle(facing - chase) * .05f;
                const Vec3 body = self.motor.position + Vec3{0, 3, 0};
                const Vec3 back = body - forwardFrom(chase) * 11.f + Vec3{0, 5, 0};
                following = {{back.x, back.y, back.z}, {body.x, body.y, body.z}, {0, 1, 0}, 70, CAMERA_PERSPECTIVE};
            }
            const Camera3D camera = own ? matchCamera(1) : behind ? following : Camera3D{Vector3Lerp(scene.from, scene.to, t), scene.look, {0, 1, 0}, 62, CAMERA_PERSPECTIVE};
            heard = {camera.position.x, camera.position.y, camera.position.z};
            BeginDrawing();
            ClearBackground(BLACK);
            gfx::Frame f = frameFor(camera, bench ? kTickDt : 2 * kTickDt);
            f.instantExposure = tick < 4;
            renderer->render(f, *effects);
            if (own)
            {
                HudInfo info = hudFor(camera);
                ui->draw(settings, &info);
                drawProving();
            }
            rlDrawRenderBatchActive();
            if (bench)
            {
                // Reading one pixel back waits for the whole frame.
                MemFree(rlReadScreenPixels(1, 1));
                times.push_back((GetTime() - began) * 1000);
                EndDrawing();
                frame++;
                continue;
            }
            if (climbs && tick < kSettled)
            {
                EndDrawing();
                continue;
            }
            Image image = LoadImageFromScreen();
            if (pipe)
            {
                std::fwrite(image.data, 4, size_t(image.width) * size_t(image.height), pipe);
                frame++;
            }
            else
            {
                char name[64];
                std::snprintf(name, sizeof name, "p%04d.png", frame++);
                ExportImage(image, (options.provingShots / name).string().c_str());
            }
            UnloadImage(image);
            EndDrawing();
        }
        std::printf("%s: frames %d-%d, simulation %.2f ms mean, %.2f worst\n", scene.name, first, frame - 1,
                    double(sum / (scene.seconds * 60)), double(worst));
        if (!times.empty())
        {
            const double all = std::accumulate(times.begin(), times.end(), 0.);
            std::sort(times.begin(), times.end());
            std::printf("  whole frame: %.1f ms mean, %.1f p99, %.1f worst, %d of %d over 16.7 ms\n",
                        all / double(times.size()), times[times.size() * 99 / 100], times.back(),
                        int(std::count_if(times.begin(), times.end(), [](double t) { return t > 16.7; })), int(times.size()));
        }
        std::fflush(stdout);
        worst = sum = 0;
    }
    if (pipe)
    {
        _pclose(pipe);
    }
}
} // namespace lb::client
