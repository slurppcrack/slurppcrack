#include "sim.h"
#include <cmath>
#include <algorithm>

namespace sp {

float dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float len2(const V3& a) { return dot(a, a); }
float len(const V3& a) { return std::sqrt(len2(a)); }
V3 norm(const V3& a) {
    float l = len(a);
    return l > 1e-6f ? a * (1.f / l) : V3{0, 0, 0};
}
V3 cross(const V3& a, const V3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

// ---------------------------------------------------------------- city

namespace {
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 1u) {}
    uint32_t next() {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return s;
    }
    float f() { return (next() & 0xFFFFFF) / 16777216.f; }        // [0,1)
    float range(float a, float b) { return a + (b - a) * f(); }
    int irange(int a, int b) { return a + (int)(next() % (uint32_t)(b - a)); } // [a,b)
};
} // namespace

City genCity(uint32_t seed) {
    City c;
    c.half = 100.f;
    Rng rng(seed);

    const float cell = 40.f;           // 5×5 кварталов → 200×200 м
    bool empty[5][5] = {};
    empty[2][2] = true;                // центр — площадь спавна
    for (int k = 0; k < 3; k++) empty[rng.irange(0, 5)][rng.irange(0, 5)] = true;

    std::vector<int> roofCandidates;

    for (int gy = 0; gy < 5; gy++) {
        for (int gx = 0; gx < 5; gx++) {
            if (empty[gy][gx]) continue;
            float cx = (gx - 2) * cell;
            float cy = (gy - 2) * cell;
            float dc = std::sqrt(cx * cx + cy * cy) / 113.f;      // 0 центр .. 1 угол

            int n = rng.irange(1, 3);
            for (int b = 0; b < n; b++) {
                float s = rng.range(16.f, n == 1 ? 30.f : 22.f);
                float ox = n == 1 ? rng.range(-3.f, 3.f)
                                  : (b == 0 ? -7.f : 7.f) + rng.range(-2.f, 2.f);
                float oy = rng.range(-6.f, 6.f);
                float h = 12.f + rng.f() * rng.f() * 55.f;
                h *= (1.15f - 0.45f * dc);
                h = std::max(9.f, h);

                Box box;
                box.mn = {cx + ox - s * 0.5f, cy + oy - s * 0.5f, 0.f};
                box.mx = {cx + ox + s * 0.5f, cy + oy + s * 0.5f, h};
                bool clash = false;
                for (const Box& o : c.buildings) {
                    if (box.mn.x < o.mx.x + 4 && box.mx.x > o.mn.x - 4 &&
                        box.mn.y < o.mx.y + 4 && box.mx.y > o.mn.y - 4) { clash = true; break; }
                }
                if (clash) continue;
                roofCandidates.push_back((int)c.buildings.size());
                c.buildings.push_back(box);
            }
        }
    }

    // орбы: 10 на крышах + 6 на улицах (не внутри зданий, не у спавна)
    for (int i = 0; i < 10 && !roofCandidates.empty(); i++) {
        int idx = roofCandidates[rng.irange(0, (int)roofCandidates.size())];
        const Box& b = c.buildings[idx];
        c.orbPos.push_back({(b.mn.x + b.mx.x) * 0.5f, (b.mn.y + b.mx.y) * 0.5f, b.mx.z + 1.1f});
    }
    for (int i = 0; i < 6; i++) {
        float x = 0, y = 0;
        for (int attempt = 0; attempt < 64; attempt++) {
            x = rng.range(-85.f, 85.f);
            y = rng.range(-85.f, 85.f);
            if (std::fabs(x) < 10 && std::fabs(y) < 10) continue;   // не у спавна
            bool inside = false;
            for (const Box& b : c.buildings)
                if (x > b.mn.x - 1 && x < b.mx.x + 1 &&
                    y > b.mn.y - 1 && y < b.mx.y + 1) { inside = true; break; }
            if (!inside) break;
        }
        c.orbPos.push_back({x, y, 1.1f});
    }
    c.orbGot.assign(c.orbPos.size(), false);
    c.spawn = {0, 0, 0};
    return c;
}

