// ПАУТИНЩИК — рендер/HUD/звук третьего лица (raylib). Логика — spider/sim.*.
#include "raylib.h"
#include "sim.h"
#include "font_data.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using sp::Game;
using sp::Hero;
using sp::Input;
using sp::St;
using sp::V3;

static Vector3 rv(V3 v) { return {v.x, v.y, v.z}; }

// ---------------------------------------------------------------- шрифт/текст
static Font gFontHud, gFontBig;

static void textL(Font f, const char* t, float x, float y, float size, float spacing, Color c) {
    DrawTextEx(f, t, Vector2{x, y}, size, spacing, c);
}
static void textC(Font f, const char* t, float x, float y, float size, float spacing, Color c) {
    Vector2 m = MeasureTextEx(f, t, size, spacing);
    DrawTextEx(f, t, Vector2{x - m.x * 0.5f, y}, size, spacing, c);
}
static const char* fmtTime(float t, char* buf, int n) {
    int s = (int)t;
    snprintf(buf, n, "%02d:%02d", s / 60, s % 60);
    return buf;
}

// ---------------------------------------------------------------- звук
enum SfxId { SFX_WEB, SFX_ZIP, SFX_JUMP, SFX_LAND, SFX_ORB, SFX_WIN, SFX_CLICK, SFX_COUNT };
struct Sfx {
    Sound snd[SFX_COUNT];
    bool ok = false;
};

static Wave buildWave(int kind) {
    const int RATE = 44100;
    float dur = 0.2f;
    switch (kind) {
        case SFX_WEB:   dur = 0.18f; break;
        case SFX_ZIP:   dur = 0.25f; break;
        case SFX_JUMP:  dur = 0.10f; break;
        case SFX_LAND:  dur = 0.16f; break;
        case SFX_ORB:   dur = 0.35f; break;
        case SFX_WIN:   dur = 0.90f; break;
        case SFX_CLICK: dur = 0.05f; break;
        default: break;
    }
    int n = (int)(dur * RATE);
    auto* buf = (short*)malloc((size_t)n * sizeof(short));
    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)RATE;
        float u = t / dur;
        float v = 0.f;
        float noise = ((float)(rand() % 32768) / 32768.f) * 2.f - 1.f;
        switch (kind) {
            case SFX_WEB:   // «шмэлк» — щелчок пальцем + шипение
                v = noise * expf(-t * 38.f) * 0.75f +
                    sinf(2 * PI * (1400.f - 900.f * u) * t) * expf(-t * 22.f) * 0.5f;
                break;
            case SFX_ZIP:   // свист рывка
                v = (noise * 0.55f + sinf(2 * PI * (500.f + 700.f * u) * t) * 0.45f) *
                    expf(-t * 9.f) * 0.8f;
                break;
            case SFX_JUMP:
                v = sinf(2 * PI * (300.f + 500.f * u) * t) * expf(-t * 30.f) * 0.55f;
                break;
            case SFX_LAND:
                v = (noise * 0.5f + sinf(2 * PI * 90.f * t) * 0.8f) * expf(-t * 24.f) * 0.85f;
                break;
            case SFX_ORB: {
                float f = (u < 0.5f) ? 880.f : 1320.f;
                v = sinf(2 * PI * f * t) * expf(-t * 7.f) * 0.6f;
                break;
            }
            case SFX_WIN: {
                float f = 523.f;
                if (u > 0.66f) f = 784.f;
                else if (u > 0.33f) f = 659.f;
                v = sinf(2 * PI * f * t) * 0.65f;
                break;
            }
            case SFX_CLICK:
                v = noise * expf(-t * 200.f) * 0.6f;
                break;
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
    SetSoundVolume(s.snd[SFX_WEB], 0.5f);
    SetSoundVolume(s.snd[SFX_LAND], 0.55f);
    SetSoundVolume(s.snd[SFX_JUMP], 0.4f);
    s.ok = true;
    return s;
}
static void play(const Sfx& s, int id) {
    if (s.ok) PlaySound(s.snd[id]);
}

// ---------------------------------------------------------------- рендер мира
static Model gCube;
static Texture2D gWinTex;

static void initModels() {
    gCube = LoadModelFromMesh(GenMeshCube(1.f, 1.f, 1.f));
    Image img = GenImageChecked(64, 128, 4, 8,
                                Color{70, 76, 92, 255}, Color{148, 176, 210, 255});
    gWinTex = LoadTextureFromImage(img);
    UnloadImage(img);
    gCube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = gWinTex;
}

