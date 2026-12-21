// The training range: a stretch of the district where every weapon can be
// tried on targets that stand up again, the first-person weapon can be moved
// by hand, and the three builds show each of their animations side by side.
#include "client/app.hpp"
#include <cmath>
#include <cstdio>
#include <raylib.h>

namespace lb::client
{
namespace
{
struct Showcase
{
    const char *name;
    Task task = Task::None;
};
// What the three builds do, in the order N goes through them.
constexpr Showcase kShows[] = {
    {"Quietos"},          {"Correr"},          {"Esprintar"},       {"Correr de lado"},
    {"Saltar"},           {"Apuntar"},         {"Disparar"},        {"Recargar"},
    {"Abrir la caja", Task::Vault}, {"Robar la estación", Task::Station}, {"Reanimar", Task::Revive},
    {"Caer"},
};
constexpr int kShowCount = int(std::size(kShows));
enum ShowId
{
    Still,
    Walk,
    Run,
    Strafe,
    Jump,
    Aim,
    Fire,
    Reload,
    Vault,
    Station,
    Revive,
    Fall
};

// The weapons on 4 to 9: each build's two, in order.
struct Choice
{
    Build build;
    bool secondary;
};
constexpr Choice kChoices[] = {{Build::Light, false},  {Build::Light, true},  {Build::Medium, false},
                               {Build::Medium, true}, {Build::Heavy, false}, {Build::Heavy, true}};

void stand(Fighter &f, Vec3 at, float yaw)
{
    f.motor = {};
    f.motor.position = at;
    f.yaw = yaw;
    f.pitch = 0;
    f.task = Task::None;
    f.taskTicks = 0;
    f.patient = -1;
}

std::string fixed(float v, int digits = 3)
{
    char text[32];
    std::snprintf(text, sizeof text, "%.*f", digits, double(v));
    return text;
}
} // namespace

void equipPilot(Fighter &f, Build build, bool secondary)
{
    const auto &s = spec(build);
    f.build = f.wanted = build;
    f.health = f.vitality = s.health;
    f.energy = 1;
    f.gadget = f.grenade = f.cloak = f.respawn = f.protection = 0;
    f.beam = f.holding = -1;
    f.arm = secondary ? 1 : 0;
    f.gear = Gear::Weapon;
    f.arsenal.loadout(secondary ? s.secondary : s.primary);
    f.arsenal.switching = f.arsenal.reloading = 0;
}

void Application::startRange()
{
    selectArena(Arena::Distrito);
    GameSettings game = settings.game;
    game.mode = GameMode::Heist;
    game.bots = 0;
    game.lobby = false;
    session = std::make_unique<HostSession>(map, game, settings.name.empty() ? "Piloto" : settings.name, false);
    auto &host = static_cast<HostSession &>(*session);
    auto &world = host.simulation();
    const char *names[] = {"Diana 1", "Diana 2", "Diana 3", "Diana 4", "Diana 5"};
    for (size_t i = 0; i < range.dummies.size(); i++)
    {
        range.dummies[i] = world.join(names[i], false);
    }
    for (int i = 0; i < kBuildCount; i++)
    {
        range.actors[size_t(i)] = world.join(spec(Build(i)).name, false);
    }
    range.on = true;
    // The open lot in the west corner of the district: some sixty metres
    // clear along the outer wall, looking east down it.
    range.origin = {-118, 0, 1};
    range.ahead = {1, 0, 0};
    range.side = range.ahead.cross({0, 1, 0}).normalized();
    const float out[] = {9, 15, 24, 36, 55}, across[] = {1.5f, 3.5f, -.5f, 2.5f, .5f};
    for (size_t i = 0; i < range.posts.size(); i++)
    {
        range.posts[i] = range.origin + range.ahead * out[i] + range.side * across[i] + Vec3{0, .2f, 0};
    }
    for (int i = 0; i < kBuildCount; i++)
    {
        range.stands[size_t(i)] = range.origin + range.ahead * 6.5f + range.side * (-6.f + 2.2f * float(i)) + Vec3{0, .2f, 0};
    }
    auto &w = world.state();
    w.match.phase = Phase::Playing;
    const int me = session->localSlot();
    auto &self = w.fighters[size_t(me)];
    equipPilot(self, Build::Medium, false);
    self.squad = 0;
    stand(self, range.origin + Vec3{0, .2f, 0}, yawTowards(range.ahead));
    for (size_t i = 0; i < range.dummies.size(); i++)
    {
        auto &d = w.fighters[size_t(range.dummies[i])];
        equipPilot(d, Build(i % kBuildCount), false);
        d.squad = 1;
        d.skin = heist::skins[1];
        stand(d, range.posts[i], yawTowards(range.origin - range.posts[i]));
    }
    placeActors();
    yaw = self.yaw;
    pitch = 0;
    eyeValid = false;
    ui->show(Screen::Match);
    if (!options.smoke && options.rangeShots.empty())
    {
        DisableCursor();
    }
    audio->setMusic(false);
}

void Application::placeActors()
{
    auto &w = static_cast<HostSession &>(*session).simulation().state();
    for (int i = 0; i < kBuildCount; i++)
    {
        auto &a = w.fighters[size_t(range.actors[size_t(i)])];
        equipPilot(a, Build(i), range.alternate);
        a.squad = 2;
        a.skin = heist::skins[size_t(i)];
        stand(a, range.stands[size_t(i)], yawTowards(range.origin - range.stands[size_t(i)]));
    }
    range.clock = 0;
    renderer->resetMatch();
}

void Application::rangeInput()
{
    auto &w = static_cast<HostSession &>(*session).simulation().state();
    auto &self = w.fighters[size_t(session->localSlot())];
    for (int i = 0; i < 6; i++)
    {
        if (IsKeyPressed(KEY_FOUR + i))
        {
            const Vec3 at = self.motor.position;
            equipPilot(self, kChoices[i].build, kChoices[i].secondary);
            self.motor.position = at;
        }
    }
    const int shows = kShowCount;
    if (IsKeyPressed(KEY_N) || IsKeyPressed(KEY_B))
    {
        range.show = (range.show + (IsKeyPressed(KEY_N) ? 1 : shows - 1)) % shows;
        placeActors();
    }
    if (IsKeyPressed(KEY_G))
    {
        range.alternate = !range.alternate;
        placeActors();
    }
    if (IsKeyPressed(KEY_H))
    {
        range.help = !range.help;
    }
    if (IsKeyPressed(KEY_T))
    {
        range.tuning = !range.tuning;
        range.help = true;
    }
    if (!range.tuning)
    {
        return;
    }
    // Moving the weapon in first person, a step per press (held, it repeats).
    const bool healer = self.gear == Gear::Beam;
    const auto &base = gfx::weaponFit(self.arsenal.current, healer);
    auto &fit = renderer->viewFits[size_t(&base - gfx::guns)];
    if (!fit)
    {
        fit = gfx::Renderer::ViewFit{base.hip, base.toe, base.cant};
    }
    auto pressed = [](int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); };
    const float big = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) ? 4.f : 1.f;
    const float step = .004f * big, turn = radians(1.f) * big;
    fit->hip.x += step * float(pressed(KEY_RIGHT) - pressed(KEY_LEFT));
    fit->hip.y += step * float(pressed(KEY_UP) - pressed(KEY_DOWN));
    fit->hip.z += step * float(pressed(KEY_END) - pressed(KEY_HOME));
    fit->toe += turn * float(pressed(KEY_J) - pressed(KEY_L));
    fit->cant += turn * float(pressed(KEY_I) - pressed(KEY_K));
    if (IsKeyPressed(KEY_BACKSPACE))
    {
        fit.reset();
    }
    if (IsKeyPressed(KEY_ENTER) && fit)
    {
        // Next to the executable, one line per weapon each time: the values
        // as they go in client/equipment.hpp.
        if (FILE *file = std::fopen("ajustes_armas.txt", "a"))
        {
            std::fprintf(file, "%s: hip {%.3ff, %.3ff, %.3ff}  toe %.3ff  cant %.3ff\n",
                         healer ? "CURACION" : spec(self.arsenal.current).name, double(fit->hip.x),
                         double(fit->hip.y), double(fit->hip.z), double(fit->toe), double(fit->cant));
            std::fclose(file);
            range.saved = "Guardado en ajustes_armas.txt";
        }
        else
        {
            range.saved = "No se pudo escribir ajustes_armas.txt";
        }
        range.savedTime = time;
    }
}

