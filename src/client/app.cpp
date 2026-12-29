#include "core/profile.hpp"
#include "client/app.hpp"
#include "client/pace.hpp"
#include "client/pointer.hpp"
#include <cstdio>
#include <cstdlib>
#include <raymath.h>
#include <rlgl.h>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
// windows.h and raylib share names.
extern "C" __declspec(dllimport) void *__stdcall GetCurrentThread();
extern "C" __declspec(dllimport) int __stdcall SetThreadPriority(void *thread, int priority);
#endif

namespace lb::client
{
namespace
{
// Shorter than this, E is a tap that picks up or drops; longer, a hold that uses.
constexpr float kTapTime = .22f;
Vec3 vv(Vector3 v)
{
    return {v.x, v.y, v.z};
}
Vector3 rv(Vec3 v)
{
    return {v.x, v.y, v.z};
}
const char *pickupName(PickupKind k)
{
    switch (k)
    {
    case PickupKind::Health:
        return "+40  VIDA";
    case PickupKind::Assault:
        return "FUSIL DE ASALTO";
    case PickupKind::Sniper:
        return "FRANCOTIRADOR";
    case PickupKind::Rocket:
        return "LANZACOHETES";
    }
    return "";
}
gfx::Cue shootCue(Weapon w)
{
    constexpr gfx::Cue cues[] = {gfx::Cue::ShootPistol, gfx::Cue::ShootAssault, gfx::Cue::ShootSniper,
                                 gfx::Cue::ShootRocket, gfx::Cue::ShootShotgun, gfx::Cue::ShootMachine,
                                 gfx::Cue::ShootBurst, gfx::Cue::ShootAssault};
    static_assert(std::size(cues) == kWeaponCount);
    return cues[size_t(w)];
}
gfx::Cue reloadCue(Weapon w)
{
    constexpr gfx::Cue cues[] = {gfx::Cue::ReloadPistol, gfx::Cue::ReloadAssault, gfx::Cue::ReloadSniper,
                                 gfx::Cue::ReloadRocket, gfx::Cue::ReloadShotgun, gfx::Cue::ReloadMachine,
                                 gfx::Cue::ReloadBurst, gfx::Cue::ReloadAssault};
    static_assert(std::size(cues) == kWeaponCount);
    return cues[size_t(w)];
}
} // namespace

Application::Application(Options o) : options(std::move(o))
{
    // LASTBULLET_REAL: with --watch, on the screen as the player has it, with
    // their settings, their sound and in step with the display.
    const bool real = options.watch > 0 && std::getenv("LASTBULLET_REAL");
    const bool automated = !real && (options.smoke || !options.shots.empty() || !options.provingShots.empty());
    if (!automated)
    {
        settings.load();
    }
    else if (const char *q = std::getenv("LASTBULLET_QUALITY"))
    {
        settings.quality = std::clamp(std::atoi(q), 0, 3);
    }
    if (automated)
    {
        if (const char *fov = std::getenv("LASTBULLET_FOV"))
        {
            settings.fov = std::clamp(std::atoi(fov), 70, 110);
        }
    }
    if (!options.name.empty())
    {
        settings.name = options.name;
    }
    if (!options.connect.empty())
    {
        settings.address = options.connect;
    }
    assets = findAssets();
    if (assets.empty())
    {
        throw std::runtime_error("No se encuentra la carpeta assets. Ejecuta scripts\\import-media.ps1");
    }
    // Keep raylib's narrow file names relative even when the installation
    // folder contains Unicode characters outside the system code page.
    if (!options.shots.empty())
    {
        options.shots = std::filesystem::absolute(options.shots);
    }
    std::filesystem::current_path(assets.parent_path());
    assets = "assets";
    SetTraceLogLevel(options.recordDemo ? LOG_NONE : std::getenv("LASTBULLET_LOG") ? LOG_INFO : LOG_WARNING);
    SetConfigFlags((automated ? FLAG_WINDOW_HIDDEN : FLAG_VSYNC_HINT) | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_ALWAYS_RUN);
    InitWindow(options.width, options.height, options.range ? "LastBullet - Campo de pruebas" : "LastBullet");
    if (!IsWindowReady())
    {
        throw std::runtime_error("No se pudo crear la ventana OpenGL 3.3");
    }
    // Plain vertical sync, and not the kind that shows a late frame at once: that
    // one held an empty window for 45 ms every six seconds (see RENDIMIENTO.md).
    // raylib writes all that it draws on the fly in the same buffer, and to write
    // it again waits for the graphics card to be done with the frame before. With
    // a good many in turns there is always one free.
    static rlRenderBatch batches = rlLoadRenderBatch(96, 2048);
    rlSetRenderBatchActive(&batches);
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), 1); // above normal: the helpers must not take its place
#endif
    SetWindowMinSize(960, 540);
    SetExitKey(KEY_NULL);
#ifndef _WIN32
    // On Windows GLFW uses the multi-resolution icon embedded in the EXE.
    if (Image icon = LoadImage("art/icons/LastBullet.png"); IsImageValid(icon))
    {
        SetWindowIcon(icon);
        UnloadImage(icon);
    }
#endif
    if (!automated)
    {
        pointer::start();
    }
    meterShown = std::getenv("LASTBULLET_FPS") != nullptr;
    ui = std::make_unique<Interface>(assets);
    settings.arena = options.arena.value_or(settings.arena);
    if (settings.arena == Arena::Alameda)
    {
        settings.game.mode = GameMode::Heist;
        if (options.arena) settings.game.bots = capacity(settings.game.mode, settings.arena) - 1;
    }
    else if (!heistArena(settings.arena) && settings.game.mode == GameMode::Heist)
    {
        settings.game.mode = GameMode::Classic;
    }
    ui->loading(std::string("CARGANDO ") + arenaTitle(settings.arena));
    selectArena(settings.arena);
    renderer = std::make_unique<gfx::Renderer>(assets);
    effects = std::make_unique<gfx::Effects>();
    audio = std::make_unique<gfx::Audio>(assets, options.mute || (options.smoke && !real) || !options.shots.empty() || !options.provingShots.empty());
    applySettings();
}

Application::~Application()
{
    session.reset();
    ui.reset();
    effects.reset();
    renderer.reset();
    audio.reset();
    if (IsWindowReady())
    {
        CloseWindow();
    }
}

void Application::selectArena(Arena choice)
{
    if (map && map->arena == choice)
    {
        return;
    }
    auto &data = maps.at(size_t(choice));
    if (!data)
    {
        data = std::make_shared<const MapData>(MapData::loadArena(assets, choice));
    }
    map = data;
    menuPhysics = std::make_unique<PhysicsWorld>(*map);
}

void Application::applySettings()
{
    renderer->setQuality(settings.quality);
    audio->setVolumes(float(settings.volume) / 100.f, float(settings.music) / 100.f);
    if (settings.fullscreen != IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE))
    {
        ToggleBorderlessWindowed();
    }
    const int lines = kResolutions[std::clamp(settings.resolution, 0, kResolutionCount - 1)];
    renderer->setResolution(lines);
    if (lines > 0 && !settings.fullscreen && !options.smoke && options.shots.empty())
    {
        // A window of that size, as large as the display allows, in the middle of it.
        const int monitor = GetCurrentMonitor(), mw = GetMonitorWidth(monitor), mh = GetMonitorHeight(monitor);
        const int h = std::min(lines, mh - 80), w = std::min(h * 16 / 9, mw);
        if (w != GetScreenWidth() || h != GetScreenHeight())
        {
            SetWindowSize(w, h);
            const Vector2 origin = GetMonitorPosition(monitor);
            SetWindowPosition(int(origin.x) + (mw - w) / 2, int(origin.y) + (mh - h) / 2);
        }
    }
}

void Application::renderFrame(gfx::Frame frame)
{
    matchPresentation.prepare(frame, viewFits, [this](int slot) { return renderer->fallenBody(slot); });

    renderer->render(frame, *effects);
    // Pieces of the weapon in hand, each when the hands get to it. A light
    // weapon is worked with a higher voice than a heavy one.
    static constexpr float voices[] = {1.16f, .98f, .92f, .74f, .94f, .80f, 1.10f, 1.f};
    static_assert(std::size(voices) == kWeaponCount);
    // Out, In, Click, Back, Home, Shell, Cover, Belt, Spin: all are stored as loud.
    static constexpr float volumes[] = {.40f, .62f, .20f, .44f, .62f, .42f, .58f, .32f, .30f};
    static_assert(std::size(volumes) == size_t(gfx::Foley::Count));
    for (const gfx::Foley what : matchPresentation.weapon.foley())
    {
        if (frame.state && frame.local >= 0)
        {
            const Weapon w = frame.state->fighters[size_t(frame.local)].arsenal.current;
            audio->play2D(gfx::Cue(int(gfx::Cue::FoleyOut) + int(what)), volumes[size_t(what)], voices[size_t(w)]);
        }
    }
}

void Application::resetPresentation()
{
    matchPresentation = MatchPresentation{};

    renderer->resetMatch();
}

void Application::leave()
{
    range.on = proving.on = false;
    session.reset();
    resetPresentation();
    kills.clear();
    feedback = {};
    effects->clear();
    eyeValid = viewPortalTurn = blended = false;
    shownSeen = 0;
    blendAlpha = 1;
    accumulator = notice = viewKick = hitMarker = hurt = aimBlend = landDip = roll = 0;
    jumpLatch = reloadLatch = fireLatch = zipLatch = false;
    kitInput={};
    sprintBlend=speedKick=aidBeep=dashFx=0;
    robbing=-1;
    selectLatch = -1;
    stepTimers.fill(0);
    if (!options.smoke && options.shots.empty())
    {
        pointer::release();
    }
    audio->setMusic(true);
    ui->show(Screen::Home);
}

void Application::startSolo()
{
    GameSettings game = settings.game;
    game.lobby = false;
    session = std::make_unique<HostSession>(map, game, settings.name, false);
    ui->show(Screen::Match);
    if (!options.smoke)
    {
        pointer::capture();
    }
    audio->setMusic(false);
}

void Application::startHost()
{
    GameSettings game = settings.game;
    game.lobby = true;
    try
    {
        session = std::make_unique<HostSession>(map, game, settings.name, true);
    }
    catch (const std::exception &e)
    {
        ui->show(Screen::Host);
        ui->message = e.what();
        return;
    }
    ui->show(Screen::Lobby);
    audio->setMusic(false);
}

void Application::startJoin()
{
    net::Endpoint endpoint;
    if (!net::parseEndpoint(settings.address, endpoint))
    {
        ui->message = "Dirección no válida";
        return;
    }
    try
    {
        session = std::make_unique<RemoteSession>(endpoint, settings.name);
    }
    catch (const std::exception &e)
    {
        ui->message = e.what();
        return;
    }
    ui->show(Screen::Connecting);
}

void Application::latchInput(bool active)
{
    if (!active)
    {
        return;
    }
    fireLatch |= IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    jumpLatch |= IsKeyPressed(KEY_SPACE);
    zipLatch |= IsKeyPressed(KEY_E);
    zipReach = IsKeyPressed(KEY_E) ? .4f : IsKeyDown(KEY_E) ? std::max(0.f, zipReach - GetFrameTime()) : 0.f;
    reloadLatch |= IsKeyPressed(KEY_R);
    if (IsKeyPressed(KEY_F))
    {
        matchPresentation.weapon.inspect();
    }
    const auto &s=session->state();
    int slot=session->localSlot();
    const bool heist=s.match.mode==GameMode::Heist;
    float wheel=GetMouseWheelMove();
    if(slot>=0 && heist)
    {
        const auto &me=s.fighters[size_t(slot)];
        if(me.alive() && s.match.phase==Phase::Playing)
        {
            kitInput.specialize|=IsKeyPressed(KEY_Q);
            kitInput.secondary|=IsKeyPressed(KEY_X);
            // A tap of E picks up; held, it becomes the use key. With a load in the
            // hands E only takes ziplines: the load leaves by a throw, with the fire button.
            if(IsKeyPressed(KEY_E))
            {
                useHeld=0;
                useTap=!(me.loaded || me.holding>=0);
            }
            else if(IsKeyDown(KEY_E)) useHeld+=GetFrameTime();
            if (IsKeyReleased(KEY_E) && useTap && useHeld<kTapTime && me.motor.zip<0 && !me.loaded)
                kitInput.grab=true;
            if(!IsKeyDown(KEY_E)) useTap=false;
            kitInput.ping|=IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE);
            kitInput.cancel|=IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
            if(wheel!=0) kitInput.wheel=wheel<0 ? 1 : -1;
            for(int i=1;i<=3;++i)
            {
                if(IsKeyPressed(KEY_ONE+i-1)) kitInput.number=i;
            }
        }
        else
        {
            kitInput={};
            for(int i=0;i<kBuildCount;++i)
            {
                if(IsKeyPressed(KEY_ONE+i))
                {
                    // The class already chosen: its other weapon.
                    const auto &mine=session->state().fighters[size_t(session->localSlot())];
                    if(int(mine.wanted)==i) ui->armRequest=1-mine.arm;
                    else ui->buildRequest=i;
                }
            }
        }
    }
    else if(slot>=0)
    {
        for(int i=0;i<kStages;++i)
        {
            if(IsKeyPressed(KEY_ONE+i)) selectLatch=i;
        }
        if(wheel!=0)
        {
            Arsenal probe=s.fighters[size_t(slot)].arsenal;
            if(selectLatch>=0) probe.current=Weapon(selectLatch);
            selectLatch=int(probe.next(wheel<0?1:-1));
        }
    }
    // Mouse look happens every frame for responsiveness.
    Vector2 d = pointer::delta();
    float zoom = 1;
    if (session && session->localSlot() >= 0)
    {
        const auto &me = session->state().fighters[size_t(session->localSlot())];
        zoom = 1 + (spec(me.arsenal.current).aimZoom - 1) * aimBlend;
    }
    float k = .00042f * float(settings.sensitivity) * zoom;
    yaw = wrapAngle(yaw + d.x * k);
    pitch = std::clamp(pitch + d.y * k * (settings.invertY ? 1.f : -1.f), -1.5f, 1.5f);
}

void Application::cheer(float level)
{
    excitement = std::min(1.f, excitement + level * .5f);
    if (time - cheerTime > 2.2f || level >= 1)
    {
        cheerTime = time;
        audio->roar(.2f + .5f * level, .97f + .06f * level);
    }
}

void Application::gasp(float level)
{
    excitement = std::min(1.f, excitement + level * .3f);
    if (time - gaspTime > 3.5f && time - cheerTime > 1.2f)
    {
        gaspTime = time;
        audio->play2D(gfx::Cue::Gasp, .22f + .4f * level);
    }
}

void Application::warn(const std::string &text)
{
    if(feedback.warning!=text || time-feedback.warningTime>.65f)
        audio->play2D(gfx::Cue::Cancel,.46f);
    feedback.warning=text;
    feedback.warningTime=time;
}

Command Application::sampleInput(bool active)
{
    Command c;
    c.sequence = ++sequence;
    c.yaw = yaw;
    c.pitch = pitch;
    c.portalTurn = viewPortalTurn;
    // The moment on screen when the player pressed: kept from the last frame
    // drawn, since several ticks may run before the next one.
    if (blended && shownSeen > 0)
    {
        c.seen = uint32_t(std::lround(shownSeen * 4));
    }
    if (active)
    {
        c.forward = int8_t(IsKeyDown(KEY_W) - IsKeyDown(KEY_S));
        c.strafe = int8_t(IsKeyDown(KEY_D) - IsKeyDown(KEY_A));
        c.fire = fireLatch || IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        c.aim = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
        c.jump = jumpLatch;
        c.reload = reloadLatch;
        c.sprint=IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        c.select=int8_t(selectLatch);
        int slot=session->localSlot();
        auto &s=session->state();
        // Once on a cable the reach is spent: holding E does not take the next one.
        if(slot>=0 && s.fighters[size_t(slot)].motor.zip>=0) zipReach=0;
        c.zip=zipLatch || zipReach>0;
        if(slot>=0 && s.match.mode==GameMode::Heist && s.match.phase==Phase::Playing)
        {
            const auto &me=s.fighters[size_t(slot)];
            if(me.alive())
            {
                c.use=IsKeyDown(KEY_E) && useTap && useHeld>=kTapTime;
                feedback.usingKey=c.use;
                Gear old=kitInput.selected;
                kitInput.apply(c,me,fireLatch);
                feedback.healing=c.gear==Gear::Beam && c.ability;
                if(!kitInput.warning.empty()) warn(kitInput.warning);
                else if(c.grab && !me.loaded && !c.zip && me.motor.zip<0 && s.grabbable(slot,session->physics())<0 &&
                        s.interaction(session->map(),slot).task==Task::None)
                    warn("Acércate y mira al objeto");
                else if(c.use && me.loaded && time-feedback.warningTime>1.8f)
                    warn("Lanza la carga con clic izquierdo");
                if(c.arm>=0)
                {
                    const auto &b=spec(me.wanted);
                    warn(std::string("Al reaparecer: ")+spec(c.arm ? b.secondary : b.primary).name);
                    audio->play2D(gfx::Cue::Ready,.34f);
                }
                if(old!=kitInput.selected)
                {
                    feedback.gearTime=time;
                    feedback.lastGear=kitInput.selected;
                    if(!c.grenade && !c.gadget && !c.scan) audio->play2D(gfx::Cue::Aim,.44f,kitInput.selected==Gear::Weapon?.88f:1.28f);
                }
            }
        }
    }
    c.squad = int8_t(std::exchange(ui->squadRequest, -1));
    c.build = int8_t(std::exchange(ui->buildRequest, -1));
    if(ui->armRequest>=0) c.arm = int8_t(std::exchange(ui->armRequest, -1));
    if(!active) kitInput={};
    jumpLatch = reloadLatch = fireLatch = zipLatch = false;
    selectLatch = -1;
    return c;
}

