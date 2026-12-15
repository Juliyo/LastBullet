#include "client/app.hpp"
#include <cstdio>
#include <cstdlib>
#include <raymath.h>
#include <rlgl.h>
#include <stdexcept>

namespace lb::client
{
namespace
{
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
                                 gfx::Cue::ShootRocket};
    return cues[size_t(w)];
}
gfx::Cue reloadCue(Weapon w)
{
    constexpr gfx::Cue cues[] = {gfx::Cue::ReloadPistol, gfx::Cue::ReloadAssault, gfx::Cue::ReloadSniper,
                                 gfx::Cue::ReloadRocket};
    return cues[size_t(w)];
}
} // namespace

Application::Application(Options o) : options(std::move(o))
{
    const bool automated = options.smoke || !options.shots.empty();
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
    InitWindow(options.width, options.height, "LastBullet");
    if (!IsWindowReady())
    {
        throw std::runtime_error("No se pudo crear la ventana OpenGL 3.3");
    }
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
    ui = std::make_unique<Interface>(assets);
    settings.arena = options.arena.value_or(settings.arena);
    ui->loading(std::string("CARGANDO ") + arenaTitle(settings.arena));
    selectArena(settings.arena);
    renderer = std::make_unique<gfx::Renderer>(assets);
    effects = std::make_unique<gfx::Effects>();
    audio = std::make_unique<gfx::Audio>(assets, options.mute || options.smoke || !options.shots.empty());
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
}

