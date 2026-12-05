// ПАУТИНЩИК — headless-логика: город, герой, паутина, камера.
// Не зависит от raylib; покрыта tests/test_spider.cpp.
#pragma once
#include <vector>
#include <cstdint>

namespace sp {

struct V3 {
    float x = 0, y = 0, z = 0;
    V3() = default;
    V3(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
    V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(float s) const { return {x * s, y * s, z * s}; }
    V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    V3& operator-=(const V3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    V3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    float& operator[](int i) { return i == 0 ? x : (i == 1 ? y : z); }
    float operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }
};
float dot(const V3& a, const V3& b);
float len(const V3& a);
float len2(const V3& a);
V3 norm(const V3& a);
V3 cross(const V3& a, const V3& b);

struct Box { V3 mn, mx; }; // осевые параллелепипеды зданий (z: 0..H)

struct RayHit {
    bool hit = false;
    V3 pos, nrm;
    float dist = 1e30f;
};

// Процедурный город: сетка 5×5 кварталов, здания + орбы на крышах/улицах.
struct City {
    std::vector<Box> buildings;
    std::vector<V3> orbPos;
    std::vector<bool> orbGot;
    float half = 100.f;   // граница мира ±half
    V3 spawn{0, 0, 0};
    void clear() { buildings.clear(); orbPos.clear(); orbGot.clear(); }
};
City genCity(uint32_t seed);

RayHit rayCity(const City& c, V3 o, V3 dir, float maxT);
bool pointInCity(const City& c, V3 p, float margin = 0.f);

enum class St { Ground, Air, Swing };

struct Hero {
    V3 pos, vel;          // pos = ноги (z=0 — земля)
    St st = St::Ground;
    bool onGround = false;
    // паутина
    bool web = false;
    V3 anchor;
    float ropeLen = 0;
    float webT = 0;       // время с момента зацепа
    // прыжки/стены
    int airJumps = 0;
    float wallT = -100;   // касание стены (для wall-jump)
    V3 wallN;
    float jumpBuf = 0;    // буфер нажатия прыжка
    // zip (RMB)
    float zipCd = 0;
    // камера (yaw/pitch в радианах; pitch>0 — вверх)
    float camYaw = 0, camPitch = 0.12f;
    V3 camPos;
    // прогресс
    float time = 0;
    float scoreF = 0;
    int orbs = 0;
    float airT = 0;       // время в воздухе (для бонуса)
    float bonusF = 0;     // всплывающий текст
    int bonusShow = 0;
    bool won = false;
    int respawns = 0;
};

struct Input {
    float moveF = 0, moveR = 0; // -1..1
    bool sprint = false;
    bool jumpHeld = false;
    bool webHeld = false;
    bool zipPressed = false;    // edge
    float mouseDX = 0, mouseDY = 0;
};

struct Game {
    City city;
    Hero h;
    float airScore = 0;         // счёт за серию в воздухе
    bool paused = false;
    // внутреннее состояние кадра
    float acc = 0;              // аккумулятор подшагов
    bool prevJumpHeld = false;
    bool prevWebHeld = false;
};

void resetGame(Game& g, uint32_t seed = 7);

// Шаг симуляции: fixed-substep внутри (1/120, защита от spiral of death).
void stepGame(Game& g, const Input& in, float realDt);

// Направление взгляда камеры (нормировано).
V3 camForward(const Hero& h);
// Позиция камеры (за героем, с отсечкой по зданиям).
V3 camPosition(const Game& g);
// Подходит ли точка под прицелом для паутины/зипа (общая логика аима).
bool aimWeb(const City& c, const Hero& h, V3 from, V3 dir, float maxT,
            float minAbove, V3& outAnchor, float& outDist);
// Цель под прицелом (для раскрашивания прицела) — вызывается каждый кадр.
bool crosshairTarget(const Game& g, V3& outAnchor);

} // namespace sp