// Somebody who plays with nobody at the keys, for the tests with two clients:
// walks, sprints, strafes, turns, jumps, aims, fires and reloads, away from
// walls and drops. Everything goes through ordinary commands.
Command Application::stroll()
{
    Command c = sampleInput(false);
    const auto &me = session->state().fighters[size_t(session->localSlot())];
    if (!me.alive())
    {
        return c;
    }
    const uint32_t beat = c.sequence % 960, turn = c.sequence / 960;
    const Vec3 eye = me.motor.position + Vec3{0, 2, 0};
    auto blocked = [&](float way) {
        const Vec3 ahead = eye + forwardFrom(way) * 9.f;
        return session->physics().raycast(eye, ahead).hit || !session->physics().raycast(ahead, ahead - Vec3{0, 7, 0}).hit;
    };
    const float side = turn % 2 ? 1.f : -1.f;
    yaw = std::remainder(yaw + side * (blocked(yaw) ? .075f : beat > 600 && beat < 680 ? .035f : .004f), 2 * kPi);
    pitch = .12f * std::sin(float(c.sequence) * .013f);
    c.yaw = yaw;
    c.pitch = pitch;
    const bool clear = !blocked(yaw);
    c.forward = int8_t(clear && (beat < 700 || beat > 780));
    c.sprint = c.forward && beat < 240;
    c.strafe = int8_t(!clear ? 0 : beat > 360 && beat < 460 ? 1 : beat > 460 && beat < 560 ? -1 : 0);
    c.jump = clear && (beat == 150 || beat == 420);
    c.aim = beat > 690 && beat < 800;
    c.fire = beat > 710 && beat < 770;
    c.reload = beat == 810;
    return c;
}

void Application::step(bool active, ai::Bot *pilot)
{
    auto *host = pilot ? dynamic_cast<HostSession *>(session.get()) : nullptr;
    if (range.on)
    {
        rangeDrive();
    }
    session->tick(proving.script ? *proving.script : host ? std::exchange(pilotSays, {}) : pilot ? stroll() : sampleInput(active));
    pilotAsks = true;
    if (range.on)
    {
        rangeKeep();
    }
    if (proving.on)
    {
        provingKeep();
    }
    if (session->ready())
    {
        hearRuins();
    }
    renderer->tickRagdolls();
    // Emit along the fixed-tick trajectory, regardless of render frame rate.
    for (const auto &p : session->state().projectiles)
    {
        switch (p.kind)
        {
        case Shell::Rocket:
            effects->rocketTrail(p.position, p.velocity, kTickDt);
            break;
        case Shell::Meteor:
            effects->meteorTrail(p.position, p.velocity, kTickDt);
            break;
        default:
            effects->shellTrail(p.position,
                                p.kind == Shell::Gas    ? Color{170, 255, 80, 200}
                                : p.kind == Shell::Fire ? Color{255, 150, 60, 220}
                                                        : Color{255, 230, 190, 200},
                                kTickDt);
        }
    }
    for (const auto &b : session->state().canisters)
    {
        if (b.status == CanisterStatus::Flying || b.status == CanisterStatus::Lit)
        {
            effects->shellTrail(b.position, {255, 170, 80, 230}, kTickDt);
        }
    }
    for (const auto &e : session->takeEvents())
    {
        if (host)
        {
            pilot->onEvent(host->simulation(), e);
        }
        present(e);
    }
    if(blended && session->localSlot()>=0 && session->state().match.mode==GameMode::Heist)
    {
        auto slot=size_t(session->localSlot());
        const auto &last=after.fighters[slot];
        const auto &now=session->state().fighters[slot];
        if(last.alive() && now.alive() && session->state().match.phase==Phase::Playing)
        {
            if(last.task!=Task::None && now.task==Task::None &&
               last.taskTicks>8 && last.taskTicks+5<taskDuration(last.task))
            {
                if(!feedback.usingKey)
                    warn("Acción cancelada al soltar E");
                else if(session->state().interaction(session->map(),int(slot)).task==Task::None)
                    warn("Objetivo fuera de alcance o no disponible");
                else warn("Acción interrumpida");
            }
            if(last.task==Task::None && now.task!=Task::None)
                audio->play2D(gfx::Cue::Ping,.34f,.78f);
            if((last.gadget>0 && now.gadget<=0) || (last.grenade>0 && now.grenade<=0) ||
               (last.scanner>0 && now.scanner<=0))
                audio->play2D(gfx::Cue::Ready,.22f);
        }
    }
    if (blended)
    {
        // The hosts react to the match itself: its start, the last minute, the winners.
        const auto &was = after.match, &now = session->state().match;
        const bool heistMatch = now.mode == GameMode::Heist;
        if (heistMatch && was.phase != Phase::Playing && now.phase == Phase::Playing)
        {
            audio->announce(gfx::Line::Start);
            cheer(.5f);
        }
        if (heistMatch && now.phase == Phase::Playing && was.heist.clock > 60 * kTickRate &&
            now.heist.clock <= 60 * kTickRate)
        {
            audio->announce(gfx::Line::Minute);
            excitement = std::max(excitement, .7f);
        }
        // The last ten seconds: a tock each second, sharper at the end, and the buzzer at zero.
        // Also when a transfer is about to win the match before the clock runs out.
        if (heistMatch && now.phase == Phase::Playing && now.finalTicks() < was.finalTicks())
        {
            const int before = (was.finalTicks() + kTickRate - 1) / kTickRate;
            const int left = (now.finalTicks() + kTickRate - 1) / kTickRate;
            if (left < before && left <= 10)
            {
                if (now.deciding() >= 0 && now.finalTicks() < now.heist.clock)
                {
                    // The transfer's own end is the payout: only the tocks here.
                    if (left > 0)
                    {
                        audio->play2D(gfx::Cue::Tick, left <= 3 ? .95f : .7f, left <= 3 ? 1.25f : 1.f);
                    }
                }
                else if (left > 0)
                {
                    audio->play2D(gfx::Cue::Tick, left <= 3 ? .95f : .7f, left <= 3 ? 1.25f : 1.f);
                }
                else
                {
                    audio->play2D(gfx::Cue::Arrive, 1.f, .7f);
                }
            }
        }
        // The countdown before the match: the same tock, and the chime at the start.
        if (was.phase == Phase::Countdown && now.phase == Phase::Countdown &&
            int(std::ceil(now.timer)) < int(std::ceil(was.timer)) && now.timer > 0)
        {
            audio->play2D(gfx::Cue::Tick, .8f);
        }
        if (was.winner < 0 && now.winner >= 0)
        {
            if (heistMatch)
            {
                const int team = session->state().fighters[size_t(now.winner)].squad;
                // The three recorded names belong to the Distrito teams.
                if (team < 3)
                    audio->announce(gfx::Line(int(gfx::Line::Win0) + team));
            }
            cheer(1.f);
        }
    }
    const bool live = session->state().match.phase == Phase::Playing ||
                      session->state().match.phase == Phase::Countdown;
    excitement = std::max(0.f, excitement - kTickDt * .12f);
    // Distrito has stands on its six sides: the murmur grows as the listener nears them.
    float nearness = 0;
    if (session->map().arena == Arena::Distrito)
    {
        const Vec3 at = heard;
        float out = 0;
        for (int k = 0; k < 3; k++)
        {
            const float a = float(k) * kPi / 3;
            out = std::max(out, std::abs(at.x * std::sin(a) + at.z * std::cos(a)));
        }
        nearness = std::clamp((out - 55) / 50, 0.f, 1.f);
    }
    else if (session->map().arena == Arena::Alameda)
    {
        const auto &land = session->map().terrain;
        const float side = .5f * float(land.columns - 1) * land.step - std::abs(heard.x);
        const float end = .5f * float(land.rows - 1) * land.step - std::abs(heard.z);
        nearness = std::clamp(1.f - std::min(side, end) / 68.f, 0.f, 1.f);
    }
    audio->crowd(live, excitement, nearness);
    beforeSeen = blended ? afterSeen : session->viewTick();
    afterSeen = session->viewTick();
    before = blended ? std::move(after) : session->state();
    after = session->state();
    blended = true;
    int me = session->localSlot();
    if (me >= 0)
    {
        const auto &self = session->state().fighters[size_t(me)];
        // React to the predicted crossing, not to the later reliable audio
        // event. The server may confirm the same turn several frames later.
        if (viewPortalTurn != self.portalTurn)
        {
            viewPortalTurn = self.portalTurn;
            yaw = wrapAngle(yaw + kPi);
            eyeValid = false;
        }
        eyePrevious = eyeCurrent;
        eyeCurrent = self.eye();
        if (!eyeValid || distance(eyePrevious, eyeCurrent) > 6.f)
        {
            eyePrevious = eyeCurrent;
            eyeValid = true;
        }
    }
}

void Application::blendView(float alpha)
{
    if (blended)
    {
        blendAlpha = std::clamp(alpha, 0.f, 1.f);
        blendStates(before, after, blendAlpha, kTickDt, shown);
        // With vertical sync this frame reaches the screen one frame later:
        // that is the picture the player reacts to.
        const double onScreen = std::min(2.0, double(GetFrameTime()) / double(kTickDt));
        shownSeen = beforeSeen + (afterSeen - beforeSeen) * double(blendAlpha) - onScreen;
    }
}

void Application::present(const GameEvent &e)
{
    const auto &s = session->state();
    int me = session->localSlot();
    auto fighter = [&](int i) -> const Fighter * {
        return i >= 0 && i < kMaxPlayers ? &s.fighters[size_t(i)] : nullptr;
    };
    switch (e.type)
    {
    case EventType::Shot: {
        const Fighter *f = fighter(e.actor);
        if (!f)
        {
            break;
        }
        Weapon w = Weapon(e.detail);
        Vec3 fwd = forwardFrom(f->yaw, f->pitch), right = rightFrom(f->yaw), upv = right.cross(fwd);
        bool local = e.actor == me;
        Vec3 muzzle = local ? e.a + fwd * .75f + right * .17f - upv * .16f : e.a + fwd * .9f + right * .3f - upv * .4f;
        if (const auto tip = local && !spectator ? matchPresentation.weapon.muzzle() : std::nullopt)
        {
            muzzle = e.a + *tip;
        }
        effects->muzzle(muzzle, fwd, w == Weapon::Rocket || w == Weapon::Sniper);
        if (w == Weapon::Shotgun)
        {
            // Only the middle of the blast travels: the rest is for show.
            const float reach = std::min(14.f, distance(e.a, e.b));
            for (int i = 0; i < 6; i++)
            {
                float a = float(i) * kPi / 3 + e.b.x;
                Vec3 way = fwd + (right * std::cos(a) + upv * std::sin(a)) * (.035f + .015f * float(i % 3));
                auto hit = session->physics().raycast(e.a, e.a + way * (reach + 4));
                effects->tracer(muzzle, hit.hit ? hit.point : e.a + way * (reach + 4), false);
                if (hit.hit)
                {
                    effects->impact(hit.point, hit.normal);
                }
            }
        }
        if (w != Weapon::Rocket)
        {
            effects->tracer(muzzle, e.b, w == Weapon::Sniper);
            // Stopped by a dome: the round glances off its skin.
            for (const auto &d : session->state().devices)
            {
                if (e.value == 0 && d.kind == DeviceKind::Dome && std::abs(distance(d.position, e.b) - kit::domeRadius) < .2f)
                {
                    const Vec3 normal = (e.b - d.position).normalized(), in = (e.b - e.a).normalized();
                    const Vec3 out = (in - normal * (2 * in.dot(normal))).normalized();
                    effects->tracer(e.b, e.b + out * 7.f, false);
                    effects->impact(e.b, normal);
                    effects->wave(e.b, normal, .9f, {150, 230, 255, 230}, .3f);
                    audio->play(gfx::Cue::Ricochet, e.b, local ? .55f : .8f);
                    break;
                }
            }
            if (e.value == 1)
            {
                Vec3 dir = (e.b - e.a).normalized();
                auto hit = session->physics().raycast(e.a, e.b + dir * .2f);
                effects->impact(e.b, hit.hit ? hit.normal : dir * -1.f);
            }
        }
        audio->play(shootCue(w), e.a, local ? .7f : 1.f);
        if (local)
        {
            matchPresentation.weapon.fired(w);
            viewKick += spec(w).recoil;
            if (w == Weapon::Rocket || w == Weapon::Shotgun)
            {
                effects->addShake(.25f);
            }
        }
        break;
    }
    case EventType::Hit:
        effects->hit(e.a, e.b, (e.detail & 0x80) != 0);
        if (e.actor == me && e.target != me)
        {
            hitMarker = .25f;
            if(e.target!=feedback.damageTarget || time-feedback.damageNumberTime>.65f)
                feedback.damageNumber=0;
            feedback.damageTarget=e.target;
            feedback.damageNumber+=e.value;
            feedback.damageNumberTime=time;
            // The top bit of the detail marks a shot to the head.
            const bool head = (e.detail & 0x80) != 0;
            if (head)
            {
                feedback.headTime = time;
                audio->play2D(gfx::Cue::HitHead, .72f);
            }
            else
            {
                audio->play2D(gfx::Cue::HitMarker, .55f, e.value >= 40 ? .82f : 1.f);
            }
        }
        if (e.target == me)
        {
            if (const auto *victim = fighter(me))
            {
                Vec3 source = (e.b - victim->eye()).flat();
                if (source.lengthSq() > .1f && e.b.lengthSq() > .01f)
                {
                    feedback.damageYaw = yawTowards(source);
                    feedback.damageTime = time;
                }
            }
            hurt = std::min(1.f, hurt + float(e.value) / 60.f);
            effects->addShake(std::min(.5f, float(e.value) / 150.f));
        }
        break;
    case EventType::Kill:
        if (fighter(e.target))
        {
            renderer->fall(e.target, e.b);
        }
        if (!fighter(e.actor) || !fighter(e.target))
        {
            break;
        }
        kills.push_back({e.actor, e.target, Weapon(e.detail), time, fighter(e.actor)->name, fighter(e.target)->name});
        while (kills.size() > 6)
        {
            kills.pop_front();
        }
        audio->play(gfx::Cue::Death, e.a + Vec3{0, 2, 0});
        cheer(e.actor == me ? .45f : .2f);
        // The pilot comes apart in the colour of the squad, and into coins in Atraco.
        effects->eliminate(e.a, gfx::skinColor(fighter(e.target)->skin));
        if (s.match.mode == GameMode::Heist)
        {
            effects->cash(e.a, gfx::skinColor(fighter(e.target)->skin));
        }
        if (e.actor == me && e.target != me)
        {
            ++feedback.streak;
            feedback.multi = time - feedback.killTime <= 3.f ? feedback.multi + 1 : 1;
            feedback.killTime = time;
            feedback.defeated = fighter(e.target)->name;
            audio->play2D(gfx::Cue::Elimination, .7f, 1.f + .06f * float(std::min(4, feedback.multi) - 1));
            if (feedback.multi >= 2)
            {
                audio->announce(feedback.multi == 2   ? gfx::Line::Double
                                : feedback.multi == 3 ? gfx::Line::Triple
                                                      : gfx::Line::Rampage);
                cheer(.8f);
            }
            if (s.match.carrying(me))
            {
                notice = 1.6f;
                noticeText = "NÚCLEO ENFRIADO   +" + std::to_string(core::carrierPoints);
            }
        }
        break;
    case EventType::Explosion: {
        effects->explosion(e.a, e.b);
        renderer->blast(e.a);
        gasp(.35f);
        audio->play(gfx::Cue::Explosion, e.a);
        if (me >= 0)
        {
            float d = distance(e.a, s.fighters[size_t(me)].eye());
            effects->addShake(std::clamp(1.2f - d / 25.f, 0.f, 1.f));
        }
        break;
    }
    case EventType::Pickup: {
        auto kind = PickupKind(e.detail);
        bool charge = s.match.mode == GameMode::Arsenal && kind != PickupKind::Health;
        effects->pickup(e.a + Vec3{0, 1.3f, 0}, gfx::pickupColor(charge ? PickupKind::Assault : kind));
        audio->play(kind == PickupKind::Health ? gfx::Cue::Health : gfx::Cue::Pickup, e.a);
        if (e.actor == me)
        {
            notice = 1.6f;
            noticeText = charge ? "MUNICIÓN COMPLETA" : pickupName(kind);
        }
        break;
    }
    case EventType::Launch:
        effects->boost(e.a);
        effects->spawnFlash(e.a, {50, 245, 236, 255});
        audio->play(gfx::Cue::Launch, e.a);
        break;
    case EventType::Portal:
        effects->spawnFlash(e.a, {175, 72, 255, 255});
        effects->spawnFlash(e.b, {199, 123, 255, 255});
        audio->play(gfx::Cue::Portal, e.a, .64f, .85f);
        if (e.actor == me)
        {
            audio->play2D(gfx::Cue::Portal, .8f);
        }
        else
        {
            audio->play(gfx::Cue::Portal, e.b);
        }
        break;
    case EventType::Jump:
        if (e.detail)
        {
            effects->boost(e.a, e.b);
            if (e.detail == 2)
            {
                audio->play(gfx::Cue::Launch, e.a, .62f, 1.48f);
            }
        }
        audio->play(gfx::Cue::Jump, e.a, e.actor == me ? .45f : .8f, e.detail ? 1.15f : 1.f);
        break;
    case EventType::Land:
        if (e.actor == session->localSlot())
        {
            landDip = std::min(.45f, landDip + float(e.value) * .018f);
        }
        if (e.value > 8)
        {
            effects->landing(e.a, float(e.value));
            audio->play(gfx::Cue::Footstep, e.a, std::min(1.f, float(e.value) / 25.f), .8f);
        }
        break;
    case EventType::Reload:
        if (e.value == 0)
        {
            // One's own is heard from the pieces as they move: renderFrame.
            const bool own = e.actor == me && !spectator && gfx::movesOf(e.detail);
            if (const Fighter *f = own ? nullptr : fighter(e.actor))
            {
                audio->play(reloadCue(Weapon(e.detail)), f->eye(), e.actor == me ? .8f : 1.f);
            }
        }
        break;
    case EventType::Spawn:
        effects->spawnFlash(e.a, gfx::skinColor(fighter(e.actor) ? fighter(e.actor)->skin : e.actor));
        if (e.actor == me)
        {
            audio->play2D(gfx::Cue::Arrive, .75f);
            yaw = s.fighters[size_t(me)].yaw;
            viewPortalTurn = s.fighters[size_t(me)].portalTurn;
            pitch = 0;
            feedback = {};
            hitMarker = hurt = notice = 0;
            kitInput={};
            aimBlend = viewKick = landDip = sprintBlend=speedKick=0;
            eyeValid = false;
        }
        break;
    case EventType::Core:
        presentCore(e);
        break;
    case EventType::Heist:
        presentHeist(e);
        break;
    case EventType::Kit:
        presentKit(e);
        break;
    case EventType::Panel: {
        // The renderer throws the pieces and the dust: see gfx::City.
        const float size = std::min(1.f, .35f + .06f * float(e.detail));
        audio->play(gfx::Cue::Crumble, e.a, size, 1.25f - .35f * size);
        if (e.detail > 5)
        {
            renderer->blast(e.a);
        }
        if (me >= 0)
        {
            float near = 1 - distance(e.a, s.fighters[size_t(me)].eye()) / 26.f;
            effects->addShake(std::clamp(near * size, 0.f, .6f));
        }
        break;
    }
    case EventType::Round:
        notice = 3;
        noticeText = "FIN DE LA RONDA";
        break;
    }
}