static void drawStreets() {
    // асфальт между кварталами (границы ячеек: ±60, ±20)
    Color road{52, 56, 66, 255};
    const float bs = 200.f;
    float lines[] = {-60.f, -20.f, 20.f, 60.f};
    for (float c : lines) {
        DrawCube(Vector3{c, 0.f, 0.02f}, 11.f, 0.04f, bs, road);
        DrawCube(Vector3{0.f, c, 0.02f}, bs, 0.04f, 11.f, road);
    }
    // разметка
    Color mark{180, 180, 170, 160};
    for (float c : lines) {
        for (float d = -95.f; d < 95.f; d += 8.f) {
            DrawCube(Vector3{c, d, 0.05f}, 0.35f, 0.04f, 3.5f, mark);
            DrawCube(Vector3{d, c, 0.05f}, 3.5f, 0.04f, 0.35f, mark);
        }
    }
}

static void drawBuildings(const Game& g) {
    for (size_t i = 0; i < g.city.buildings.size(); i++) {
        const sp::Box& b = g.city.buildings[i];
        float w = b.mx.x - b.mn.x, d = b.mx.y - b.mn.y, h = b.mx.z - b.mn.z;
        Vector3 c{(b.mn.x + b.mx.x) * 0.5f, (b.mn.y + b.mx.y) * 0.5f, h * 0.5f};
        // лёгкий разброс оттенка по индексу
        unsigned char k = (unsigned char)(170 + (i * 37) % 60);
        Color tint{k, k, (unsigned char)(k + 8), 255};
        DrawModelEx(gCube, c, Vector3{0, 0, 1}, 0.f, Vector3{w, h, d}, tint);
        // карниз
        DrawCube(Vector3{c.x, c.y, h + 0.15f}, w + 0.6f, 0.3f, d + 0.6f,
                 Color{96, 102, 118, 255});
    }
}

static void drawOrbs(const Game& g, float t) {
    for (size_t i = 0; i < g.city.orbPos.size(); i++) {
        if (g.city.orbGot[i]) continue;
        V3 p = g.city.orbPos[i];
        float pulse = 0.5f + 0.12f * sinf(t * 4.f + (float)i);
        DrawSphere(rv(p), pulse, Color{255, 205, 60, 255});
        DrawSphereWires(rv(p), pulse + 0.25f, 6, 8, Color{255, 230, 140, 190});
        // лёгкий столб света
        DrawCylinderEx(rv(p), rv(p + V3{0, 0, 3.f}), 0.16f, 0.05f, 8,
                       Color{255, 220, 110, 70});
    }
}