RayHit rayCity(const City& c, V3 o, V3 dir, float maxT) {
    RayHit best;
    best.dist = maxT;
    dir = norm(dir);
    for (const Box& b : c.buildings) {
        float t0 = 0.f, t1 = maxT;
        int axis = -1;
        bool ok = true;
        const float* O = &o.x;
        const float* D = &dir.x;
        const float* MN = &b.mn.x;
        const float* MX = &b.mx.x;
        for (int a = 0; a < 3; a++) {
            if (std::fabs(D[a]) < 1e-8f) {
                if (O[a] < MN[a] || O[a] > MX[a]) { ok = false; break; }
            } else {
                float inv = 1.f / D[a];
                float ta = (MN[a] - O[a]) * inv;
                float tb = (MX[a] - O[a]) * inv;
                if (ta > tb) std::swap(ta, tb);
                if (ta > t0) { t0 = ta; axis = a; }
                t1 = std::min(t1, tb);
                if (t0 > t1) { ok = false; break; }
            }
        }
        if (!ok || t0 > best.dist || t0 < 0.f) continue;
        best.hit = true;
        best.dist = t0;
        best.pos = o + dir * t0;
        best.nrm = {0, 0, 0};
        if (axis >= 0) {
            float s = D[axis] > 0 ? -1.f : 1.f;
            if (axis == 0) best.nrm.x = s;
            if (axis == 1) best.nrm.y = s;
            if (axis == 2) best.nrm.z = s;
        }
    }
    return best;
}

bool pointInCity(const City& c, V3 p, float margin) {
    for (const Box& b : c.buildings)
        if (p.x > b.mn.x - margin && p.x < b.mx.x + margin &&
            p.y > b.mn.y - margin && p.y < b.mx.y + margin &&
            p.z > b.mn.z - margin && p.z < b.mx.z + margin) return true;
    return false;
}

// ---------------------------------------------------------------- game