void Application::presentCore(const GameEvent &e)
{
    const auto &s = session->state();
    const int me = session->localSlot();
    auto say = [&](std::string text, float seconds = 2.2f) {
        notice = seconds;
        noticeText = std::move(text);
    };
    const Vec3 heart = e.a + Vec3{0, 1.75f, 0};
    const Color tone = gfx::coreColor(0);
    switch (CoreEvent(e.detail))
    {
    case CoreEvent::Moved:
        audio->play(gfx::Cue::Portal, heart, .7f, .7f);
        break;
    case CoreEvent::Ready:
        effects->spawnFlash(e.a, tone);
        audio->play(gfx::Cue::Launch, heart, 1.f, .8f);
        say("EL NÚCLEO ESTÁ LIBRE");
        break;
    case CoreEvent::Dropped:
        effects->pickup(heart, tone);
        audio->play(gfx::Cue::Portal, heart, .9f, 1.3f);
        say(e.target == me && me >= 0 ? "NÚCLEO ARREBATADO   +" + std::to_string(core::stealPoints) : "NÚCLEO SUELTO");
        break;
    case CoreEvent::Taken:
        effects->pickup(heart, tone);
        coreBeep = 0;
        if (e.actor == me)
        {
            audio->play2D(gfx::Cue::Pickup, .9f, .8f);
            say("TIENES EL NÚCLEO");
        }
        else if (e.actor >= 0)
        {
            audio->play(gfx::Cue::Pickup, heart, 1.f, .8f);
            say(s.fighters[size_t(e.actor)].name + " TIENE EL NÚCLEO");
        }
        break;
    case CoreEvent::Detonated:
        effects->coreBlast(e.a);
        renderer->blast(e.a);
        audio->play(gfx::Cue::Explosion, e.a, 1.f, .62f);
        audio->play(gfx::Cue::Explosion, e.a, .8f, 1.1f);
        if (me >= 0)
        {
            effects->addShake(std::clamp(1.5f - distance(e.a, s.fighters[size_t(me)].eye()) / 32.f, 0.f, 1.f));
        }
        say("NÚCLEO SOBRECARGADO");
        break;
    }
}

void Application::presentHeist(const GameEvent &e)
{
    const auto &s = session->state();
    const int me = session->localSlot();
    const int squad = me >= 0 ? s.fighters[size_t(me)].squad : -1;
    // Global events get a separate short history. A simultaneous update
    // on B must not overwrite the local player's confirmation on A.
    const bool route=e.target>=0 && e.target<heist::loots && HeistEvent(e.detail)!=HeistEvent::Revived;
    const auto prefix=route ? std::string(1,char('A'+e.target))+"   /   " : std::string{};
    auto say = [&](std::string text, float seconds = 2.4f) {
        bool local=e.actor==me && me>=0;
        auto event=HeistEvent(e.detail);
        if(local || (event==HeistEvent::Revived && e.target==me) || event==HeistEvent::Overtime ||
           (event==HeistEvent::Paid && e.value==squad))
        {
            notice=seconds;
            noticeText=prefix+text;
        }
        else
        {
            auto &list=feedback.updates;
            list[2]=std::move(list[1]);
            list[1]=std::move(list[0]);
            list[0]={prefix+text,time,event==HeistEvent::Vault ? Color{255,196,70,255} :
                      gfx::skinColor(heist::skins[std::clamp(int(e.value),0,s.match.heist.squads - 1)])};
        }
    };
    auto name = [&](int slot) {
        return slot == me ? std::string("TÚ") : slot >= 0 ? s.fighters[size_t(slot)].name : std::string();
    };
    const int group = std::clamp(int(e.value), 0, s.match.heist.squads - 1);
    const std::string team = std::string(heist::names[group]);
    const Color gold{255, 196, 70, 255}, tone = gfx::skinColor(heist::skins[group]);
    const bool ours = group == squad, mine = e.actor == me && me >= 0;
    switch (HeistEvent(e.detail))
    {
    case HeistEvent::Vault:
        audio->announce(gfx::Line::Vault);
        effects->spawnFlash(e.a + Vec3{0, 2.6f, 0}, gold);
        audio->play2D(gfx::Cue::Portal, .6f, .8f);
        say("CAJA FUERTE LOCALIZADA");
        break;
    case HeistEvent::Opened:
        audio->announce(gfx::Line::Opened);
        cheer(.4f);
        effects->cash(e.a, gold);
        audio->play(gfx::Cue::VaultOpen, e.a);
        say(mine ? "CAJA FUERTE ABIERTA" : team + " ABRE LA CAJA FUERTE");
        break;
    case HeistEvent::Taken:
        // The host keeps quiet for the loot changing hands: it happens all the time.
        effects->pickup(e.a, gold);
        if (mine)
        {
            audio->play2D(gfx::Cue::Pickup, .9f, .8f);
            say("BOTÍN RECOGIDO   /   ENTRA EN UNA ESTACIÓN", 2.2f);
        }
        else
        {
            audio->play(gfx::Cue::Pickup, e.a, 1.f, .8f);
            say(ours ? name(e.actor) + " LLEVA EL BOTÍN" : team + " TIENE EL BOTÍN");
        }
        break;
    case HeistEvent::Dropped:
        gasp(.6f);
        effects->pickup(e.a, gold);
        audio->play(gfx::Cue::Portal, e.a, .9f, 1.3f);
        say("BOTÍN EN EL SUELO");
        break;
    case HeistEvent::Thrown:
        audio->play(gfx::Cue::Throw, e.a);
        break;
    case HeistEvent::Deposited:
    case HeistEvent::Stolen: {
        const bool stolen = HeistEvent(e.detail) == HeistEvent::Stolen;
        audio->announce(stolen ? gfx::Line::Stolen : gfx::Line::Deposit);
        stolen ? gasp(.9f) : cheer(.4f);
        effects->cash(e.a, tone);
        audio->play(gfx::Cue::Deposit, e.a);
        if (stolen)
        {
            // Your transfer taken from you sounds the alarm wherever you are.
            audio->play2D(gfx::Cue::Steal, ours ? .45f : .7f, ours ? 1.15f : 1.f);
        }
        else
        {
            audio->play2D(gfx::Cue::Ready, .4f, ours ? 1.f : .75f);
        }
        say(ours ? "DEFENDED LA TRANSFERENCIA"
                 : team + (stolen ? " ROBA LA TRANSFERENCIA" : " INICIA LA TRANSFERENCIA"),
            3);
        break;
    }
    case HeistEvent::Paid:
        effects->cashout(e.a, tone);
        audio->play(gfx::Cue::Payout, e.a);
        audio->play(gfx::Cue::Fanfare, e.a, .9f);
        audio->announce(gfx::Line::Paid);
        cheer(1.f);
        audio->play2D(gfx::Cue::Payout, ours ? .8f : .35f, ours ? 1.f : .8f);
        if (ours)
        {
            audio->play2D(gfx::Cue::Fanfare, .6f, 1.06f);
        }
        cashoutTime = time;
        cashoutAmount = int(e.b.x) > 0 ? int(e.b.x) : heist::lootValue;
        cashoutSquad = group;
        break;
    case HeistEvent::Show:
        audio->play2D(gfx::Cue::Fanfare, .8f);
        audio->announce(gfx::Line(int(gfx::Line::Show1) + std::clamp(int(e.value) - 1, 0, 4)));
        cheer(.7f);
        break;
    case HeistEvent::Overtime:
        audio->play2D(gfx::Cue::Fanfare, .8f, .84f);
        audio->announce(gfx::Line::Overtime);
        cheer(.8f);
        say("TIEMPO AÑADIDO    /    LA ÚLTIMA TRANSFERENCIA DECIDE", 4);
        break;
    case HeistEvent::Wiped:
        audio->play2D(gfx::Cue::Death, .55f, ours ? .7f : 1.3f);
        if (group < 3)
            audio->announce(gfx::Line(int(gfx::Line::Wiped0) + group));
        cheer(.9f);
        say(ours ? "TU ESCUADRA HA CAÍDO" : team + "  ¡ELIMINADOS!");
        break;
    case HeistEvent::Revived:
        effects->spawnFlash(e.a, tone);
        audio->play(gfx::Cue::Revive, e.a);
        if (e.target == me && me >= 0)
        {
            say(name(e.actor) + " TE HA REANIMADO");
            audio->announce(gfx::Line::Revived);
            effects->addShake(.2f);
            hurt = 0;
            eyeValid = false;
            pitch = 0;
        }
        else if (mine)
        {
            say("HAS REANIMADO A " + name(e.target));
        }
        break;
    }
}

void Application::presentKit(const GameEvent &e)
{
    const auto &s = session->state();
    const int me = session->localSlot();
    const bool mine = e.actor == me && me >= 0;
    const Color tone = e.actor >= 0 ? gfx::skinColor(s.fighters[size_t(e.actor)].skin) : WHITE;
    const float volume = mine ? .6f : .9f;
    switch (KitEvent(e.detail))
    {
    case KitEvent::Dash:
        if(mine) speedKick=1;
        effects->boost(e.a, e.b.normalized());
        effects->wave(e.a + Vec3{0, 1.2f, 0}, e.b.lengthSq() > .1f ? e.b.normalized() : Vec3{0, 1, 0}, 1.6f, tone, .35f);
        audio->play(gfx::Cue::Launch, e.a, volume, 1.7f);
        break;
    case KitEvent::Charge:
        // The heavy's charge: a roar, the camera punching forward, speed lines.
        if(mine)
        {
            speedKick=1;
            dashFx=1;
            dashDir=e.b;
        }
        effects->boost(e.a, e.b.normalized());
        audio->play(gfx::Cue::Launch, e.a, volume, .62f);
        audio->play(gfx::Cue::Fury, e.a, mine ? .5f : .6f);
        break;
    case KitEvent::Cloak:
        effects->spawnFlash(e.a, {120, 235, 255, 160});
        audio->play(gfx::Cue::Portal, e.a, mine ? .6f : .4f, 1.5f);
        break;
    case KitEvent::Pad:
        audio->play(gfx::Cue::ReloadRocket, e.a, volume);
        effects->wave(e.a + Vec3{0, .2f, 0}, {0, 1, 0}, 2.2f, {90, 235, 255, 220});
        break;
    case KitEvent::Dome:
        audio->play(gfx::Cue::ShieldUp, e.a, 1.f);
        effects->wave(e.a + Vec3{0, .2f, 0}, {0, 1, 0}, kit::domeRadius, tone);
        break;
    case KitEvent::DomeDown:
        audio->play(gfx::Cue::ShieldDown, e.a, 1.f);
        effects->wave(e.a + Vec3{0, 1, 0}, {0, 1, 0}, kit::domeRadius * 1.3f, {255, 255, 255, 190}, .4f);
        break;
    case KitEvent::Lob:
        audio->play(gfx::Cue::Jump, e.a, volume, .75f);
        break;
    case KitEvent::Grab:
        audio->play(gfx::Cue::Pickup, e.a, volume, .7f);
        if (mine)
        {
            notice = 2;
            noticeText = e.target >= 0 ? "LLEVAS A TU COMPAÑERO    /    CLIC PARA LANZAR" : "CLIC PARA LANZAR EL BIDÓN";
        }
        break;
    case KitEvent::Toss:
        audio->play(gfx::Cue::Jump, e.a, volume, .6f);
        break;
    case KitEvent::Bounce:
        effects->wave(e.a + Vec3{0, .3f, 0}, {0, 1, 0}, 2.8f, {90, 235, 255, 230}, .4f);
        audio->play(gfx::Cue::Bounce, e.a, 1.f);
        break;
    case KitEvent::Burst: {
        const bool fire = DeviceKind(e.value) == DeviceKind::Fire;
        audio->play(gfx::Cue::Ignition, e.a, 1.f, fire ? 1.f : 1.45f);
        effects->wave(e.a + Vec3{0, .3f, 0}, {0, 1, 0}, fire ? kit::fireRadius : kit::gasRadius,
                      fire ? Color{255, 150, 60, 230} : Color{170, 240, 80, 200});
        break;
    }
    case KitEvent::Contact:
        if(me>=0 && e.target>=0 && e.value==s.fighters[size_t(me)].squad)
            feedback.contacts[size_t(e.target)]={e.a,time};
        break;
    case KitEvent::Ping:
        if(me>=0 && e.actor>=0 && e.value==s.fighters[size_t(me)].squad)
        {
            feedback.pings[size_t(e.actor)]={e.a,time};
            audio->play2D(gfx::Cue::Ping,.5f,mine?1.f:1.18f);
        }
        break;
    case KitEvent::Scan:
        effects->wave(e.a-Vec3{0,2,0},{0,1,0},kit::scannerRange,tone,.83f);
        if(mine || s.allied(me,e.actor))
        {
            audio->play2D(gfx::Cue::Scan,mine?.72f:.38f);
            if(mine)
            {
                notice=2.f;
                noticeText=e.value==0?"ESCÁNER   /   SIN CONTACTOS":
                    std::to_string(e.value)+(e.value==1?" CONTACTO MARCADO":" CONTACTOS MARCADOS");
            }
        }
        break;
    case KitEvent::Ram:
        effects->landing(e.a, 22);
        audio->play(gfx::Cue::Explosion, e.a, .6f, 1.8f);
        if (mine || e.target == me)
        {
            effects->addShake(.5f);
        }
        break;
    }
}

// Clicks while a machine is being worked on, so it can be heard from the
// next room, and a countdown for the end of a transfer.
void Application::heistAlarm(float dt)
{
    const auto &s = session->state();
    // The transfer that is about to end, if any.
    const auto &loot = s.match.heist.loot;
    auto left = [](const Loot &l) { return l.status == LootStatus::Transfer ? int(l.timer) : 1 << 20; };
    const auto &h = left(loot[0]) <= left(loot[1]) ? loot[0] : loot[1];
    if (s.match.mode != GameMode::Heist || s.match.phase != Phase::Playing)
    {
        workBeep = 0;
        return;
    }
    int slot=session->localSlot();
    if(slot>=0)
    {
        const auto &self=s.fighters[size_t(slot)];
        int attack=-1;
        bool healing=self.beam>=0;
        for(const auto &p:s.fighters)
        {
            if(!p.alive()) continue;
            if(p.beam==slot) healing=true;
            if(p.task==Task::Station && p.squad!=self.squad && loot[p.box].owner==self.squad)
                attack=p.box;
        }
        if(attack>=0 && attack!=robbing)
            audio->play2D(gfx::Cue::Alert,.76f);
        robbing=attack;
        // Any station being robbed sounds an alarm for as long as it lasts:
        // all over when it is our cashout, from the station otherwise.
        int robbed=-1;
        for(const auto &p:s.fighters)
            if(p.alive() && p.task==Task::Station) robbed=p.box;
        if(robbed<0) alarmClock=0;
        else if((alarmClock-=dt)<=0)
        {
            alarmClock=gfx::kAlarmCycle;
            if(loot[size_t(robbed)].owner==self.squad) audio->play2D(gfx::Cue::Alarm,.5f);
            else audio->play(gfx::Cue::Alarm,loot[size_t(robbed)].position,1.f);
        }
        // The healing beam is silent: the glow and the health bar say enough.
        (void)healing;
    }
    float progress = 0;
    Vec3 where = h.position;
    for (const auto &f : s.fighters)
    {
        if (f.active && f.alive() && (f.task == Task::Vault || f.task == Task::Station))
        {
            float k = float(f.taskTicks) / float(taskDuration(f.task));
            if (k >= progress)
            {
                progress = std::max(k, .01f);
                where = f.motor.position + Vec3{0, 1.5f, 0};
            }
        }
    }
    const bool ending = h.status == LootStatus::Transfer && h.timer < 8 * kTickRate;
    if (progress <= 0 && !ending)
    {
        workBeep = 0;
        return;
    }
    workBeep -= dt;
    if (workBeep > 0)
    {
        return;
    }
    if (progress > 0)
    {
        workBeep = std::lerp(.42f, .13f, progress);
        audio->play(gfx::Cue::Beep, where, .75f, .7f + .6f * progress);
    }
    else
    {
        float urgency = 1 - float(h.timer) / (8 * kTickRate);
        workBeep = std::lerp(.9f, .25f, urgency);
        audio->play(gfx::Cue::Beep, where, 1.f, 1.05f + .35f * urgency);
    }
}

// A beep that quickens with heat, from wherever the carrier is.
void Application::coreAlarm(float dt)
{
    const auto &m = session->state().match;
    if (m.mode != GameMode::Core || m.phase != Phase::Playing || m.core.carrier < 0 || m.core.heatRatio() < .45f)
    {
        coreBeep = 0;
        return;
    }
    coreBeep -= dt;
    if (coreBeep > 0)
    {
        return;
    }
    float urgency = (m.core.heatRatio() - .45f) / .55f;
    coreBeep = std::lerp(.82f, .13f, urgency);
    float pitch = 1.15f + .75f * urgency;
    if (m.core.carrier == session->localSlot())
    {
        audio->play2D(gfx::Cue::Beep, .3f + .35f * urgency, pitch * .8f);
    }
    else
    {
        audio->play(gfx::Cue::Beep, session->state().fighters[size_t(m.core.carrier)].eye(), .7f, pitch * .8f);
    }
}

void Application::footsteps(float dt)
{
    const auto &s = session->state();
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &f = s.fighters[size_t(i)];
        float speed = f.motor.velocity.flat().length();
        if (!f.alive() || !f.motor.grounded || speed < 4)
        {
            stepTimers[size_t(i)] = 0;
            continue;
        }
        stepTimers[size_t(i)] -= dt * speed / tuning::runSpeed;
        if (stepTimers[size_t(i)] <= 0)
        {
            stepTimers[size_t(i)] = .3f;
            audio->play(gfx::Cue::Footstep, f.motor.position, i == session->localSlot() ? .25f : .5f,
                        .9f + .2f * float((i * 7 + int(time * 10)) % 3) / 2);
        }
    }
}

float Application::verticalFov(float horizontal) const
{
    float aspect = float(GetScreenWidth()) / float(std::max(1, GetScreenHeight()));
    return 2 * std::atan(std::tan(radians(horizontal) * .5f) / aspect) * RAD2DEG;
}