// герой: простая анимация по состоянию
static void drawHero(const Hero& h, float t) {
    V3 p = h.pos;
    float speed = sp::len(h.vel);
    float yaw = h.camYaw;
    if (speed > 1.f) yaw = std::atan2(h.vel.x, h.vel.y);
    float sy = std::sin(yaw), cy = std::cos(yaw);
    // right в нашей конвенции fwd=(sin,cos): right=(cos,-sin)
    auto P = [&](float rx, float fy, float z) {
        return Vector3{p.x + rx * cy + fy * sy, p.y - rx * sy + fy * cy, p.z + z};
    };

    bool running = h.onGround && speed > 1.f;
    bool swinging = (h.st == St::Swing);
    float cycle = running ? std::fmod(t * (6.f + speed * 0.5f), 2.f * PI) : 0.f;
    float legSwing = running ? std::sin(cycle) * 0.45f : 0.f;
    float armSwing = running ? std::sin(cycle) * 0.4f : 0.f;

    Color red{214, 48, 48, 255}, blue{40, 74, 190, 255}, dark{30, 32, 40, 255};

    // ноги
    float kneeAir = (!h.onGround) ? 0.35f : 0.f;
    DrawCapsule(P(-0.13f, legSwing, 0.05f), P(-0.13f, legSwing * 0.3f, 0.9f + kneeAir * 0.2f),
                0.14f, 8, 6, blue);
    DrawCapsule(P(0.13f, -legSwing, 0.05f), P(0.13f, -legSwing * 0.3f, 0.9f + kneeAir * 0.2f),
                0.14f, 8, 6, blue);
    // торс
    DrawCapsule(P(0, 0, 0.95f), P(0, 0, 1.42f), 0.24f, 10, 8, red);
    // пояс
    DrawCylinderEx(P(0, 0, 0.92f), P(0, 0, 1.0f), 0.25f, 0.25f, 12, dark);
    // голова
    DrawSphere(P(0, 0, 1.66f), 0.19f, red);
    // глаза (белые, смотрят по yaw)
    Vector3 fwd{sy, cy, 0};
    DrawSphere(Vector3{P(0, 0, 1.68f).x + fwd.x * 0.14f - fwd.y * 0.07f,
                       P(0, 0, 1.68f).y + fwd.y * 0.14f + fwd.x * 0.07f,
                       P(0, 0, 1.68f).z},
               0.055f, Color{240, 240, 245, 255});
    DrawSphere(Vector3{P(0, 0, 1.68f).x + fwd.x * 0.14f + fwd.y * 0.07f,
                       P(0, 0, 1.68f).y + fwd.y * 0.14f - fwd.x * 0.07f,
                       P(0, 0, 1.68f).z},
               0.055f, Color{240, 240, 245, 255});

    // руки
    Vector3 shoulderR = P(0.26f, 0.f, 1.4f);
    Vector3 shoulderL = P(-0.26f, 0.f, 1.4f);
    Vector3 handR, handL;
    if (swinging) {
        // правая рука тянется к якорю
        Vector3 a = rv(h.anchor);
        Vector3 dir = Vector3{a.x - shoulderR.x, a.y - shoulderR.y, a.z - shoulderR.z};
        float L = sqrtf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
        if (L > 1e-4f) { dir.x /= L; dir.y /= L; dir.z /= L; }
        handR = Vector3{shoulderR.x + dir.x * 0.62f, shoulderR.y + dir.y * 0.62f,
                        shoulderR.z + dir.z * 0.62f};
        handL = P(-0.34f, -armSwing, 1.05f);
    } else if (!h.onGround) {
        handR = P(0.4f, 0.2f, 1.75f);
        handL = P(-0.4f, -0.2f, 1.7f);
    } else {
        handR = P(0.3f, armSwing, 1.05f);
        handL = P(-0.3f, -armSwing, 1.05f);
    }
    DrawCapsule(shoulderR, handR, 0.11f, 8, 6, red);
    DrawCapsule(shoulderL, handL, 0.11f, 8, 6, red);
}

struct TrailPt { Vector3 p; float a; };

static void drawGame(const Game& g, const Camera3D& cam, float t,
                     const std::vector<TrailPt>& trail) {
    BeginMode3D(cam);

    // небо/солнце
    DrawSphere(Vector3{-120, 90, -160}, 12.f, Color{255, 236, 170, 255});

    // земля и улицы
    DrawPlane(Vector3{0, 0, 0}, Vector2{220, 220}, Color{40, 44, 54, 255});
    drawStreets();
    // площадка спавна
    DrawCircle3D(Vector3{0, 0, 0.04f}, 9.f, Vector3{1, 0, 0}, 90.f,
                 Color{66, 72, 86, 255});

    drawBuildings(g);
    drawOrbs(g, t);

    // след полёта
    for (size_t i = 1; i < trail.size(); i++) {
        Color c{235, 240, 255, (unsigned char)(trail[i].a * 150)};
        DrawCylinderEx(trail[i - 1].p, trail[i].p, 0.05f, 0.05f, 5, c);
    }

    drawHero(g.h, t);

    // паутина: линия от руки к якорю (+ прицельная, если ещё не цепнулись)
    if (g.h.web) {
        V3 hp = g.h.pos + V3{0, 0, 1.4f};
        DrawCylinderEx(rv(hp), rv(g.h.anchor), 0.035f, 0.035f, 6,
                       Color{235, 235, 240, 255});
    } else if (!g.h.won) {
        V3 anc;
        if (sp::crosshairTarget(g, anc)) {
            V3 hp = g.h.pos + V3{0, 0, 1.4f};
            DrawCylinderEx(rv(hp), rv(anc), 0.015f, 0.015f, 4,
                           Color{180, 255, 190, 90});
        }
    }

    EndMode3D();
}

