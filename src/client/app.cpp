#include "client/app.hpp"
#include <cstdio>
#include <cstdlib>
#include <raymath.h>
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
    settings.load();
    assets = findAssets();
    if (assets.empty())
    {
        throw std::runtime_error("No se encuentra la carpeta assets. Ejecuta scripts\\import-media.ps1");
    }
    SetTraceLogLevel(std::getenv("LASTBULLET_LOG") ? LOG_INFO : LOG_WARNING);
    SetConfigFlags((options.smoke ? 0u : unsigned(FLAG_VSYNC_HINT)) | FLAG_WINDOW_RESIZABLE);
    InitWindow(1600, 900, "LastBullet");
    if (!IsWindowReady())
    {
        throw std::runtime_error("No se pudo crear la ventana OpenGL 3.3");
    }
    SetWindowMinSize(960, 540);
    SetExitKey(KEY_NULL);
    if (Image icon = LoadImage((assets / "ui/logo.png").string().c_str()); IsImageValid(icon))
    {
        SetWindowIcon(icon);
        UnloadImage(icon);
    }
    ui = std::make_unique<Interface>(assets);
    ui->loading("CARGANDO LANDING");
    map = std::make_shared<const MapData>(MapData::load(assets / "maps/landing.json"));
    menuPhysics = std::make_unique<PhysicsWorld>(*map);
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
    kills.clear();
    eyeValid = false;
    EnableCursor();
    audio->setMusic(true);
    ui->show(Screen::Home);
}

void Application::startSolo()
{
    GameSettings game = settings.game;
    game.lobby = false;
    session = std::make_unique<HostSession>(map, game, settings.name, false);
    ui->show(Screen::Match);
    DisableCursor();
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
    if (active)
    {
        c.forward = int8_t(IsKeyDown(KEY_W) - IsKeyDown(KEY_S));
        c.strafe = int8_t(IsKeyDown(KEY_D) - IsKeyDown(KEY_A));
        c.fire = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        c.aim = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
        c.jump = jumpLatch;
        c.reload = reloadLatch;
        c.select = int8_t(selectLatch);
    }
    jumpLatch = reloadLatch = false;
    selectLatch = -1;
    return c;
}

