// Тест-расследование: почему штатный трекер едет К цели, а виртуальный
// контур автотюнера — хаотично по кругу. Оба подают ошибку в один и тот же
// адаптер; разница только в том, КАК формируется st.dist и откуда берётся
// фактический угол.
//
// Модель адаптера (точно по vdb_vrt_tracker_adapter_impl.cpp):
//   setTrackerStatusUpdate(dist, size, fov):
//       rawDist = dist;  recalc: centerDist = size/2 + rawDist - 0.5;
//   calcAngles(): alfa = centerDist * fov;
//   sendControl(): u = Kp*alfa;  cmd_to_gsp = -u;   (slew ±30)
//   ГСП: angle -= cmd_to_gsp * dt  ⇒ angle += u*dt = Kp*alfa*dt
//
// Реальный трекер: dist = (cx - w/2)/frameW, size = w/frameW
//   ⇒ centerDist = (cx - frameW/2)/frameW  (центр рамки относительно центра кадра)
//   ⇒ alfa = (target_px - frameW/2)/frameW * fov = угловая ошибка цели
//   ⇒ cmd гонит angle К цели. Отрицательная обратная связь. ✔
//
// SETPOS/автотюнер (старый код): dist = err/fov, size = 0.04
//   ⇒ centerDist = 0.02 + err/fov - 0.5 = err/fov - 0.48
//   ⇒ alfa = err - 0.48*fov. Лишнее смещение ~-20° ⇒ неверная цель. ✘
#include "test_framework.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr float kFov = 41.7f;
constexpr float kKp = 5.0f;
constexpr float kSlew = 30.0f;

struct Adapter {
    float dist = 0.5f, size = 0.04f, fov = kFov;

    // То, что адаптер вычисляет внутри из raw dist/size (alfa до PID).
    float alfa() const {
        const float centerDist = size / 2.0f + dist - 0.5f;
        return centerDist * fov;
    }
    // Команда на ГСП (после инверсии и slew).
    float command() const {
        const float u = kKp * alfa();
        return std::clamp(-u, -kSlew, kSlew);
    }
};

// Модель ГСП: угол меняется с обратным знаком к команде.
struct Gsp {
    float angle = 0;
    void apply(float cmd, float dt) { angle -= cmd * dt; }
};

void test_real_tracker_goes_to_target()
{
    // Цель на 10° правее центра: centerDist = 10/41.7 = 0.24.
    // Реальный трекер: dist = (cx - w/2)/frameW, size = w/frameW.
    // Возьмём frameW=1, w=0.04, cx = 0.5 + 0.24 = 0.74.
    const float frameW = 1.0f, w = 0.04f, cx = 0.5f + 10.0f / kFov;
    Adapter a;
    a.dist = (cx - 0.5f * w) / frameW;   // как в updateTrackerObject
    a.size = w / frameW;
    a.fov = kFov;

    const float err = a.alfa();
    std::printf("  tracker: alfa=%.2f (want ~10)\n", err);
    CHECK_NEAR(err, 10.0f, 0.5f);

    Gsp g;
    for (int i = 0; i < 50; ++i) {
        // Цель неподвижна в мире (угол 10°); платформа поворачивается,
        // поэтому её смещение в кадре уменьшается на angle/fov.
        const float cxNow = cx - g.angle / kFov;
        a.dist = (cxNow - 0.5f * w) / frameW;
        g.apply(a.command(), 0.02f);
    }
    std::printf("  tracker: angle=%.2f (want ~10)\n", g.angle);
    CHECK_NEAR(g.angle, 10.0f, 1.0f);   // доехал К цели и стоит
}

void test_old_virtual_convention_goes_wrong_way()
{
    // Старый автотюнер: dist = err/fov, size = 0.04.
    // При err=+5° адаптер видит alfa = 5 - 0.48*41.7 = -15°,
    // команда = -Kp*(-15) = +75 → НЕ в ту сторону. Это и есть «круг».
    const float errWanted = 5.0f;
    Adapter a;
    a.dist = errWanted / kFov;
    a.size = 0.04f;
    a.fov = kFov;
    const float alfa = a.alfa();
    std::printf("  old virtual: alfa=%.2f (want %.2f) cmd=%.2f\n",
                alfa, errWanted, a.command());
    CHECK_TRUE(std::fabs(alfa - errWanted) > 5.0f);   // баг воспроизведён
    CHECK_TRUE(alfa < 0.0f);                          // знак перевёрнут
}

void test_fixed_virtual_convention_matches_tracker()
{
    // Исправление: rawDist = err/fov + 0.5 - size/2 ⇒ centerDist = err/fov.
    const float errWanted = 5.0f;
    Adapter a;
    a.size = 0.04f;
    a.fov = kFov;
    a.dist = errWanted / kFov + 0.5f - a.size / 2.0f;
    const float alfa = a.alfa();
    std::printf("  fixed virtual: alfa=%.2f (want %.2f) cmd=%.2f\n",
                alfa, errWanted, a.command());
    CHECK_NEAR(alfa, errWanted, 1e-4f);
    CHECK_TRUE(a.command() < 0.0f);  // отрицательная команда → угол растёт → к цели

    // Проверка доезда с исправленной конвенцией.
    Gsp g;
    float err = errWanted;
    for (int i = 0; i < 50; ++i) {
        a.dist = err / kFov + 0.5f - a.size / 2.0f;
        g.apply(a.command(), 0.02f);
        err = errWanted - g.angle;   // virtual target фиксирован
    }
    std::printf("  fixed virtual: angle=%.2f (want %.2f)\n", g.angle, errWanted);
    CHECK_NEAR(g.angle, errWanted, 0.5f);
}

} // namespace

int main()
{
    RUN(test_real_tracker_goes_to_target);
    RUN(test_old_virtual_convention_goes_wrong_way);
    RUN(test_fixed_virtual_convention_matches_tracker);
    REPORT_AND_RETURN();
}