// ---------------------------------------------------------------- HUD
static void drawHud(const Game& g, int W, int H, bool targetAim) {
    const Hero& h = g.h;
    // прицел
    int cx = W / 2, cy = H / 2;
    Color xc = h.web ? Color{255, 96, 96, 255}
                     : (targetAim ? Color{130, 255, 150, 255} : Color{240, 240, 245, 230});
    DrawCircle(cx, cy, 2.5f, xc);
    DrawLine(cx - 12, cy, cx - 5, cy, xc);
    DrawLine(cx + 5, cy, cx + 12, cy, xc);
    DrawLine(cx, cy - 12, cx, cy - 5, xc);
    DrawLine(cx, cy + 5, cx, cy + 12, xc);

    // слева-сверху: прогресс
    DrawRectangle(14, 14, 250, 96, Color{0, 0, 0, 120});
    char buf[128], tb[16];
    snprintf(buf, sizeof buf, "СЧЁТ   %d", (int)h.scoreF);
    textL(gFontHud, buf, 26, 22, 26, 1, Color{255, 220, 110, 255});
    int total = (int)g.city.orbPos.size();
    snprintf(buf, sizeof buf, "ОРБЫ   %d / %d", h.orbs, total);
    textL(gFontHud, buf, 26, 54, 22, 1, WHITE);
    snprintf(buf, sizeof buf, "ВРЕМЯ  %s", fmtTime(h.time, tb, sizeof tb));
    textL(gFontHud, buf, 26, 82, 22, 1, Color{210, 218, 235, 255});

    // скорость снизу-слева
    float kmh = sp::len(h.vel) * 3.6f;
    snprintf(buf, sizeof buf, "%3.0f км/ч", kmh);
    Color sc = kmh > 45.f ? Color{255, 170, 80, 255} : Color{200, 214, 240, 255};
    textL(gFontHud, buf, 20, H - 46.f, 30, 1, sc);

    // подсказка снизу
    textL(gFontHud, "ЛКМ — паутина (держать)    ПКМ — рывок    SPACE — прыжок    "
                    "SHIFT — бег    ESC — пауза",
          14, H - 24.f, 15, 0.5f, Color{190, 198, 215, 210});

    // всплывающий бонус
    if (h.bonusF > 0.f) {
        float k = 1.f - h.bonusF / 1.6f;
        if (k < 0) k = 0;
        char bb[32];
        snprintf(bb, sizeof bb, "+%d", h.bonusShow);
        textC(gFontHud, bb, (float)cx, cy - 70.f - k * 40.f, 30, 1,
              Color{255, 225, 120, (unsigned char)(h.bonusF * 170)});
    }

    // индикатор каната
    if (h.web) {
        textC(gFontHud, "ПАУТИНА", (float)cx, cy + 26.f, 16, 2,
              Color{255, 120, 120, 230});
    }
}

static void drawMenu(int W, int H) {
    DrawRectangle(0, 0, W, H, Color{8, 12, 24, 150});
    textC(gFontBig, "ПАУТИНЩИК", W * 0.5f, H * 0.24f, 88, 6, Color{230, 60, 60, 255});
    textC(gFontHud, "Собери орбы на крышах большого города", W * 0.5f, H * 0.38f, 26, 1,
          Color{220, 226, 240, 255});
    textC(gFontHud, "WASD — движение    Мышь — камера    ЛКМ — паутина    ПКМ — рывок",
          W * 0.5f, H * 0.52f, 20, 0.5f, Color{200, 208, 226, 255});
    textC(gFontHud, "SPACE — прыжок / отскок от стены    SHIFT — бег    T — телепорт",
          W * 0.5f, H * 0.57f, 20, 0.5f, Color{200, 208, 226, 255});
    float blink = 0.55f + 0.45f * sinf((float)GetTime() * 4.f);
    textC(gFontBig, "ENTER — начать", W * 0.5f, H * 0.7f, 34, 2,
          Color{255, 220, 90, (unsigned char)(blink * 255)});
}

static void drawPause(int W, int H) {
    DrawRectangle(0, 0, W, H, Color{0, 0, 0, 140});
    textC(gFontBig, "ПАУЗА", W * 0.5f, H * 0.34f, 64, 4, WHITE);
    textC(gFontHud, "ESC — продолжить        R — заново        M — в меню",
          W * 0.5f, H * 0.5f, 24, 1, Color{225, 230, 242, 255});
}

