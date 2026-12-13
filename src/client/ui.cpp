#include "client/ui.hpp"
#include "client/shaders.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace lb::client
{
namespace
{
using std::string;
constexpr Color dark{7, 13, 31, 255}, panel{13, 23, 48, 239}, line{116, 143, 190, 88}, muted{179, 199, 227, 255},
    red{255, 117, 99, 255}, cyan{94, 243, 255, 255}, amber{255, 185, 67, 255}, violet{192, 150, 255, 255},
    lime{210, 244, 56, 255};
// Team colours of the original soldiers (azul, naranja, amarillo, verde) and extras.
constexpr Color kColors[kMaxPlayers] = {{64, 120, 255, 255},  {255, 128, 40, 255},  {255, 214, 64, 255},
                                        {90, 220, 110, 255},  {120, 200, 255, 255}, {255, 110, 150, 255},
                                        {200, 160, 255, 255}, {240, 240, 240, 255}};
constexpr const char *kDifficulties[] = {"Fácil", "Media", "Difícil", "Pesadilla"};
// Weapon icons inside LastBulletHUD2.png (pistol, assault, sniper, rocket launcher).
constexpr Rectangle kIcons[] = {{1787, 591, 90, 64}, {1729, 727, 158, 68}, {1719, 801, 168, 57}, {1733, 661, 152, 58}};

Font loadFont(const std::filesystem::path &file)
{
    std::vector<int> glyphs;
    for (int i = 32; i < 127; i++)
    {
        glyphs.push_back(i);
    }
    for (int i : {161, 191, 193, 201, 205, 211, 218, 209, 220, 225, 233, 237, 243, 250, 241, 252})
    {
        glyphs.push_back(i);
    }
    Font f = LoadFontEx(file.string().c_str(), 64, glyphs.data(), int(glyphs.size()));
    if (!IsFontValid(f))
    {
        throw std::runtime_error("Falta la fuente " + file.string());
    }
    GenTextureMipmaps(&f.texture);
    SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
    return f;
}
Texture loadTexture(const std::filesystem::path &file)
{
    Texture t = LoadTexture(file.string().c_str());
    if (!IsTextureValid(t))
    {
        throw std::runtime_error("Falta " + file.string());
    }
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    return t;
}

struct Canvas
{
    Font heading, body;
    float scale = std::min(float(GetScreenWidth()) / 1280.f, float(GetScreenHeight()) / 720.f);
    float dx = (float(GetScreenWidth()) / scale - 1280) * .5f, dy = (float(GetScreenHeight()) / scale - 720) * .5f;
    Vector2 mouse{float(GetMouseX()) / scale - dx, float(GetMouseY()) / scale - dy};
    bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    bool hand = false;
    Canvas(Font a, Font b) : heading(a), body(b)
    {
        BeginMode2D({{dx * scale, dy * scale}, {0, 0}, 0, scale});
    }
    ~Canvas()
    {
        EndMode2D();
        if (!IsCursorHidden())
        {
            SetMouseCursor(hand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
        }
    }
    Vector2 project(Vector2 screen) const
    {
        return {screen.x / scale - dx, screen.y / scale - dy};
    }
    void rect(float x, float y, float w, float h, Color c)
    {
        DrawRectangleRec({x, y, w, h}, c);
    }
    void dim(Color color)
    {
        rect(-dx, -dy, 1280 + 2 * dx, 720 + 2 * dy, color);
    }
    float width(const string &s, float size, bool big = false, float spacing = .4f)
    {
        return MeasureTextEx(big ? heading : body, s.c_str(), size, spacing).x;
    }
    void text(const string &s, float x, float y, float size, Color color = WHITE, float align = 0, bool big = false,
              float spacing = .4f)
    {
        Font f = big ? heading : body;
        float w = MeasureTextEx(f, s.c_str(), size, spacing).x;
        DrawTextEx(f, s.c_str(), {x - w * align, y - size * .5f}, size, spacing, color);
    }
    bool hover(Rectangle r)
    {
        bool over = CheckCollisionPointRec(mouse, r);
        hand |= over;
        return over;
    }
    bool button(const string &s, float x, float y, float w, float h, bool primary = false, bool compact = false)
    {
        Rectangle r{x, y, w, h};
        bool over = hover(r);
        Color bg = primary ? (over ? WHITE : cyan) : (over ? Color{39, 63, 97, 253} : panel);
        DrawRectangleRec(r, bg);
        DrawRectangleLinesEx(r, 1, over || primary ? cyan : line);
        if (!compact)
        {
            rect(x, y, 4, h, primary ? WHITE : over ? cyan : Color{92, 107, 163, 255});
            text(s, x + 24, y + h / 2 - 1, 26, primary ? dark : WHITE, 0, true, .9f);
            Color arrow = primary ? dark : cyan;
            float a = x + w - 32, b = y + h * .5f;
            DrawLineEx({a - 4, b - 6}, {a + 3, b}, 2, arrow);
            DrawLineEx({a + 3, b}, {a - 4, b + 6}, 2, arrow);
        }
        else
        {
            text(s, x + w / 2, y + h / 2 - 1, 21, primary ? dark : WHITE, .5f, true);
        }
        return over && click;
    }
    void stepper(const string &label, const string &value, int &number, int low, int high, float y, int step = 1)
    {
        text(label, 80, y, 22, muted);
        if (button("-", 298, y - 19, 40, 38, false, true))
        {
            number = std::max(low, number - step);
        }
        text(value, 413, y, 22, WHITE, .5f);
        if (button("+", 488, y - 19, 40, 38, false, true))
        {
            number = std::min(high, number + step);
        }
    }
};

std::vector<int> ranking(const WorldState &s)
{
    std::vector<int> order;
    for (int n = 0; n < kMaxPlayers; n++)
    {
        if (s.fighters[size_t(n)].active)
        {
            order.push_back(n);
        }
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const auto &p = s.fighters[size_t(a)], &q = s.fighters[size_t(b)];
        return p.kills != q.kills ? p.kills > q.kills : p.deaths < q.deaths;
    });
    return order;
}

void scoreboard(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    c.dim(Fade(dark, .6f));
    c.rect(230, 85, 820, 550, panel);
    c.rect(230, 85, 820, 3, cyan);
    string title = "DEATH MATCH";
    if (s.match.phase == Phase::Intermission && s.match.winner >= 0)
    {
        title = "VICTORIA  /  " + s.fighters[size_t(s.match.winner)].name;
    }
    c.text(title, 267, 137, 33, cyan, 0, true);
    c.text("LANDING    /    " + std::to_string(s.match.fragLimit) + " BAJAS", 1012, 137, 18, muted, 1);
    c.text("NOMBRE", 295, 202, 18, muted);
    c.text("BAJAS", 702, 202, 18, muted, 1);
    c.text("MUERTES", 855, 202, 18, muted, 1);
    c.text("SCORE", 1009, 202, 18, muted, 1);
    float y = 242;
    for (int n : ranking(s))
    {
        const auto &p = s.fighters[size_t(n)];
        Color color = n == h.local ? cyan : WHITE;
        c.rect(262, y - 18, 754, 36, n == h.local ? Color{36, 71, 93, 255} : Fade(dark, .55f));
        c.rect(262, y - 18, 5, 36, kColors[n]);
        c.text(p.name, 295, y, 22, color);
        if (p.bot)
        {
            string label = "IA";
            if (h.debug && h.session)
            {
                label += "  " + h.session->debugState(n);
            }
            c.text(label, 563, y, 17, muted);
        }
        c.text(std::to_string(p.kills), 702, y, 23, color, 1);
        c.text(std::to_string(p.deaths), 855, y, 23, color, 1);
        c.text(std::to_string(std::max(0, p.kills * 100 - p.deaths * 25)), 1009, y, 23, color, 1);
        y += 42;
    }
    c.text(s.match.phase == Phase::Intermission
               ? "Otra ronda en " + std::to_string(int(std::ceil(s.match.timer))) + " s"
               : "TAB    /    Volver a la partida",
           640, 599, 20, muted, .5f);
}

void minimap(Canvas &c, const HudInfo &h)
{
    const auto &map = *h.map;
    constexpr float x0 = 42, y0 = 36, size = 138;
    float spanX = map.bounds.max.x - map.bounds.min.x, spanZ = map.bounds.max.z - map.bounds.min.z;
    float k = size / std::max(spanX, spanZ);
    auto to = [&](Vec3 p) { return Vector2{x0 + (p.x - map.bounds.min.x) * k, y0 + (p.z - map.bounds.min.z) * k}; };
    c.rect(x0 - 10, y0 - 10, size + 20, size + 20, Fade(dark, .84f));
    std::vector<const Prop *> props;
    for (const auto &p : map.props)
    {
        props.push_back(&p);
    }
    std::sort(props.begin(), props.end(), [](auto *a, auto *b) {
        return a->colliderCenter.y + a->colliderHalf.y < b->colliderCenter.y + b->colliderHalf.y;
    });
    for (const auto *p : props)
    {
        Vec3 ax = p->basis.column(0) * p->colliderHalf.x, az = p->basis.column(2) * p->colliderHalf.z;
        ax.y = az.y = 0;
        Vector2 q[4] = {to(p->colliderCenter - ax - az), to(p->colliderCenter + ax - az),
                        to(p->colliderCenter + ax + az), to(p->colliderCenter - ax + az)};
        float top = p->colliderCenter.y + p->colliderHalf.y;
        Color col = p->colliderHalf.y * 2 > 2.5f ? Color{105, 127, 162, 255}
                                                 : (top > 1 ? Color{70, 90, 125, 255} : Color{44, 58, 86, 255});
        DrawTriangle(q[0], q[2], q[1], col);
        DrawTriangle(q[0], q[1], q[2], col);
        DrawTriangle(q[0], q[3], q[2], col);
        DrawTriangle(q[0], q[2], q[3], col);
    }
    for (size_t n = 0; n < map.pickups.size() && n < h.state->pickups.size(); n++)
    {
        if (!h.state->pickups[n].available())
        {
            continue;
        }
        DrawCircleV(to(map.pickups[n].position), 2.6f,
                    map.pickups[n].kind == PickupKind::Health ? Color{111, 243, 156, 255} : amber);
    }
    const auto &me = h.state->fighters[size_t(h.local)];
    Vector2 at = to(me.motor.position);
    Vector2 f{std::sin(me.yaw), -std::cos(me.yaw)}, r{-f.y, f.x};
    auto point = [&](float a, float b) { return Vector2{at.x + f.x * a + r.x * b, at.y + f.y * a + r.y * b}; };
    DrawTriangle(point(8, 0), point(-5, 5), point(-5, -5), cyan);
    DrawTriangle(point(8, 0), point(-5, -5), point(-5, 5), cyan);
    c.rect(x0 - 10, y0 - 10, size + 20, 2, cyan);
    c.rect(x0 + size + 8, y0 - 8, 2, size + 18, {245, 97, 46, 255});
    c.rect(x0 - 10, y0 + size + 8, size + 20, 2, violet);
    c.rect(x0 - 10, y0 - 8, 2, size + 18, amber);
}

void inGame(Canvas &c, const HudInfo &h, Texture hud, Texture scope)
{
    const auto &s = *h.state;
    const auto &p = s.fighters[size_t(h.local)];
    const auto &arsenal = p.arsenal;
    if (h.scoped && p.alive())
    {
        float w = std::max(1280 + 2 * c.dx, (720 + 2 * c.dy) * 16 / 9);
        DrawTexturePro(scope, {0, 0, float(scope.width), float(scope.height)},
                       {640 - w / 2, 360 - w * 9 / 32, w, w * 9 / 16}, {}, 0, WHITE);
    }
    if (h.hurt > 0)
    {
        Color hurt = Fade(RED, std::min(1.f, h.hurt * 1.2f));
        DrawRectangleGradientV(int(-c.dx), int(-c.dy), int(1280 + 2 * c.dx), 150, hurt, BLANK);
        DrawRectangleGradientV(int(-c.dx), int(570 + c.dy), int(1280 + 2 * c.dx), 150, BLANK, hurt);
    }
    // Name tags of visible fighters.
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &q = s.fighters[size_t(i)];
        if (!q.alive() || i == h.local || h.scoped)
        {
            continue;
        }
        Vec3 d = q.eye() - p.eye();
        float dist = d.length();
        if (d.dot(forwardFrom(p.yaw, p.pitch)) <= 0 || dist > 35 ||
            (h.physics && !h.physics->lineOfSight(p.eye(), q.eye())))
        {
            continue;
        }
        Vector2 at =
            c.project(GetWorldToScreen({q.motor.position.x, q.motor.position.y + 4.4f, q.motor.position.z}, h.camera));
        if (at.x < 0 || at.x > 1280 || at.y < 75 || at.y > 600)
        {
            continue;
        }
        string label = q.name;
        if (h.debug && h.session && q.bot)
        {
            label += "  [" + h.session->debugState(i) + "]";
        }
        float w = c.width(label, 17) + 18;
        c.rect(at.x - w / 2, at.y - 11, w, 23, Fade(dark, .75f));
        c.rect(at.x - w / 2, at.y + 11, w, 2, kColors[i]);
        c.text(label, at.x, at.y, 17, q.protection > 0 ? cyan : WHITE, .5f);
    }
    // Crosshair: the gap follows the current spread.
    if (p.alive() && s.match.phase == Phase::Playing && !h.scoped)
    {
        float gap = 5 + h.spread;
        for (int i = 0; i < 4; i++)
        {
            float a = float(i) * kPi / 2;
            Vector2 d{std::cos(a), std::sin(a)};
            Vector2 start{640 + gap * d.x, 360 + gap * d.y}, end{start.x + 8 * d.x, start.y + 8 * d.y};
            DrawLineEx(start, end, 4, Fade(dark, .64f));
            DrawLineEx(start, end, 2, WHITE);
        }
        DrawCircle(640, 360, 1.8f, cyan);
    }
    if (h.hitMarker > 0)
    {
        Color hc = Fade(amber, std::min(1.f, h.hitMarker * 4));
        for (int i = 0; i < 4; i++)
        {
            float a = kPi / 4 + float(i) * kPi / 2;
            Vector2 d{std::cos(a), std::sin(a)};
            DrawLineEx({640 + 9 * d.x, 360 + 9 * d.y}, {640 + 17 * d.x, 360 + 17 * d.y}, 2.5f, hc);
        }
    }
    // Top bar: rank, kills and deaths.
    int rank = 1;
    for (const auto &q : s.fighters)
    {
        if (q.active && (q.kills > p.kills || (q.kills == p.kills && q.deaths < p.deaths)))
        {
            rank++;
        }
    }
    DrawTexturePro(hud, {754, 31, 452, 85}, {457, 16, 366, 68.8f}, {}, 0, WHITE);
    c.text(std::to_string(rank), 500, 49, 32, WHITE, .5f, true);
    c.text(std::to_string(p.kills), 615, 49, 32, WHITE, .5f, true);
    c.text(std::to_string(p.deaths), 730, 49, 32, WHITE, .5f, true);
    c.rect(1154, 16, 101, 32, Fade(dark, .7f));
    c.text(h.ping >= 0 ? std::to_string(h.ping) + " ms" : (h.hosting ? "HOST" : "LOCAL"), 1245, 32, 17, WHITE, 1);
    // Kill feed.
    if (h.kills)
    {
        float y = 71;
        for (auto it = h.kills->rbegin(); it != h.kills->rend() && y < 260; ++it)
        {
            if (h.time - it->time > 6)
            {
                continue;
            }
            const auto &killer = s.fighters[size_t(it->killer)].name;
            const auto &victim = s.fighters[size_t(it->victim)].name;
            string verb = it->killer == it->victim ? "  /  " : "    " + string(spec(it->weapon).name) + "    ";
            string textLine = it->killer == it->victim ? victim + "  cayó" : killer + verb + victim;
            float w = c.width(textLine, 18) + 24;
            c.rect(1248 - w, y - 16, w, 32, Fade(dark, .8f));
            c.rect(1248 - w, y - 16, 3, 32, kColors[it->killer]);
            c.text(textLine, 1237, y, 18, it->killer == h.local || it->victim == h.local ? amber : WHITE, 1);
            y += 38;
        }
    }
    // Health and ammunition panels.
    DrawTexturePro(hud, {117, 899, 344, 140}, {31, 576, 292, 119}, {}, 0, WHITE);
    DrawRectangleGradientV(967, 601, 259, 59, Fade(dark, .82f), Fade(dark, .4f));
    DrawTexturePro(hud, {1476, 899, 344, 140}, {957, 576, 292, 119}, {}, 0, WHITE);
    int health = std::max<int>(0, p.health);
    c.text(std::to_string(health), 101, 646, 30, WHITE, 1, true);
    DrawTexturePro(hud, {1819, 511, 50, 50}, {108, 626, 35, 35}, {}, 0, WHITE);
    auto gauge = [&](float x, float y, float value, float angle, Color shade) {
        DrawRectanglePro({x, y, 149, 25}, {0, 12.5f}, angle, WHITE);
        DrawRectanglePro({x + 2, y, 145, 21}, {0, 10.5f}, angle, dark);
        if (value > 0)
        {
            DrawRectanglePro({x + 5, y, 139 * std::min(1.f, value), 13}, {0, 6.5f}, angle, shade);
        }
    };
    gauge(151, 643, float(health) * .01f, -5, health < 35 ? red : lime);
    Weapon w = arsenal.current;
    auto icon = kIcons[size_t(w)];
    float iw = icon.width * 33 / icon.height;
    DrawTexturePro(hud, icon, {1183 - iw / 2, 625, iw, 33}, {}, 0, WHITE);
    int clip = arsenal.clip[size_t(w)], reserve = arsenal.reserve[size_t(w)];
    c.text(std::to_string(clip), 1005, 619, 26, WHITE, .5f, true);
    c.text("/ " + std::to_string(reserve), 1080, 623, 20, muted, .5f, true);
    gauge(980, 644, float(clip) / float(spec(w).magazine), 5, clip <= spec(w).magazine / 4 ? red : lime);
    // Owned weapons strip.
    float x = 1239;
    for (int i = kWeaponCount - 1; i >= 0; i--)
    {
        if (!arsenal.has(Weapon(i)))
        {
            continue;
        }
        x -= 60;
        bool current = Weapon(i) == w;
        c.rect(x, 545, 54, 30, current ? Color{36, 71, 93, 240} : panel);
        c.rect(x, 573, 54, 2, current ? lime : line);
        c.text(std::to_string(i + 1), x + 9, 559, 16, WHITE, .5f, true);
        auto pic = kIcons[size_t(i)];
        float width = std::min(32.f, pic.width * 18 / pic.height);
        DrawTexturePro(hud, pic, {x + 32 - width / 2, 552, width, width * pic.height / pic.width}, {}, 0,
                       arsenal.ammo(Weapon(i)) > 0 ? (current ? lime : WHITE) : Fade(WHITE, .3f));
    }
    if (arsenal.reloading > 0)
    {
        float k = 1 - arsenal.reloading / spec(w).reloadTime;
        c.rect(583, 447, 114, 4, panel);
        c.rect(583, 447, 114 * k, 4, amber);
        c.text("RECARGANDO", 640, 425, 20, amber, .5f, true);
    }
    else if (arsenal.ammo(w) == 0)
    {
        c.text("SIN MUNICIÓN", 640, 425, 20, amber, .5f, true);
    }
    if (p.protection > 0 && p.alive())
    {
        c.text("PROTECCIÓN", 640, 529, 20, cyan, .5f, true);
    }
    if (h.notice > 0)
    {
        c.text(h.noticeText, 640, 500, 26, Fade(cyan, std::min(1.f, h.notice * 2)), .5f, true);
    }
    if (s.match.phase == Phase::Countdown || (!p.alive() && s.match.phase == Phase::Playing))
    {
        bool countdown = s.match.phase == Phase::Countdown;
        c.rect(435, 275, 410, 136, panel);
        c.rect(435, 275, 410, 3, countdown ? cyan : red);
        c.text(countdown ? "DEATH MATCH" : "REAPARICIÓN", 640, 310, 24, cyan, .5f, true, 2);
        float t = countdown ? s.match.timer : p.respawn;
        c.text(std::to_string(std::max(1, int(std::ceil(t)))), 640, 366, 61, WHITE, .5f, true);
        if (!countdown && p.lastAttacker >= 0 && p.lastAttacker != h.local)
        {
            c.text("Abatido por " + s.fighters[size_t(p.lastAttacker)].name, 640, 440, 20, muted, .5f);
        }
    }
    if (IsKeyDown(KEY_TAB) || s.match.phase == Phase::Intermission)
    {
        scoreboard(c, h);
    }
}
} // namespace