Camera3D Application::matchCamera(float alpha) const
{
    const auto &s = drawn();
    int me = session->localSlot();
    Camera3D cam{};
    cam.up = {0, 1, 0};
    cam.projection = CAMERA_PERSPECTIVE;
    const auto &f = s.fighters[size_t(me)];
    float zoom = 1 + (spec(f.arsenal.current).aimZoom - 1) * aimBlend;
    // A sharp punch of the field of view at the dash, then a slow release.
    const float punch = dashFx * dashFx * 16.f;
    float rush=settings.reducedMotion ? 0.f : (sprintBlend*6.f+speedKick*5.f+punch)*(1-aimBlend);
    cam.fovy = verticalFov(float(settings.fov)+rush) * zoom;
    if (!f.alive())
    {
        // Death camera: a slow orbit round the pilot's own figure, which sits
        // in the upper half of the screen, clear of the class cards below.
        float a = time * .3f;
        // In Atraco the fallen are figures where they stand; elsewhere a body tumbles.
        const Vec3 figure = f.motor.position + Vec3{0, 1, 0};
        Vec3 at = s.match.mode == GameMode::Heist ? figure : renderer->followBody(me, figure);
        Vec3 from = at + Vec3{std::sin(a) * 6.5f, 3.4f, std::cos(a) * 6.5f};
        auto hit = session->physics().raycast(at, from);
        if (hit.hit)
        {
            from = at + (from - at).normalized() * std::max(1.f, hit.distance - .4f);
        }
        cam.position = rv(from);
        // Aim below it by the same share of the distance, so it keeps its place on screen.
        cam.target = rv(at - Vec3{0, 3.f * distance(from, at) / 7.34f, 0});
        return cam;
    }
    Vec3 eye = eyeValid ? lerp(eyePrevious, eyeCurrent, alpha) : f.eye();
    eye.y -= landDip;
    float shake = settings.reducedMotion ? 0.f : effects->shakeAmount();
    float sy = shake * shake * .03f * std::sin(time * 61), sp = shake * shake * .03f * std::sin(time * 47 + 1);
    Vec3 fwd = forwardFrom(yaw + sy, std::clamp(pitch + viewKick + sp, -1.55f, 1.55f));
    cam.position = rv(eye);
    cam.target = rv(eye + fwd);
    Vec3 side = fwd.cross({0, 1, 0}).normalized();
    cam.up = rv(side.cross(fwd) * std::cos(roll) + side * std::sin(roll));
    return cam;
}