namespace {
constexpr float HERO_R = 0.45f;
constexpr float HERO_H = 1.8f;
constexpr float EYE = 1.6f;
constexpr float GRAV = 24.f;
constexpr float ROPE_MAX = 46.f;
constexpr float SUB_DT = 1.f / 120.f;
constexpr float VMAX = 62.f;

V3 heroCenter(const Hero& h) { return h.pos + V3{0, 0, HERO_H * 0.5f}; }

// Разрешение столкновений AABB героя со зданиями по оси (после интегрирования).
// Направление выталкивания — по центрам (не зависит от знака скорости).
bool resolveAxis(City& c, Hero& h, int axis) {
    V3 p = h.pos;
    float mn[3] = {p.x - HERO_R, p.y - HERO_R, p.z};
    float mx[3] = {p.x + HERO_R, p.y + HERO_R, p.z + HERO_H};

    bool hit = false;
    for (const Box& b : c.buildings) {
        if (mn[0] >= b.mx.x || mx[0] <= b.mn.x) continue;
        if (mn[1] >= b.mx.y || mx[1] <= b.mn.y) continue;
        if (mn[2] >= b.mx.z || mx[2] <= b.mn.z) continue;

        float heroC = (mn[axis] + mx[axis]) * 0.5f;
        float boxC = (b.mn[axis] + b.mx[axis]) * 0.5f;
        float pen = std::min(mx[axis] - b.mn[axis], b.mx[axis] - mn[axis]);
        float push = (heroC > boxC) ? pen : -pen;

        p[axis] += push;
        mn[axis] += push; mx[axis] += push;
        hit = true;

        V3 nrm{0, 0, 0};
        // нормаль указывает из стены в свободное пространство (куда вытолкнули)
        nrm[axis] = push > 0 ? 1.f : -1.f;
        float vn = dot(h.vel, nrm);
        if (vn < 0.f) h.vel -= nrm * vn;          // гасим составляющую в стену
        if (axis == 2 && nrm.z > 0.7f) { /* крыша — обработка в support */ }
        else if (axis != 2) {
            // боковое касание в воздухе — кандидат на wall-jump
            if (!h.onGround) { h.wallT = h.time; h.wallN = nrm; }
        }
    }
    h.pos = p;
    return hit;
}

// Стоит ли герой на опоре (земля или крыша) после интегрирования.
bool supported(const City& c, const Hero& h) {
    if (h.pos.z <= 0.03f) return true;
    float mn[3] = {h.pos.x - HERO_R, h.pos.y - HERO_R, h.pos.z};
    float mx[3] = {h.pos.x + HERO_R, h.pos.y + HERO_R, h.pos.z + HERO_H};
    for (const Box& b : c.buildings) {
        if (mn[0] >= b.mx.x || mx[0] <= b.mn.x) continue;
        if (mn[1] >= b.mx.y || mx[1] <= b.mn.y) continue;
        // герой стоит крышой на верхней грани
        if (h.pos.z >= b.mx.z - 0.08f && h.pos.z <= b.mx.z + 0.18f) return true;
    }
    return false;
}

void tryAttach(Game& g, V3 from, V3 dir) {
    Hero& h = g.h;
    V3 anchor;
    float dist;
    // основной прицел — вверх-вперёд
    V3 d1 = norm(dir + V3{0, 0, 0.55f});
    if (aimWeb(g.city, h, from, d1, ROPE_MAX, 1.0f, anchor, dist) ||
        aimWeb(g.city, h, from, dir, ROPE_MAX, 1.0f, anchor, dist)) {
        h.web = true;
        h.anchor = anchor;
        h.ropeLen = std::max(4.f, dist * 0.98f);
        h.webT = 0.f;
        h.st = St::Swing;
        h.onGround = false;
    }
}

void doZip(Game& g, V3 from, V3 dir) {
    Hero& h = g.h;
    if (h.web || h.zipCd > 0.f) return;
    V3 d = norm(dir + V3{0, 0, 0.35f});
    RayHit r = rayCity(g.city, from, d, 40.f);
    if (r.hit && r.pos.z > from.z + 0.5f) {
        V3 to = r.pos - h.pos;
        float dist = len(to);
        if (dist > 3.f) {
            float speed = std::min(38.f, std::max(16.f, dist * 1.15f));
            h.vel = norm(to) * speed + V3{0, 0, 3.f};
            h.st = St::Air;
            h.onGround = false;
            h.airJumps = 1;
            h.zipCd = 0.45f;
        }
    }
}

void subStep(Game& g, const Input& in, float dt) {
    Hero& h = g.h;
    h.time += dt;
    h.webT += dt;
    if (h.zipCd > 0.f) h.zipCd -= dt;
    if (h.jumpBuf > 0.f) h.jumpBuf -= dt;

    // ---- направления от камеры
    float cy = std::cos(h.camYaw), sy = std::sin(h.camYaw);
    V3 fwdH{sy, cy, 0}, rightH{cy, -sy, 0};
    V3 wish = fwdH * in.moveF + rightH * in.moveR;
    float wishL = len(wish);
    if (wishL > 1.f) { wish *= 1.f / wishL; wishL = 1.f; }

    bool wantJump = in.jumpHeld && h.jumpBuf > 0.f;

    // ---- горизонтальное управление
    if (h.onGround && h.st != St::Swing) {
        float target = in.sprint ? 14.f : 9.f;
        V3 wantV = wish * target;
        float k = 1.f - std::exp(-14.f * dt);
        h.vel.x += (wantV.x - h.vel.x) * k;
        h.vel.y += (wantV.y - h.vel.y) * k;
        h.vel.z = 0.f;
    } else if (!h.onGround && h.st != St::Swing) {
        if (wishL > 0.01f) {
            float target = in.sprint ? 16.f : 11.f;
            V3 hv{h.vel.x, h.vel.y, 0};
            if (len(hv) < target) {
                V3 nv = hv + wish * (30.f * dt);
                if (len(nv) > target) nv = norm(nv) * target;
                h.vel.x = nv.x;
                h.vel.y = nv.y;
            }
        }
        h.vel.z -= GRAV * dt;
    } else {
        h.vel.z -= GRAV * dt;               // присутствует при качели на канате
    }

    // ---- прыжок (буфер нажатия), отцеп на прыжке, wall-jump, двойной
    if (wantJump) {
        h.jumpBuf = 0.f;
        if (h.web) {
            h.web = false;                  // прыжок в качелях = толчок вверх
            h.vel.z = std::max(h.vel.z, 0.f) + 6.5f;
            h.onGround = false;
            h.airJumps = 1;
            h.st = St::Air;
        } else if (h.onGround) {
            h.vel.z = 9.5f;
            h.onGround = false;
            h.airJumps = 1;
            h.st = St::Air;
        } else if (h.time - h.wallT < 0.25f) {
            h.vel = h.wallN * 10.f + V3{0, 0, 11.f};
            h.airJumps = 1;
            h.wallT = -100.f;
        } else if (h.airJumps > 0) {
            h.vel.z = 9.5f;
            h.airJumps--;
        }
    }

    // ---- интегрирование позиции
    if (h.web) {
        // тангажное управление, ⊥ канату
        V3 com = heroCenter(h);
        V3 toA = com - h.anchor;
        float d = len(toA);
        V3 radial = d > 1e-5f ? toA * (1.f / d) : V3{0, 0, -1};
        if (wishL > 0.01f) {
            V3 push = wish - radial * dot(wish, radial);
            float pl = len(push);
            if (pl > 0.05f) h.vel += push * (1.f / pl) * (20.f * dt);
        }
        // подтягивание каната вперёд
        if (in.moveF > 0.5f && h.ropeLen > 5.f)
            h.ropeLen = std::max(5.f, h.ropeLen - 7.f * dt);

        h.pos += h.vel * dt;

        // жёсткая проекция на сферу каната
        com = heroCenter(h);
        toA = com - h.anchor;
        d = len(toA);
        if (d > h.ropeLen && d > 1e-5f) {
            radial = toA * (1.f / d);
            com = h.anchor + radial * h.ropeLen;
            float vRad = dot(h.vel, radial);
            if (vRad > 0.f) h.vel -= radial * vRad;   // без отскока
            h.pos = com - V3{0, 0, HERO_H * 0.5f};
        }

        if (d > ROPE_MAX + 8.f) {           // якорь «оторвался»
            h.web = false;
        }
    } else {
        h.pos += h.vel * dt;
    }

    // ---- границы мира (мягкая стена) — ДО разрешения зданий,
    // иначе кламп может вернуть героя внутрь здания у края мира
    const float lim = 102.f;   // дальше всех зданий (макс. ±101), чтобы кламп не ловил в здании
    if (h.pos.x < -lim) { h.pos.x = -lim; if (h.vel.x < 0) h.vel.x = 0; }
    if (h.pos.x >  lim) { h.pos.x =  lim; if (h.vel.x > 0) h.vel.x = 0; }
    if (h.pos.y < -lim) { h.pos.y = -lim; if (h.vel.y < 0) h.vel.y = 0; }
    if (h.pos.y >  lim) { h.pos.y =  lim; if (h.vel.y > 0) h.vel.y = 0; }

    // ---- столкновения со зданиями + земля
    if (h.pos.z < 0.f) h.pos.z = 0.f;
    resolveAxis(g.city, h, 0);
    resolveAxis(g.city, h, 1);
    resolveAxis(g.city, h, 2);

    // ---- опора / приземление / сход с опоры
    bool sup = supported(g.city, h);
    if (sup && !h.onGround && h.airT > 0.05f) {
        // приземление
        if (h.airT > 2.f) {
            int b = (int)(h.airT * 20.f);
            h.bonusShow = b;
            h.bonusF = 1.6f;
            h.scoreF += b;
        }
        h.vel.z = 0.f;
        h.airJumps = 0;
        h.airT = 0.f;
        if (h.web) h.web = false;
    } else if (!sup && h.onGround) {
        h.onGround = false;                 // сшли с крыши
    }
    h.onGround = sup;
    if (h.web) h.st = St::Swing;
    else h.st = h.onGround ? St::Ground : St::Air;

    if (!h.onGround) {
        h.airT += dt;
        float sp = len(h.vel);
        if (sp > 14.f && !h.won) h.scoreF += (sp - 14.f) * dt * 0.06f;
    }

    // ---- авто-отцеп по времени
    if (h.web && h.webT > 6.f) {
        h.web = false;
        h.st = h.onGround ? St::Ground : St::Air;
    }

    // ---- скорость (анти-взрыв)
    float sp = len(h.vel);
    if (sp > VMAX) h.vel *= VMAX / sp;

    // ---- орбы
    if (!h.won) {
        V3 com = heroCenter(h);
        for (size_t i = 0; i < g.city.orbPos.size(); i++) {
            if (g.city.orbGot[i]) continue;
            if (len2(com - g.city.orbPos[i]) < 2.4f * 2.4f) {
                g.city.orbGot[i] = true;
                h.orbs++;
                h.scoreF += 100.f;
                h.bonusShow = 100;
                h.bonusF = 1.2f;
            }
        }
        if (h.orbs == (int)g.city.orbPos.size()) {
            h.won = true;
            h.scoreF += std::max(0.f, 3000.f - h.time * 25.f);
        }
    }

    // ---- защита от NaN
    if (!std::isfinite(h.pos.x) || !std::isfinite(h.pos.y) || !std::isfinite(h.pos.z) ||
        !std::isfinite(h.vel.x) || !std::isfinite(h.vel.y) || !std::isfinite(h.vel.z)) {
        h.pos = g.city.spawn;
        h.vel = {0, 0, 0};
        h.web = false;
        h.onGround = true;
        h.st = St::Ground;
        h.respawns++;
    }

    if (h.bonusF > 0.f) h.bonusF -= dt;
}

} // namespace

