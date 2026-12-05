// sim.h — игровая логика (без рендера, тестируется headless)
#pragma once

#include <string>
#include <vector>

namespace sim {

// ---------- math ----------
struct V3 {
    float x = 0.f, y = 0.f, z = 0.f;
    V3() = default;
    V3(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
};

V3 v3(float x, float y, float z);
V3 add(V3 a, V3 b);
V3 sub(V3 a, V3 b);
V3 mul(V3 a, float s);
float dot(V3 a, V3 b);
float len(V3 a);
V3 norm(V3 a);
float dist2d(V3 a, V3 b); // расстояние в плоскости XZ
V3 cross(V3 a, V3 b);

// ---------- данные карты ----------
struct Box {
    V3 min, max; // AABB
};

enum class Team { Neutral, Blue, Red };

struct Zone {
    V3 pos;
    float radius = 4.f;
    Team owner = Team::Neutral;
    Team capturing = Team::Neutral; // кто заполняет прогресс сейчас
    float progress = 0.f;           // 0..100
    char id = 'A';
};

struct Bot {
    V3 pos, vel;
    float yaw = 0.f;
    float hp = 100.f;
    bool alive = false;
    float respawn = 0.f;
    float fireCd = 0.f;
    float think = 0.f;      // таймер выбора цели
    float strafe = 1.f;     // направление стрейфа
    float stuckT = 0.f;
    V3 lastPos;
    V3 waypoint;
    bool hasWaypoint = false;
    int targetZone = -1;
    std::string name;
    float bob = 0.f;
};

struct Player {
    V3 pos, vel;
    float yaw = 0.f, pitch = 0.f;
    float hp = 100.f;
    bool alive = true;
    float respawn = 0.f;
    float fireCd = 0.f;
    int ammo = 30;
    bool reloading = false;
    float reloadT = 0.f;
    float lastDamage = -1000.f;
    float lastShot = -1000.f;
};

struct Tracer {
    V3 a, b;
    float life = 0.07f;
};

struct HitFx {
    V3 pos;
    float life = 0.25f;
    bool big = false;
};

struct FeedEntry {
    std::string text;
    float life = 4.f;
};

struct Input {
    float moveF = 0.f, moveR = 0.f; // -1..1
    bool sprint = false;
    bool jump = false;
    bool fire = false;
    bool reloadPressed = false;
    float lookX = 0.f, lookY = 0.f; // дельта мыши
};

enum class Phase { Menu, Playing, Paused, Won, Lost };

struct Stats {
    int kills = 0;
    int deaths = 0;
    float time = 0.f;
};

struct Sim {
    // мир
    std::vector<Box> boxes;
    std::vector<Zone> zones;
    std::vector<Bot> bots;
    Player player;
    std::vector<Tracer> tracers;
    std::vector<HitFx> hits;
    std::vector<FeedEntry> feed;

    float scoreB = 0.f; // синие (игрок)
    float scoreR = 0.f; // красные (боты)
    float targetScore = 60.f;

    Phase phase = Phase::Menu;
    Stats stats;
    float lastHitMark = -1000.f; // момент попадания по врагу (для HUD)

    float time = 0.f; // общее время симуляции
    float endT = 0.f;
};

// ---------- API ----------
void init(Sim& s);
void reset(Sim& s); // новый матч
void update(Sim& s, const Input& in, float dt);

// raycast: возвращает расстояние до ближайшего пересечения с boxes, или -1
float rayBoxes(const std::vector<Box>& boxes, V3 o, V3 d, float maxT);

} // namespace sim
