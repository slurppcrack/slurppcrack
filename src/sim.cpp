// sim.cpp — игровая логика (без рендера, тестируется headless)
#include "sim.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sim {

// ---------- math ----------
V3 v3(float x, float y, float z) { return V3(x, y, z); }
V3 add(V3 a, V3 b) { return V3(a.x + b.x, a.y + b.y, a.z + b.z); }
V3 sub(V3 a, V3 b) { return V3(a.x - b.x, a.y - b.y, a.z - b.z); }
V3 mul(V3 a, float s) { return V3(a.x * s, a.y * s, a.z * s); }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float len(V3 a) { return std::sqrt(dot(a, a)); }
V3 norm(V3 a) {
    float l = len(a);
    return l > 1e-6f ? mul(a, 1.f / l) : V3(0, 0, 0);
}
float dist2d(V3 a, V3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
V3 cross(V3 a, V3 b) {
    return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static float frand() { return (float)std::rand() / (float)RAND_MAX; }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

// ---------- карта ----------
static void buildMap(Sim& s) {
    s.boxes.clear();
    const float H = 6.f;  // высота внешних стен
    const float S = 40.f; // внутренний радиус арены

    auto wall = [&](float x0, float z0, float x1, float z1, float h) {
        Box b;
        b.min = V3(std::min(x0, x1), 0.f, std::min(z0, z1));
        b.max = V3(std::max(x0, x1), h, std::max(z0, z1));
        s.boxes.push_back(b);
    };

    // внешние стены
    wall(-S - 1, -S - 1, S + 1, -S, H);
    wall(-S - 1, S, S + 1, S + 1, H);
    wall(-S - 1, -S - 1, -S, S + 1, H);
    wall(S, -S - 1, S + 1, S + 1, H);

    // центральный крест-укрытие (можно забраться, прыжок ~1.8м)
    wall(-6, -1.2f, 6, 1.2f, 2.0f);
    wall(-1.2f, -6, 1.2f, 6, 2.0f);

    // угловые блоки
    wall(-24, -24, -16, -20, 3.f);
    wall(16, -24, 24, -20, 3.f);
    wall(-24, 20, -16, 24, 3.f);
    wall(16, 20, 24, 24, 3.f);

    // боковые стены-прикрытия (вне зон)
    wall(-36, -8, -32, 8, 2.2f);
    wall(32, -8, 36, 8, 2.2f);

    // низкие ящики
    wall(-12, -18, -8, -14, 1.4f);
    wall(8, 14, 12, 18, 1.4f);
    wall(-14, 10, -10, 14, 1.4f);
    wall(10, -14, 14, -10, 1.4f);

    // зоны захвата
    s.zones.clear();
    Zone z1; z1.pos = V3(0, 0, -24); z1.radius = 5.f; z1.id = 'A';
    Zone z2; z2.pos = V3(-24, 0, 0); z2.radius = 5.f; z2.id = 'B';
    Zone z3; z3.pos = V3(24, 0, 0);  z3.radius = 5.f; z3.id = 'C';
    s.zones = {z1, z2, z3};
}

static const char* kBotNames[4] = {"Фантом", "Кобра", "Вихрь", "Шакал"};

static const float kBotSpawns[4][2] = {
    {32.f, 32.f}, {-32.f, 32.f}, {-32.f, -32.f}, {32.f, -32.f},
};

static void spawnPlayer(Sim& s) {
    s.player.pos = V3(0, 0, 32);
    s.player.vel = V3(0, 0, 0);
    s.player.yaw = 0.f; // fwd = (0,0,-1) — взгляд в центр арены
    s.player.pitch = 0.f;
    s.player.hp = 100.f;
    s.player.alive = true;
    s.player.respawn = 0.f;
    s.player.ammo = 30;
    s.player.reloading = false;
    s.player.reloadT = 0.f;
}

static void spawnBot(Sim& /*s*/, Bot& b, int idx) {
    idx &= 3;
    b.pos = V3(kBotSpawns[idx][0], 0.f, kBotSpawns[idx][1]);
    b.vel = V3(0, 0, 0);
    b.hp = 100.f;
    b.alive = true;
    b.respawn = 0.f;
    b.fireCd = 0.5f + frand();
    b.think = frand() * 0.5f;
    b.hasWaypoint = false;
    b.targetZone = -1;
    b.stuckT = 0.f;
}

void init(Sim& s) {
    std::srand(12345);
    reset(s);
}

void reset(Sim& s) {
    buildMap(s);
    s.bots.clear();
    for (int i = 0; i < 4; i++) {
        Bot b;
        b.name = kBotNames[i];
        s.bots.push_back(b);
        spawnBot(s, s.bots.back(), i);
    }
    spawnPlayer(s);
    s.tracers.clear();
    s.hits.clear();
    s.feed.clear();
    s.scoreB = 0.f;
    s.scoreR = 0.f;
    s.stats = Stats{};
    s.time = 0.f;
    s.endT = 0.f;
    s.lastHitMark = -1000.f;
    s.phase = Phase::Playing;
    s.feed.push_back({"Захватите точки A, B и C! Первая команда до 60 очков — победа.", 6.f});
}

void pushFeed(Sim& s, const std::string& t) {
    s.feed.push_back({t, 4.f});
    if (s.feed.size() > 5) s.feed.erase(s.feed.begin());
}

// ---------- коллизии ----------
static bool circleBox(float px, float pz, float r, const Box& b,
                      float& outNx, float& outNz, float& outDepth) {
    float cx = clampf(px, b.min.x, b.max.x);
    float cz = clampf(pz, b.min.z, b.max.z);
    float dx = px - cx, dz = pz - cz;
    float d2 = dx * dx + dz * dz;
    if (d2 >= r * r) return false;
    if (d2 > 1e-8f) {
        float d = std::sqrt(d2);
        outNx = dx / d;
        outNz = dz / d;
        outDepth = r - d;
        return true;
    }
    // центр внутри AABB — выталкиваем к ближайшей грани
    float l = px - b.min.x, rr = b.max.x - px;
    float u = pz - b.min.z, dd = b.max.z - pz;
    float m = std::min(std::min(l, rr), std::min(u, dd));
    outNx = outNz = 0.f;
    if (m == l)      { outNx = -1.f; outDepth = m + r; }
    else if (m == rr){ outNx = 1.f;  outDepth = m + r; }
    else if (m == u) { outNz = -1.f; outDepth = m + r; }
    else             { outNz = 1.f;  outDepth = m + r; }
    return true;
}

static bool boxBlocksAt(const Box& b, float yFeet, float height) {
    return b.max.y > yFeet + 0.35f && b.min.y < yFeet + height;
}

// высота опоры под точкой (пол или верх бокса, не выше ступни + эпсилон)
static float supportHeight(const Sim& s, float x, float z, float feetY) {
    float g = 0.f;
    for (const Box& b : s.boxes) {
        if (x > b.min.x - 0.15f && x < b.max.x + 0.15f &&
            z > b.min.z - 0.15f && z < b.max.z + 0.15f) {
            if (b.max.y <= feetY + 0.05f && b.max.y > g) g = b.max.y;
        }
    }
    return g;
}

static void resolveMovement(const Sim& s, V3& pos, V3& vel, float r, float dt) {
    float nx = pos.x + vel.x * dt;
    float nz = pos.z + vel.z * dt;

    for (int iter = 0; iter < 4; iter++) {
        bool hit = false;
        for (const Box& b : s.boxes) {
            if (!boxBlocksAt(b, pos.y, 1.8f)) continue;
            float ox = 0, oz = 0, depth = 0;
            if (circleBox(nx, nz, r, b, ox, oz, depth)) {
                nx += ox * depth;
                nz += oz * depth;
                float vn = vel.x * ox + vel.z * oz;
                if (vn < 0.f) {
                    vel.x -= vn * ox;
                    vel.z -= vn * oz;
                }
                hit = true;
            }
        }
        if (!hit) break;
    }
    pos.x = nx;
    pos.z = nz;
}

float rayBoxes(const std::vector<Box>& boxes, V3 o, V3 d, float maxT) {
    float best = maxT;
    bool found = false;
    for (const Box& b : boxes) {
        float tmin = 0.f, tmax = maxT;
        const float* op = &o.x;
        const float* dd = &d.x;
        const float* mn = &b.min.x;
        const float* mx = &b.max.x;
        bool inside = true;
        for (int i = 0; i < 3; i++) {
            if (std::fabs(dd[i]) < 1e-8f) {
                if (op[i] < mn[i] || op[i] > mx[i]) { inside = false; break; }
            } else {
                float inv = 1.f / dd[i];
                float t1 = (mn[i] - op[i]) * inv;
                float t2 = (mx[i] - op[i]) * inv;
                if (t1 > t2) std::swap(t1, t2);
                tmin = std::max(tmin, t1);
                tmax = std::min(tmax, t2);
                if (tmin > tmax) { inside = false; break; }
            }
        }
        if (inside && tmin >= 0.f && tmin < best) {
            best = tmin;
            found = true;
        }
    }
    return found ? best : -1.f;
}

static float raySphere(V3 o, V3 d, V3 c, float r) {
    V3 oc = sub(o, c);
    float b = dot(oc, d);
    float cc = dot(oc, oc) - r * r;
    float h = b * b - cc;
    if (h < 0.f) return -1.f;
    float t = -b - std::sqrt(h);
    return t >= 0.f ? t : -1.f;
}

static bool losClear(const Sim& s, V3 a, V3 b) {
    V3 d = sub(b, a);
    float L = len(d);
    if (L < 1e-4f) return true;
    V3 dn = mul(d, 1.f / L);
    float t = rayBoxes(s.boxes, a, dn, L);
    return t < 0.f || t >= L - 0.01f;
}

// общая физика падения/приземления для игрока и ботов
static void verticalStep(const Sim& s, V3& pos, V3& vel, float dt) {
    float prevY = pos.y;
    vel.y -= 22.f * dt;
    pos.y += vel.y * dt;
    if (vel.y <= 0.f) {
        float g = supportHeight(s, pos.x, pos.z, prevY);
        if (pos.y < g && prevY >= g - 0.02f) {
            pos.y = g;
            vel.y = 0.f;
        }
    }
    if (pos.y < 0.f) {
        pos.y = 0.f;
        vel.y = 0.f;
    }
}

// ---------- игрок ----------
static void updatePlayer(Sim& s, const Input& in, float dt) {
    Player& p = s.player;

    if (!p.alive) {
        p.respawn -= dt;
        if (p.respawn <= 0.f) spawnPlayer(s);
        return;
    }

    // обзор
    p.yaw -= in.lookX * 0.0025f;
    p.pitch -= in.lookY * 0.0025f;
    p.pitch = clampf(p.pitch, -1.5f, 1.5f);

    float sy = std::sin(p.yaw), cy = std::cos(p.yaw);
    V3 fwd = V3(-sy, 0.f, -cy); // yaw=0 → (0,0,-1)
    V3 right = V3(cy, 0.f, -sy);

    float speed = in.sprint ? 11.f : 7.5f;
    V3 wish = add(mul(fwd, in.moveF), mul(right, in.moveR));
    float wl = len(wish);
    if (wl > 1.f) wish = mul(wish, 1.f / wl);

    float sup = supportHeight(s, p.pos.x, p.pos.z, p.pos.y);
    bool grounded = p.pos.y <= sup + 0.02f && p.vel.y <= 0.01f;

    V3 target = mul(wish, speed);
    float accel = grounded ? 60.f : 14.f;
    float k = clampf(accel * dt, 0.f, 1.f);
    p.vel.x += (target.x - p.vel.x) * k;
    p.vel.z += (target.z - p.vel.z) * k;

    if (in.jump && grounded) p.vel.y = 9.f;

    verticalStep(s, p.pos, p.vel, dt);
    resolveMovement(s, p.pos, p.vel, 0.5f, dt);

    // ---------- оружие ----------
    p.fireCd -= dt;
    if (p.reloading) {
        p.reloadT -= dt;
        if (p.reloadT <= 0.f) {
            p.reloading = false;
            p.ammo = 30;
        }
    }
    if (in.reloadPressed && !p.reloading && p.ammo < 30) {
        p.reloading = true;
        p.reloadT = 1.4f;
    }
    if (in.fire && !p.reloading && p.fireCd <= 0.f && p.ammo > 0) {
        p.ammo--;
        p.fireCd = 0.11f;
        p.lastShot = s.time;

        float spread = 0.012f + wl * 0.012f + (grounded ? 0.f : 0.02f);
        float rx = (frand() - 0.5f) * spread;
        float ry = (frand() - 0.5f) * spread;

        float cp = std::cos(p.pitch), sp = std::sin(p.pitch);
        V3 dir = norm(V3(-sy * cp, sp, -cy * cp));
        V3 rightA = V3(cy, 0.f, -sy);
        dir = norm(add(dir, add(mul(rightA, rx), V3(0, ry, 0))));

        V3 eye = add(p.pos, V3(0.f, 1.6f, 0.f));
        float tw = rayBoxes(s.boxes, eye, dir, 120.f);
        float bestT = tw >= 0.f ? tw : 120.f;
        int hitBot = -1;
        for (int i = 0; i < (int)s.bots.size(); i++) {
            if (!s.bots[i].alive) continue;
            V3 c = add(s.bots[i].pos, V3(0.f, 1.0f, 0.f));
            float t = raySphere(eye, dir, c, 0.75f);
            if (t >= 0.f && t < bestT) { bestT = t; hitBot = i; }
        }

        V3 hitP = add(eye, mul(dir, bestT));
        s.tracers.push_back({eye, hitP, 0.07f});

        if (hitBot >= 0) {
            float dmg = (hitP.y - s.bots[hitBot].pos.y) > 1.55f ? 60.f : 34.f;
            s.bots[hitBot].hp -= dmg;
            s.hits.push_back({hitP, 0.25f, false});
            s.lastHitMark = s.time;
            if (s.bots[hitBot].hp <= 0.f) {
                s.bots[hitBot].alive = false;
                s.bots[hitBot].respawn = 5.f;
                s.stats.kills++;
                s.scoreB += 2.f;
                s.hits.push_back({hitP, 0.4f, true});
                pushFeed(s, "Вы уничтожили " + s.bots[hitBot].name + "  (+2)");
            }
        } else if (tw >= 0.f) {
            s.hits.push_back({hitP, 0.25f, false});
        }
    }

    if (s.time - p.lastDamage > 5.f && p.hp < 100.f)
        p.hp = std::min(100.f, p.hp + 12.f * dt);
}

// ---------- ИИ ботов ----------
static void damagePlayer(Sim& s, float dmg, const std::string& from) {
    Player& p = s.player;
    if (!p.alive) return;
    p.hp -= dmg;
    p.lastDamage = s.time;
    if (p.hp <= 0.f) {
        p.hp = 0.f;
        p.alive = false;
        p.respawn = 3.f;
        s.stats.deaths++;
        s.scoreR += 2.f;
        pushFeed(s, from + " уничтожил вас  (+2 красным)");
    }
}

static void updateBot(Sim& s, Bot& b, float dt) {
    if (!b.alive) {
        b.respawn -= dt;
        if (b.respawn <= 0.f) spawnBot(s, b, (int)(frand() * 4.f));
        return;
    }

    Player& p = s.player;
    V3 eye = add(b.pos, V3(0.f, 1.6f, 0.f));
    V3 pEye = add(p.pos, V3(0.f, 1.6f, 0.f));
    float dPlayer = dist2d(b.pos, p.pos);
    bool seePlayer = p.alive && dPlayer < 45.f && losClear(s, eye, pEye);

    b.think -= dt;
    if (b.think <= 0.f) {
        b.think = 0.6f + frand() * 0.5f;
        int best = -1;
        float bestScore = 1e9f;
        for (int i = 0; i < (int)s.zones.size(); i++) {
            const Zone& z = s.zones[i];
            if (z.owner == Team::Red) continue;
            float d = dist2d(b.pos, z.pos);
            float pref = (z.owner == Team::Blue) ? 8.f : 0.f;
            float sc = d + pref;
            if (sc < bestScore) { bestScore = sc; best = i; }
        }
        if (best < 0) {
            b.targetZone = -1;
            b.waypoint = V3((frand() - 0.5f) * 20.f, 0.f, (frand() - 0.5f) * 20.f);
            b.hasWaypoint = true;
        } else {
            b.targetZone = best;
            const Zone& z = s.zones[best];
            float a = frand() * 6.283f;
            float rr = frand() * z.radius * 0.6f;
            b.waypoint = add(z.pos, V3(std::cos(a) * rr, 0.f, std::sin(a) * rr));
            b.hasWaypoint = true;
        }
        if (frand() < 0.4f) b.strafe = -b.strafe;
    }

    V3 wish(0, 0, 0);
    float speed = 6.2f;

    if (seePlayer && dPlayer < 30.f) {
        V3 toP = sub(p.pos, b.pos);
        toP.y = 0;
        V3 dirP = norm(toP);
        V3 side = norm(cross(V3(0, 1, 0), dirP));
        wish = mul(side, b.strafe);
        if (dPlayer > 16.f) wish = add(wish, dirP);
        else if (dPlayer < 8.f) wish = sub(wish, dirP);
        b.yaw = std::atan2(-dirP.x, -dirP.z);

        b.fireCd -= dt;
        if (b.fireCd <= 0.f) {
            b.fireCd = 0.55f + frand() * 0.5f;
            float acc = clampf(1.f - dPlayer / 55.f, 0.25f, 0.85f);
            V3 muz = add(eye, mul(dirP, 0.6f));
            V3 tgt = add(pEye, V3((frand() - 0.5f) * (1.f - acc) * 3.f,
                                  (frand() - 0.5f) * (1.f - acc) * 2.f,
                                  (frand() - 0.5f) * (1.f - acc) * 3.f));
            bool blocked = !losClear(s, muz, tgt);
            s.tracers.push_back({muz, blocked ? add(muz, mul(dirP, dPlayer)) : tgt, 0.07f});
            if (!blocked && frand() < acc)
                damagePlayer(s, 9.f + frand() * 5.f, b.name);
        }
    } else {
        if (b.hasWaypoint) {
            V3 to = sub(b.waypoint, b.pos);
            to.y = 0;
            float d = len(to);
            if (d < 1.2f) {
                b.hasWaypoint = false;
            } else {
                wish = mul(to, 1.f / d);
                b.yaw = std::atan2(-wish.x, -wish.z);
            }
        }
    }

    V3 old = b.pos;
    verticalStep(s, b.pos, b.vel, dt);

    float wl = len(wish);
    if (wl > 1.f) wish = mul(wish, 1.f / wl);
    float k = clampf(50.f * dt, 0.f, 1.f);
    b.vel.x += (wish.x * speed - b.vel.x) * k;
    b.vel.z += (wish.z * speed - b.vel.z) * k;
    resolveMovement(s, b.pos, b.vel, 0.5f, dt);

    // обход препятствий при застревании
    float moved = dist2d(old, b.pos);
    if (wl > 0.1f && moved < speed * dt * 0.35f) {
        b.stuckT += dt;
        if (b.stuckT > 0.5f) {
            b.stuckT = 0.f;
            float a = frand() * 6.283f;
            b.waypoint = add(b.pos, V3(std::cos(a) * 6.f, 0.f, std::sin(a) * 6.f));
            b.hasWaypoint = true;
            b.strafe = -b.strafe;
        }
    } else {
        b.stuckT = 0.f;
    }

    b.bob += len(V3(b.vel.x, 0, b.vel.z)) * dt * 2.f;
}

// ---------- зоны и счёт ----------
static void updateZones(Sim& s, float dt) {
    for (Zone& z : s.zones) {
        bool blueIn = s.player.alive && dist2d(s.player.pos, z.pos) <= z.radius;
        int redIn = 0;
        for (Bot& b : s.bots)
            if (b.alive && dist2d(b.pos, z.pos) <= z.radius) redIn++;

        Team present = Team::Neutral;
        if (blueIn && redIn > 0) present = Team::Neutral; // контест
        else if (blueIn) present = Team::Blue;
        else if (redIn > 0) present = Team::Red;

        if (present != Team::Neutral) {
            if (z.capturing != present) {
                z.capturing = present;
                z.progress = 0.f;
            }
            if (z.owner != present) {
                float rate = present == Team::Blue ? 35.f : 22.f + redIn * 6.f;
                z.progress += rate * dt;
                if (z.progress >= 100.f) {
                    z.owner = present;
                    z.progress = 0.f;
                    z.capturing = Team::Neutral;
                    pushFeed(s, std::string("Зона ") + z.id + " захвачена " +
                                    (present == Team::Blue ? "синими!" : "красными!"));
                }
            } else {
                z.progress = 0.f;
                z.capturing = Team::Neutral;
            }
        } else if (z.progress > 0.f && z.capturing != z.owner) {
            z.progress = std::max(0.f, z.progress - 10.f * dt);
        }

        if (z.owner == Team::Blue) s.scoreB += dt * 1.5f;
        else if (z.owner == Team::Red) s.scoreR += dt * 1.5f;
    }

    if (s.scoreB >= s.targetScore) { s.phase = Phase::Won; s.endT = 0.f; }
    else if (s.scoreR >= s.targetScore) { s.phase = Phase::Lost; s.endT = 0.f; }
}

// ---------- главный апдейт ----------
void update(Sim& s, const Input& in, float dt) {
    if (dt > 0.05f) dt = 0.05f;
    if (dt <= 0.f) dt = 1.f / 60.f;
    s.time += dt;

    for (auto& t : s.tracers) t.life -= dt;
    s.tracers.erase(std::remove_if(s.tracers.begin(), s.tracers.end(),
                                   [](const Tracer& t) { return t.life <= 0.f; }),
                    s.tracers.end());
    for (auto& h : s.hits) h.life -= dt;
    s.hits.erase(std::remove_if(s.hits.begin(), s.hits.end(),
                                [](const HitFx& h) { return h.life <= 0.f; }),
                 s.hits.end());
    for (auto& f : s.feed) f.life -= dt;
    s.feed.erase(std::remove_if(s.feed.begin(), s.feed.end(),
                                [](const FeedEntry& f) { return f.life <= 0.f; }),
                 s.feed.end());

    if (s.phase == Phase::Playing) {
        s.stats.time += dt;
        updatePlayer(s, in, dt);
        for (Bot& b : s.bots) updateBot(s, b, dt);
        updateZones(s, dt);
    } else if (s.phase == Phase::Won || s.phase == Phase::Lost) {
        s.endT += dt;
    }
}

} // namespace sim