bool aimWeb(const City& c, const Hero& h, V3 from, V3 dir, float maxT,
            float minAbove, V3& outAnchor, float& outDist) {
    (void)h;
    RayHit r = rayCity(c, from, dir, maxT);
    if (!r.hit) return false;
    if (r.pos.z < from.z + minAbove) return false;
    outAnchor = r.pos;
    outDist = r.dist;
    return true;
}

V3 camForward(const Hero& h) {
    float cp = std::cos(h.camPitch), sp = std::sin(h.camPitch);
    return {std::sin(h.camYaw) * cp, std::cos(h.camYaw) * cp, sp};
}

V3 camPosition(const Game& g) {
    const Hero& h = g.h;
    V3 fwd = camForward(h);
    V3 target = h.pos + V3{0, 0, EYE} + h.vel * 0.07f;
    float dist = 6.2f;
    V3 want = target - fwd * dist;

    V3 to = want - target;
    float L = len(to);
    if (L > 1e-4f) {
        RayHit r = rayCity(g.city, target, to, L);
        if (r.hit) dist = std::max(1.4f, r.dist - 0.35f);
    }
    V3 pos = target - fwd * dist;
    if (pos.z < 0.6f) pos.z = 0.6f;
    return pos;
}

bool crosshairTarget(const Game& g, V3& outAnchor) {
    const Hero& h = g.h;
    if (h.won) return false;
    V3 from = h.pos + V3{0, 0, EYE};
    V3 dir = camForward(h);
    V3 d1 = norm(dir + V3{0, 0, 0.55f});
    float dist;
    if (aimWeb(g.city, h, from, d1, ROPE_MAX, 1.0f, outAnchor, dist)) return true;
    return aimWeb(g.city, h, from, dir, ROPE_MAX, 1.0f, outAnchor, dist);
}