Interface::Interface(const std::filesystem::path &assets)
    : title(loadFont(assets / "ui/Jura-DemiBold.ttf")), body(loadFont(assets / "ui/OpenSans.ttf")),
      logo(loadTexture(assets / "ui/LastBulletHeader.png")), hud(loadTexture(assets / "ui/LastBulletHUD2.png")),
      scope(loadTexture(assets / "ui/sniper.png")), splash(loadTexture(assets / "ui/LastBulletCarga.png")),
      header(LoadShaderFromMemory(nullptr, gl::header)), ips(net::localAddresses())
{
}

Interface::~Interface()
{
    UnloadShader(header);
    UnloadFont(title);
    UnloadFont(body);
    for (Texture t : {logo, hud, scope, splash})
    {
        UnloadTexture(t);
    }
}

void Interface::show(Screen s)
{
    page = s;
    if (s != Screen::Home)
    {
        message.clear();
    }
    focus = 0;
    replace = false;
    if (s == Screen::Join)
    {
        discovery.search();
    }
}

void Interface::loading(const std::string &text)
{
    BeginDrawing();
    ClearBackground(BLACK);
    float sw = float(GetScreenWidth()), sh = float(GetScreenHeight());
    float k = std::max(sw / float(splash.width), sh / float(splash.height));
    DrawTexturePro(splash, {0, 0, float(splash.width), float(splash.height)},
                   {(sw - splash.width * k) / 2, (sh - splash.height * k) / 2, splash.width * k, splash.height * k}, {},
                   0, WHITE);
    {
        Canvas c(title, body);
        c.rect(-c.dx, 640, 1280 + 2 * c.dx, 80 + c.dy, Fade(dark, .8f));
        c.text(text, 640, 676, 22, cyan, .5f, true, 2);
    }
    EndDrawing();
}

