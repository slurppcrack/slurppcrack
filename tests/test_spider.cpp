// Тесты логики ПАУТИНЩИКА: физика паутины, коллизии, город, soak-прогон.
#include "../spider/sim.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>

using namespace sp;

static int g_fail = 0;
#define CHECK(cond, msg) do { \
    if (cond) { std::printf("[ok] %s\n", msg); } \
    else { std::printf("[FAIL] %s\n", msg); g_fail++; } \
} while (0)

static bool finiteV(const V3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// герой висит на канате: после каждого шага |com-anchor| <= ropeLen + eps
static void test_rope_constraint() {
    Game g;
    resetGame(g, 3);
    Hero& h = g.h;
    // поднимаем героя в воздух и цепляем к точке
    h.pos = {10, 10, 25};
    h.vel = {14, 0, 0};
    h.onGround = false;
    h.st = St::Air;
    h.web = true;
    h.anchor = {10, 10, 45};
    h.ropeLen = 15.f;

    Input in;
    in.webHeld = true;
    float worst = 0;
    bool allFinite = true;
    for (int i = 0; i < 1200; i++) {          // 10 сим-секунд
        stepGame(g, in, 1.f / 60.f);
        if (h.web) {
            V3 com = h.pos + V3{0, 0, 0.9f};
            float d = len(com - h.anchor);
            worst = std::max(worst, d - h.ropeLen);
        }
        if (!finiteV(h.pos) || !finiteV(h.vel)) { allFinite = false; break; }
    }
    std::printf("[info] худшее превышение каната: %.4f м\n", worst);
    CHECK(allFinite, "10 с качели — нет NaN");
    CHECK(worst < 0.75f, "канат не растягивается сильнее 0.75 м (проекция позиции работает)");
    CHECK(h.respawns == 0, "нет NaN-респавнов за 10 с качели");
}

// туннелирование: герой летит в стену на 60 м/с — не должен пройти сквозь
static void test_no_tunneling() {
    Game g;
    resetGame(g, 3);
    Hero& h = g.h;
    // ищем первое здание и летим в него
    const Box& b = g.city.buildings[0];
    h.pos = {b.mn.x - 20, (b.mn.y + b.mx.y) * 0.5f, 0};
    h.vel = {60, 0, 0};
    h.onGround = false;
    h.st = St::Air;
    Input in;
    for (int i = 0; i < 300; i++) stepGame(g, in, 1.f / 60.f);
    bool inside = pointInCity(g.city, h.pos + V3{0, 0, 0.9f});
    CHECK(!inside, "герой не прошёл сквозь здание на 60 м/с");
    CHECK(h.pos.x <= b.mn.x + 0.01f, "остановился перед фасадом");
    CHECK(finiteV(h.pos), "нет NaN после удара");
}

// падение с крыши: приземлился, бонус, состояние Ground
static void test_roof_landing() {
    Game g;
    resetGame(g, 3);
    Hero& h = g.h;
    const Box& b = g.city.buildings[0];
    h.pos = {(b.mn.x + b.mx.x) * 0.5f, (b.mn.y + b.mx.y) * 0.5f, b.mx.z + 12};
    h.vel = {0, 0, 0};
    h.onGround = false;
    h.st = St::Air;
    Input in;
    float scoreBefore = h.scoreF;
    for (int i = 0; i < 600 && !h.onGround; i++) stepGame(g, in, 1.f / 60.f);
    CHECK(h.onGround, "приземлился на крышу");
    CHECK(h.pos.z > b.mx.z - 0.1f, "z крыши с точностью до 0.1");
    CHECK(h.scoreF > scoreBefore, "бонус за падение начислен");
}

// стрельба паутиной вверх: зацеп на здании выше героя
static void test_web_attach() {
    Game g;
    resetGame(g, 3);
    Hero& h = g.h;
    // ставим героя рядом с высоким зданием, смотрим на него
    const Box* tall = nullptr;
    for (const Box& b : g.city.buildings)
        if (!tall || b.mx.z > tall->mx.z) tall = &b;
    h.pos = {tall->mn.x - 12, (tall->mn.y + tall->mx.y) * 0.5f, 0};
    h.camYaw = std::atan2((tall->mn.x - h.pos.x), (tall->mn.y + h.pos.y)); // смотрим на здание
    // yaw: forward = (sin, cos) → нужен вектор к зданию
    V3 to{tall->mn.x - h.pos.x, (tall->mn.y + tall->mx.y) * 0.5f - h.pos.y, 0};
    h.camYaw = std::atan2(to.x, to.y);
    h.camPitch = 0.5f;                         // смотрим вверх

    Input in;
    in.webHeld = true;
    for (int i = 0; i < 120 && !h.web; i++) stepGame(g, in, 1.f / 60.f);
    CHECK(h.web, "паутина зацепилась прицельным выстрелом вверх");
    if (h.web) {
        CHECK(h.anchor.z > h.pos.z + 1.f, "якорь выше героя");
        CHECK(h.ropeLen <= 46.f, "длина каната в лимите");
    }
    // отпустили кнопку — отцепились
    in.webHeld = false;
    stepGame(g, in, 1.f / 60.f);
    CHECK(!h.web, "отпускание кнопки отцепляет паутину");
}

// управляемость: держа паутину и нажимая вперёд, герой набирает скорость и не падает в бесконечность
static void test_swing_momentum() {
    Game g;
    resetGame(g, 7);
    Hero& h = g.h;
    h.pos = {0, 0, 30};
    h.vel = {10, 5, 0};
    h.onGround = false;
    h.st = St::Air;
    Input in;
    in.webHeld = true;
    in.moveF = 1.f;
    float maxSpeed = 0;
    for (int i = 0; i < 1800; i++) {          // 30 с
        stepGame(g, in, 1.f / 60.f);
        maxSpeed = std::max(maxSpeed, len(h.vel));
        if (!finiteV(h.pos)) break;
    }
    CHECK(finiteV(h.pos), "30 с раскачки — нет NaN");
    CHECK(maxSpeed <= 62.5f, "скорость ограничена (≤62.5)");
    CHECK(h.pos.z > -1.f, "герой не улетел под мир");
}

// soak: 3 минуты случайных действий — всё конечное, мир цел
static void test_soak() {
    Game g;
    resetGame(g, 11);
    Input in;
    uint32_t s = 12345;
    auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.f; };
    for (int i = 0; i < 180 * 60; i++) {
        in.moveF = rnd() * 2 - 1;
        in.moveR = rnd() * 2 - 1;
        in.jumpHeld = rnd() > 0.97f;
        in.webHeld = rnd() > 0.6f;
        in.zipPressed = rnd() > 0.995f;
        in.mouseDX = (rnd() - 0.5f) * 40.f;
        in.mouseDY = (rnd() - 0.5f) * 20.f;
        stepGame(g, in, 1.f / 60.f);
        if (!finiteV(g.h.pos) || !finiteV(g.h.vel)) break;
    }
    CHECK(finiteV(g.h.pos) && finiteV(g.h.vel), "180 с soak — нет NaN");
    CHECK(std::fabs(g.h.pos.x) <= 103.f && std::fabs(g.h.pos.y) <= 103.f,
          "герой внутри мира (лимит ±102)");
    CHECK(g.h.pos.z >= -0.01f, "герой не под землёй");
}

