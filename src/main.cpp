// main.cpp — «ЗАХВАТ»: 3D арена-шутер с захватом точек (raylib + C++)
#include "raylib.h"
#include "sim.h"
#include "font_data.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace sim;

// ---------------------------------------------------------------- цвета
static const Color COL_BLUE = {80, 160, 255, 255};
static const Color COL_RED = {255, 90, 90, 255};
static const Color COL_NEUTRAL = {190, 195, 205, 255};
static const Color COL_SKY_TOP = {22, 26, 44, 255};
static const Color COL_SKY_BOT = {64, 74, 108, 255};

static Color teamColor(Team t) {
    if (t == Team::Blue) return COL_BLUE;
    if (t == Team::Red) return COL_RED;
    return COL_NEUTRAL;
}

// ---------------------------------------------------------------- вспомогательное
static Font gFontHud;   // мелкий шрифт
static Font gFontBig;   // крупный шрифт

static float clampf01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

static void textC(const Font& f, const char* t, float cx, float cy, float size, float spacing, Color c) {
    Vector2 m = MeasureTextEx(f, t, size, spacing);
    DrawTextEx(f, t, Vector2{cx - m.x * 0.5f, cy - m.y * 0.5f}, size, spacing, c);
}

static void textL(const Font& f, const char* t, float x, float y, float size, float spacing, Color c) {
    DrawTextEx(f, t, Vector2{x, y}, size, spacing, c);
}

static const char* fmtTime(float t, char* buf, int n) {
    int s = (int)t;
    snprintf(buf, n, "%02d:%02d", s / 60, s % 60);
    return buf;
}

// ---------------------------------------------------------------- звук (процедурная генерация)
enum SfxId { SFX_SHOOT, SFX_HIT, SFX_KILL, SFX_HURT, SFX_CAP, SFX_WIN, SFX_LOSE, SFX_CLICK, SFX_COUNT };

struct Sfx {
    Sound snd[SFX_COUNT];
    bool ok = false;
};

static short* gNoiseBuf = nullptr;
static int gNoiseLen = 0;

static Wave buildWave(int kind) {
    const int RATE = 44100;
    float dur = 0.2f;
    switch (kind) {
        case SFX_SHOOT: dur = 0.14f; break;
        case SFX_HIT:   dur = 0.08f; break;
        case SFX_KILL:  dur = 0.30f; break;
        case SFX_HURT:  dur = 0.25f; break;
        case SFX_CAP:   dur = 0.45f; break;
        case SFX_WIN:   dur = 0.90f; break;
        case SFX_LOSE:  dur = 0.90f; break;
        case SFX_CLICK: dur = 0.05f; break;
        default: break;
    }
    int n = (int)(dur * RATE);
    auto* buf = (short*)malloc((size_t)n * sizeof(short));
    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)RATE;
        float u = t / dur; // 0..1
        float v = 0.f;
        switch (kind) {
            case SFX_SHOOT: {
                float noise = ((float)(rand() % 32768) / 32768.f) * 2.f - 1.f;
                v = noise * expf(-t * 45.f) * 0.8f + sinf(2 * PI * 160.f * t) * expf(-t * 35.f) * 0.5f;
                break;
            }
            case SFX_HIT:
                v = sinf(2 * PI * 880.f * t) * expf(-t * 60.f) * 0.7f;
                break;
            case SFX_KILL: {
                float f = (u < 0.5f) ? 660.f : 990.f;
                v = sinf(2 * PI * f * t) * expf(-t * 9.f) * 0.7f;
                break;
            }
            case SFX_HURT: {
                float noise = ((float)(rand() % 32768) / 32768.f) * 2.f - 1.f;
                v = (noise * 0.5f + sinf(2 * PI * 110.f * t) * 0.8f) * expf(-t * 14.f) * 0.8f;
                break;
            }
            case SFX_CAP: {
                float f = 400.f + 900.f * u;
                v = sinf(2 * PI * f * t) * expf(-t * 6.f) * 0.6f;
                break;
            }
            case SFX_WIN: {
                float f = 523.f;
                if (u > 0.66f) f = 784.f;
                else if (u > 0.33f) f = 659.f;
                v = sinf(2 * PI * f * t) * 0.65f;
                break;
            }
            case SFX_LOSE: {
                float f = 392.f;
                if (u > 0.66f) f = 262.f;
                else if (u > 0.33f) f = 330.f;
                v = sinf(2 * PI * f * t) * 0.65f;
                break;
            }
            case SFX_CLICK: {
                float noise = ((float)(rand() % 32768) / 32768.f) * 2.f - 1.f;
                v = noise * expf(-t * 200.f) * 0.6f;
                break;
            }
            default: break;
        }
        if (v > 1.f) v = 1.f;
        if (v < -1.f) v = -1.f;
        buf[i] = (short)(v * 30000.f);
    }
    Wave w{};
    w.frameCount = (unsigned)n;
    w.sampleRate = RATE;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = buf;
    return w;
}