Camera3D Application::menuCamera() const
{
    // A slow dolly on the west balcony. Keep the hero on node 27 and
    // compose the right side of the frame independently of the aspect ratio.
    float a = settings.reducedMotion ? 0.f : std::sin(time * .195f);
    Camera3D cam{};
    float azimuth = .946f + .039f * a;
    float aspect = float(GetScreenWidth()) / std::max(1, GetScreenHeight());
    float setback = std::max(0.f, 1.71f - aspect) * 1.37f;
    Vec3 centre = gfx::heroStand(map->arena) + Vec3{0, 2.65f, 0};
    Vec3 at = centre - forwardFrom(azimuth) * (2.68f + .16f * a + setback) -
              rightFrom(azimuth) * (1.02f * std::clamp(aspect, 1.3f, 1.92f));
    cam.position = rv(at);
    cam.target = rv(at + forwardFrom(azimuth, .326f));
    cam.up = {0, 1, 0};
    cam.fovy = 69;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

gfx::Frame Application::frameFor(const Camera3D &camera, float dt) const
{
    gfx::Frame f;
    f.camera = camera;
    f.time = time;
    f.aimBlend = aimBlend;
    f.reducedMotion = settings.reducedMotion;
    f.dt = dt;
    f.colliders = debug;
    f.viewModel = !spectator;
    if (session && session->ready())
    {
        f.state = &drawn();
        f.alpha = blendAlpha;
        f.map = &session->map();
        f.physics = &session->physics();
        f.local = session->localSlot();
        if (f.local >= 0)
        {
            const auto &me = f.state->fighters[size_t(f.local)];
            f.scoped = me.arsenal.current == Weapon::Sniper && aimBlend > .8f;
            f.damage = hurt;
        }
    }
    else
    {
        f.map = map.get();
        f.physics = menuPhysics.get();
    }
    return f;
}

HudInfo Application::hudFor(const Camera3D &camera) const
{
    HudInfo h;
    h.state = &drawn();
    h.map = &session->map();
    h.physics = &session->physics();
    h.local = session->localSlot();
    h.camera = camera;
    h.time = time;
    h.ping = session->ping();
    h.hosting = session->hosting();
    h.online = session->online();
    h.hitMarker = hitMarker;
    h.hurt = hurt;
    h.notice = notice;
    h.noticeText = noticeText;
    h.cashoutTime = cashoutTime;
    h.dash = settings.reducedMotion ? 0.f : dashFx;
    h.cashoutAmount = cashoutAmount;
    h.cashoutSquad = cashoutSquad;
    h.feedback = feedback;
    h.kills = &kills;
    h.debug = debug;
    h.session = session.get();
    const auto &me = h.state->fighters[size_t(h.local)];
    h.scoped = me.arsenal.current == Weapon::Sniper && aimBlend > .8f;
    const auto &w = spec(me.arsenal.current);
    float moving = std::min(1.f, me.motor.velocity.flat().length() / tuning::runSpeed);
    float cone = (me.aiming ? w.aimedSpread : w.spread) * (1 + moving * (me.motor.grounded ? .6f : 1.5f));
    h.spread = cone * 720.f / (2 * std::tan(radians(camera.fovy) * .5f)) + viewKick * 300;
    return h;
}

void Application::updatePresentation(float dt)
{
    audio->update();
    effects->update(dt);
    hitMarker = std::max(0.f, hitMarker - dt);
    hurt = std::max(0.f, hurt - dt * .8f);
    notice = std::max(0.f, notice - dt);
    viewKick *= std::exp(-dt * 9);
    landDip *= std::exp(-dt * 7);
    float rollTarget = 0;
    float running=0;
    speedKick*=std::exp(-dt*6.5f);
    if (session && session->ready() && session->localSlot() >= 0)
    {
        const auto &me = session->state().fighters[size_t(session->localSlot())];
        if (me.alive() && me.motor.grounded)
        {
            running=me.motor.sprinting?1.f:0.f;
            // Lean a little into strafes.
            rollTarget = -me.motor.velocity.dot(rightFrom(yaw)) / tuning::runSpeed * .012f;
        }
    }
    sprintBlend=std::lerp(sprintBlend,running,1-std::exp(-dt*10.f));
    // The charge: held while it lasts, then it fades; the camera shakes a
    // little with the heavy steps and banks the way it goes.
    if (session && session->ready() && session->localSlot() >= 0)
    {
        const auto &me = session->state().fighters[size_t(session->localSlot())];
        if (me.alive() && me.build == Build::Heavy && me.motor.dashTime > 0 && dashFx > 0)
        {
            dashFx = std::max(dashFx, .85f);
            dashDir = me.motor.dash;
        }
    }
    if (dashFx > 0)
    {
        const float across = dashDir.flat().normalized().dot(rightFrom(yaw));
        rollTarget += -across * .07f * dashFx + .022f * dashFx * std::sin(time * 17);
    }
    dashFx = std::max(0.f, dashFx - dt * 1.6f);
    roll += (rollTarget - roll) * std::min(1.f, dt * 8);
    if (settings.reducedMotion)
    {
        roll = landDip = 0;
    }
}

int Application::run()
{
    if (options.demo)
    {
        playDemo();
        return 0;
    }
    if (options.viewer)
    {
        runViewer();
        return 0;
    }
    if (!options.shots.empty())
    {
        renderShots();
        return 0;
    }
    if (!options.provingShots.empty())
    {
        renderProving();
        return 0;
    }
    if (!options.connect.empty())
    {
        startJoin();
    }
    else if (options.range)
    {
        startRange();
    }
    else if (options.proving)
    {
        startProving();
    }
    else if (options.smoke)
    {
        if (heistArena(settings.arena))
        {
            settings.game.mode = GameMode::Heist;
            settings.game.bots = capacity(GameMode::Heist, settings.arena) - 1;
        }
        startSolo();
    }
    int mostHumans = 0;
    bool sawPlay = false;
    float smokeTime = 0;
    int smokeFrames = 0;
    // --watch: a bot plays for the local pilot and the frame times are kept.
    std::unique_ptr<ai::NavGraph> watchGraph;
    std::unique_ptr<ai::Bot> watchPilot;
    std::unique_ptr<Worker> pilotHand; // last: it uses the other two
    float watchWorst = 0, watchReport = 30, watchSpan = 0;
    int watchFrames = 0, watchSlow = 0;
    // LASTBULLET_FOLLOW: with --watch, this client does not play: it looks at
    // the other person's pilot, and says how evenly it moves. LASTBULLET_FILM:
    // a video encoder that takes raw RGBA frames, thirty a second.
    const bool following = std::getenv("LASTBULLET_FOLLOW") != nullptr;
    const char *encoder = std::getenv("LASTBULLET_FILM");
    FILE *film = nullptr;
    float filmTime = 0;
    Vec3 followed, followedSpeed;
    std::vector<float> jolts;
    int followSlot = -1, backwards = 0;
    float walked = 0, followSide = .55f;
    profile::Frames bench;
    Phase watchPhase = Phase::Playing;
    // LASTBULLET_RAZE: with --watch, in Haneul, a building after another comes
    // down in the middle of the match, before the camera.
    struct Raze
    {
        float at;
        Vec3 from, look;
        std::vector<Vec3> charges;
        float next = 0;
    };
    std::vector<Raze> razes;
    if (const char *which = std::getenv("LASTBULLET_RAZE"))
    {
        auto both = [](std::initializer_list<Vec3> at, float off) {
            std::vector<Vec3> all;
            for (Vec3 p : at)
            {
                all.push_back(p + Vec3{off, 0, 0});
                all.push_back(p - Vec3{off, 0, 0});
            }
            return all;
        };
        razes = {{13, {-14, 20, 122}, {30, 13, 68}, both({{34.5f, 3, 75}, {56.5f, 3, 75}, {34.5f, 3, 55.7f}, {56.5f, 3, 55.7f}, {10.5f, 3, 75}, {10.5f, 3, 55.7f}}, 1.7f)},
                 {33, {74, 24, 226}, {8, 12, 178}, both({{18.75f, 3, 169.25f}, {-5.5f, 3, 169.25f}, {18.75f, 3, 190}, {-5.5f, 3, 190}}, 1.6f)},
                 {55, {106, 90, 40}, {62, 80, -14}, {{76.3f, 74, 1.7f}, {59.5f, 74, 1.7f}, {76.3f, 74, -15.2f}, {51, 74, -28.5f}}}};
        if (const int only = std::atoi(which); only >= 2 && only <= 4) // that one alone, and soon
        {
            razes = {razes[size_t(only - 2)]};
            razes[0].at = 6;
        }
        for (Raze &r : razes)
        {
            r.next = r.at + 1;
        }
    }
    Pace pace;
    while (!WindowShouldClose())
    {
        float dt = std::min(GetFrameTime(), .1f);
        pace.step(dt);
        if (meterSkip > 0) // the first ones still load what the match needs
        {
            meterSkip--;
        }
        else
        {
            meter.add(GetFrameTime() * 1000);
        }
        time += dt;
        if (IsKeyPressed(KEY_F11))
        {
            settings.fullscreen = !settings.fullscreen;
            ToggleBorderlessWindowed();
        }
        if (IsKeyPressed(KEY_F3))
        {
            debug = !debug;
        }
        if (IsKeyPressed(KEY_F10))
        {
            meterShown = !meterShown;
        }
        updatePresentation(dt);

        Camera3D camera = menuCamera();
        bool inMatch = false;
        if (session)
        {
            session->pump();
            if (auto error = session->error(); !error.empty())
            {
                if (options.smoke)
                {
                    std::fprintf(stderr, "Connection failed: %s\n", error.c_str());
                    return 1;
                }
                leave();
                ui->show(Screen::Join);
                ui->message = error;
            }
            else if (session->ready())
            {
                const auto &s = session->state();
                if (ui->page == Screen::Connecting)
                {
                    audio->setMusic(false);
                    if (session->localSlot() >= 0)
                    {
                        yaw = s.fighters[size_t(session->localSlot())].yaw;
                        viewPortalTurn = s.fighters[size_t(session->localSlot())].portalTurn;
                        pitch = 0;
                    }
                    ui->show(s.match.phase == Phase::Lobby ? Screen::Lobby : Screen::Match);
                }
                if (ui->page == Screen::Lobby && s.match.phase != Phase::Lobby)
                {
                    ui->show(Screen::Match);
                }
                bool playing = ui->page == Screen::Match;
                const bool captureMouse = playing && IsWindowFocused() && !options.smoke && options.rangeShots.empty();
                if (captureMouse && !IsCursorHidden())
                {
                    pointer::capture();
                }
                else if (!captureMouse && IsCursorHidden())
                {
                    pointer::release();
                }
                bool active = captureMouse;
                latchInput(active);
                if (range.on && active)
                {
                    rangeInput();
                }
                if (proving.on && active)
                {
                    provingInput();
                }
                bool paused = ui->page == Screen::Pause && !session->online();
                if (!paused)
                {
                    accumulator += proving.on && proving.slow ? dt * .25f : dt;
                    int steps = 0;
                    if (options.watch > 0 && !following && !watchPilot && session->localSlot() >= 0)
                    {
                        watchGraph = std::make_unique<ai::NavGraph>(session->map());
                        watchPilot = std::make_unique<ai::Bot>(session->localSlot(), ai::Difficulty::Hard,
                                                               *watchGraph, 77);
                    }
                    // LASTBULLET_HOLD: the same weapon all along, to compare runs.
                    static const char *held = std::getenv("LASTBULLET_HOLD");
                    if (auto *host = watchPilot && held && heistArena(map->arena) ? dynamic_cast<HostSession *>(session.get()) : nullptr)
                    {
                        auto &f = host->simulation().state().fighters[size_t(session->localSlot())];
                        const int wanted = std::clamp(std::atoi(held), 0, 5);
                        const auto &b = spec(Build(wanted / 2));
                        const Weapon arm = wanted % 2 ? b.secondary : b.primary;
                        if (f.alive() && (f.build != Build(wanted / 2) || f.arsenal.current != arm))
                        {
                            f.build = f.wanted = Build(wanted / 2);
                            f.arm = uint8_t(wanted % 2);
                            f.arsenal.loadout(arm);
                        }
                    }
                    while (accumulator >= kTickDt && steps < 5)
                    {
                        const profile::Scope watched(profile::Tick);
                        step(active, watchPilot.get());
                        if (watchPilot)
                        {
                            const auto &me = session->state().fighters[size_t(session->localSlot())];
                            yaw = me.yaw;
                            pitch = me.pitch;
                        }
                        accumulator -= kTickDt;
                        steps++;
                    }
                    if (steps == 5)
                    {
                        accumulator = 0;
                    }
                    footsteps(dt);
                    coreAlarm(dt);
                    heistAlarm(dt);
                }
                int me = session->localSlot();
                if (me >= 0)
                {
                    const auto &f = s.fighters[size_t(me)];
                    float target = f.aiming && f.alive() ? 1.f : 0.f;
                    aimBlend += (target - aimBlend) * std::min(1.f, dt * 14);
                    blendView(accumulator / kTickDt);
                    camera = matchCamera(accumulator / kTickDt);
                    audio->listen(vv(camera.position), yaw);
                    heard = vv(camera.position);
                    inMatch = true;
                }
                for (auto &r : razes)
                {
                    if (!inMatch || smokeTime < r.at)
                    {
                        continue;
                    }
                    spectator = true;
                    camera = {rv(r.from), rv(r.look), {0, 1, 0}, 62, CAMERA_PERSPECTIVE};
                    for (; !r.charges.empty() && smokeTime > r.next; r.next += .45f)
                    {
                        detonate(r.charges.front());
                        r.charges.erase(r.charges.begin());
                    }
                }
                if (options.watch > 0 && inMatch && session->online() && s.match.phase == Phase::Playing)
                {
                    followSlot = following ? followSlot : me;
                    for (int i = 0; following && i < kMaxPlayers; i++)
                    {
                        const auto &f = s.fighters[size_t(i)];
                        followSlot = f.active && !f.bot && i != me ? i : followSlot;
                    }
                    if (followSlot >= 0)
                    {
                        const auto &f = drawn().fighters[size_t(followSlot)];
                        const Vec3 at = f.motor.position, from = at + Vec3{0, 3, 0};
                        // From behind and to one side; from another if a wall is in the way.
                        auto room = [&](float side) {
                            const Vec3 back = Mat3::rotationY(-f.yaw + side) * Vec3{0, .22f, 1};
                            const auto wall = session->physics().raycast(from, from + back * 8.5f);
                            return wall.hit ? wall.distance : 9.f;
                        };
                        if (room(followSide) < 4)
                        {
                            for (float side : {.55f, -.55f, 1.3f, -1.3f, 2.2f, -2.2f, 3.1f})
                            {
                                followSide = room(side) > room(followSide) + 1 ? side : followSide;
                            }
                        }
                        const Vec3 back = Mat3::rotationY(-f.yaw + followSide) * Vec3{0, .22f, 1};
                        spectator = following;
                        camera = !following ? camera : Camera3D{rv(from + back * std::max(1.2f, room(followSide) - .5f)),
                                          rv(at + Vec3{0, 2.1f, 0}), {0, 1, 0}, 58, CAMERA_PERSPECTIVE};
                        // A change of speed that no push explains is a jolt.
                        const Vec3 speed = dt > 1e-4f ? (at - followed) / dt : followedSpeed;
                        if (f.alive() && smokeTime > 4 && distance(at, followed) < 8)
                        {
                            jolts.push_back((speed - followedSpeed).flat().length());
                            walked += distance(at, followed);
                            // Going back against the way it was going, for a frame.
                            backwards += speed.flat().length() > .5f && followedSpeed.flat().length() > .5f &&
                                         speed.flat().dot(followedSpeed.flat()) < 0;
                        }
                        followed = at;
                        followedSpeed = speed;
                    }
                }
            }
        }
        if (IsKeyPressed(KEY_F12))
        {
            // raylib saves the picture; keep the view next to it so that a
            // reported glitch can be rendered again with LASTBULLET_CAM.
            if (FILE *log = std::fopen("screenshots.txt", "a"))
            {
                std::fprintf(log, "%.3f %.3f %.3f %.3f %.3f %.3f %.2f\n", camera.position.x, camera.position.y,
                             camera.position.z, camera.target.x, camera.target.y, camera.target.z, camera.fovy);
                std::fclose(log);
            }
        }
        if (inMatch != meterMatch) // neither the loading nor the menu count for the match
        {
            meterMatch = inMatch;
            meter.clear();
            meterSkip = 30;
        }
        BeginDrawing(); // the picture covers all of it: nothing to clear, and touching the screen so soon would wait for it
        HudInfo info;
        if (inMatch)
        {
            info = hudFor(camera);
        }
        gfx::Frame frame = frameFor(camera, dt);
        if (frame.map->arena == Arena::Distrito) // the only one with giant screens
        {
            frame.screen = ui->billboard(inMatch ? &info : nullptr, time);
        }
        if (inMatch && heistArena(frame.map->arena))
        {
            frame.terminal = ui->deviceScreen(info);
        }
        if (session && inMatch)
        {
            session->idle(); // the bots decide while the picture is drawn
            // And the one that stands for the player, that nobody else has.
            auto *host = watchPilot ? dynamic_cast<HostSession *>(session.get()) : nullptr;
            if (host && std::exchange(pilotAsks, false))
            {
                pilotHand = pilotHand ? std::move(pilotHand) : std::make_unique<Worker>();
                pilotHand->start([this, host, &watchGraph, &watchPilot] {
                    watchGraph->follow(host->simulation().physics());
                    pilotSays = watchPilot->think(host->simulation());
                });
            }
        }
        {
            const profile::Scope watched(profile::Draw);
            renderFrame(frame);
        }
        Action action;
        {
            const profile::Scope watched(profile::Hud);
            action = following ? Action{} : ui->draw(settings, inMatch ? &info : nullptr);
            if (meterShown)
            {
                ui->performance(meter);
            }
        }
        if (encoder && inMatch && session->state().match.phase == Phase::Playing && smokeTime > 4)
        {
#ifdef _WIN32
            film = film ? film : _popen(encoder, "wb");
#else
            film = film ? film : popen(encoder, "w");
#endif
            filmTime += dt;
            if (film && filmTime >= 1 / 30.f)
            {
                rlDrawRenderBatchActive();
                Image image = LoadImageFromScreen();
                for (; filmTime >= 1 / 30.f; filmTime -= 1 / 30.f)
                {
                    std::fwrite(image.data, 1, size_t(image.width) * size_t(image.height) * 4, film);
                }
                UnloadImage(image);
            }
        }
        if (proving.on && inMatch && ui->page == Screen::Match)
        {
            drawProving();
        }
        if (range.on && inMatch && ui->page == Screen::Match)
        {
            drawRange();
            if (!options.rangeShots.empty() && (range.shotTime += dt) > 2.2f)
            {
                // One picture of each animation, a moment into it, then the next.
                range.shotTime = 0;
                std::filesystem::create_directories(options.rangeShots);
                rlDrawRenderBatchActive();
                Image image = LoadImageFromScreen();
                char name[32];
                std::snprintf(name, sizeof name, "range-%02d.png", range.shot);
                ExportImage(image, (options.rangeShots / name).string().c_str());
                UnloadImage(image);
                if (++range.shot > 12)
                {
                    EndDrawing();
                    return 0;
                }
                range.show = range.shot % 12;
                session->wake();
                placeActors();
            }
        }
        if (debug)
        {
            DrawFPS(10, GetScreenHeight() - 24);
        }
        {
            {
                const profile::Scope watched(profile::Swap);
                pace.before();
                EndDrawing();
                pace.after();
            }
            if (session)
            {
                const profile::Scope watched(profile::Wait);
                session->wake();
                if (pilotHand)
                {
                    pilotHand->wait();
                }
            }
        }
        if (!session)
        {
            selectArena(settings.arena);
        }
        switch (action)
        {
        case Action::Solo:
            startSolo();
            break;
        case Action::Host:
            startHost();
            break;
        case Action::Join:
            startJoin();
            break;
        case Action::Demo:
            if (playDemo())
            {
                return 0;
            }
            break;
        case Action::Leave:
            if (options.range || options.proving)
            {
                return 0;
            }
            leave();
            break;
        case Action::Quit:
            return 0;
        case Action::Resume:
            ui->show(Screen::Match);
            break;
        case Action::Start:
            if (session)
            {
                session->start();
            }
            break;
        case Action::ApplySettings:
            applySettings();
            break;
        case Action::None:
            break;
        }
        if (options.smoke)
        {
            smokeFrames++;
            smokeTime += dt;
            if (inMatch)
            {
                const auto &s = session->state();
                int humans = 0;
                for (const auto &f : s.fighters)
                {
                    humans += f.active && !f.bot;
                }
                mostHumans = std::max(mostHumans, humans);
                sawPlay |= s.match.phase == Phase::Playing;
                if (options.watch > 0 && sawPlay)
                {
                    const float raw = GetFrameTime();
                    bench.take(smokeTime > 12);
                    if (smokeTime <= 12)
                    {
                        pace.watch();
                    }
                    watchWorst = std::max(watchWorst, raw);
                    watchSlow += raw > 1 / 45.f;
                    watchFrames++;
                    watchSpan += raw;
                    const bool turned = s.match.phase != watchPhase;
                    watchPhase = s.match.phase;
                    if (smokeTime > watchReport || smokeTime > options.watch || turned)
                    {
                        watchReport = turned ? watchReport : watchReport + 30;
                        const auto &h = s.match.heist;
                        std::printf("watch %3.0f s: %.2f ms per frame, worst %.1f ms, %d slow of %d, phase %d, "
                                    "loot %d/%d, cash",
                                    smokeTime, 1000.0 * watchSpan / std::max(1, watchFrames), 1000.0 * watchWorst,
                                    watchSlow, watchFrames, int(s.match.phase), int(h.loot[0].status),
                                    int(h.loot[1].status));
                        for (int c : h.cash)
                        {
                            std::printf(" %d", c);
                        }
                        std::printf("\n");
                        std::fflush(stdout);
                        watchWorst = watchSpan = 0;
                        watchFrames = watchSlow = 0;
                    }
                }
                if (smokeTime > std::max(6.f, options.watch) && sawPlay)
                {
                    double luminance = renderer->sceneLuminance();
                    bench.report();
                    pace.report();
                    if (profile::on)
                    {
                        const auto interval = reinterpret_cast<int (*)()>(glfwGetProcAddress("wglGetSwapIntervalEXT"));
                        std::printf("bench: focused %d, hidden %d, %dx%d at %d Hz, swap interval %d\n", IsWindowFocused(), IsWindowHidden(), GetRenderWidth(),
                                    GetRenderHeight(), GetMonitorRefreshRate(GetCurrentMonitor()), interval ? interval() : 99);
                    }
                    if (film)
                    {
#ifdef _WIN32
                        _pclose(film);
#else
                        pclose(film);
#endif
                    }
                    if (!jolts.empty())
                    {
                        std::sort(jolts.begin(), jolts.end());
                        auto at = [&](double share) { return double(jolts[size_t(share * double(jolts.size() - 1))]); };
                        std::printf("%s: slot %d walked %.0f in %zu frames, change of speed per frame: median %.2f, 95%% %.2f, "
                                    "99%% %.2f, 99.9%% %.2f, most %.2f; %d frames backwards\n",
                                    following ? "follow" : "own", followSlot, double(walked), jolts.size(), at(.5), at(.95), at(.99),
                                    at(.999), at(1), backwards);
                    }
                    std::printf("smoke: %d frames, %.2f ms per frame, luminance %.3f\n", smokeFrames,
                                1000.0 * smokeTime / smokeFrames, luminance);
                    std::printf("playing %s, slot %d, humans %d, round %u, map %s\n",
                                s.match.mode == GameMode::Heist     ? "Heist"
                                : s.match.mode == GameMode::Core    ? "Core"
                                : s.match.mode == GameMode::Arsenal ? "Arsenal"
                                                                    : "Classic",
                                session->localSlot(), mostHumans, s.match.round, session->map().name.c_str());
                    return std::isfinite(luminance) && luminance > 0 ? 0 : 1;
                }
            }
            if (!session || (smokeTime > 14 && !sawPlay) || smokeTime > options.watch + 14)
            {
                std::fprintf(stderr, "Smoke test did not reach gameplay: %s\n", ui->message.c_str());
                return 1;
            }
        }
    }
    return 0;
}

// Locations, equipment and the different stages of Atraco.
void Application::shootHeist(HostSession &host, const Capture &capture)
{
    auto &w = host.simulation().state();
    const int me = session->localSlot();
    auto &self = w.fighters[size_t(me)];
    auto &heist = w.match.heist;
    auto &loot = heist.loot[0];
    effects->clear();
    kills.clear();
    feedback = {};
    hitMarker = hurt = notice = viewKick = landDip = roll = 0;
    auto become = [&](Fighter &f, Build build, bool secondary = false) {
        const auto &s = spec(build);
        f.build = f.wanted = build;
        f.health = f.vitality = s.health;
        f.energy = 1;
        f.gadget = f.grenade = f.cloak = f.respawn = f.protection = 0;
        f.beam = f.holding = -1;
        f.arm = secondary ? 1 : 0;
        f.arsenal.loadout(secondary ? s.secondary : s.primary);
        f.arsenal.switching = f.arsenal.reloading = 0;
    };
    for (int i = 0; i < kMaxPlayers; i++)
    {
        become(w.fighters[size_t(i)], Build(i % kBuildCount));
    }
    become(self, Build::Medium);
    heist.show = Show::None;
    w.devices.clear();
    w.panels.assign(w.panels.size(), panel::integrity);
    w.match.phase = Phase::Playing;
    auto overlook = [&](const char *name, Vector3 pos, Vector3 aim, float fov) {
        capture(name, {pos, aim, {0, 1, 0}, fov, CAMERA_PERSPECTIVE}, false);
    };
    auto first = [&](const char *name, Vec3 pos, Vec3 aim) {
        self.motor = {};
        self.motor.position = pos;
        self.motor.grounded = true;
        eyeCurrent = eyePrevious = self.eye();
        eyeValid = true;
        yaw = self.yaw = yawTowards(aim - eyeCurrent);
        pitch = self.pitch = pitchTowards(aim - eyeCurrent);
        capture(name, matchCamera(1), true);
    };
    if (map->arena == Arena::Alameda)
    {
        overlook("alameda.png", {155, 136, 208}, {-14, 12, -23}, 65);
        overlook("port.png", {15, 3.35f, 119}, {-4, 3.65f, 112}, 71);
        overlook("clock.png", {-116, 32.5f, -96}, {-109, 45, -123}, 73);
        overlook("terrace.png", {66, 3.4f, 91}, {79, 2.67f, 83}, 62);
        overlook("market.png", {66, 3.4f, 106}, {75, 2.3f, 108}, 69);
        overlook("boulevard.png", {-32, 19, 2}, {-76, 24, -7}, 67);
        overlook("stage.png", {118, 4, 25}, {139, 33, 12}, 70);
        overlook("casino.png", {-119, 27.35f, -58}, {-109, 27.2f, -45}, 65);
        overlook("penthouse.png", {-65, 27.28f, -18}, {-54, 26.4f, -30}, 71);
        overlook("taxi.png", {-16, 15.4f, 3}, {-32, 13.5f, 10}, 69);
        // Keep a fixed view through all three damage levels. The middle of
        // the display can break without either adjacent showcase vanishing.
        auto damage = [&](Vec3 at, float radius, uint8_t left) {
            for (size_t i = 0; i < map->cells.size(); ++i)
            {
                if (distance(map->props[size_t(map->panels[i])].colliderCenter, at) < radius)
                {
                    w.panels[i] = left;
                }
            }
        };
        auto display = [&](const char *name) {
            overlook(name, {-114, 27.25f, -54}, {-110.6f, 27, -46.1f}, 63);
        };
        display("wall.png");
        const Vec3 bay{-110.6f, 26.4f, -46.1f};
        damage(bay, 2.2f, panel::integrity / 2);
        display("wall-worn.png");
        damage(bay, 2.2f, 0);
        display("wall-break.png");
        display("wall-open.png");
        auto cafe = [&](const char *name) {
            overlook(name, {69, 3.2f, 91}, {73.65f, 1.65f, 86.17f}, 58);
        };
        cafe("cafe.png");
        damage({72.35f, .9f, 86.1f}, .55f, 0);
        cafe("chair.png");
        effects->clear();
        w.panels.assign(w.panels.size(), panel::integrity);
        first("shop.png", {104, 0, 116}, {111, 2.8f, 108});
        first("view.png", {143, 0, 112}, {86, 8, 68});
        for (size_t i = 0; !options.quickShots && i < map->spawns.size(); ++i)
        {
            const auto &s = map->spawns[i];
            first(("spawn" + std::to_string(i) + ".png").c_str(), s.position,
                  s.position + forwardFrom(s.yaw) * 24 + Vec3{0, 3.45f, 0});
        }
        w.match.phase = Phase::Intermission;
        w.match.winner = me;
        w.match.timer = 7;
        heist.cash[self.squad] = w.match.goal();
        capture("victory.png", matchCamera(1), true);
        w.match.phase = Phase::Lobby;
        ui->page = Screen::Lobby;
        capture("lobby.png", matchCamera(1), true);
        return;
    }
    auto settle = [&](int ticks) {
        for (int i = 0; i < ticks; i++)
        {
            effects->update(kTickDt);
        }
    };
    // What the match is played with, from close and from a little further.
    auto pieces = [&](size_t safe, size_t till) {
        const auto was = w.fighters;
        const auto round = heist;
        for (auto &l : heist.loot)
        {
            l.status = LootStatus::Waiting;
            l.carrier = l.owner = -1;
            l.timer = 300;
            l.vault = uint8_t(safe);
        }
        heist.loot[1].vault = uint8_t(safe + 1);
        const auto &vault = map->vaults[safe], &station = map->stations[till];
        // The two in it stand far away; the fallen, in front of the vault.
        for (auto &p : w.fighters)
        {
            p.motor = {};
            p.motor.grounded = true;
            p.motor.position = map->spawns.back().position;
        }
        auto around = [&](const std::string &name, const Machine &m, float away, float high, float aim, float fov) {
            const Vec3 front = (m.stand - m.position).flat().normalized(), side = front.cross({0, 1, 0});
            overlook(name.c_str(), rv(m.position + front * away + side * (away * .55f) + Vec3{0, high, 0}), rv(m.position + Vec3{0, aim, 0}), fov);
        };
        resetPresentation();
        loot.status = LootStatus::Locked;
        around("vault-shut.png", vault, 4.6f, 3.4f, 1.3f, 50);
        loot.status = LootStatus::Loose;
        loot.position = vault.stand + Vec3{0, .5f, 0};
        for (int k = 0; k < 60; k++)
        {
            around(k == 10 ? "vault-burst.png" : k == 59 ? "vault-open.png" : "vault-settle.png", vault, 5.6f, 4.2f, 1.f, 58);
        }
        const Vec3 front = (vault.stand - vault.position).flat().normalized(), side = front.cross({0, 1, 0});
        overlook("box.png", rv(loot.position + front * 1.7f + side * 1.3f + Vec3{0, 1.1f, 0}), rv(loot.position), 45);
        loot.station = {uint8_t(till), uint8_t(till)};
        around("station-awaiting.png", station, 5.4f, 3.6f, 2.f, 55);
        loot.status = LootStatus::Transfer;
        loot.owner = 2;
        loot.used = 0;
        loot.timer = 600;
        around("station-paying.png", station, 5.4f, 3.6f, 2.f, 55);
        around("station-far.png", station, 14, 5.f, 2.f, 55);
        loot.status = LootStatus::Waiting;
        loot.owner = -1;
        around("station-idle.png", station, 3.4f, 3.4f, 2.6f, 55);
        // A row of statuettes, one per squad, and the three builds.
        const int squads = squadCount(map->arena);
        for (int i = 0, n = 0; i < kMaxPlayers && n < 4; i++)
        {
            if (i == me)
            {
                continue;
            }
            auto &p = w.fighters[size_t(i)];
            become(p, Build(n % 3));
            p.squad = uint8_t(n % squads);
            p.skin = heist::skins[p.squad];
            p.motor.position = vault.stand + front * 1.f + side * (float(n) * 1.7f - 2.55f);
            p.yaw = yawTowards(front);
            p.health = 0;
            p.respawn = 5;
            n++;
        }
        for (int k = 0; k < 160; k++)
        {
            overlook(k == 159 ? "fallen.png" : k == 12 ? "fallen-hit.png" : "fallen-settle.png", rv(vault.stand + front * 4.9f + side * .8f + Vec3{0, 2.1f, 0}), rv(vault.stand + front * 1.f + Vec3{0, .7f, 0}), 66);
        }
        // In the hand, and over somebody else's.
        become(self, Build::Medium);
        self.holding = me == 0 ? 1 : 0;
        const Vec3 here = station.stand + (station.stand - station.position).flat().normalized() * 3.f;
        first("hold-figure.png", here, station.position + Vec3{0, 2, 0});
        self.holding = -1;
        loot.status = LootStatus::Carried;
        loot.carrier = int8_t(me);
        first("hold-box.png", here, station.position + Vec3{0, 2, 0});
        auto &other = w.fighters[size_t(me == 5 ? 6 : 5)];
        become(other, Build::Heavy);
        other.motor = {};
        other.motor.grounded = true;
        other.motor.position = station.stand;
        other.yaw = yawTowards((station.stand - station.position).flat());
        loot.carrier = int8_t(&other - w.fighters.data());
        resetPresentation();
        for (int k = 0; k < 12; k++)
        {
            around(k == 11 ? "carried.png" : "carried-settle.png", station, 9.f, 3.2f, 2.4f, 48);
        }
        w.fighters = was;
        heist = round;
        effects->clear();
        resetPresentation();
    };
    if (map->arena == Arena::Haneul)
    {
        pieces(0, 0);
        if (std::getenv("LB_PIECES"))
        {
            return;
        }
        overlook("roofs.png", {-230, 150, 210}, {0, 0, -10}, 54);
        overlook("north.png", {-72, 5, -204}, {-20, 12, -170}, 74);
        overlook("yard.png", {48, 4, -150}, {10, 14, -166}, 74);
        overlook("hall.png", {48.7f, 4, 51.2f}, {12, 8, 32}, 74);
        overlook("works.png", {26, 75, -58}, {60, 78, -24}, 74);
        overlook("summit.png", {112, 98, 42}, {58, 84, -20}, 66);
        overlook("top.png", {0, 420, 6}, {0, 0, 4}, 54);
        // The first thing that each squad sees, and one from an upper floor.
        for (size_t i = 0; i < map->spawns.size(); i += map->spawns.size() / size_t(squadCount(map->arena)))
        {
            const Vec3 at = map->spawns[i].position;
            first(("base" + std::to_string(map->spawns[i].base) + ".png").c_str(), at, {10, 9, -30});
        }
        // Coins are lit by the sky here, not by the lamps of Distrito.
        auto &victim = w.fighters[size_t(me == 1 ? 0 : 1)];
        victim.motor.position = {-129.5f, .01f, -22.2f};
        victim.motor.velocity = {};
        resetPresentation();
        for (int k = 0; k < 14; k++)
        {
            if (k == 1)
            {
                victim.health = 0;
                victim.respawn = 5;
            }
            overlook(k == 13 ? "coins.png" : "coins-start.png", {-122, 4, -18}, {-129.5f, 2.2f, -22.2f}, 42);
        }
        return;
    }
    pieces(3, 1);
    if (std::getenv("LB_PIECES"))
    {
        return;
    }
    overlook("district.png", {-150, 92, 150}, {0, 8, 0}, 54);
    overlook("street.png", {-46, 5, 62}, {0, 18, 70}, 70);
    overlook("block.png", {22, 13, 66}, {-2, 8, 34}, 62);
    overlook("towers.png", {38, 34, 44}, {-4, 22, 90}, 66);
    overlook("plaza.png", {38, 6, 40}, {8, 9, 0}, 68);
    overlook("market.png", {46, 30, 66}, {78, 14, 40}, 70);
    overlook("ring.png", {30, 19, 60}, {70, 15, 58}, 70);
    overlook("top.png", {0, 262, 6}, {0, 0, 0}, 54);
    overlook("skyline.png", {-6, 42.5f, 102}, {50, 20, -60}, 70);

    // The street props, at eye height: a pile against a container and a parked car.
    for (auto [shot, model] : {std::pair{"props.png", "BarrelOld"}, std::pair{"cars.png", "Taxi"}})
    {
        for (const auto &d : map->dressing)
        {
            if (d.model == model)
            {
                Vec3 out = Mat3::fromEulerYXZ({0, d.yaw, 0}) * Vec3{1.4f, 0, 2.2f};
                overlook(shot, rv(d.position + out * 2.6f + Vec3{0, 1.7f, 0}), rv(d.position + Vec3{0, .5f, 0}), 70);
                break;
            }
        }
    }

    const auto &vault = map->vaults[0], &station = map->stations[0];
    auto &mate = w.fighters[size_t(me == 1 ? 0 : 1)];
    for (int i = 0, n = 0, mates = 0; i < kMaxPlayers; i++)
    {
        auto &f = w.fighters[size_t(i)];
        f.squad = uint8_t(i == me || mates < 2 ? self.squad : (self.squad + 1 + n++ % 2) % 3);
        mates += i != me;
        f.skin = heist::skins[f.squad];
        f.motor = {};
        f.motor.grounded = true;
        f.motor.position = map->spawns[size_t(i) * 3].position;
    }
    resetPresentation();
    heist.cash = {12250, 4500, 10750};
    loot.status = LootStatus::Locked;
    loot.vault = 0;
    heist.loot[1].status = LootStatus::Transfer;
    heist.loot[1].owner = int8_t((self.squad + 2) % 3);
    heist.loot[1].vault = 8;
    heist.loot[1].station = {7, 11};
    heist.loot[1].timer = 21 * kTickRate;
    heist.loot[1].position = map->stations[7].position;
    Vec3 into = (vault.position - vault.stand).normalized();
    mate.motor.position = vault.stand - into * 1.f + Vec3{-3.2f, 0, 0};
    self.task = Task::Vault;
    self.taskTicks = uint16_t(heist::vaultTicks * .6f);
    first("vault.png", vault.stand - into * .8f, vault.position + Vec3{0, 1.6f, 0});
    self.task = Task::None;
    first("vault-far.png", map->spawns[0].position, vault.position + Vec3{0, 5, 0});
    loot.status = LootStatus::Loose;
    loot.timer = heist::looseTicks;
    loot.station = {0, 3};
    loot.position = vault.stand + Vec3{0, .5f, 0};
    first("loot.png", vault.stand - into * 5.f, vault.stand + Vec3{0, 1, 0});
    loot.status = LootStatus::Carried;
    loot.carrier = int8_t(me);
    notice = 1;
    noticeText = "LLEVAS EL BOTÍN    /    DISPARA PARA LANZARLO";
    first("carry.png", map->coreSites[0].position, {0, 11, 0});
    notice = 0;
    Vec3 use = (station.position - station.stand).normalized();
    loot.status = LootStatus::Transfer;
    loot.carrier = -1;
    loot.owner = int8_t((self.squad + 1) % 3);
    loot.timer = 14 * kTickRate;
    loot.position = station.position;
    self.task = Task::Station;
    self.taskTicks = uint16_t(heist::stealTicks * .35f);
    first("station.png", station.stand - use * .7f, station.position + Vec3{0, 1.5f, 0});
    self.task = Task::None;
    // Rival with the loot, seen from the street.
    auto &rival = w.fighters[size_t(me == 3 ? 4 : 3)];
    rival.squad = uint8_t((self.squad + 1) % 3);
    rival.skin = heist::skins[rival.squad];
    Vec3 street = map->spawns[0].position;
    Vec3 ahead = (Vec3{0, 0, 0} - street).flat().normalized();
    rival.motor.position = street + ahead * 7.f;
    rival.yaw = yawTowards(ahead.cross({0, 1, 0}) - ahead * .6f);
    loot.status = LootStatus::Carried;
    loot.carrier = int8_t(&rival - w.fighters.data());
    loot.owner = -1;
    resetPresentation();
    first("rival.png", street, rival.motor.position + Vec3{0, 2.4f, 0});
    // A fallen team mate next to us.
    loot.status = LootStatus::Waiting;
    loot.carrier = -1;
    loot.timer = 120;
    rival.motor.position = map->spawns[15].position;
    mate.motor.position = street + ahead * 4.5f;
    resetPresentation();
    first("mate.png", street, mate.motor.position + Vec3{0, 2, 0});
    mate.health = 0;
    mate.respawn = 5.4f;
    self.task = Task::Revive;
    self.patient = int8_t(&mate - w.fighters.data());
    self.taskTicks = heist::reviveTicks / 2;
    capture("falling.png", matchCamera(1), true);
    for (int i = 0; i < 70; i++)
    {
        renderer->tickRagdolls();
    }
    first("revive.png", street + ahead * 2.f, mate.motor.position);
    self.task = Task::None;
    self.patient = -1;
    // Picking the figure up, and waiting for a spawn with the three builds.
    self.holding = int8_t(&mate - w.fighters.data());
    first("figure-held.png", street, street + ahead * 20.f + Vec3{0, 2, 0});
    self.holding = -1;
    self.health = 0;
    self.respawn = 8.2f;
    capture("builds.png", matchCamera(1), true);
    self.lastAttacker = int8_t(&rival - w.fighters.data());
    self.arsenal.reloading = .5f;
    capture("killed.png", matchCamera(1), true);
    self.lastAttacker = -1;
    self.arsenal.reloading = 0;
    become(self, Build::Medium);
    become(mate, Build::Heavy);
    // The weapons of every build, and the pilots seen from the side.
    for (int i = 0; i < kBuildCount * 2; i++)
    {
        become(self, Build(i / 2), i % 2);
        first(("weapon" + std::to_string(i) + ".png").c_str(), street, street + ahead * 20.f + Vec3{0, 3, 0});
        aimBlend = 1;
        first(("aim" + std::to_string(i) + ".png").c_str(), street, street + ahead * 20.f + Vec3{0, 3, 0});
        aimBlend = 0;
        self.arsenal.reloading = spec(self.arsenal.current).reloadTime * .68f;
        first(("reload" + std::to_string(i) + ".png").c_str(), street, street + ahead * 20.f + Vec3{0,3,0});
        self.arsenal.reloading = 0;
        if (self.arsenal.current == Weapon::Sniper || self.arsenal.current == Weapon::Shotgun)
        {
            // Between two shots: the bolt pulled back, the lever worked.
            auto &arsenal = self.arsenal;
            arsenal.reloading = arsenal.switching = 0;
            arsenal.cooldown = spec(arsenal.current).fireInterval * (1 - .53f);
            first(self.arsenal.current == Weapon::Sniper ? "fp-bolt.png" : "fp-pump.png", street, street + ahead * 20.f + Vec3{0, 3, 0});
            arsenal.cooldown = 0;
            if (self.arsenal.current == Weapon::Shotgun)
            {
                // The pump stroke: the spent shell thrown out and falling.
                for (int k = 0; k < 4; k++)
                {
                    arsenal.cooldown = spec(Weapon::Shotgun).fireInterval * (.45f - .03f * float(k));
                    first(("fp-eject" + std::to_string(k) + ".png").c_str(), street, street + ahead * 20.f + Vec3{0, 3, 0});
                }
                arsenal.cooldown = 0;
                // The blast itself, a moment after the trigger.
                matchPresentation.weapon.fired(Weapon::Shotgun);
                first("fp-blast.png", street, street + ahead * 20.f + Vec3{0, 3, 0});
                matchPresentation.weapon = {}; // at rest again
            }
        }
    }
    become(self, Build::Medium);
    for (int i = 0; i < kBuildCount; i++)
    {
        auto &f = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
        become(f, Build(i));
        f.motor = {};
        f.motor.grounded = true;
        f.motor.position = street + ahead * 7.f + ahead.cross({0, 1, 0}) * (float(i - 1) * 2.6f);
        f.yaw = yawTowards(ahead * -1.f + ahead.cross({0, 1, 0}) * .7f);
    }
    resetPresentation();
    first("pilots.png", street, street + ahead * 7.f + Vec3{0, 2, 0});
    {
        // Inspect the three real outfits without a weapon, markers or
        // foreground scenery hiding the grip, cuffs or back of the vest.
        auto fighters = w.fighters;
        Vec3 centre{5.7f,42.01f,94.f};
        const Vec3 view = Vec3{-.21f,0,-1}.normalized();
        const Vec3 right = view.cross({0,1,0});
        for(int i=0;i<3;i++)
        {
            auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
            o.motor.position = centre - Vec3{0,2,0} + right * (float(i-1)*2.12f);
            o.yaw = yawTowards(-view + right * (.88f-.87f*i));
            o.pitch = 0;
            o.skin = heist::skins[i];
            o.task = Task::None;
            o.gear = Gear::Weapon;
        }
        resetPresentation();
        overlook("crew.png",rv(centre-view*7.6f + Vec3{0,-.26f,0}),rv(centre),35);
        overlook("crew-back.png",rv(centre+view*6.9f),rv(centre),39);
        // The same three reloading, then firing: the armed clips with the
        // support hand off to the magazine, and shouldered under fire.
        for (int i = 0; i < 3; i++)
        {
            auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
            o.arsenal.reloading = spec(o.arsenal.current).reloadTime * .5f;
        }
        overlook("crew-reload.png",rv(centre-view*7.6f + Vec3{0,-.26f,0}),rv(centre),35);
        for (int i = 0; i < 3; i++)
        {
            auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
            o.arsenal.reloading = 0;
            o.arsenal.cooldown = .05f;
        }
        overlook("crew-fire.png",rv(centre-view*7.6f + Vec3{0,-.26f,0}),rv(centre),35);
        for (int i = 0; i < 3; i++)
        {
            w.fighters[size_t(6 + i == me ? 5 : 6 + i)].arsenal.cooldown = 0;
        }
        debug = true;
        overlook("colliders-crew.png",rv(centre-view*7.6f + Vec3{0,-.26f,0}),rv(centre),35);
        debug = false;
        for(int i=0;i<3;i++)
        {
            auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
            Vec3 at = o.motor.position + Vec3{0,2.85f,0};
            overlook(("outfit"+std::to_string(i)+".png").c_str(),rv(at-view*3.35f-right*1.72f),
                     rv(at),37);
        }
        // At work: opening the vault, reviving and robbing a station.
        {
            const Task tasks[] = {Task::Vault, Task::Revive, Task::Station};
            for(int i=0;i<3;i++)
            {
                auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
                become(o, Build(i));
                o.skin = heist::skins[i];
                o.motor = {};
                o.motor.grounded = true;
                o.motor.position = centre - Vec3{0,2,0} + right * (float(i-1)*2.6f);
                o.yaw = yawTowards(-view);
                o.task = tasks[i];
                o.taskTicks = 100;
            }
            resetPresentation();
            for(int k=0;k<20;k++) overlook(k==19 ? "work-front.png" : "work-settle.png",rv(centre-view*6.f+Vec3{0,-.6f,0}),rv(centre-Vec3{0,.8f,0}),40);
            overlook("work-side.png",rv(centre+right*6.5f-view*1.f+Vec3{0,-.6f,0}),rv(centre-Vec3{0,.8f,0}),48);
            for(int i=0;i<3;i++) w.fighters[size_t(6 + i == me ? 5 : 6 + i)].task = Task::None;
        }
        // Falling in Atraco: no body, a burst of coins, then the figures.
        {
            for(int i=0;i<3;i++)
            {
                auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
                become(o, Build(i));
                o.skin = heist::skins[i];
                o.motor = {};
                o.motor.grounded = true;
                o.motor.position = centre - Vec3{0,2,0} + right * (float(i-1)*2.6f);
                o.yaw = yawTowards(-view);
                o.gear = Gear::Weapon;
            }
            resetPresentation();
            // The one on the right was running to the right.
            w.fighters[size_t(6 + 2 == me ? 5 : 8)].motor.velocity = right * tuning::runSpeed;
            const Vec3 eye = centre-view*7.f+Vec3{0,-.3f,0}, at = centre-Vec3{0,1.f,0};
            overlook("coins-before.png",rv(eye),rv(at),42);
            for(int i=0;i<3;i++) w.fighters[size_t(6 + i == me ? 5 : 6 + i)].health = 0;
            for(int k=0;k<60;k++)
                overlook(k==5 ? "coins-burst.png" : k==12 ? "coins-fall.png" : k==59 ? "coins-rest.png" : "coins-settle.png",
                         rv(eye),rv(at),42);
            for(int i=0;i<3;i++) w.fighters[size_t(6 + i == me ? 5 : 6 + i)].health = 100;
        }
        // Running: a light ahead, a heavy and a light to the side; a few
        // moments of the stride.
        const Vec3 run[] = {right * -1.f, view * -1.f, view * -1.f};
        for(int i=0;i<3;i++)
        {
            auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
            become(o, i == 1 ? Build::Heavy : Build::Light);
            o.skin = heist::skins[i];
            o.gear = Gear::Weapon;
            o.motor.position = centre - Vec3{0,2,0} + right * (float(i-1)*3.2f);
            o.motor.velocity = run[i] * tuning::runSpeed;
            o.motor.grounded = true;
            o.yaw = yawTowards(right * -1.f);
        }
        resetPresentation();
        for(int k=0;k<6;k++)
        {
            for(int i=0;i<3;i++)
            {
                auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
                o.motor.position += run[i] * .6f;
            }
            overlook(("run"+std::to_string(k)+".png").c_str(),rv(centre-view*9.f+run[0]*.6f*float(k)+Vec3{0,-.5f,0}),
                     rv(centre+run[0]*.6f*float(k)),40);
        }
        // From the front and from behind: the three coming at the camera and
        // going away from it, running and walking, a few moments of each.
        // Each build's primary, then its secondary, then the medium's beam.
        for (int arm = 0; arm < 3; arm++)
        for (int pace = 0; pace < 2; pace++)
        {
            for (int towards = 0; towards < 3; towards++)
            {
                const float speed = tuning::runSpeed * (pace ? .2f : 1.f);
                // Away, towards the camera, then across it side on.
                const Vec3 travel = towards == 2 ? right * -1.f : towards ? view * -1.f : view;
                for(int i=0;i<3;i++)
                {
                    auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
                    become(o, Build(i), arm == 1);
                    o.skin = heist::skins[i];
                    o.gear = arm == 2 && Build(i) == Build::Medium ? Gear::Beam : Gear::Weapon;
                    o.task = Task::None;
                    o.motor = {};
                    o.motor.grounded = true;
                    o.motor.position = centre - Vec3{0,2,0} + right * (float(i-1)*2.4f);
                    o.motor.velocity = travel * speed;
                    o.yaw = yawTowards(travel);
                }
                resetPresentation();
                const std::string name = std::string(arm == 1 ? "alt-" : arm == 2 ? "beam-" : "") +
                                         (pace ? "walk" : "run") +
                                         (towards == 2 ? "-side" : towards ? "-front" : "-back");
                for(int k=0;k<16;k++)
                {
                    const Vec3 moved = travel * (speed * .05f * float(k + 1));
                    for(int i=0;i<3;i++)
                        w.fighters[size_t(6 + i == me ? 5 : 6 + i)].motor.position =
                            centre - Vec3{0,2,0} + right * (float(i-1)*2.4f) + moved;
                    const Vec3 at = centre + moved + Vec3{0,-.9f,0};
                    overlook(k % 4 == 3 ? (name + std::to_string(k/4) + ".png").c_str() : (name + "-step.png").c_str(),
                             rv(at - view * 9.f + Vec3{0,.4f,0}), rv(at), 40);
                }
            }
        }
        // A video: the three running, then walking, seen from the front,
        // behind, the side and three quarters, every 20th of a second
        // (video-<pace>-<angle>-NNN.png).
        for (int pace = 0; pace < 2; pace++)
        {
            for (int angle = 0; angle < 4; angle++)
            {
                const float speed = tuning::runSpeed * (pace ? .2f : 1.f);
                // Down the open lot of the training range, some sixty metres
                // clear along the outer wall, side by side; seen from the side
                // they keep a step apart so none hides another.
                const Vec3 travel{1, 0, 0};
                const Vec3 across = travel.cross({0, 1, 0});
                const Vec3 feet = Vec3{-114, .2f, 1} + across * 2.f;
                // The lot opens to the -across side: the side views look from there.
                const Vec3 from = angle == 0 ? travel : angle == 1 ? travel * -1.f : angle == 2 ? across * -1.f
                                                                                                : (travel - across).normalized();
                const int frames = 48;
                auto spot = [&](int i) {
                    return feet + across * (float(i - 1) * 2.4f) + travel * (angle >= 2 ? float(i - 1) * 2.2f : 0.f);
                };
                for (int i = 0; i < 3; i++)
                {
                    auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
                    become(o, Build(i));
                    o.skin = heist::skins[i];
                    o.gear = Gear::Weapon;
                    o.task = Task::None;
                    o.motor = {};
                    o.motor.grounded = true;
                    o.motor.position = spot(i);
                    o.motor.velocity = travel * speed;
                    o.yaw = yawTowards(travel);
                }
                resetPresentation();
                static const char *angles[4] = {"front", "back", "side", "quarter"};
                const std::string name = std::string("video-") + (pace ? "walk-" : "run-") + angles[angle] + "-";
                for (int k = 0; k < frames; k++)
                {
                    const Vec3 moved = travel * (speed * .05f * float(k + 1));
                    for (int i = 0; i < 3; i++)
                    {
                        // Only walking: nothing fired, reloaded or aimed lifts the weapon.
                        auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
                        o.motor.position = spot(i) + moved;
                        o.aiming = false;
                        o.arsenal.cooldown = 0;
                        o.arsenal.reloading = 0;
                    }
                    const Vec3 at = feet + moved + Vec3{0, 1.6f, 0};
                    char frame[8];
                    std::snprintf(frame, sizeof frame, "%03d", k);
                    overlook((name + frame + ".png").c_str(), rv(at + from * (angle == 2 ? 7.5f : 10.f) + Vec3{0, 1.f, 0}), rv(at), 40);
                }
            }
        }
        // Walking: the same three at a fifth of the speed, side on.
        for(int i=0;i<3;i++)
        {
            auto &o = w.fighters[size_t(6 + i == me ? 5 : 6 + i)];
            o.motor.position = centre - Vec3{0,2,0} + right * (float(i-1)*3.2f) - view * float(i) * 1.5f;
            o.motor.velocity = right * -1.f * tuning::runSpeed * .2f;
            o.yaw = yawTowards(right * -1.f);
        }
        resetPresentation();
        for(int k=0;k<24;k++)
        {
            for(int i=0;i<3;i++)
                w.fighters[size_t(6 + i == me ? 5 : 6 + i)].motor.position += right * -1.f * tuning::runSpeed * .2f * .05f;
            const Vec3 follow = right * -1.f * tuning::runSpeed * .2f * .05f * float(k);
            overlook(k % 4 == 3 ? ("walk"+std::to_string(k/4)+".png").c_str() : "walk-step.png",
                     rv(centre-view*10.f+follow+Vec3{0,-.5f,0}),rv(centre+follow-view*1.5f),40);
        }
        w.fighters = fighters;
        resetPresentation();
    }
    // The climbing ropes: up the front of the tower and of the market.
    first("rope-tower.png", {17.5f, 0, 64}, {12.4f, 16, 72});
    first("rope-market.png", {52.7f, 0, 33.9f}, {58.35f, 14, 42.9f});
    {
        // The colliders fitted to the props (F3), over a parked car and a pile.
        auto shoot = [&](const char *name, auto pick) {
            for (const auto &d : map->dressing)
            {
                if (d.solid && pick(d.model))
                {
                    const Vec3 side = Mat3::fromEulerYXZ({0, d.yaw + 35, 0}) * Vec3{0, 0, 1};
                    debug = true;
                    overlook(name, rv(d.position + side * 7.5f + Vec3{0, 4.5f, 0}), rv(d.position + Vec3{0, 1, 0}), 50);
                    debug = false;
                    return;
                }
            }
        };
        shoot("colliders-car.png", [](const std::string &m) { return m == "Sedan" || m == "Taxi" || m == "Police"; });
        shoot("colliders-pile.png", [](const std::string &m) { return m == "Generator" || m == "HandTruck"; });
        shoot("colliders-tree.png", [](const std::string &m) { return m.starts_with("trees/"); });
    }
    {
        // Each action with its own pose: sprint, a machine, the loot overhead.
        auto pick = [&](int i) -> Fighter & { return w.fighters[size_t(6 + i == me ? 5 : 6 + i)]; };
        auto &runner = pick(0), &worker = pick(1), &porter = pick(2);
        for (auto &o : w.fighters)
        {
            o.task = Task::None;
        }
        mate.motor.position = map->spawns[20].position;
        auto shot = [&](const char *name) {
            resetPresentation();
            first(name, street, street + ahead * 7.f + Vec3{0, 2, 0});
        };
        runner.motor.sprinting = true;
        runner.motor.velocity = forwardFrom(runner.yaw) * (tuning::runSpeed * tuning::sprintScale);
        shot("act-sprint.png");
        runner.motor.sprinting = false;
        runner.motor.velocity = {};
        worker.task = Task::Vault;
        worker.taskTicks = 100;
        shot("act-work.png");
        worker.task = Task::None;
        heist.loot[0].status = LootStatus::Carried;
        heist.loot[0].carrier = int8_t(&porter - w.fighters.data());
        shot("act-carry.png");
        heist.loot[0].status = LootStatus::Waiting;
        heist.loot[0].carrier = -1;
        porter.gear = Gear::Grenade;
        shot("act-gear.png");
        porter.gear = Gear::Weapon;
        shot("act-rest.png");
        worker.gear = Gear::Beam;
        shot("act-heal.png");
        worker.gear = Gear::Weapon;
        // The same from the eyes of the pilot.
        first("fp-walk.png", street, street + ahead * 20.f + Vec3{0, 3, 0});
        self.motor.sprinting = true;
        capture("fp-sprint.png", matchCamera(1), true);
        self.motor.sprinting = false;
        self.task = Task::Vault;
        self.taskTicks = taskDuration(self.task)*2/3;
        capture("fp-work.png", matchCamera(1), true);
        self.task = Task::Station;
        self.taskTicks = taskDuration(self.task)/3;
        capture("fp-steal.png", matchCamera(1), true);
        self.task = Task::Revive;
        self.patient = int8_t(&mate-w.fighters.data());
        const auto oldName=mate.name;
        mate.name="Vega";
        self.taskTicks = taskDuration(self.task)*2/3;
        capture("fp-revive.png", matchCamera(1), true);
        mate.name=oldName;
        self.task = Task::None;
        self.patient = -1;
        self.taskTicks = 0;
        for(auto build : {Build::Light,Build::Heavy})
        {
            become(self,build);
            self.gear = Gear::Grenade;
            first(build == Build::Light ? "fp-frag.png":"fp-fire.png",street,street + ahead * 20.f + Vec3{0,3,0});
            self.gear = Gear::Gadget;
            first(build == Build::Light ? "fp-emitter.png":"fp-dome.png",street,street + ahead * 20.f + Vec3{0,3,0});
        }
        become(self,Build::Medium);
        self.gear = Gear::Grenade;
        first("fp-grenade.png", street, street + ahead * 20.f + Vec3{0, 3, 0});
        self.gear = Gear::Gadget;
        first("fp-gadget.png", street, street + ahead * 20.f + Vec3{0, 3, 0});
        self.gear = Gear::Beam;
        first("fp-heal.png", street, street + ahead * 20.f + Vec3{0, 3, 0});
        self.gear = Gear::Weapon;
        self.cloak = 5;
        first("fp-cloak.png", street, street + ahead * 20.f + Vec3{0, 3, 0});
        self.cloak = 0;
    }
    if (std::getenv("LASTBULLET_MAP_ONLY"))
    {
        return; // just the views of the arena
    }
    // A wall whole, cracked and with a hole, and the gadgets in front of it.
    Vec3 middle, face; // of the wall, and out of it
    Structure *building = session->physics().structure();
    if (building)
    {
        float nearest = 1e9f;
        for (const auto &chunk : building->chunks())
        {
            const auto &slab = map->building.slabs[size_t(chunk.slab)];
            const float far = (chunk.centre - street).length();
            if (slab.v.y > .9f && slab.width > 3 && slab.height > 6 && chunk.centre.y > 2.5f && far < nearest)
            {
                nearest = far;
                middle = chunk.centre;
                face = slab.u.cross(slab.v);
            }
        }
    }
    size_t nearest = 0;
    for (size_t i = 0; i < map->cells.size(); i++)
    {
        auto middle = [&](size_t n) {
            const auto &cell = map->cells[n];
            float far = (map->props[size_t(map->panels[n])].colliderCenter - street).length();
            return cell.row == 1 && cell.style != Cell::Floor && cell.style != Cell::Lintel ? far : 1e9f;
        };
        nearest = middle(i) < middle(nearest) ? i : nearest;
    }
    if (!building)
    {
        const auto &wall = map->props[size_t(map->panels[nearest])];
        middle = wall.colliderCenter;
        face = wall.basis.column(2).flat().normalized();
    }
    face = face.dot(street - middle) < 0 ? face * -1.f : face;
    Vec3 stand = (middle + face * 10.f).flat();
    stand.y = session->physics().floorBelow(stand + Vec3{0, 2, 0}, 6);
    first("wall.png", stand, middle);
    auto damage = [&](float reach, uint8_t left) {
        for (size_t i = 0; i < map->cells.size(); i++)
        {
            if (distance(map->props[size_t(map->panels[i])].colliderCenter, middle) < reach)
            {
                w.panels[i] = std::min(w.panels[i], left);
            }
        }
    };
    damage(5.4f, 80);
    if (building)
    {
        building->blast(middle + face * 2.2f, 4.f, .5f);
    }
    first("wall-worn.png", stand, middle);
    damage(3.3f, 0);
    if (building)
    {
        building->blast(middle, 4.8f);
    }
    capture("wall-break.png", matchCamera(1), true);
    for (int i = 0; i < 12; i++)
    {
        capture("wall-fall.png", matchCamera(1), true);
        for (int k = 0; building && k < 2; k++)
        {
            building->step(kTickDt);
        }
        settle(3);
    }
    settle(200);
    for (int i = 0; i < 90; i++)
    {
        capture("wall-open.png", matchCamera(1), true);
        for (int k = 0; building && k < 3; k++)
        {
            building->step(kTickDt);
        }
        if (options.quickShots && i > 30)
        {
            break;
        }
        settle(5);
    }
    Vec3 side = face.cross({0, 1, 0});
    auto place = [&](DeviceKind kind, Vec3 at) {
        Device d;
        d.kind = kind;
        d.owner = int8_t(me);
        d.squad = self.squad;
        d.health = kit::domeHealth;
        d.left = 5;
        d.position = at;
        w.devices.push_back(d);
    };
    Vec3 ground{0, stand.y - middle.y, 0};
    place(DeviceKind::Fire, middle + ground + face * 3.f + side * 6.f);
    place(DeviceKind::Gas, middle + ground + face * 3.f - side * 6.f);
    for (int i = 0; i < 25; i++)
    {
        capture("zones.png", matchCamera(1), true);
        settle(2);
    }
    w.devices.clear();
    effects->clear();
    place(DeviceKind::Dome, stand - face * 8.f);
    place(DeviceKind::Pad, stand - face * 3.f + side * 4.f);
    become(mate, Build::Medium);
    mate.motor = {};
    mate.motor.grounded = true;
    mate.motor.position = stand - face * 8.f;
    self.beam = int8_t(&mate - w.fighters.data());
    heist.show = Show::Meteors;
    heist.showTimer = heist::showTicks - 80;
    first("dome.png", stand + face * 2.f, stand - face * 8.f + Vec3{0, 2.5f, 0});
    self.beam = -1;
    heist.show = Show::None;
    w.devices.clear();
    if (!w.canisters.empty())
    {
        Vec3 barrel = w.canisters[0].position;
        Vec3 away = (Vec3{0, 0, 0} - barrel).flat().normalized() * 3.f;
        Vec3 at = barrel + away;
        at.y = session->physics().floorBelow(at + Vec3{0, 1, 0}, 6);
        first("barrel.png", at, barrel);
        self.holding = int8_t(Fighter::kBarrel);
        first("barrel-held.png", at, barrel + Vec3{0, 2, 0} - away);
        self.holding = -1;
        // A vault paid out a few steps away: the banner and the show.
        effects->clear();
        const Vec3 spot = at;
        effects->cashout(spot, gfx::skinColor(heist::skins[self.squad % 3]));
        for (int i = 0; i < 66; i++)
        {
            effects->update(kTickDt);
        }
        cashoutTime = time - 1.1f;
        cashoutAmount = heist::lootValue;
        cashoutSquad = self.squad;
        first("cashout.png", at + away * 4.f, spot + Vec3{0, 5, 0});
        cashoutTime = -10;
        effects->clear();
        // A transfer about to win the match: the last seconds count down, for
        // the squad that gets it and for the others.
        auto &heist = w.match.heist;
        const auto saved = heist;
        heist.loot[1].status = LootStatus::Transfer;
        heist.loot[1].timer = uint16_t(4 * kTickRate + 20);
        heist.loot[1].position = spot;
        for (int owner : {int(self.squad), (self.squad + 1) % heist.squads})
        {
            heist.loot[1].owner = int8_t(owner);
            heist.cash[size_t(owner)] = w.match.goal() - heist.prize();
            first(owner == self.squad ? "final-ours.png" : "final-theirs.png", at + away * 4.f, spot);
            heist = saved;
            heist.loot[1].status = LootStatus::Transfer;
            heist.loot[1].timer = uint16_t(4 * kTickRate + 20);
            heist.loot[1].position = spot;
        }
        heist = saved;
    }
    effects->clear();
    for (int level = 0; level < 6; level++)
    {
        const auto &p = map->vaults[size_t(level)];
        first(("interior" + std::to_string(level) + ".png").c_str(), p.stand,
              p.stand * 2.f - p.position + Vec3{0, 3, 0});
    }
    first("bridge.png", map->coreSites[0].position, {0, 11, 0});
    first("crown.png", {0, 24, 3.4f}, {30, 20, 60});
    first("roof.png", {4, 40, 75}, {0, 18, 0});
    first("site.png", (map->vaults[5].stand), {0, 24, 0});
    for (size_t i = 0; !options.quickShots && i < map->spawns.size(); i += 3)
    {
        const auto &s = map->spawns[i];
        first(("spawn" + std::to_string(i) + ".png").c_str(), s.position,
              s.position + forwardFrom(s.yaw) * 24 + Vec3{0, 3.45f, 0});
    }
    w.match.phase = Phase::Countdown;
    w.match.timer = 2.4f;
    first("countdown.png", street, street + ahead * 20.f + Vec3{0, 3, 0});
    w.match.phase = Phase::Intermission;
    w.match.winner = me;
    w.match.timer = 7;
    heist.cash[self.squad] = w.match.goal();
    capture("victory.png", matchCamera(1), true);
    w.match.phase = Phase::Lobby;
    ui->page = Screen::Lobby;
    capture("lobby.png", matchCamera(1), true);
}

// Scripted captures used to check the port visually: menu, first person with
// every weapon, the soldiers in third person, pickups and an overview.
void Application::renderShots()
{
    std::filesystem::create_directories(options.shots);
    const char *selectedShots = std::getenv("LASTBULLET_SHOTS");
    auto capture = [&](const char *name, const Camera3D &camera, bool hud) {
        if(selectedShots && *selectedShots && std::string_view(selectedShots).find(name) == std::string_view::npos)
            return;
        spectator = !hud;
        hurt = 0;
        // The script edits the panels between frames. Give the debris its
        // real floor without stepping the match and moving the actors.
        const bool cityShot = session && map->arena == Arena::Alameda;
        const int frames = cityShot && std::string_view(name) == "wall-open.png" ? 85 : 3;
        for (int i = 0; i < frames; i++)
        { // let effects and buffers settle
            BeginDrawing();
            ClearBackground(BLACK);
            gfx::Frame frame = frameFor(camera, 1.f / 60);
            frame.instantExposure = true;
            if (cityShot && frame.state)
            {
                if (i == 0)
                {
                    menuPhysics->setPanels(frame.state->panels, frame.state->sunk);
                }
                frame.physics = menuPhysics.get();
                effects->update(kTickDt);
            }
            if (heistArena(frame.map->arena))
            {
                HudInfo info;
                if (session)
                {
                    info = hudFor(camera);
                }
                if (frame.map->arena != Arena::Alameda)
                {
                    frame.screen = ui->billboard(session ? &info : nullptr, time);
                }
                if (session) frame.terminal = ui->deviceScreen(info);
            }
            renderFrame(frame);
            if (hud && session)
            {
                HudInfo info = hudFor(camera);
                ui->draw(settings, &info);
            }
            else if (hud)
            {
                ui->draw(settings, nullptr);
            }
            if (i + 1 == frames)
            {
                rlDrawRenderBatchActive();
                Image image = LoadImageFromScreen();
                bool ok = IsImageValid(image) && ExportImage(image, (options.shots / name).string().c_str());
                UnloadImage(image);
                if (!ok)
                {
                    throw std::runtime_error(std::string("Error al guardar ") + name);
                }
            }
            EndDrawing();
        }
        if (std::getenv("LASTBULLET_LOG"))
        {
            std::printf("%s: luminance %.3f\n", name, double(renderer->sceneLuminance()));
        }
    };
    time = 3;
    if (const char *spec = std::getenv("LASTBULLET_CAM"))
    {
        // Views logged by F12 in screenshots.txt ("position target fovy"),
        // separated by ';', rendered as cam0.png, cam1.png... in the match.
        int k = 0;
        for (const char *s = spec; s && *s; k++)
        {
            Camera3D cam{{}, {}, {0, 1, 0}, 0, CAMERA_PERSPECTIVE};
            if (std::sscanf(s, "%f %f %f %f %f %f %f", &cam.position.x, &cam.position.y, &cam.position.z, &cam.target.x,
                            &cam.target.y, &cam.target.z, &cam.fovy) != 7)
            {
                break;
            }
            capture(("cam" + std::to_string(k) + ".png").c_str(), cam, false);
            s = std::strchr(s, ';');
            s = s ? s + 1 : nullptr;
        }
        return;
    }
    capture("menu.png", menuCamera(), true);
    for (auto page : {Screen::Solo, Screen::Join, Screen::Options, Screen::Help})
    {
        ui->page = page; // preview the join screen without broadcasting LAN discovery
        const char *name = page == Screen::Solo      ? "solo.png"
                           : page == Screen::Join    ? "join.png"
                           : page == Screen::Options ? "options.png"
                                                     : "help.png";
        capture(name, menuCamera(), true);
    }
    ui->page = Screen::Host;
    settings.game.mode = GameMode::Arsenal;
    capture("arsenal-menu.png", menuCamera(), true);
    settings.game.mode = GameMode::Core;
    capture("core-menu.png", menuCamera(), true);
    if (heistArena(map->arena))
    {
        settings.game.mode = GameMode::Heist;
        settings.game.bots = capacity(GameMode::Heist, settings.arena) - 1;
        capture("heist-menu.png", menuCamera(), true);
    }
    settings.game.mode = GameMode::Classic;
    ui->show(Screen::Home);

    GameSettings game = settings.game;
    game.bots = 5;
    if (heistArena(map->arena))
    {
        game.mode = GameMode::Heist;
        game.bots = capacity(game.mode, map->arena) - 1;
    }
    game.difficulty = ai::Difficulty::Medium;
    game.lobby = false;
    auto host = std::make_unique<HostSession>(map, game, "Piloto", false);
    HostSession *h = host.get();
    session = std::move(host);
    ui->show(Screen::Match);
    int me = session->localSlot();
    // The core at its site, above a carrier close to overheating, and from
    // the carrier's own eyes. Used for both arenas.
    auto coreShots = [&](Vec3 stand, Vec3 heading) {
        auto &w = h->simulation().state();
        auto &self = w.fighters[size_t(me)];
        const auto oldMatch = w.match;
        const auto oldFighters = w.fighters;
        effects->clear();
        kills.clear();
        w.match.mode = GameMode::Core;
        auto &c = w.match.core;
        heading = heading.flat().normalized();
        self.motor = {};
        self.motor.position = stand;
        self.motor.grounded = true;
        self.points = 34;
        yaw = self.yaw = yawTowards(heading);
        pitch = self.pitch = 0;
        eyeCurrent = eyePrevious = self.eye();
        eyeValid = true;
        resetPresentation();
        auto &rival = w.fighters[size_t(me == 0 ? 1 : 0)];
        for (auto &f : w.fighters)
        {
            f.active = &f == &self || &f == &rival;
        }
        rival.motor = {};
        rival.motor.position = stand - heading * 14;
        rival.health = 100;
        rival.points = 61;
        c = {};
        c.status = CoreStatus::Docked;
        c.position = stand + heading * 9;
        capture("core-docked.png", matchCamera(1), true);
        c.status = CoreStatus::Carried;
        c.carrier = int8_t(&rival - w.fighters.data());
        c.heat = uint16_t(core::overheat * .7f);
        rival.motor.position = stand + heading * 8;
        rival.motor.grounded = true;
        rival.motor.velocity = rightFrom(yaw) * tuning::runSpeed;
        rival.yaw = wrapAngle(yaw + 2.2f);
        resetPresentation();
        capture("core-carrier.png", matchCamera(1), true);
        rival.motor.position = stand - heading * 14 + rightFrom(yaw) * 5.f;
        capture("core-behind.png", matchCamera(1), true);
        c.carrier = int8_t(me);
        c.heat = uint16_t(core::overheat * .82f);
        notice = 1;
        noticeText = "NÚCLEO ENFRIADO   +5";
        capture("core-mine.png", matchCamera(1), true);
        notice = 0;
        effects->coreBlast(stand + heading * 12 + Vec3{0, 2, 0});
        for (int i = 0; i < 9; i++)
        {
            effects->update(kTickDt);
        }
        c.carrier = -1;
        c.status = CoreStatus::Charging;
        c.position = stand + heading * 12;
        c.timer = core::ignition / 2;
        capture("core-blast.png", matchCamera(1), true);
        effects->clear();
        w.match.phase = Phase::Countdown;
        w.match.timer = 2.4f;
        capture("core-countdown.png", matchCamera(1), true);
        w.match.phase = Phase::Intermission;
        w.match.winner = me;
        w.match.timer = 7;
        self.points = int16_t(w.match.goal());
        capture("core-victory.png", matchCamera(1), true);
        w.match = oldMatch;
        w.fighters = oldFighters;
        effects->clear();
        resetPresentation();
    };
    for (int i = 0; i < 60 * 8; i++)
    {
        step(false);
        effects->update(kTickDt);
        time += kTickDt;
    }
    blended = false; // the captures below edit the simulation directly
    auto &world = h->simulation().state();
    auto &self = world.fighters[size_t(me)];
    for (int w = 0; w < kWeaponCount; w++)
    {
        self.arsenal.give(Weapon(w));
    }
    self.health = 100;
    self.respawn = 0;
    if (heistArena(map->arena))
    {
        shootHeist(*h, capture);
        return;
    }
    if (map->arena == Arena::Vertice)
    {
        coreShots({-16, 24, -10}, {16, 0, 10});
        effects->clear();
        kills.clear();
        feedback = {};
        hitMarker = hurt = notice = viewKick = landDip = roll = 0;
        self.motor = {};
        self.arsenal.select(Weapon::Assault);
        self.arsenal.switching = self.arsenal.reloading = self.protection = 0;
        auto overlook = [&](const char *name, Vector3 pos, Vector3 aim, float fov) {
            capture(name, {pos, aim, {0, 1, 0}, fov, CAMERA_PERSPECTIVE}, false);
        };
        auto first = [&](const char *name, Vec3 pos, Vec3 aim) {
            self.motor.position = pos;
            self.motor.grounded = true;
            eyeCurrent = eyePrevious = self.eye();
            eyeValid = true;
            yaw = self.yaw = yawTowards(aim - eyeCurrent);
            pitch = self.pitch = pitchTowards(aim - eyeCurrent);
            capture(name, matchCamera(1), true);
        };
        overlook("station.png", {-55, 47, 63}, {1, 15, 0}, 58);
        overlook("orbit.png", {-52, 22, 44}, {0, 23, 0}, 59);
        overlook("tiers.png", {-34, 11, 30}, {3, 14, 0}, 69);
        overlook("vertical.png", {0, 108, 14}, {0, 0, 0}, 53);
        first("launch.png", {-18, 0, 20}, {-10, 3.8f, 10});
        first("portal.png", {16, 0, 21}, {17, 2.52f, 32});
        first("reactor.png", {-10, 0, -10}, {0, 6, 0});
        first("exchange.png", {0, 16, 19}, {0, 19, 0});
        first("view.png", {-25, 24, 7}, {0, 25, -2});
        first("summit.png", {0, 32, -7}, {26, 33, -12});
        first("slope.png", {30, 8, -8}, {19, 15, -18});
        first("entry.png", {-7, 16, 24}, {-6, 19, 36});
        if (!options.quickShots)
        {
            for (size_t i = 0; i < map->spawns.size(); ++i)
            {
                const auto &s = map->spawns[i];
                first(("spawn" + std::to_string(i) + ".png").c_str(), s.position,
                      s.position + forwardFrom(s.yaw) * 24 + Vec3{0, 3.45f, 0});
            }
            ui->page = Screen::Lobby;
            capture("lobby.png", matchCamera(1), true);
        }
        return;
    }
    // Keep references comparable: a view over the landing pad from node 45.
    self.motor.position = map->nav.at(45).position;
    self.motor.position.y = session->physics().floorBelow(self.motor.position + Vec3{0, 1, 0}, 6);
    self.yaw = yawTowards(Vec3{27, 0, -9});
    kills.clear();
    feedback = {};
    hitMarker = hurt = notice = viewKick = landDip = roll = 0;
    effects->clear();
    coreShots(self.motor.position, {27, 0, -9});
    self.motor.velocity = {};
    self.motor.grounded = true;
    yaw = self.yaw;
    pitch = .138f;
    eyeValid = false;
    const char *names[] = {"weapon_pistol.png", "weapon_assault.png", "weapon_sniper.png", "weapon_rocket.png"};
    for (int w = 0; w < kStages; w++)
    {
        self.arsenal.select(Weapon(w));
        self.arsenal.switching = 0;
        self.arsenal.reloading = 0;
        self.health = 100;
        self.respawn = 0;
        self.protection = 0;
        eyeCurrent = eyePrevious = self.eye();
        eyeValid = true;
        capture(names[w], matchCamera(1), true);
        if (Weapon(w) != Weapon::Sniper)
        {
            aimBlend = 1;
            self.aiming = true;
            auto aimed = std::string("aim_") + names[w];
            capture(aimed.c_str(), matchCamera(1), true);
            self.aiming = false;
            aimBlend = 0;
        }
    }
    auto oldKills = self.kills;
    self.kills = 4;
    feedback = {.damageYaw=yaw + 1.04f, .damageTime=time - .16f, .killTime=time - .24f,
                .streak=4, .multi=2, .defeated="Atlas", .warning={}};
    hitMarker = .198f;
    effects->eliminate(self.motor.position + forwardFrom(yaw) * 7.f, gfx::skinColor(2));
    effects->hit(self.eye() + forwardFrom(yaw) * 5.f + rightFrom(yaw) * 1.5f, self.eye(), true);
    effects->update(.12f);
    capture("combo.png", matchCamera(1), true);
    effects->clear();
    hitMarker = 0;
    feedback = {};
    auto oldArsenal = self.arsenal;
    world.match.mode = GameMode::Arsenal;
    self.kills = 2;
    self.arsenal.equipOnly(Weapon::Sniper);
    capture("arsenal.png", matchCamera(1), true);
    aimBlend = 1;
    capture("scope.png", matchCamera(1), true);
    aimBlend = 0;
    auto oldMatch = world.match;
    world.match.phase = Phase::Intermission;
    world.match.winner = me;
    world.match.timer = 7;
    self.kills = int16_t(world.match.fragLimit);
    capture("victory.png", matchCamera(1), true);
    world.match = oldMatch;
    world.match.mode = GameMode::Classic;
    self.kills = oldKills;
    self.arsenal = oldArsenal;
    if (options.quickShots)
    {
        return;
    }
    // Third person views of a few soldiers.
    int shot = 0;
    for (int i = 0; i < kMaxPlayers && shot < 3; i++)
    {
        const auto &f = world.fighters[size_t(i)];
        if (i == me || !f.alive())
        {
            continue;
        }
        Vec3 fwd = forwardFrom(f.yaw);
        Vec3 at = f.motor.position + Vec3{0, 2, 0};
        Vec3 from = at + fwd * 5.5f + rightFrom(f.yaw) * 2.f + Vec3{0, .8f, 0};
        Camera3D cam{rv(from), rv(at), {0, 1, 0}, 50, CAMERA_PERSPECTIVE};
        std::string name = "soldier" + std::to_string(shot++) + ".png";
        capture(name.c_str(), cam, false);
    }
    // A soldier dying, at a few points of the animation.
    for (int i = 0; i < kMaxPlayers; i++)
    {
        auto &f = world.fighters[size_t(i)];
        if (i == me || !f.alive())
        {
            continue;
        }
        // Keep other pilots out of the lens during the turntable and fall.
        const auto live = world.fighters;
        resetPresentation();
        for (auto &other : world.fighters)
        {
            if (&other != &f && &other != &self)
            {
                other.active = false;
            }
        }
        f.motor.position = self.motor.position + forwardFrom(self.yaw) * 6.f;
        f.yaw = self.yaw + 2.4f;
        f.motor.position.y = session->physics().floorBelow(f.motor.position + Vec3{0, 1, 0}, 6);
        Vec3 at = f.motor.position + Vec3{0, 2.15f, 0};
        Vec3 from = self.motor.position + Vec3{0, 2.7f, 0} + rightFrom(self.yaw) * 1.5f;
        Camera3D cam{rv(from), rv(at), {0, 1, 0}, 50, CAMERA_PERSPECTIVE};
        f.protection = 0;
        // Every clip of the soldier: idle, run and jump with both weapon poses.
        for (Weapon w : {Weapon::Assault, Weapon::Rocket})
        {
            f.arsenal.give(w);
            f.arsenal.select(w);
            f.arsenal.switching = f.arsenal.cooldown = 0;
            const char *states[] = {"idle", "run", "jump", "strafe", "aim", "reload"};
            for (int k = 0; k < 6; k++)
            {
                resetPresentation();
                f.motor.grounded = k != 2;
                f.motor.velocity = k == 1   ? forwardFrom(f.yaw) * tuning::runSpeed
                                   : k == 3 ? rightFrom(f.yaw) * tuning::runSpeed
                                            : Vec3{0, k == 2 ? 2.f : 0, 0};
                f.aiming = k == 4;
                f.pitch = k == 4 ? .53f : 0;
                f.arsenal.reloading = k == 5 ? .5f * spec(w).reloadTime : 0;
                std::string name =
                    std::string("clip_") + (w == Weapon::Rocket ? "rocket_" : "rifle_") + states[k] + ".png";
                capture(name.c_str(), cam, false);
                if (w == Weapon::Assault && k == 0)
                {
                    auto portrait = [&](const char *photo, float angle, float radius, float height, float fov) {
                        auto target = f.motor.position + Vec3{0, height, 0};
                        auto origin = target + forwardFrom(f.yaw + angle) * radius + Vec3{0, .42f, 0};
                        capture(photo, {rv(origin), rv(target), {0, 1, 0}, fov, CAMERA_PERSPECTIVE}, false);
                    };
                    portrait("portrait.png", -.7f, 3.25f, 3.07f, 38);
                    portrait("profile.png", 1.57f, 6.f, 2.05f, 48);
                    portrait("back.png", 3.6f, 6.2f, 2.05f, 47);
                }
            }
        }
        f.arsenal.reloading = 0;
        f.motor.grounded = true;
        f.motor.velocity = {};
        capture("dying0.png", cam, false);
        f.health = 0;
        f.respawn = 5;
        renderer->fall(i, rightFrom(self.yaw) * 1.6f + forwardFrom(self.yaw) * 2.7f + Vec3{0, 1.2f, 0});
        float start = time;
        const char *names[] = {"dying1.png", "dying2.png", "dying3.png"};
        for (int k = 0; k < 3; k++)
        {
            for (int step = 0; step < (k == 0 ? 3 : 27); ++step)
            {
                renderer->tickRagdolls();
            }
            time = start + .05f + .45f * float(k);
            capture(names[k], cam, false);
        }
        // Back in play somewhere else: the body stays, and in the end it sinks.
        f.health = 100;
        f.respawn = 0;
        f.motor.position = f.motor.position + forwardFrom(self.yaw) * 60.f;
        capture("body-left.png", cam, false);
        for (int k = 0; k < 220; k++)
        {
            time += .05f;
            BeginDrawing();
            renderFrame(frameFor(cam, .05f));
            EndDrawing();
        }
        capture("body-sinks.png", cam, false);
        time = start;
        world.fighters = live;
        resetPresentation();
        break;
    }
    // Pickups.
    for (size_t i = 0; i < map->pickups.size(); i++)
    {
        const auto &p = map->pickups[i];
        if (p.kind != PickupKind::Rocket && i != 0)
        {
            continue;
        }
        Vec3 at = p.position + Vec3{0, 1, 0};
        Camera3D cam{rv(at + Vec3{4, 2.5f, 4}), rv(at), {0, 1, 0}, 50, CAMERA_PERSPECTIVE};
        std::string name = "pickup" + std::to_string(i) + ".png";
        float oldTime = world.pickups[i].respawn;
        world.pickups[i].respawn = 0;
        capture(name.c_str(), cam, false);
        if (p.kind == PickupKind::Rocket)
        {
            world.match.mode = GameMode::Arsenal;
            capture("charge.png", cam, false);
            world.pickups[i].respawn = 4;
            capture("cooldown.png", cam, false);
            world.match.mode = GameMode::Classic;
        }
        world.pickups[i].respawn = oldTime;
    }
    Vec3 mid = (map->bounds.min + map->bounds.max) * .5f;
    // Eye level views from waypoints spread over the arena.
    for (size_t n = 0, k = 0; n < map->nav.size() && k < 8; n += map->nav.size() / 8, k++)
    {
        Vec3 eye = map->nav[n].position + Vec3{0, tuning::eyeHeight, 0};
        float bestDistance = 0;
        Vec3 look = eye + Vec3{0, 0, -1};
        for (const auto &other : map->nav)
        {
            Vec3 target = other.position + Vec3{0, tuning::eyeHeight, 0};
            float d = distance(eye, target);
            if (d > bestDistance && menuPhysics->lineOfSight(eye, target))
            {
                bestDistance = d;
                look = target;
            }
        }
        std::string name = "eye" + std::to_string(k) + ".png";
        capture(name.c_str(), Camera3D{rv(eye), rv(look), {0, 1, 0}, 62, CAMERA_PERSPECTIVE}, false);
    }
    capture("orbit.png", Camera3D{{44, 8, -24}, {75, 16, -35}, {0, 1, 0}, 65, CAMERA_PERSPECTIVE}, false);
    capture("loader.png", Camera3D{{13.9f, 4, -18.4f}, {8.4f, 3.9f, -12.64f}, {0, 1, 0}, 58, CAMERA_PERSPECTIVE},
            false);
    {
        gfx::Ferry craft = gfx::Ferry::at(time);
        auto at = craft.centre;
        Vec3 cam = at + craft.basis * Vec3{-45.f, -24.f, 24.f};
        capture("ferry.png", Camera3D{rv(cam), rv(at), {0, 1, 0}, 39, CAMERA_PERSPECTIVE}, false);
    }
    // Inspect the same effects used by live matches at a known simulation age.
    {
        Vec3 centre{62, 0, -36};
        centre.y = session->physics().floorBelow({62, 8, -36}, 11) + .55f;
        Camera3D cam{{48, 9, -30}, rv(centre + Vec3{0, 3.f, 0}), {0, 1, 0}, 61, CAMERA_PERSPECTIVE};
        effects->explosion(centre, {0, 1, 0});
        for (int i = 0; i < 10; i++)
        {
            effects->update(kTickDt);
        }
        effects->tracer({71, 8, -22}, {56, 5, -43}, true);
        effects->boost(centre + Vec3{-3, 4, 4});
        effects->impact({82, 9, -32}, {-1, 0, 0});
        for (int i = 0; i < 3; i++)
        {
            effects->update(kTickDt);
        }
        capture("blast.png", cam, false);
        for (int i = 0; i < 25; i++)
        {
            effects->update(kTickDt);
        }
        capture("embers.png", cam, false);
        effects->clear();
        // A pilot teleporting in, a third of a second after the spawn event.
        Vec3 pad = centre - Vec3{0, .55f, 0};
        effects->spawnFlash(pad, gfx::skinColor(1));
        for (int i = 0; i < 20; i++)
        {
            effects->update(kTickDt);
        }
        capture("spawn.png",
                Camera3D{rv(pad + Vec3{-5, 2.2f, 3}), rv(pad + Vec3{0, 1.2f, 0}), {0, 1, 0}, 55, CAMERA_PERSPECTIVE},
                false);
        effects->clear();
    }
    capture("overview.png", Camera3D{rv(mid + Vec3{-45, 55, 45}), rv(mid), {0, 1, 0}, 50, CAMERA_PERSPECTIVE}, false);
    capture("overview2.png", Camera3D{rv(mid + Vec3{40, 30, -40}), rv(mid), {0, 1, 0}, 55, CAMERA_PERSPECTIVE}, false);
    debug = true;
    capture("colliders.png", Camera3D{rv(mid + Vec3{-20, 18, 25}), rv(mid), {0, 1, 0}, 60, CAMERA_PERSPECTIVE}, false);
    debug = false;
    session.reset();
}
} // namespace lb::client