Action Interface::draw(Settings &settings, const HudInfo *h)
{
    Canvas c(title, body);
    bool back = IsKeyPressed(KEY_ESCAPE), enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    if (h && page == Screen::Lobby)
    {
        const auto &s = *h->state;
        c.dim(Fade(dark, .73f));
        c.rect(170, 88, 940, 544, panel);
        c.rect(170, 88, 940, 3, cyan);
        c.text("SALA DE ESPERA", 211, 147, 35, WHITE, 0, true);
        c.text("LANDING    /    " + std::to_string(s.match.fragLimit) + " BAJAS", 1065, 147, 21, cyan, 1, true, 1);
        c.rect(211, 191, 858, 1, line);
        int total = 0;
        for (const auto &p : s.fighters)
        {
            total += p.active;
        }
        c.text("PILOTOS    " + std::to_string(total) + " / " + std::to_string(kMaxPlayers), 211, 227, 19, muted, 0,
               true);
        float y = 271;
        for (int n = 0; n < kMaxPlayers; n++)
        {
            const auto &p = s.fighters[size_t(n)];
            if (!p.active)
            {
                continue;
            }
            c.rect(211, y - 11, 4, 22, kColors[n]);
            c.text(p.name, 231, y, 21, n == h->local ? cyan : WHITE);
            c.text(p.bot ? "IA" : n == h->local ? "TÚ" : "EN RED", 580, y, 17, muted, 1);
            y += 36;
        }
        c.rect(620, 220, 1, 328, line);
        c.text(h->hosting ? "INVITAR A LA PARTIDA" : "SERVIDOR", 664, 229, 21, cyan, 0, true);
        if (h->hosting)
        {
            c.text("Comparte tu IP de LAN o VPN.", 664, 275, 20, WHITE);
            if (!ips.empty())
            {
                ipIndex %= int(ips.size());
                c.text(ips[size_t(ipIndex)], 664, 323, 25, WHITE);
                if (ips.size() > 1 && c.button(">", 1015, 302, 51, 43, false, true))
                {
                    ipIndex = (ipIndex + 1) % int(ips.size());
                }
                if (c.button("COPIAR IP", 664, 361, 186, 45, false, true))
                {
                    SetClipboardText(ips[size_t(ipIndex)].c_str());
                    message = "IP copiada";
                }
                c.text(message, 875, 384, 18, muted);
            }
            c.text("Puerto UDP  " + std::to_string(settings.game.port), 664, 445, 18, muted);
            if (c.button("EMPEZAR", 664, 492, 402, 57, true) || enter)
            {
                return Action::Start;
            }
        }
        else
        {
            c.text(settings.address, 664, 280, 24, WHITE);
            c.text("Esperando al anfitrión...", 664, 373, 23, muted);
        }
        if (c.button(h->hosting ? "CERRAR SALA" : "SALIR", 664, 562, 402, 44, false, true) || back)
        {
            return Action::Leave;
        }
        return Action::None;
    }
    if (h)
    {
        inGame(c, *h, hud, scope);
        if (IsKeyPressed(KEY_M))
        {
            minimapVisible = !minimapVisible;
        }
        if (minimapVisible && !h->scoped && h->state->match.phase != Phase::Intermission && !IsKeyDown(KEY_TAB))
        {
            minimap(c, *h);
        }
        if (page == Screen::Match)
        {
            if (back)
            {
                show(Screen::Pause);
            }
            return Action::None;
        }
        c.dim(Fade(dark, .78f));
        c.rect(392, 130, 496, 460, panel);
        c.rect(392, 130, 496, 3, cyan);
        c.text(h->online ? "PARTIDA EN CURSO" : "PAUSA", 640, 187, 32, WHITE, .5f, true);
        c.text(h->hosting  ? "Servidor  /  UDP " + std::to_string(settings.game.port)
               : h->online ? "Conectado a " + settings.address
                           : "Entrenamiento con IA",
               640, 238, 20, muted, .5f);
        if (h->hosting)
        {
            for (size_t n = 0; n < ips.size() && n < 3; n++)
            {
                c.text(ips[n], 640, 274 + float(n) * 24, 20, cyan, .5f);
            }
        }
        c.text("WASD   Mover    /    R   Recargar    /    TAB   Marcador", 640, 368, 17, muted, .5f);
        if (back || enter || c.button("CONTINUAR", 430, 403, 420, 59, true))
        {
            return Action::Resume;
        }
        if (c.button(h->hosting ? "CERRAR PARTIDA" : "VOLVER AL MENÚ", 430, 477, 420, 59))
        {
            return Action::Leave;
        }
        return Action::None;
    }

    c.rect(-c.dx, -c.dy, 544 + c.dx, 720 + 2 * c.dy, Fade(dark, .94f));
    DrawRectangleGradientH(544, int(-c.dy), 247, int(720 + 2 * c.dy), Fade(dark, .94f), BLANK);
    DrawRectangleGradientV(int(-c.dx), 519, int(1280 + 2 * c.dx), int(202 + c.dy), BLANK, dark);
    BeginShaderMode(header);
    DrawTexturePro(logo, {364, 11, 549, 85}, {74, 64, 465, 72}, {}, 0, WHITE);
    EndShaderMode();
    c.rect(80, 165, 36, 3, cyan);
    c.text("LANDING", 131, 166, 19, cyan, 0, true, 2.7f);
    c.text("DEATH MATCH", 528, 166, 18, muted, 1, true, 1.8f);
    c.rect(80, 194, 448, 1, line);
    c.text("PARADOX STUDIOS     /     LASTBULLET   2.0", 80, 679, 16, muted, 0, true, 1.2f);
    c.text("F11    PANTALLA COMPLETA", 1201, 679, 16, muted, 1, true, 1.1f);
    if (!message.empty())
    {
        c.text(message, 80, 623, 19, red);
    }
    if (page == Screen::Home)
    {
        if (c.button("JUGAR CON IA", 80, 235, 448, 63, true) || enter)
        {
            show(Screen::Solo);
        }
        if (c.button("CREAR PARTIDA", 80, 311, 448, 63))
        {
            show(Screen::Host);
        }
        if (c.button("UNIRSE A PARTIDA", 80, 387, 448, 63))
        {
            show(Screen::Join);
        }
        if (c.button("AJUSTES", 80, 477, 215, 48, false, true))
        {
            show(Screen::Options);
        }
        if (c.button("CONTROLES", 312, 477, 216, 48, false, true))
        {
            show(Screen::Help);
        }
        if (c.button("SALIR", 80, 545, 448, 46, false, true))
        {
            return Action::Quit;
        }
        return Action::None;
    }
    if (page == Screen::Connecting)
    {
        c.text("CONECTANDO", 80, 270, 32, WHITE, 0, true);
        c.text(settings.address, 80, 329, 25, cyan);
        if (back || c.button("CANCELAR", 80, 515, 448, 58))
        {
            return Action::Leave;
        }
        return Action::None;
    }
    auto field = [&](const string &label, string &value, int id, float y, size_t limit) {
        c.text(label, 80, y, 22, muted);
        Rectangle r{213, y - 22, 315, 44};
        bool over = c.hover(r);
        if (c.click && over)
        {
            focus = id;
            replace = true;
        }
        else if (c.click && focus == id)
        {
            focus = 0;
        }
        c.rect(r.x, r.y, r.width, r.height, panel);
        DrawRectangleLinesEx(r, 1, focus == id || over ? cyan : line);
        if (focus == id)
        {
            if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_A))
            {
                replace = true;
            }
            if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))
            {
                if (replace)
                {
                    value.clear();
                }
                else if (!value.empty())
                {
                    value.pop_back();
                }
                replace = false;
            }
            if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_V))
            {
                if (const char *clip = GetClipboardText(); clip && std::strlen(clip) <= limit)
                {
                    net::Endpoint ep;
                    if ((id == 1 && net::validName(clip)) || (id == 2 && net::parseEndpoint(clip, ep)))
                    {
                        value = clip;
                        replace = false;
                    }
                }
            }
            for (int ch = GetCharPressed(); ch; ch = GetCharPressed())
            {
                if (ch >= 128)
                {
                    continue;
                }
                char a = char(ch);
                bool ok = id == 1 ? net::validName(string(1, a))
                                  : (std::isalnum((unsigned char)a) || a == '.' || a == ':' || a == '-');
                if (!ok)
                {
                    continue;
                }
                if (replace)
                {
                    value.clear();
                }
                replace = false;
                if (value.size() < limit)
                {
                    value += a;
                }
            }
        }
        if (focus == id && replace)
        {
            c.rect(220, y - 15, 299, 30, {39, 83, 115, 255});
        }
        c.text(value + (focus == id && int(GetTime() * 2) % 2 ? "|" : ""), 226, y, 21, WHITE);
    };
    auto &game = settings.game;
    if (page == Screen::Solo || page == Screen::Host)
    {
        bool solo = page == Screen::Solo;
        game.bots = std::clamp(game.bots, solo ? 1 : 0, kMaxPlayers - (solo ? 1 : 2));
        int difficulty = int(game.difficulty);
        c.text(solo ? "JUGAR CON IA" : "CREAR PARTIDA", 80, 232, 29, WHITE, 0, true);
        field("Nombre", settings.name, 1, 292, 16);
        c.stepper("Bots", std::to_string(game.bots), game.bots, solo ? 1 : 0, kMaxPlayers - (solo ? 1 : 2), 353);
        c.stepper("Dificultad", kDifficulties[difficulty], difficulty, 0, 3, 410);
        game.difficulty = ai::Difficulty(difficulty);
        c.stepper("Objetivo", std::to_string(game.fragLimit) + " bajas", game.fragLimit, 5, 50, 466, 5);
        c.text(solo ? "Partida local  /  ESC para pausar"
                    : "UDP " + std::to_string(game.port) + "   /   los bots ceden su plaza a jugadores",
               80, 515, 18, muted);
        if (c.button(solo ? "INICIAR" : "ABRIR SALA", 80, 550, 300, 53, true) || enter)
        {
            settings.save();
            return solo ? Action::Solo : Action::Host;
        }
    }
    else if (page == Screen::Join)
    {
        discovery.poll();
        c.text("UNIRSE A PARTIDA", 80, 232, 29, WHITE, 0, true);
        field("Nombre", settings.name, 1, 292, 16);
        field("Servidor", settings.address, 2, 352, 64);
        c.text("RED LOCAL", 80, 421, 19, cyan, 0, true);
        if (c.button("BUSCAR", 395, 403, 133, 36, false, true))
        {
            discovery.search();
        }
        const auto &found = discovery.results();
        if (found.empty())
        {
            c.text("Escribe IP[:puerto] o busca salas en la LAN.", 80, 477, 20, muted);
        }
        for (size_t n = 0; n < found.size() && n < 2; n++)
        {
            string label = found[n].address + (found[n].description.empty() ? "" : "  " + found[n].description);
            if (c.button(label, 80, 451 + 42 * float(n), 448, 36, false, true))
            {
                settings.address = found[n].address;
            }
        }
        if (c.button("CONECTAR", 80, 550, 300, 53, true) || enter)
        {
            settings.save();
            return Action::Join;
        }
    }
    else if (page == Screen::Options)
    {
        c.text("AJUSTES", 80, 232, 29, WHITE, 0, true);
        constexpr const char *profiles[] = {"Baja", "Media", "Alta"};
        c.stepper("Sensibilidad", std::to_string(settings.sensitivity), settings.sensitivity, 1, 15, 282);
        c.stepper("Volumen", std::to_string(settings.volume) + " %", settings.volume, 0, 100, 328, 5);
        c.stepper("Música", std::to_string(settings.music) + " %", settings.music, 0, 100, 374, 5);
        c.stepper("Calidad", profiles[settings.quality], settings.quality, 0, 2, 420);
        c.stepper("Campo visión", std::to_string(settings.fov) + "°", settings.fov, 70, 110, 466, 5);
        if (c.button(settings.fullscreen ? "MODO VENTANA" : "PANTALLA COMPLETA", 80, 492, 215, 40, false, true))
        {
            settings.fullscreen = !settings.fullscreen;
        }
        if (c.button(settings.invertY ? "EJE Y INVERTIDO" : "EJE Y NORMAL", 313, 492, 215, 40, false, true))
        {
            settings.invertY = !settings.invertY;
        }
        if (c.button("GUARDAR", 80, 550, 300, 53, true) || enter)
        {
            settings.save();
            show(Screen::Home);
            return Action::ApplySettings;
        }
    }
    else if (page == Screen::Help)
    {
        c.text("CONTROLES", 80, 232, 29, WHITE, 0, true);
        constexpr const char *keys[] = {
            "W A S D", "Espacio", "Clic izquierdo", "Clic derecho", "R", "1 - 4  /  Rueda", "Tabulador", "M",
            "F3",      "Esc"};
        constexpr const char *descriptions[] = {
            "Moverse",  "Saltar / doble salto",   "Disparar",      "Apuntar",        "Recargar", "Cambiar arma",
            "Marcador", "Mostrar u ocultar mapa", "Depuración IA", "Menú de partida"};
        for (int i = 0; i < 10; i++)
        {
            c.text(keys[i], 80, 262 + float(i) * 28, 20, cyan);
            c.text(descriptions[i], 528, 262 + float(i) * 28, 20, WHITE, 1);
        }
    }
    if (c.button("VOLVER", 395, 550, 133, 53, false, true) || back)
    {
        settings.save();
        show(Screen::Home);
        return Action::ApplySettings;
    }
    return Action::None;
}
} // namespace lb::client