static Sfx loadSfx() {
    Sfx s;
    if (!IsAudioDeviceReady()) return s;
    for (int i = 0; i < SFX_COUNT; i++) {
        Wave w = buildWave(i);
        s.snd[i] = LoadSoundFromWave(w);
        free(w.data);
    }
    SetSoundVolume(s.snd[SFX_SHOOT], 0.45f);
    SetSoundVolume(s.snd[SFX_HIT], 0.5f);
    SetSoundVolume(s.snd[SFX_HURT], 0.55f);
    SetSoundVolume(s.snd[SFX_CLICK], 0.4f);
    s.ok = true;
    return s;
}

static void play(const Sfx& s, int id) {
    if (s.ok) PlaySound(s.snd[id]);
}

// ---------------------------------------------------------------- рендер мира
static Camera3D buildCam(const Sim& s, float bob, float shake) {
    Camera3D cam{};
    const Player& p = s.player;
    float sy = sinf(p.yaw), cy = cosf(p.yaw);
    float cp = cosf(p.pitch), sp = sinf(p.pitch);
    Vector3 dir = {-sy * cp, sp, -cy * cp};
    cam.position = Vector3{p.pos.x, p.pos.y + 1.6f + bob, p.pos.z};
    if (shake > 0.f) {
        cam.position.x += ((rand() % 1000) / 1000.f - 0.5f) * shake;
        cam.position.y += ((rand() % 1000) / 1000.f - 0.5f) * shake;
    }
    cam.target = Vector3{cam.position.x + dir.x, cam.position.y + dir.y, cam.position.z + dir.z};
    cam.up = Vector3{0, 1, 0};
    cam.fovy = 75.f;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

static Camera3D menuCam() {
    Camera3D cam{};
    float t = (float)GetTime() * 0.12f;
    cam.position = Vector3{cosf(t) * 52.f, 24.f, sinf(t) * 52.f};
    cam.target = Vector3{0, 2.f, 0};
    cam.up = Vector3{0, 1, 0};
    cam.fovy = 60.f;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

static void drawWorld(const Sim& s, const Camera3D& cam) {
    BeginMode3D(cam);

    // пол
    DrawPlane(Vector3{0, 0, 0}, Vector2{200, 200}, Color{38, 42, 52, 255});
    DrawGrid(80, 1.0f);

    // солнце-диск на небе (декор)
    DrawSphere(Vector3{-90, 70, -140}, 10.f, Color{255, 214, 120, 255});

    // боксы
    for (size_t i = 0; i < s.boxes.size(); i++) {
        const Box& b = s.boxes[i];
        Vector3 c = {(b.min.x + b.max.x) * 0.5f, (b.min.y + b.max.y) * 0.5f, (b.min.z + b.max.z) * 0.5f};
        Vector3 sz = {b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z};
        Color fill;
        float h = b.max.y;
        if (h >= 5.f) fill = Color{58, 64, 80, 255};
        else if (h >= 2.f) fill = Color{74, 84, 102, 255};
        else fill = Color{116, 92, 64, 255};
        DrawCube(c, sz.x, sz.y, sz.z, fill);
        DrawCubeWires(c, sz.x, sz.y, sz.z, Color{30, 34, 44, 255});
    }

    // зоны
    for (const Zone& z : s.zones) {
        Color col = teamColor(z.owner);
        // диск
        DrawCylinder(Vector3{z.pos.x, 0.02f, z.pos.z}, z.radius, z.radius, 0.10f, 40,
                     Color{col.r, col.g, col.b, 70});
        // кольцо-владение
        DrawCircle3D(Vector3{z.pos.x, 0.14f, z.pos.z}, z.radius, Vector3{1, 0, 0}, -90.f,
                     Color{col.r, col.g, col.b, 230});
        // луч-метка
        DrawCylinderEx(Vector3{z.pos.x, 0.1f, z.pos.z}, Vector3{z.pos.x, 7.f, z.pos.z},
                       0.30f, 0.10f, 8, Color{col.r, col.g, col.b, 55});
        // дуга прогресса захвата
        if (z.progress > 1.f && z.capturing != Team::Neutral) {
            Color pc = teamColor(z.capturing);
            int segs = 40;
            float step = (z.progress / 100.f) * 2.f * PI / segs;
            float r = z.radius + 0.45f;
            Vector3 prev = {z.pos.x + cosf(-PI * 0.5f) * r, 0.16f, z.pos.z + sinf(-PI * 0.5f) * r};
            for (int i = 1; i <= segs; i++) {
                float a = -PI * 0.5f + step * i;
                Vector3 cur = {z.pos.x + cosf(a) * r, 0.16f, z.pos.z + sinf(a) * r};
                DrawLine3D(prev, cur, pc);
                prev = cur;
            }
        }
    }

    // боты
    for (const Bot& b : s.bots) {
        if (!b.alive) continue;
        float sy = sinf(b.yaw), cy = cosf(b.yaw);
        Vector3 fwd = {-sy, 0.f, -cy};
        Color body = COL_RED;
        DrawCapsule(Vector3{b.pos.x, b.pos.y + 0.45f, b.pos.z},
                    Vector3{b.pos.x, b.pos.y + 1.25f, b.pos.z}, 0.34f, 10, 6, body);
        DrawSphere(Vector3{b.pos.x, b.pos.y + 1.55f, b.pos.z}, 0.26f, Color{235, 170, 150, 255});
        // винтовка
        Vector3 gun = {b.pos.x + fwd.x * 0.45f, b.pos.y + 1.15f, b.pos.z + fwd.z * 0.45f};
        DrawCube(gun, 0.10f, 0.10f, 0.75f, Color{40, 40, 46, 255});
        // полоса HP
        float hpw = 0.9f;
        float hpf = clampf01(b.hp / 100.f);
        Vector3 hpBg = {b.pos.x, b.pos.y + 2.0f, b.pos.z};
        // рисуем в 2D позже — здесь только маркер-точка основания
        (void)hpw; (void)hpf; (void)hpBg;
    }

    // трассеры
    for (const Tracer& t : s.tracers) {
        unsigned char a = (unsigned char)(clampf01(t.life / 0.07f) * 220.f);
        DrawLine3D(Vector3{t.a.x, t.a.y, t.a.z}, Vector3{t.b.x, t.b.y, t.b.z},
                   Color{255, 240, 170, a});
    }

    // эффекты попаданий
    for (const HitFx& h : s.hits) {
        float k = clampf01(h.life / (h.big ? 0.4f : 0.25f));
        float r = (h.big ? 0.55f : 0.18f) * (1.4f - k);
        Color c = h.big ? Color{255, 120, 60, (unsigned char)(k * 230)}
                        : Color{255, 230, 120, (unsigned char)(k * 230)};
        DrawSphere(Vector3{h.pos.x, h.pos.y, h.pos.z}, r, c);
    }

    EndMode3D();
}

// ---------------------------------------------------------------- HUD
static void drawCrosshair(const Sim& s, int W, int H) {
    bool hit = (s.time - s.lastHitMark) < 0.15f;
    int cx = W / 2, cy = H / 2;
    Color c = hit ? Color{255, 90, 90, 255} : Color{240, 244, 255, 220};
    int gap = hit ? 4 : 6, len = 7;
    DrawLine(cx - gap - len, cy, cx - gap, cy, c);
    DrawLine(cx + gap, cy, cx + gap + len, cy, c);
    DrawLine(cx, cy - gap - len, cx, cy - gap, c);
    DrawLine(cx, cy + gap, cx, cy + gap + len, c);
    DrawRectangle(cx - 1, cy - 1, 2, 2, c);
    if (hit) {
        DrawLine(cx - 10, cy - 10, cx - 5, cy - 5, c);
        DrawLine(cx + 10, cy - 10, cx + 5, cy - 5, c);
        DrawLine(cx - 10, cy + 10, cx - 5, cy + 5, c);
        DrawLine(cx + 10, cy + 10, cx + 5, cy + 5, c);
    }
}

static void drawMinimap(const Sim& s, int W) {
    const float size = 176.f;
    const float x0 = (float)W - size - 16.f, y0 = 16.f;
    const float scale = size / 86.f; // мир ±43
    auto mx = [&](float wx) { return x0 + (wx + 43.f) * scale; };
    auto mz = [&](float wz) { return y0 + (wz + 43.f) * scale; };

    DrawRectangle((int)x0 - 2, (int)y0 - 2, (int)size + 4, (int)size + 4, Color{0, 0, 0, 160});
    DrawRectangleLines((int)x0 - 2, (int)y0 - 2, (int)size + 4, (int)size + 4, Color{120, 130, 150, 220});

    for (const Box& b : s.boxes) {
        float rx = mx(b.min.x), rz = mz(b.min.z);
        float rw = (b.max.x - b.min.x) * scale, rh = (b.max.z - b.min.z) * scale;
        DrawRectangle((int)rx, (int)rz, (int)rw, (int)rh, Color{95, 105, 125, 200});
    }
    for (const Zone& z : s.zones) {
        Color c = teamColor(z.owner);
        DrawCircleV(Vector2{mx(z.pos.x), mz(z.pos.z)}, z.radius * scale, Color{c.r, c.g, c.b, 120});
        DrawCircleLines((int)mx(z.pos.x), (int)mz(z.pos.z), (int)(z.radius * scale),
                        Color{c.r, c.g, c.b, 255});
        char lb[2] = {z.id, 0};
        textL(gFontHud, lb, mx(z.pos.x) - 4, mz(z.pos.z) - 6, 12, 1, WHITE);
    }
    for (const Bot& b : s.bots) {
        if (!b.alive) continue;
        DrawCircleV(Vector2{mx(b.pos.x), mz(b.pos.z)}, 3.f, COL_RED);
    }
    if (s.player.alive) {
        Vector2 p = {mx(s.player.pos.x), mz(s.player.pos.z)};
        float sy = sinf(s.player.yaw), cy = cosf(s.player.yaw);
        Vector2 dir = {-sy, -cy};
        DrawLineEx(p, Vector2{p.x + dir.x * 9.f, p.y + dir.y * 9.f}, 2.f, COL_BLUE);
        DrawCircleV(p, 3.5f, COL_BLUE);
    }
}

static void drawWeapon(const Sim& s, int W, int H) {
    const Player& p = s.player;
    if (!p.alive) return;

    float sinceShot = s.time - p.lastShot;
    float recoil = (sinceShot < 0.12f) ? (0.12f - sinceShot) / 0.12f : 0.f;

    float bob = 0.f, dip = 0.f;
    if (p.reloading) {
        float prog = 1.f - p.reloadT / 1.4f;
        dip = sinf(prog * PI) * 70.f;
    }
    float sway = sinf((float)GetTime() * 9.f) * 3.f + recoil * 4.f;

    float bx = W * 0.58f + sway;
    float by = H - 118.f + dip + recoil * 26.f;

    // ствол
    DrawRectangle((int)(bx + 78), (int)(by + 8), 130, 14, Color{52, 54, 62, 255});
    DrawRectangle((int)(bx + 78), (int)(by + 8), 130, 4, Color{78, 82, 94, 255});
    // корпус
    DrawRectangle((int)bx, (int)(by - 6), 96, 36, Color{46, 48, 56, 255});
    DrawRectangle((int)bx, (int)(by - 6), 96, 6, Color{70, 74, 86, 255});
    // магазин
    DrawRectangle((int)(bx + 26), (int)(by + 30), 22, 40, Color{40, 42, 50, 255});
    // приклад
    DrawRectangle((int)(bx - 54), (int)(by + 2), 56, 22, Color{62, 50, 40, 255});
    // цевьё-подсветка
    DrawRectangle((int)(bx + 96), (int)(by + 22), 60, 6, Color{60, 64, 76, 255});
    // рука
    DrawRectangle((int)(bx + 40), (int)(by + 34), 34, 60, Color{222, 178, 140, 255});

    // вспышка
    if (sinceShot < 0.05f && !p.reloading) {
        float fx = bx + 212, fy = by + 15;
        float k = sinceShot / 0.05f;
        Color fl = Color{255, 230, 140, (unsigned char)(240 * (1.f - k))};
        DrawCircleV(Vector2{fx, fy}, 16.f * (1.f - k * 0.5f), fl);
        DrawCircleV(Vector2{fx, fy}, 8.f, WHITE);
    }
}

static void drawHud(const Sim& s, const Camera3D& cam, int W, int H) {
    char buf[64];

    // ---- верх: счёт
    int cx = W / 2;
    textL(gFontHud, "СИНИЕ", cx - 190, 14, 18, 1, COL_BLUE);
    snprintf(buf, sizeof buf, "%d", (int)s.scoreB);
    textL(gFontBig, buf, cx - 120, 8, 34, 1, COL_BLUE);

    snprintf(buf, sizeof buf, "%d", (int)s.scoreR);
    Vector2 mr = MeasureTextEx(gFontBig, buf, 34, 1);
    textL(gFontBig, buf, cx + 90 - mr.x, 8, 34, 1, COL_RED);
    textL(gFontHud, "КРАСНЫЕ", cx + 96, 14, 18, 1, COL_RED);

    textC(gFontHud, "до 60", cx, 46, 14, 1, Color{170, 178, 196, 255});

    // ---- чипы зон
    float chipX = cx - 66.f;
    for (const Zone& z : s.zones) {
        Color c = teamColor(z.owner);
        DrawRectangle((int)chipX, 64, 40, 22, Color{c.r, c.g, c.b, 60});
        DrawRectangleLines((int)chipX, 64, 40, 22, Color{c.r, c.g, c.b, 255});
        char lb[2] = {z.id, 0};
        textC(gFontHud, lb, chipX + 12, 75, 16, 1, c);
        // прогресс захвата
        if (z.progress > 1.f && z.capturing != Team::Neutral) {
            float w = 22.f * (z.progress / 100.f);
            Color pc = teamColor(z.capturing);
            DrawRectangle((int)(chipX + 16), 71, (int)w, 10, pc);
        }
        chipX += 46.f;
    }

    // ---- таймер
    textC(gFontHud, fmtTime(s.stats.time, buf, sizeof buf), cx, 96, 16, 1, Color{170, 178, 196, 255});

    // ---- лента событий (слева сверху)
    float fy = 16.f;
    for (const FeedEntry& f : s.feed) {
        unsigned char a = (unsigned char)(clampf01(f.life) * 255.f);
        textL(gFontHud, f.text.c_str(), 16, fy, 17, 1, Color{235, 238, 248, a});
        fy += 24.f;
    }

    // ---- миникарта
    drawMinimap(s, W);

    // ---- здоровье (слева снизу)
    int hp = (int)s.player.hp;
    DrawRectangle(16, H - 54, 240, 26, Color{0, 0, 0, 150});
    Color hpc = hp > 55 ? Color{90, 220, 120, 255} : (hp > 25 ? Color{240, 200, 80, 255} : Color{240, 90, 90, 255});
    DrawRectangle(18, H - 52, (int)(236 * clampf01(s.player.hp / 100.f)), 22, hpc);
    snprintf(buf, sizeof buf, "HP %d", hp);
    textL(gFontHud, buf, 26, H - 50, 18, 1, BLACK);

    // ---- патроны (справа снизу)
    if (s.player.alive) {
        if (s.player.reloading) {
            textL(gFontHud, "ПЕРЕЗАРЯДКА...", W - 210, H - 78, 18, 1, Color{240, 200, 80, 255});
        }
        snprintf(buf, sizeof buf, "%d / 30", s.player.ammo);
        textL(gFontBig, buf, W - 170, H - 56, 32, 1,
              s.player.ammo <= 6 ? Color{240, 90, 90, 255} : WHITE);
    }

    // ---- прицел / оружие / урон
    drawCrosshair(s, W, H);
    drawWeapon(s, W, H);

    // виньетка урона
    if (s.player.alive) {
        float since = s.time - s.player.lastDamage;
        if (since < 0.45f) {
            float k = 1.f - since / 0.45f;
            unsigned char a = (unsigned char)(k * 130.f);
            DrawRectangle(0, 0, W, 80, Color{200, 20, 20, (unsigned char)(a * 0.7f)});
            DrawRectangle(0, H - 80, W, 80, Color{200, 20, 20, (unsigned char)(a * 0.7f)});
            DrawRectangle(0, 0, 90, H, Color{200, 20, 20, (unsigned char)(a * 0.5f)});
            DrawRectangle(W - 90, 0, 90, H, Color{200, 20, 20, (unsigned char)(a * 0.5f)});
        }
        if (s.player.hp < 30.f) {
            float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 6.f);
            unsigned char a = (unsigned char)(30 + 40 * pulse);
            DrawRectangle(0, 0, W, 70, Color{180, 10, 10, a});
            DrawRectangle(0, H - 70, W, 70, Color{180, 10, 10, a});
        }
    }

    // ---- подписи ботов (имя + HP)
    Vector3 fwd = {cam.target.x - cam.position.x, cam.target.y - cam.position.y, cam.target.z - cam.position.z};
    float flen = sqrtf(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z);
    if (flen > 0.001f) { fwd.x /= flen; fwd.y /= flen; fwd.z /= flen; }
    for (const Bot& b : s.bots) {
        if (!b.alive) continue;
        Vector3 to = {b.pos.x - cam.position.x, b.pos.y - cam.position.y, b.pos.z - cam.position.z};
        if (to.x * fwd.x + to.y * fwd.y + to.z * fwd.z <= 0.5f) continue;
        Vector2 sp = GetWorldToScreen(Vector3{b.pos.x, b.pos.y + 2.15f, b.pos.z}, cam);
        if (sp.x < -50 || sp.x > W + 50 || sp.y < -30 || sp.y > H + 30) continue;
        Vector2 m = MeasureTextEx(gFontHud, b.name.c_str(), 15, 1);
        textL(gFontHud, b.name.c_str(), sp.x - m.x * 0.5f, sp.y - 16, 15, 1, Color{255, 210, 210, 255});
        DrawRectangle((int)(sp.x - 30), (int)(sp.y + 2), 60, 6, Color{0, 0, 0, 170});
        DrawRectangle((int)(sp.x - 29), (int)(sp.y + 3), (int)(58 * clampf01(b.hp / 100.f)), 4, COL_RED);
    }

    // ---- смерть
    if (!s.player.alive) {
        DrawRectangle(0, 0, W, H, Color{120, 0, 0, 90});
        textC(gFontBig, "ВЫ ПОГИБЛИ", cx, H / 2 - 24, 56, 2, WHITE);
        snprintf(buf, sizeof buf, "возрождение через %.1f", s.player.respawn);
        textC(gFontHud, buf, cx, H / 2 + 30, 22, 1, Color{255, 220, 220, 255});
    }
}

// ---------------------------------------------------------------- экраны
static void drawMenu(int W, int H) {
    DrawRectangle(0, 0, W, H, Color{8, 10, 18, 150});
    int cx = W / 2;
    textC(gFontBig, "ЗАХВАТ", cx, H * 0.26f, 96, 6, WHITE);
    textC(gFontHud, "3D-арена · шутер от первого лица · захват точек", cx, H * 0.26f + 66, 22, 1,
          Color{160, 200, 255, 255});

    const char* lines[] = {
        "WASD — движение          Мышь — прицел",
        "ЛКМ — огонь              R — перезарядка",
        "SHIFT — спринт            ПРОБЕЛ — прыжок",
        "ESC — пауза              F11 — полный экран",
        "",
        "Захватывайте точки A, B и C и наберите 60 очков раньше красных.",
    };
    float y = H * 0.46f;
    for (const char* l : lines) {
        if (l[0]) textC(gFontHud, l, cx, y, 20, 1, Color{225, 230, 242, 255});
        y += 32.f;
    }

    float blink = 0.55f + 0.45f * sinf((float)GetTime() * 4.f);
    textC(gFontBig, "НАЖМИТЕ ENTER — ЧТОБЫ НАЧАТЬ", cx, H * 0.82f, 30, 2,
          Color{255, 220, 90, (unsigned char)(blink * 255)});
    textC(gFontHud, "C++ · raylib · процедурный ИИ и звук", cx, H - 30, 15, 1,
          Color{130, 140, 160, 255});
}

static void drawPause(int W, int H) {
    DrawRectangle(0, 0, W, H, Color{0, 0, 0, 150});
    int cx = W / 2;
    textC(gFontBig, "ПАУЗА", cx, H * 0.32f, 64, 4, WHITE);
    textC(gFontHud, "ESC — продолжить        R — заново        M — в меню", cx, H * 0.5f, 22, 1,
          Color{225, 230, 242, 255});
}

static void drawEnd(const Sim& s, bool win, int W, int H) {
    DrawRectangle(0, 0, W, H, win ? Color{10, 30, 60, 170} : Color{50, 8, 8, 170});
    int cx = W / 2;
    textC(gFontBig, win ? "ПОБЕДА СИНИХ!" : "ПОРАЖЕНИЕ", cx, H * 0.3f, 64, 4,
          win ? Color{140, 210, 255, 255} : Color{255, 150, 150, 255});
    char buf[128];
    snprintf(buf, sizeof buf, "Счёт  %d : %d", (int)s.scoreB, (int)s.scoreR);
    textC(gFontHud, buf, cx, H * 0.3f + 56, 26, 1, WHITE);
    char tb[16];
    snprintf(buf, sizeof buf, "Убийства: %d    Смерти: %d    Время: %s",
             s.stats.kills, s.stats.deaths, fmtTime(s.stats.time, tb, sizeof tb));
    textC(gFontHud, buf, cx, H * 0.3f + 92, 22, 1, Color{220, 226, 240, 255});
    if (s.endT > 0.5f) {
        float blink = 0.55f + 0.45f * sinf((float)GetTime() * 4.f);
        textC(gFontBig, "ENTER — заново       ESC — в меню", cx, H * 0.72f, 28, 2,
              Color{255, 220, 90, (unsigned char)(blink * 255)});
    }
}

// ================================================================ main
int main() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "ЗАХВАТ — Capture Zone (C++ / raylib)");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    InitAudioDevice();

    // шрифт из встроенного TTF (латиница + кириллица)
    {
        std::vector<int> cps;
        for (int c = 32; c < 127; c++) cps.push_back(c);
        for (int c = 0x400; c <= 0x45F; c++) cps.push_back(c);
        cps.push_back(0x00AB); cps.push_back(0x00BB);
        cps.push_back(0x2014); cps.push_back(0x2026); cps.push_back(0x2192);
        gFontHud = LoadFontFromMemory(".ttf", kFontTTF, (int)kFontTTFSize, 32, cps.data(), (int)cps.size());
        gFontBig = LoadFontFromMemory(".ttf", kFontTTF, (int)kFontTTFSize, 96, cps.data(), (int)cps.size());
        SetTextureFilter(gFontHud.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureFilter(gFontBig.texture, TEXTURE_FILTER_BILINEAR);
    }

    Sfx sfx = loadSfx();

    Sim s;
    init(s);
    s.phase = Phase::Menu;

    // состояние для звуковых триггеров
    int prevKills = 0, prevAmmo = 30;
    float prevLastShot = -1000.f, prevLastDamage = -1000.f, prevHitMark = -1000.f;
    bool prevReloading = false;
    Team prevOwner[3] = {Team::Neutral, Team::Neutral, Team::Neutral};
    Phase prevPhase = Phase::Menu;
    bool cursorLocked = false;

    float bobPhase = 0.f;

    while (!WindowShouldClose()) {
        int W = GetScreenWidth(), H = GetScreenHeight();
        float dt = GetFrameTime();

        // ---- глобальные клавиши
        if (IsKeyPressed(KEY_F11)) ToggleFullscreen();

        Phase ph = s.phase;

        // ---- переходы состояний
        if (ph == Phase::Menu) {
            if (IsKeyPressed(KEY_ENTER)) {
                reset(s);
                prevPhase = Phase::Menu;
                if (!cursorLocked) { DisableCursor(); cursorLocked = true; }
            }
            if (IsKeyPressed(KEY_ESCAPE)) break;
        } else if (ph == Phase::Playing) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                s.phase = Phase::Paused;
                if (cursorLocked) { EnableCursor(); cursorLocked = false; }
            }
        } else if (ph == Phase::Paused) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                s.phase = Phase::Playing;
                if (!cursorLocked) { DisableCursor(); cursorLocked = true; }
            }
            if (IsKeyPressed(KEY_R)) {
                reset(s);
                if (!cursorLocked) { DisableCursor(); cursorLocked = true; }
            }
            if (IsKeyPressed(KEY_M)) {
                s.phase = Phase::Menu;
                if (cursorLocked) { EnableCursor(); cursorLocked = false; }
            }
        } else if (ph == Phase::Won || ph == Phase::Lost) {
            if (IsKeyPressed(KEY_ENTER) && s.endT > 0.5f) {
                reset(s);
                if (!cursorLocked) { DisableCursor(); cursorLocked = true; }
            }
            if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_M)) {
                s.phase = Phase::Menu;
                if (cursorLocked) { EnableCursor(); cursorLocked = false; }
            }
        }

        // ---- ввод в симуляцию
        Input in;
        if (s.phase == Phase::Playing) {
            if (IsKeyDown(KEY_W)) in.moveF += 1.f;
            if (IsKeyDown(KEY_S)) in.moveF -= 1.f;
            if (IsKeyDown(KEY_D)) in.moveR += 1.f;
            if (IsKeyDown(KEY_A)) in.moveR -= 1.f;
            in.sprint = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            in.jump = IsKeyDown(KEY_SPACE);
            in.fire = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
            in.reloadPressed = IsKeyPressed(KEY_R);
            Vector2 md = GetMouseDelta();
            // защита от всплесков при захвате мыши
            in.lookX = fabsf(md.x) > 200.f ? 0.f : md.x;
            in.lookY = fabsf(md.y) > 200.f ? 0.f : md.y;
            update(s, in, dt);
        } else if (s.phase == Phase::Won || s.phase == Phase::Lost) {
            update(s, in, dt); // продолжаем чистку эффектов и endT
        }

        // ---- звуковые события
        if (sfx.ok) {
            if (s.player.lastShot != prevLastShot) { play(sfx, SFX_SHOOT); prevLastShot = s.player.lastShot; }
            if (s.lastHitMark != prevHitMark) { play(sfx, SFX_HIT); prevHitMark = s.lastHitMark; }
            if (s.stats.kills != prevKills) { play(sfx, SFX_KILL); prevKills = s.stats.kills; }
            if (s.player.lastDamage != prevLastDamage) { play(sfx, SFX_HURT); prevLastDamage = s.player.lastDamage; }
            if (s.player.reloading && !prevReloading) play(sfx, SFX_CLICK);
            prevReloading = s.player.reloading;
            for (int i = 0; i < 3; i++) {
                if (s.zones[i].owner != prevOwner[i]) {
                    if (s.zones[i].owner != Team::Neutral) play(sfx, SFX_CAP);
                    prevOwner[i] = s.zones[i].owner;
                }
            }
            if (s.phase != prevPhase) {
                if (s.phase == Phase::Won) play(sfx, SFX_WIN);
                if (s.phase == Phase::Lost) play(sfx, SFX_LOSE);
                prevPhase = s.phase;
            }
        }

        // ---- покачивание камеры
        float speed2 = sqrtf(s.player.vel.x * s.player.vel.x + s.player.vel.z * s.player.vel.z);
        if (s.player.alive && speed2 > 1.f && s.player.pos.y <= 0.02f)
            bobPhase += dt * (speed2 > 8.f ? 13.f : 10.f);
        float bob = sinf(bobPhase) * 0.045f;
        float shake = 0.f;
        if (s.player.alive && (s.time - s.player.lastDamage) < 0.3f)
            shake = (0.3f - (s.time - s.player.lastDamage)) * 0.5f;

        // ---- рендер
        BeginDrawing();
        ClearBackground(COL_SKY_TOP);
        // градиент неба (2D, до 3D)
        DrawRectangleGradientV(0, 0, W, H, COL_SKY_TOP, COL_SKY_BOT);

        Camera3D cam;
        if (s.phase == Phase::Menu) cam = menuCam();
        else cam = buildCam(s, bob, shake);

        drawWorld(s, cam);

        if (s.phase != Phase::Menu) drawHud(s, cam, W, H);

        if (s.phase == Phase::Menu) drawMenu(W, H);
        else if (s.phase == Phase::Paused) drawPause(W, H);
        else if (s.phase == Phase::Won) drawEnd(s, true, W, H);
        else if (s.phase == Phase::Lost) drawEnd(s, false, W, H);

        // FPS мелким углом
        char fpsBuf[32];
        snprintf(fpsBuf, sizeof fpsBuf, "%d FPS", GetFPS());
        textL(gFontHud, fpsBuf, (float)W - 92, (float)H - 24, 14, 1, Color{120, 130, 150, 200});

        EndDrawing();
    }

    if (cursorLocked) EnableCursor();
    UnloadFont(gFontHud);
    UnloadFont(gFontBig);
    if (sfx.ok) {
        for (int i = 0; i < SFX_COUNT; i++) UnloadSound(sfx.snd[i]);
    }
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