void resetGame(Game& g, uint32_t seed) {
    g.city = genCity(seed);
    g.h = Hero{};
    g.h.pos = g.city.spawn;
    g.h.onGround = true;
    g.h.st = St::Ground;
    g.h.camYaw = 0.f;
    g.h.camPitch = 0.12f;
    g.airScore = 0;
    g.paused = false;
    g.acc = 0;
    g.prevJumpHeld = false;
    g.prevWebHeld = false;
}

void stepGame(Game& g, const Input& in0, float realDt) {
    Hero& h = g.h;

    // мышь — раз в кадр (чувствительность не зависит от FPS)
    h.camYaw += in0.mouseDX * 0.0025f;
    h.camPitch -= in0.mouseDY * 0.0025f;
    h.camPitch = std::max(-0.55f, std::min(1.25f, h.camPitch));

    if (g.paused || h.won) {
        h.camPos = camPosition(g);
        if (h.bonusF > 0.f) h.bonusF -= realDt;
        return;
    }

    bool jumpEdge = in0.jumpHeld && !g.prevJumpHeld;
    g.prevJumpHeld = in0.jumpHeld;
    g.prevWebHeld = in0.webHeld;
    if (jumpEdge) h.jumpBuf = 0.15f;

    // паутина: держим кнопку — цепляемся, как только появится цель
    V3 from = h.pos + V3{0, 0, EYE};
    V3 dir = camForward(h);
    if (in0.webHeld && !h.web) {
        tryAttach(g, from, dir);
    } else if (!in0.webHeld && h.web) {
        h.web = false;
        h.st = h.onGround ? St::Ground : St::Air;
    }
    if (in0.zipPressed) doZip(g, from, dir);

    // фиксированные подшаги
    g.acc += std::min(realDt, 0.1f);
    int n = 0;
    while (g.acc >= SUB_DT && n < 12) {
        subStep(g, in0, SUB_DT);
        g.acc -= SUB_DT;
        n++;
    }
    if (n == 12) g.acc = 0.f;

    h.camPos = camPosition(g);
}

} // namespace sp