// город: здания в границах, орбы над землёй/на крышах, спавн свободен
static void test_city() {
    City c = genCity(7);
    CHECK(c.buildings.size() >= 15, "город не пустой (≥15 зданий)");
    CHECK(c.orbPos.size() >= 12, "орбов достаточно (≥12)");
    bool inBounds = true, orbHigh = true, spawnFree = true;
    for (const Box& b : c.buildings) {
        if (b.mn.x < -101 || b.mx.x > 101 || b.mn.y < -101 || b.mx.y > 101 ||
            b.mx.z < 5 || b.mx.z > 80) inBounds = false;
        if (b.mn.x < 3 && b.mx.x > -3 && b.mn.y < 3 && b.mx.y > -3) spawnFree = false;
    }
    for (const V3& o : c.orbPos) if (o.z < 0.5f) orbHigh = false;
    CHECK(inBounds, "здания в границах мира и разумной высоты");
    CHECK(spawnFree, "спавн свободен от зданий");
    CHECK(orbHigh, "орбы не под землёй");
}

// лучевой тест: луч из центра вверх ничего не задевает, в здание — задевает
static void test_raycast() {
    City c = genCity(7);
    RayHit up = rayCity(c, {0, 0, 0}, {0, 0, 1}, 500);
    CHECK(!up.hit, "луч в небо не задевает здания");
    const Box& b = c.buildings[0];
    V3 from{b.mn.x - 30, (b.mn.y + b.mx.y) * 0.5f, 1};
    RayHit fwd = rayCity(c, from, {1, 0, 0}, 100);
    CHECK(fwd.hit, "луч в здание задевает");
    if (fwd.hit) CHECK(std::fabs(fwd.pos.x - b.mn.x) < 0.1f, "точка удара на фасаде");
}

// zip (ПКМ): рывок к точке — скорость направлена к цели
static void test_zip() {
    Game g;
    resetGame(g, 3);
    Hero& h = g.h;
    const Box& b = g.city.buildings[0];
    h.pos = {b.mn.x - 15, (b.mn.y + b.mx.y) * 0.5f, 0};
    V3 to{b.mn.x - h.pos.x, (b.mn.y + b.mx.y) * 0.5f - h.pos.y, 6};
    h.camYaw = std::atan2(to.x, to.y);
    h.camPitch = 0.35f;
    Input in;
    in.zipPressed = true;
    stepGame(g, in, 1.f / 60.f);
    CHECK(len(h.vel) > 10.f, "zip даёт импульс");
    CHECK(dot(h.vel, norm(to)) > 0, "zip летит к цели");
}

// орбы: подбор при касании
static void test_orb_pickup() {
    Game g;
    resetGame(g, 7);
    Hero& h = g.h;
    h.pos = g.city.orbPos[0] - V3{0, 0, 0.9f};
    h.vel = {0, 0, 0};
    Input in;
    stepGame(g, in, 1.f / 60.f);
    CHECK(h.orbs == 1, "орб подобран при касании");
    CHECK(h.scoreF >= 100.f, "очки за орб");
}

int main() {
    test_city();
    test_raycast();
    test_roof_landing();
    test_no_tunneling();
    test_rope_constraint();
    test_web_attach();
    test_swing_momentum();
    test_zip();
    test_orb_pickup();
    test_soak();
    if (g_fail == 0) {
        std::printf("\nALL SPIDER TESTS PASSED\n");
        return 0;
    }
    std::printf("\n%d SPIDER TEST(S) FAILED\n", g_fail);
    return 1;
}