void Application::rangeDrive()
{
    auto &world = static_cast<HostSession &>(*session).simulation();
    const auto &w = world.state();
    const Vec3 me = w.fighters[size_t(session->localSlot())].motor.position;
    // The targets keep facing the start, whatever the player does: walking
    // round them shows them from every side.
    for (size_t i = 0; i < range.dummies.size(); i++)
    {
        Command c;
        c.sequence = ++range.sequence;
        c.yaw = yawTowards(range.origin - range.posts[i]);
        world.submit(range.dummies[i], c);
    }
    const int t = range.clock;
    const float seconds = float(t) * kTickDt;
    for (int i = 0; i < kBuildCount; i++)
    {
        const int slot = range.actors[size_t(i)];
        const Vec3 at = w.fighters[size_t(slot)].motor.position;
        Command c;
        c.sequence = ++range.sequence;
        c.yaw = yawTowards(me - at);
        switch (range.show)
        {
        case Walk:
        case Run: {
            // Away from the player and back, a few metres each way.
            const float leg = range.show == Walk ? 1.1f : .8f;
            const bool back = int(seconds / leg) % 2 == 1;
            c.yaw = yawTowards(back ? range.ahead * -1.f : range.ahead);
            c.forward = 1;
            c.sprint = range.show == Run;
            break;
        }
        case Strafe:
            c.strafe = int8_t(int(seconds / .9f) % 2 ? -1 : 1);
            break;
        case Jump:
            c.jump = t % kTickRate == 0;
            break;
        case Aim:
            c.aim = true;
            break;
        case Fire:
            // Down the street, away from everybody.
            c.yaw = yawTowards(range.side * -1.f + range.ahead * .3f);
            c.fire = c.aim = true;
            break;
        case Reload:
            c.reload = t % (3 * kTickRate) == 0;
            break;
        default:
            break;
        }
        world.submit(slot, c);
    }
}