void Application::leave()
{
    session.reset();
    renderer->resetMatch();
    kills.clear();
    feedback = {};
    effects->clear();
    eyeValid = viewPortalTurn = blended = false;
    blendAlpha = 1;
    accumulator = notice = viewKick = hitMarker = hurt = aimBlend = landDip = roll = 0;
    jumpLatch = reloadLatch = fireLatch = false;
    selectLatch = -1;
    stepTimers.fill(0);
    if (!options.smoke && options.shots.empty())
    {
        EnableCursor();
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
        DisableCursor();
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
    reloadLatch |= IsKeyPressed(KEY_R);
    for (int i = 0; i < kWeaponCount; i++)
    {
        if (IsKeyPressed(KEY_ONE + i))
        {
            selectLatch = i;
        }
    }
    float wheel = GetMouseWheelMove();
    if (wheel != 0 && session && session->localSlot() >= 0)
    {
        const auto &me = session->state().fighters[size_t(session->localSlot())];
        int base = selectLatch >= 0 ? selectLatch : int(me.arsenal.current);
        Arsenal probe = me.arsenal;
        probe.current = Weapon(base);
        selectLatch = int(probe.next(wheel < 0 ? 1 : -1));
    }
    // Mouse look happens every frame for responsiveness.
    Vector2 d = GetMouseDelta();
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

Command Application::sampleInput(bool active)
{
    Command c;
    c.sequence = ++sequence;
    c.yaw = yaw;
    c.pitch = pitch;
    c.portalTurn = viewPortalTurn;
    if (active)
    {
        c.forward = int8_t(IsKeyDown(KEY_W) - IsKeyDown(KEY_S));
        c.strafe = int8_t(IsKeyDown(KEY_D) - IsKeyDown(KEY_A));
        c.fire = fireLatch || IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        c.aim = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
        c.jump = jumpLatch;
        c.reload = reloadLatch;
        c.use = IsKeyDown(KEY_E);
        c.select = int8_t(selectLatch);
    }
    c.squad = int8_t(std::exchange(ui->squadRequest, -1));
    jumpLatch = reloadLatch = fireLatch = false;
    selectLatch = -1;
    return c;
}

void Application::step(bool active, ai::Bot *pilot)
{
    auto *world = pilot ? &static_cast<HostSession &>(*session).simulation() : nullptr;
    session->tick(pilot ? pilot->think(*world) : sampleInput(active));
    renderer->tickRagdolls();
    // Emit along the fixed-tick trajectory, regardless of render frame rate.
    for (const auto &p : session->state().projectiles)
    {
        effects->rocketTrail(p.position, p.velocity, kTickDt);
    }
    for (const auto &e : session->takeEvents())
    {
        if (pilot)
        {
            pilot->onEvent(*world, e);
        }
        present(e);
    }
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
        effects->muzzle(muzzle, fwd, w == Weapon::Rocket || w == Weapon::Sniper);
        if (w != Weapon::Rocket)
        {
            effects->tracer(muzzle, e.b, w == Weapon::Sniper);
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
            renderer->kick(w == Weapon::Assault ? .35f : 1.f);
            viewKick += spec(w).recoil;
            if (w == Weapon::Rocket)
            {
                effects->addShake(.25f);
            }
        }
        break;
    }
    case EventType::Hit:
        effects->hit(e.a);
        if (e.actor == me && e.target != me)
        {
            hitMarker = .25f;
            audio->play2D(gfx::Cue::HitMarker, .6f);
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
        if (e.actor == me && e.target != me)
        {
            ++feedback.streak;
            feedback.multi = time - feedback.killTime <= 3.f ? feedback.multi + 1 : 1;
            feedback.killTime = time;
            feedback.defeated = fighter(e.target)->name;
            audio->play2D(gfx::Cue::HitMarker, .54f, 1.26f + .11f * std::min(4, feedback.multi));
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
            if (const Fighter *f = fighter(e.actor))
            {
                audio->play(reloadCue(Weapon(e.detail)), f->eye(), e.actor == me ? .8f : 1.f);
            }
        }
        break;
    case EventType::Spawn:
        effects->spawnFlash(e.a, gfx::skinColor(fighter(e.actor) ? fighter(e.actor)->skin : e.actor));
        if (e.actor == me)
        {
            yaw = s.fighters[size_t(me)].yaw;
            viewPortalTurn = s.fighters[size_t(me)].portalTurn;
            pitch = 0;
            feedback = {};
            hitMarker = hurt = notice = 0;
            aimBlend = viewKick = landDip = 0;
            eyeValid = false;
        }
        break;
    case EventType::Core:
        presentCore(e);
        break;
    case EventType::Heist:
        presentHeist(e);
        break;
    case EventType::Panel:
        if (size_t(e.value) < session->map().panels.size())
        {
            const auto &wall = session->map().props[size_t(session->map().panels[size_t(e.value)])];
            effects->collapse(e.a, wall.basis);
            renderer->blast(e.a);
            audio->play(gfx::Cue::Explosion, e.a, .7f, 1.55f);
            if (me >= 0)
            {
                effects->addShake(std::clamp(.7f - distance(e.a, s.fighters[size_t(me)].eye()) / 24.f, 0.f, .6f));
            }
        }
        break;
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
    auto say = [&](std::string text, float seconds = 2.4f) {
        notice = seconds;
        noticeText = std::move(text);
    };
    auto name = [&](int slot) {
        return slot == me ? std::string("TÚ") : slot >= 0 ? s.fighters[size_t(slot)].name : std::string();
    };
    const int group = std::clamp(int(e.value), 0, heist::squads - 1);
    const std::string team = std::string("ESCUADRA ") + heist::names[group];
    const Color gold{255, 196, 70, 255}, tone = gfx::skinColor(heist::skins[group]);
    const bool ours = group == squad, mine = e.actor == me && me >= 0;
    switch (HeistEvent(e.detail))
    {
    case HeistEvent::Vault:
        effects->spawnFlash(e.a + Vec3{0, 2.6f, 0}, gold);
        audio->play2D(gfx::Cue::Portal, .6f, .8f);
        say("CAJA FUERTE LOCALIZADA");
        break;
    case HeistEvent::Opened:
        effects->cash(e.a, gold);
        audio->play(gfx::Cue::Explosion, e.a, .6f, 1.8f);
        audio->play(gfx::Cue::Launch, e.a, 1.f, .7f);
        say(mine ? "CAJA FUERTE ABIERTA" : team + " ABRE LA CAJA FUERTE");
        break;
    case HeistEvent::Taken:
        effects->pickup(e.a, gold);
        if (mine)
        {
            audio->play2D(gfx::Cue::Pickup, .9f, .8f);
            say("LLEVAS EL BOTÍN    /    DISPARA PARA LANZARLO", 3);
        }
        else
        {
            audio->play(gfx::Cue::Pickup, e.a, 1.f, .8f);
            say(ours ? name(e.actor) + " LLEVA EL BOTÍN" : team + " TIENE EL BOTÍN");
        }
        break;
    case HeistEvent::Dropped:
        effects->pickup(e.a, gold);
        audio->play(gfx::Cue::Portal, e.a, .9f, 1.3f);
        say("BOTÍN EN EL SUELO");
        break;
    case HeistEvent::Thrown:
        audio->play(gfx::Cue::Jump, e.a, 1.f, .7f);
        break;
    case HeistEvent::Deposited:
    case HeistEvent::Stolen: {
        const bool stolen = HeistEvent(e.detail) == HeistEvent::Stolen;
        effects->cash(e.a, tone);
        audio->play(gfx::Cue::Launch, e.a, 1.f, stolen ? 1.25f : .8f);
        audio->play2D(gfx::Cue::Pickup, .7f, ours ? 1.2f : .65f);
        say(ours ? "DEFENDED LA TRANSFERENCIA"
                 : team + (stolen ? " ROBA LA TRANSFERENCIA" : " INICIA LA TRANSFERENCIA"),
            3);
        break;
    }
    case HeistEvent::Paid:
        effects->cash(e.a, tone);
        audio->play(gfx::Cue::Explosion, e.a, .5f, 2.f);
        audio->play2D(gfx::Cue::Health, .9f, ours ? 1.1f : .7f);
        say(team + "   +" + money(heist::lootValue), 3.4f);
        break;
    case HeistEvent::Wiped:
        audio->play2D(gfx::Cue::Death, .55f, ours ? .7f : 1.3f);
        say(ours ? "TU ESCUADRA HA CAÍDO" : team + " ELIMINADA");
        break;
    case HeistEvent::Revived:
        effects->spawnFlash(e.a, tone);
        audio->play(gfx::Cue::Health, e.a);
        if (e.target == me && me >= 0)
        {
            say(name(e.actor) + " TE HA REANIMADO");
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

// Clicks while a machine is being worked on, so it can be heard from the
// next room, and a countdown for the end of a transfer.
void Application::heistAlarm(float dt)
{
    const auto &s = session->state();
    const auto &h = s.match.heist;
    if (s.match.mode != GameMode::Heist || s.match.phase != Phase::Playing)
    {
        workBeep = 0;
        return;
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
        audio->play(gfx::Cue::HitMarker, where, .75f, .7f + .6f * progress);
    }
    else
    {
        float urgency = 1 - float(h.timer) / (8 * kTickRate);
        workBeep = std::lerp(.9f, .25f, urgency);
        audio->play(gfx::Cue::HitMarker, where, 1.f, 1.3f + .4f * urgency);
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
        audio->play2D(gfx::Cue::HitMarker, .3f + .35f * urgency, pitch);
    }
    else
    {
        audio->play(gfx::Cue::HitMarker, session->state().fighters[size_t(m.core.carrier)].eye(), .7f, pitch);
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
    cam.fovy = verticalFov(float(settings.fov)) * zoom;
    if (!f.alive())
    {
        // Death camera: orbit above the body.
        float a = time * .3f;
        Vec3 at = renderer->followBody(me, f.motor.position + Vec3{0, 1, 0});
        Vec3 from = at + Vec3{std::sin(a) * 7, 6, std::cos(a) * 7};
        auto hit = session->physics().raycast(at, from);
        if (hit.hit)
        {
            from = at + (from - at).normalized() * std::max(1.f, hit.distance - .4f);
        }
        cam.position = rv(from);
        cam.target = rv(at);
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
    if (session && session->ready() && session->localSlot() >= 0)
    {
        const auto &me = session->state().fighters[size_t(session->localSlot())];
        if (me.alive() && me.motor.grounded)
        {
            // Lean a little into strafes.
            rollTarget = -me.motor.velocity.dot(rightFrom(yaw)) / tuning::runSpeed * .012f;
        }
    }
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
    if (!options.shots.empty())
    {
        renderShots();
        return 0;
    }
    if (!options.connect.empty())
    {
        startJoin();
    }
    else if (options.smoke)
    {
        if (settings.arena == Arena::Distrito)
        {
            settings.game.mode = GameMode::Heist;
            settings.game.bots = kMaxPlayers - 1;
        }
        startSolo();
    }
    int mostHumans = 0;
    bool sawPlay = false;
    float smokeTime = 0;
    int smokeFrames = 0;
    while (!WindowShouldClose())
    {
        float dt = std::min(GetFrameTime(), .1f);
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
                const bool captureMouse = playing && IsWindowFocused() && !options.smoke;
                if (captureMouse && !IsCursorHidden())
                {
                    DisableCursor();
                }
                else if (!captureMouse && IsCursorHidden())
                {
                    EnableCursor();
                }
                bool active = captureMouse;
                latchInput(active);
                bool paused = ui->page == Screen::Pause && !session->online();
                if (!paused)
                {
                    accumulator += dt;
                    int steps = 0;
                    while (accumulator >= kTickDt && steps < 5)
                    {
                        step(active);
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
                    inMatch = true;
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
        BeginDrawing();
        ClearBackground(BLACK);
        renderer->render(frameFor(camera, dt), *effects);
        HudInfo info;
        if (inMatch)
        {
            info = hudFor(camera);
        }
        Action action = ui->draw(settings, inMatch ? &info : nullptr);
        if (debug)
        {
            DrawFPS(10, GetScreenHeight() - 24);
        }
        EndDrawing();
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
                if (smokeTime > 6 && sawPlay)
                {
                    double luminance = renderer->sceneLuminance();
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
            if (!session || smokeTime > 14)
            {
                std::fprintf(stderr, "Smoke test did not reach gameplay: %s\n", ui->message.c_str());
                return 1;
            }
        }
    }
    return 0;
}

// Distrito from outside and from every floor, and each step of Atraco.
void Application::shootHeist(HostSession &host, const Capture &capture)
{
    auto &w = host.simulation().state();
    const int me = session->localSlot();
    auto &self = w.fighters[size_t(me)];
    auto &heist = w.match.heist;
    effects->clear();
    kills.clear();
    feedback = {};
    hitMarker = hurt = notice = viewKick = landDip = roll = 0;
    self.arsenal.select(Weapon::Assault);
    self.arsenal.switching = self.arsenal.reloading = self.protection = 0;
    for (auto &f : w.fighters)
    {
        f.health = 100;
        f.respawn = f.protection = 0;
    }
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
    auto settle = [&](int ticks) {
        for (int i = 0; i < ticks; i++)
        {
            effects->update(kTickDt);
        }
    };
    overlook("district.png", {-96, 62, 92}, {0, 2, 0}, 52);
    overlook("street.png", {-34, 5, 52}, {0, 8, 10}, 66);
    overlook("block.png", {22, 13, 66}, {-2, 8, 34}, 62);
    overlook("plaza.png", {60, 11, 34}, {8, 5, 0}, 64);
    overlook("top.png", {0, 150, 6}, {0, 0, 0}, 52);
    overlook("skyline.png", {-8, 21, 44}, {60, 22, -60}, 70);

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
        f.motor.position = map->spawns[size_t(i) * 2].position;
    }
    renderer->resetMatch();
    heist.cash = {12250, 4500, 10750};
    heist.status = LootStatus::Locked;
    heist.vault = 0;
    Vec3 into = (vault.position - vault.stand).normalized();
    mate.motor.position = vault.stand - into * 1.f + Vec3{-3.2f, 0, 0};
    self.task = Task::Vault;
    self.taskTicks = uint16_t(heist::vaultTicks * .6f);
    first("vault.png", vault.stand - into * .8f, vault.position + Vec3{0, 1.6f, 0});
    self.task = Task::None;
    first("vault-far.png", map->spawns[0].position, vault.position + Vec3{0, 5, 0});
    heist.status = LootStatus::Loose;
    heist.timer = heist::looseTicks;
    heist.station = {0, 3};
    heist.position = vault.stand + Vec3{0, .5f, 0};
    first("loot.png", vault.stand - into * 5.f, vault.stand + Vec3{0, 1, 0});
    heist.status = LootStatus::Carried;
    heist.carrier = int8_t(me);
    notice = 1;
    noticeText = "LLEVAS EL BOTÍN    /    DISPARA PARA LANZARLO";
    first("carry.png", map->coreSites[0].position, {0, 11, 0});
    notice = 0;
    Vec3 use = (station.position - station.stand).normalized();
    heist.status = LootStatus::Transfer;
    heist.carrier = -1;
    heist.owner = int8_t((self.squad + 1) % 3);
    heist.timer = 14 * kTickRate;
    heist.position = station.position;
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
    heist.status = LootStatus::Carried;
    heist.carrier = int8_t(&rival - w.fighters.data());
    heist.owner = -1;
    renderer->resetMatch();
    first("rival.png", street, rival.motor.position + Vec3{0, 2.4f, 0});
    // A fallen team mate next to us.
    heist.status = LootStatus::Waiting;
    heist.carrier = -1;
    heist.timer = 120;
    rival.motor.position = map->spawns[9].position;
    mate.motor.position = street + ahead * 4.5f;
    renderer->resetMatch();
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
    mate.health = 100;
    mate.respawn = 0;
    // The same wall whole, worn down and broken.
    const auto &wall = map->props[size_t(map->panels[0])];
    Vec3 out = wall.colliderCenter.flat().normalized() * -1.f;
    Vec3 stand = (wall.colliderCenter + out * 8.5f).flat();
    stand.y = session->physics().floorBelow(stand + Vec3{0, 2, 0}, 6);
    first("panel.png", stand, wall.colliderCenter);
    w.panels[0] = 80;
    first("panel-worn.png", stand, wall.colliderCenter);
    w.panels[0] = 0;
    effects->collapse(wall.colliderCenter, wall.basis);
    settle(14);
    first("panel-break.png", stand, wall.colliderCenter);
    settle(200);
    first("panel-open.png", stand, wall.colliderCenter);
    effects->clear();
    for (int level = 0; level < 3; level++)
    {
        const auto &p = map->vaults[size_t(level)];
        first(("interior" + std::to_string(level) + ".png").c_str(), p.stand,
              p.stand * 2.f - p.position + Vec3{0, 3, 0});
    }
    first("bridge.png", map->coreSites[0].position, {0, 11, 0});
    first("crown.png", {0, 16, 3.4f}, {30, 14, 60});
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
    auto capture = [&](const char *name, const Camera3D &camera, bool hud) {
        spectator = !hud;
        hurt = 0;
        for (int i = 0; i < 3; i++)
        { // let effects and buffers settle
            BeginDrawing();
            ClearBackground(BLACK);
            gfx::Frame frame = frameFor(camera, 1.f / 60);
            frame.instantExposure = true;
            renderer->render(frame, *effects);
            if (hud && session)
            {
                HudInfo info = hudFor(camera);
                ui->draw(settings, &info);
            }
            else if (hud)
            {
                ui->draw(settings, nullptr);
            }
            if (i == 2)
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
    if (map->arena == Arena::Distrito)
    {
        settings.game.mode = GameMode::Heist;
        settings.game.bots = kMaxPlayers - 1;
        capture("heist-menu.png", menuCamera(), true);
    }
    settings.game.mode = GameMode::Classic;
    ui->show(Screen::Home);

    GameSettings game = settings.game;
    game.bots = 5;
    if (map->arena == Arena::Distrito)
    {
        game.mode = GameMode::Heist;
        game.bots = kMaxPlayers - 1;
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
        renderer->resetMatch();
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
        renderer->resetMatch();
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
        renderer->resetMatch();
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
    if (map->arena == Arena::Distrito)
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
    for (int w = 0; w < kWeaponCount; w++)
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
    feedback = {yaw + 1.04f, time - .16f, time - .24f, 4, 2, "Atlas"};
    hitMarker = .198f;
    capture("combo.png", matchCamera(1), true);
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
        renderer->resetMatch();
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
                renderer->resetMatch();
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
        time = start;
        world.fighters = live;
        renderer->resetMatch();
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