void Application::step(bool active)
{
    session->tick(sampleInput(active));
    for (const auto &e : session->takeEvents())
    {
        present(e);
    }
    int me = session->localSlot();
    if (me >= 0)
    {
        eyePrevious = eyeCurrent;
        eyeCurrent = session->state().fighters[size_t(me)].eye();
        if (!eyeValid)
        {
            eyePrevious = eyeCurrent;
            eyeValid = true;
        }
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
            hurt = std::min(1.f, hurt + float(e.value) / 60.f);
            effects->addShake(std::min(.5f, float(e.value) / 150.f));
        }
        break;
    case EventType::Kill:
        kills.push_back({e.actor, e.target, Weapon(e.detail), time});
        while (kills.size() > 6)
        {
            kills.pop_front();
        }
        audio->play(gfx::Cue::Death, e.a + Vec3{0, 2, 0});
        if (e.actor == me && e.target != me)
        {
            notice = 1.6f;
            noticeText = "HAS ABATIDO A " + s.fighters[size_t(e.target)].name;
        }
        break;
    case EventType::Explosion: {
        effects->explosion(e.a);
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
        effects->pickup(e.a + Vec3{0, 1.3f, 0},
                        kind == PickupKind::Health ? Color{90, 255, 140, 255} : Color{110, 200, 255, 255});
        audio->play(kind == PickupKind::Health ? gfx::Cue::Health : gfx::Cue::Pickup, e.a);
        if (e.actor == me)
        {
            notice = 1.6f;
            noticeText = pickupName(kind);
        }
        break;
    }
    case EventType::Jump:
        audio->play(gfx::Cue::Jump, e.a, e.actor == me ? .45f : .8f, e.detail ? 1.15f : 1.f);
        break;
    case EventType::Land:
        if (e.actor == session->localSlot())
        {
            landDip = std::min(.45f, landDip + float(e.value) * .018f);
        }
        if (e.value > 8)
        {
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
        effects->spawnFlash(e.a);
        if (e.actor == me)
        {
            yaw = s.fighters[size_t(me)].yaw;
            pitch = 0;
            hurt = 0;
            eyeValid = false;
        }
        break;
    case EventType::Round:
        notice = 3;
        noticeText = "FIN DE LA RONDA";
        break;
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
    const auto &s = session->state();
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
        Vec3 at = f.motor.position + Vec3{0, 1, 0};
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
    float shake = effects->shakeAmount();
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
    Vec3 mid = (map->bounds.min + map->bounds.max) * .5f;
    float a = time * .05f;
    Camera3D cam{};
    cam.position = rv(mid + Vec3{std::sin(a) * 42, 24, std::cos(a) * 42});
    cam.target = rv(mid + Vec3{0, 2, 0});
    cam.up = {0, 1, 0};
    cam.fovy = 55;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

gfx::Frame Application::frameFor(const Camera3D &camera, float dt) const
{
    gfx::Frame f;
    f.camera = camera;
    f.time = time;
    f.dt = dt;
    f.colliders = debug;
    f.viewModel = !spectator;
    if (session && session->ready())
    {
        f.state = &session->state();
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
    h.state = &session->state();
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

int Application::run()
{
    if (!options.shots.empty())
    {
        renderShots();
        return 0;
    }
    if (options.smoke)
    {
        startSolo();
        EnableCursor();
    }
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

        Camera3D camera = menuCamera();
        bool inMatch = false;
        if (session)
        {
            session->pump();
            if (auto error = session->error(); !error.empty())
            {
                leave();
                ui->show(Screen::Join);
                ui->message = error;
            }
            else if (session->ready())
            {
                const auto &s = session->state();
                if (ui->page == Screen::Connecting)
                {
                    ui->show(s.match.phase == Phase::Lobby ? Screen::Lobby : Screen::Match);
                }
                if (ui->page == Screen::Lobby && s.match.phase != Phase::Lobby)
                {
                    ui->show(Screen::Match);
                }
                bool playing = ui->page == Screen::Match;
                if (playing && !IsCursorHidden() && !options.smoke)
                {
                    DisableCursor();
                }
                else if (!playing && IsCursorHidden())
                {
                    EnableCursor();
                }
                latchInput(playing && IsWindowFocused() && !options.smoke);
                bool paused = ui->page == Screen::Pause && !session->online();
                if (!paused)
                {
                    accumulator += dt;
                    int steps = 0;
                    while (accumulator >= kTickDt && steps < 5)
                    {
                        step(playing && !options.smoke);
                        accumulator -= kTickDt;
                        steps++;
                    }
                    if (steps == 5)
                    {
                        accumulator = 0;
                    }
                    footsteps(dt);
                }
                int me = session->localSlot();
                if (me >= 0)
                {
                    const auto &f = s.fighters[size_t(me)];
                    float target = f.aiming && f.alive() ? 1.f : 0.f;
                    aimBlend += (target - aimBlend) * std::min(1.f, dt * 14);
                    camera = matchCamera(accumulator / kTickDt);
                    audio->listen(vv(camera.position), yaw);
                    inMatch = true;
                }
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
        }
        if (options.smoke && (smokeTime += dt) > 6)
        {
            std::printf("smoke: %d frames, %.2f ms per frame, luminance %.3f\n", smokeFrames,
                        1000.0 * smokeTime / smokeFrames, double(renderer->sceneLuminance()));
            return session && session->ready() ? 0 : 1;
        }
    }
    return 0;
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
            EndDrawing();
        }
        if (std::getenv("LASTBULLET_LOG"))
        {
            std::printf("%s: luminance %.3f\n", name, double(renderer->sceneLuminance()));
        }
        Image img = LoadImageFromScreen();
        ExportImage(img, (options.shots / name).string().c_str());
        UnloadImage(img);
    };
    time = 3;
    capture("menu.png", menuCamera(), true);

    GameSettings game = settings.game;
    game.bots = 5;
    game.difficulty = ai::Difficulty::Medium;
    game.lobby = false;
    auto host = std::make_unique<HostSession>(map, game, "Piloto", false);
    HostSession *h = host.get();
    session = std::move(host);
    ui->show(Screen::Match);
    int me = session->localSlot();
    for (int i = 0; i < 60 * 8; i++)
    {
        step(false);
        effects->update(kTickDt);
        time += kTickDt;
    }
    auto &world = h->simulation().state();
    auto &self = world.fighters[size_t(me)];
    for (int w = 0; w < kWeaponCount; w++)
    {
        self.arsenal.give(Weapon(w));
    }
    self.health = 100;
    self.respawn = 0;
    // Stand on a waypoint with the longest clear view across the arena.
    float best = 0;
    for (const auto &a : map->nav)
    {
        for (const auto &b : map->nav)
        {
            float d = distance(a.position, b.position);
            Vec3 up{0, 3.4f, 0};
            if (d > best && d < 45 && menuPhysics->lineOfSight(a.position + up, b.position + up))
            {
                best = d;
                self.motor.position = a.position;
                self.yaw = yawTowards(b.position - a.position);
            }
        }
    }
    self.motor.velocity = {};
    yaw = self.yaw;
    pitch = -.05f;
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
    }
    // Third person views of a few soldiers.
    gfx::Frame unused;
    (void)unused;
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
        // Hide the local player's view model by temporarily using a spectator slot.
        auto saved = me;
        (void)saved;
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
        // Put it in front of the local player, where the view is clear.
        f.motor.position = self.motor.position + forwardFrom(self.yaw) * 6.f;
        f.yaw = self.yaw + 2.4f;
        Vec3 at = f.motor.position + Vec3{0, 1.2f, 0};
        Vec3 from = self.motor.position + Vec3{0, 3.2f, 0} + rightFrom(self.yaw) * 1.5f;
        Camera3D cam{rv(from), rv(at), {0, 1, 0}, 50, CAMERA_PERSPECTIVE};
        f.protection = 0;
        // Every clip of the soldier: idle, run and jump with both weapon poses.
        for (Weapon w : {Weapon::Assault, Weapon::Rocket})
        {
            f.arsenal.give(w);
            f.arsenal.select(w);
            f.arsenal.switching = 0;
            const char *states[] = {"idle", "run", "jump"};
            for (int k = 0; k < 3; k++)
            {
                f.motor.grounded = k < 2;
                f.motor.velocity = k == 1 ? forwardFrom(f.yaw) * tuning::runSpeed : Vec3{0, k == 2 ? 2.f : 0, 0};
                std::string name =
                    std::string("clip_") + (w == Weapon::Rocket ? "rocket_" : "rifle_") + states[k] + ".png";
                capture(name.c_str(), cam, false);
            }
        }
        f.motor.grounded = true;
        f.motor.velocity = {};
        capture("dying0.png", cam, false);
        f.health = 0;
        f.respawn = 5;
        float start = time;
        const char *names[] = {"dying1.png", "dying2.png", "dying3.png"};
        for (int k = 0; k < 3; k++)
        {
            time = start + .05f + .45f * float(k);
            capture(names[k], cam, false);
        }
        time = start;
        f.health = 100;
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
        capture(name.c_str(), cam, false);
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
    capture("overview.png", Camera3D{rv(mid + Vec3{-45, 55, 45}), rv(mid), {0, 1, 0}, 50, CAMERA_PERSPECTIVE}, false);
    capture("overview2.png", Camera3D{rv(mid + Vec3{40, 30, -40}), rv(mid), {0, 1, 0}, 55, CAMERA_PERSPECTIVE}, false);
    debug = true;
    capture("colliders.png", Camera3D{rv(mid + Vec3{-20, 18, 25}), rv(mid), {0, 1, 0}, 60, CAMERA_PERSPECTIVE}, false);
    debug = false;
    session.reset();
}
} // namespace lb::client