void Application::rangeKeep()
{
    auto &w = static_cast<HostSession &>(*session).simulation().state();
    range.clock++;
    // No end to the round, no shows, nothing to rob.
    w.match.heist.clock = heist::roundTicks;
    w.match.heist.show = Show::None;
    auto &self = w.fighters[size_t(session->localSlot())];
    self.squad = 0;
    if (self.alive())
    {
        self.health = self.vitality;
        self.energy = 1;
        self.gadget = std::min(self.gadget, .5f);
        self.grenade = std::min(self.grenade, .5f);
    }
    for (size_t i = 0; i < range.dummies.size(); i++)
    {
        auto &d = w.fighters[size_t(range.dummies[i])];
        d.squad = 1;
        auto &down = range.down[size_t(range.dummies[i])];
        if (d.alive())
        {
            down = 0;
            continue;
        }
        // Down for a moment, then up again at its post.
        down += kTickDt;
        if (down > 2.5f)
        {
            equipPilot(d, d.build, false);
            stand(d, range.posts[i], yawTowards(range.origin - range.posts[i]));
            down = 0;
        }
    }
    const Showcase &show = kShows[range.show];
    const float period = 5.f;
    const float phase = std::fmod(float(range.clock) * kTickDt, period);
    for (int i = 0; i < kBuildCount; i++)
    {
        auto &a = w.fighters[size_t(range.actors[size_t(i)])];
        a.squad = 2;
        if (range.show == Fall)
        {
            // Down at the start of each cycle, up again near its end.
            if (phase < kTickDt * 1.5f && a.alive())
            {
                a.health = 0;
                a.respawn = 60;
            }
            else if (phase > 3.8f && !a.alive())
            {
                equipPilot(a, Build(i), range.alternate);
                stand(a, range.stands[size_t(i)], yawTowards(range.origin - range.stands[size_t(i)]));
            }
            continue;
        }
        if (!a.alive())
        {
            equipPilot(a, Build(i), range.alternate);
            stand(a, range.stands[size_t(i)], yawTowards(range.origin - range.stands[size_t(i)]));
        }
        a.health = a.vitality;
        if (show.task != Task::None)
        {
            a.task = show.task;
            a.taskTicks = uint16_t(range.clock % taskDuration(show.task));
        }
    }
}

void Application::drawRange()
{
    const auto &w = session->state();
    const auto &self = w.fighters[size_t(session->localSlot())];
    if (!range.help)
    {
        ui->notes({"CAMPO DE PRUEBAS", "H  mostrar la ayuda"}, 24, 150);
        return;
    }
    const bool healer = self.gear == Gear::Beam;
    // The weapon keys, three to a line, with each weapon's own name.
    auto keys = [](int from) {
        std::string line;
        for (int i = from; i < from + 3; i++)
        {
            const auto &b = spec(kChoices[i].build);
            line += (line.empty() ? "" : "     ") + std::to_string(4 + i) + "  " +
                    spec(kChoices[i].secondary ? b.secondary : b.primary).name;
        }
        return line;
    };
    std::vector<std::string> lines = {
        "CAMPO DE PRUEBAS",
        std::string("Arma: ") + (healer ? "RAYO CURATIVO" : spec(self.arsenal.current).name) + "   (" +
            spec(self.build).name + ")",
        keys(0),
        keys(3),
        "N / B  animación: " + std::string(kShows[range.show].name),
        std::string("G  arma de los personajes: ") + (range.alternate ? "secundaria" : "principal"),
        std::string("T  ajustar el arma en primera persona") + (range.tuning ? " (activo)" : ""),
        "H  ocultar la ayuda     Esc  menú",
    };
    if (range.tuning)
    {
        const auto &base = gfx::weaponFit(self.arsenal.current, healer);
        const auto &fit = renderer->viewFits[size_t(&base - gfx::guns)];
        const Vec3 hip = fit ? fit->hip : base.hip;
        const float toe = fit ? fit->toe : base.toe, cant = fit ? fit->cant : base.cant;
        lines.push_back("Flechas  mover     Inicio / Fin  acercar / alejar");
        lines.push_back("J / L  girar     I / K  inclinar     Mayús  pasos grandes");
        lines.push_back("Retroceso  valores originales     Intro  guardar");
        lines.push_back("Posición  " + fixed(hip.x) + "  " + fixed(hip.y) + "  " + fixed(hip.z) + "     giro " +
                        fixed(toe * RAD2DEG, 1) + "°     inclinación " + fixed(cant * RAD2DEG, 1) + "°");
        if (time - range.savedTime < 4)
        {
            lines.push_back(range.saved);
        }
    }
    ui->notes(lines, 24, 150);
}
} // namespace lb::client