static void drawWin(const Game& g, int W, int H) {
    DrawRectangle(0, 0, W, H, Color{10, 26, 16, 190});
    textC(gFontBig, "ГОРОД ВЗЯТ!", W * 0.5f, H * 0.28f, 72, 5,
          Color{140, 255, 170, 255});
    char buf[128], tb[16];
    snprintf(buf, sizeof buf, "Время  %s", fmtTime(g.h.time, tb, sizeof tb));
    textC(gFontHud, buf, W * 0.5f, H * 0.44f, 30, 1, WHITE);
    snprintf(buf, sizeof buf, "Счёт   %d", (int)g.h.scoreF);
    textC(gFontHud, buf, W * 0.5f, H * 0.5f, 30, 1, Color{255, 220, 110, 255});
    float blink = 0.55f + 0.45f * sinf((float)GetTime() * 4.f);
    textC(gFontHud, "ENTER — заново        ESC — в меню", W * 0.5f, H * 0.66f, 26, 1,
          Color{255, 220, 90, (unsigned char)(blink * 255)});
}

// ================================================================ main
int main() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "ПАУТИНЩИК — Web Slinger (C++ / raylib)");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    InitAudioDevice();

    // шрифт с кириллицей
    {
        std::vector<int> cps;
        for (int c = 32; c < 127; c++) cps.push_back(c);
        for (int c = 0x400; c <= 0x45F; c++) cps.push_back(c);
        cps.push_back(0x00AB); cps.push_back(0x00BB);
        cps.push_back(0x2014); cps.push_back(0x2026); cps.push_back(0x2192);
        gFontHud = LoadFontFromMemory(".ttf", kFontTTF, (int)kFontTTFSize, 32,
                                      cps.data(), (int)cps.size());
        gFontBig = LoadFontFromMemory(".ttf", kFontTTF, (int)kFontTTFSize, 96,
                                      cps.data(), (int)cps.size());
    }

    initModels();
    Sfx sfx = loadSfx();

    enum State { ST_MENU, ST_PLAY, ST_PAUSE, ST_WIN };
    State state = ST_MENU;
    bool cursorLocked = false;

    Game g;
    resetGame(g, 7);

    std::vector<TrailPt> trail;
    V3 camSmooth = g.h.camPos;
    bool prevWeb = false;
    bool prevOnGround = true;
    float prevAirT = 0.f;
    int prevOrbs = 0;
    bool prevJumpEdge = false;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;
        int W = GetScreenWidth(), H = GetScreenHeight();
        Vector2 md = GetMouseDelta();

        // ---- ввод
        Input in{};
        if (state == ST_PLAY) {
            if (IsKeyDown(KEY_W)) in.moveF += 1.f;
            if (IsKeyDown(KEY_S)) in.moveF -= 1.f;
            if (IsKeyDown(KEY_D)) in.moveR += 1.f;
            if (IsKeyDown(KEY_A)) in.moveR -= 1.f;
            in.sprint = IsKeyDown(KEY_LEFT_SHIFT);
            in.jumpHeld = IsKeyDown(KEY_SPACE);
            in.webHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
            in.zipPressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
            in.mouseDX = md.x;
            in.mouseDY = md.y;
        }

        // ---- события
        bool jumpEdge = in.jumpHeld && !prevJumpEdge;
        prevJumpEdge = in.jumpHeld;

        if (state == ST_MENU) {
            if (IsKeyPressed(KEY_ENTER) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                resetGame(g, 7);
                state = ST_PLAY;
                play(sfx, SFX_CLICK);
                trail.clear();
            }
        } else if (state == ST_PLAY) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                state = ST_PAUSE;
                g.paused = true;
                EnableCursor();
                cursorLocked = false;
            }
            if (IsKeyPressed(KEY_R)) {
                resetGame(g, 7);
                play(sfx, SFX_CLICK);
                trail.clear();
            }
            if (IsKeyPressed(KEY_T)) {           // анти-застревание
                g.h.pos = g.city.spawn;
                g.h.vel = {0, 0, 0};
                g.h.web = false;
                g.h.onGround = true;
            }
        } else if (state == ST_PAUSE) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                state = ST_PLAY;
                g.paused = false;
            } else if (IsKeyPressed(KEY_R)) {
                resetGame(g, 7);
                state = ST_PLAY;
                g.paused = false;
                trail.clear();
            } else if (IsKeyPressed(KEY_M)) {
                state = ST_MENU;
                g.paused = false;
                EnableCursor();
                cursorLocked = false;
            }
        } else if (state == ST_WIN) {
            if (IsKeyPressed(KEY_ENTER)) {
                resetGame(g, 7);
                state = ST_PLAY;
                trail.clear();
            } else if (IsKeyPressed(KEY_ESCAPE)) {
                state = ST_MENU;
                EnableCursor();
                cursorLocked = false;
            }
        }

        // ---- симуляция
        if (state == ST_PLAY) {
            if (!cursorLocked) { DisableCursor(); cursorLocked = true; }
            if (g.paused) in.mouseDX = in.mouseDY = 0;
            stepGame(g, in, dt);

            // звуковые события
            if (g.h.web && !prevWeb) play(sfx, SFX_WEB);
            if (in.zipPressed && g.h.zipCd > 0.f) play(sfx, SFX_ZIP);
            if (jumpEdge && g.h.vel.z > 5.f) play(sfx, SFX_JUMP);
            if (g.h.onGround && !prevOnGround && prevAirT > 0.25f) play(sfx, SFX_LAND);
            if (g.h.orbs > prevOrbs) play(sfx, SFX_ORB);
            if (g.h.won) {
                state = ST_WIN;
                play(sfx, SFX_WIN);
                EnableCursor();
                cursorLocked = false;
            }
            prevWeb = g.h.web;
            prevOnGround = g.h.onGround;
            prevAirT = g.h.airT;
            prevOrbs = g.h.orbs;

            // след полёта
            Vector3 hp = rv(g.h.pos + V3{0, 0, 0.9f});
            bool flying = g.h.st == St::Swing ||
                          (!g.h.onGround && sp::len(g.h.vel) > 18.f);
            if (flying) {
                if (trail.empty() ||
                    (trail.back().p.x - hp.x) * (trail.back().p.x - hp.x) +
                        (trail.back().p.y - hp.y) * (trail.back().p.y - hp.y) +
                        (trail.back().p.z - hp.z) * (trail.back().p.z - hp.z) > 0.35f) {
                    trail.push_back({hp, 1.f});
                    if (trail.size() > 70) trail.erase(trail.begin());
                }
            } else if (!trail.empty()) {
                for (auto& tp : trail) tp.a = std::max(0.f, tp.a - dt * 1.6f);
                while (!trail.empty() && trail.front().a <= 0.f) trail.erase(trail.begin());
            }
        }

        // ---- камера
        Camera3D cam{};
        cam.up = Vector3{0, 0, 1};
        cam.projection = CAMERA_PERSPECTIVE;
        if (state == ST_MENU) {
            float a = (float)GetTime() * 0.15f;
            cam.position = Vector3{std::cos(a) * 95.f, std::sin(a) * 95.f, 55.f};
            cam.target = Vector3{0, 0, 12.f};
            cam.fovy = 55.f;
        } else {
            V3 want = sp::camPosition(g);
            float k = 1.f - std::exp(-16.f * dt);
            camSmooth.x += (want.x - camSmooth.x) * k;
            camSmooth.y += (want.y - camSmooth.y) * k;
            camSmooth.z += (want.z - camSmooth.z) * k;
            V3 fwd = sp::camForward(g.h);
            cam.position = rv(camSmooth);
            cam.target = rv(camSmooth + fwd * 20.f);
            float speed = sp::len(g.h.vel);
            cam.fovy = 62.f + std::min(speed, 55.f) * 0.32f;   // FOV-кик на скорости
        }

        V3 aimAnc;
        bool targetAim = sp::crosshairTarget(g, aimAnc) || g.h.web;

        // ---- рендер
        BeginDrawing();
        ClearBackground(Color{122, 178, 226, 255});
        if (state == ST_MENU) {
            // в меню — тот же мир, но без героя/HUD
            Game gm = g;
            drawGame(gm, cam, (float)GetTime(), {});
            drawMenu(W, H);
        } else {
            drawGame(g, cam, (float)GetTime(), trail);
            drawHud(g, W, H, targetAim);
            if (state == ST_PAUSE) drawPause(W, H);
            if (state == ST_WIN) drawWin(g, W, H);
        }
        EndDrawing();
    }

    if (cursorLocked) EnableCursor();
    for (int i = 0; i < SFX_COUNT; i++) UnloadSound(sfx.snd[i]);
    UnloadTexture(gWinTex);
    UnloadModel(gCube);
    UnloadFont(gFontHud);
    UnloadFont(gFontBig);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
