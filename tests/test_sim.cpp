// Headless-тест игровой логики (без рендера): компилируется и запускается на Linux.
#include "../src/sim.h"

#include <cassert>
#include <cmath>
#include <cstdio>

using namespace sim;

static Input idleInput() { return Input{}; }

// Пройти по прямой вперёд N секунд (для проверки коллизий)
static void walk(Sim& s, float moveF, float moveR, float secs) {
    Input in;
    in.moveF = moveF;
    in.moveR = moveR;
    float t = 0.f;
    while (t < secs) {
        update(s, in, 1.f / 60.f);
        t += 1.f / 60.f;
    }
}

int main() {
    Sim s;
    init(s);
    assert(s.phase == Phase::Playing);
    assert(s.boxes.size() >= 10);
    assert(s.zones.size() == 3);
    assert(s.bots.size() == 4);
    for (const Bot& b : s.bots) assert(b.alive);

    std::printf("[1] init ok: %zu boxes, %zu zones, %zu bots\n",
                s.boxes.size(), s.zones.size(), s.bots.size());

    // --- коллизии: игрок не уходит за пределы арены
    V3 startPos = s.player.pos;
    walk(s, 1.f, 0.f, 6.f); // 6 секунд вперёд (yaw=0 → в -Z, к центру)
    assert(std::fabs(s.player.pos.x - startPos.x) < 0.01f);
    assert(s.player.pos.z < startPos.z - 5.f); // реально пошёл
    std::printf("[2] movement ok: z %.1f -> %.1f\n", startPos.z, s.player.pos.z);

    // --- прыжок и падение
    {
        Input in;
        in.jump = true;
        update(s, in, 1.f / 60.f);
        assert(s.player.vel.y > 0.f);
        for (int i = 0; i < 120; i++) update(s, idleInput(), 1.f / 60.f);
        assert(std::fabs(s.player.pos.y) < 0.01f);
        std::printf("[3] jump/gravity ok\n");
    }

    // --- стены: игрок не проходит сквозь внешнюю стену
    {
        Sim t;
        init(t);
        // телепорт вплотную к южной стене и попытка уйти в +Z
        t.player.pos = V3(0, 0, 39.0f);
        Input in;
        in.moveF = -1.f; // yaw=0, -F = +Z
        for (int i = 0; i < 180; i++) update(t, in, 1.f / 60.f);
        assert(t.player.pos.z <= 40.0f + 0.01f);
        std::printf("[4] wall collision ok: z=%.2f\n", t.player.pos.z);
    }

    // --- стрельба по боту: прямой выстрел наносит урон
    {
        Sim t;
        init(t);
        // поставить бота прямо перед игроком и выстрелить
        t.bots[0].pos = V3(t.player.pos.x, 0, t.player.pos.z - 8.f);
        t.bots[0].alive = true;
        t.bots[0].hp = 100.f;
        t.bots[0].respawn = 9999.f; // не давай ему респавниться/уходить
        t.bots[0].think = 9999.f;
        // очистить зоны от ящиков на линии выстрела: линия от (0,1.6,32) в -Z
        Input in;
        in.fire = true;
        float hp0 = t.bots[0].hp;
        for (int i = 0; i < 10 && t.bots[0].hp >= hp0; i++) update(t, in, 1.f / 60.f);
        assert(t.bots[0].hp < hp0);
        std::printf("[5] shooting ok: hp %.0f -> %.0f\n", hp0, t.bots[0].hp);
    }

    // --- захват зоны игроком в одиночку
    {
        Sim t;
        init(t);
        t.player.pos = V3(t.zones[0].pos.x, 0, t.zones[0].pos.z);
        // увести ботов подальше и заморозить
        for (Bot& b : t.bots) { b.pos = V3(35.f, 0, 35.f); b.alive = false; b.respawn = 9999.f; }
        for (int i = 0; i < 60 * 5; i++) update(t, idleInput(), 1.f / 60.f);
        assert(t.zones[0].owner == Team::Blue);
        assert(t.scoreB > 0.f);
        std::printf("[6] capture ok: zone %c owner=BLUE score=%.1f\n", t.zones[0].id, t.scoreB);
    }

    // --- боты захватывают зону сами
    {
        Sim t;
        init(t);
        t.player.alive = false;
        t.player.respawn = 9999.f;
        // всех ботов — на зону A
        for (Bot& b : t.bots) { b.pos = V3(t.zones[0].pos.x, 0, t.zones[0].pos.z); b.hp = 100.f; }
        for (int i = 0; i < 60 * 8; i++) {
            // удерживаем ботов в зоне (ИИ может разойтись — возвращаем)
            for (Bot& b : t.bots) {
                if (!b.alive) { b.alive = true; b.hp = 100.f; }
                if (dist2d(b.pos, t.zones[0].pos) > 3.f)
                    b.pos = V3(t.zones[0].pos.x, 0, t.zones[0].pos.z);
            }
            update(t, idleInput(), 1.f / 60.f);
        }
        assert(t.zones[0].owner == Team::Red);
        std::printf("[7] bot capture ok: scoreR=%.1f\n", t.scoreR);
    }

    // --- долгий прогон: 3 минуты без падений/NaN
    {
        Sim t;
        init(t);
        Input in;
        for (int i = 0; i < 60 * 180; i++) {
            in.moveF = ((i / 300) % 3) - 1;
            in.moveR = ((i / 150) % 3) - 1;
            in.jump = (i % 240) == 0;
            in.fire = (i % 17) == 0;
            in.reloadPressed = (i % 301) == 0;
            update(t, in, 1.f / 60.f);
            assert(!std::isnan(t.player.pos.x) && !std::isnan(t.player.pos.y));
            for (const Bot& b : t.bots)
                assert(!std::isnan(b.pos.x) && !std::isnan(b.pos.z));
        }
        std::printf("[8] soak ok: scoreB=%.1f scoreR=%.1f phase=%d\n",
                    t.scoreB, t.scoreR, (int)t.phase);
    }

    std::printf("ALL TESTS PASSED\n");
    return 0;
}
