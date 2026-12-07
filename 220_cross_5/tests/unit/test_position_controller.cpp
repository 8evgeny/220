// ═══════════════════════════════════════════════════════════════════════
//  Deterministic tests for the REAL PositionController class
//  (Software/src/app/gpf/position_controller.cpp, compiled in as a source).
//
//  Contract under test (ТЗ SetPos/HoldPos, исполнитель 1.2):
//    error(targetCmd, actualDeg, clamped) == targetPid - actualDeg,
//    где targetPid = clamp(transformTarget(targetCmd), minDeg..maxDeg)
//    с уводом на ближайшую разрешённую границу запрещённых зон.
//    clamped выставляется ТОЛЬКО когда уставка реально ограничивалась
//    (пределы/зона/нефинитный ввод); граничные значения ==min/==max НЕ clamp.
//
//  Никакой копии логики продакшена: проверяется собранный position_controller.cpp,
//  а эталонные значения посчитаны здесь вручную задолго до вызова error().
// ═══════════════════════════════════════════════════════════════════════
//
//  ПРИМЕЧАНИЕ О СОСЕДНЕМ ТЕСТЕ (Software/tests/unit/test_trapezoid.cpp):
//  test_trapezoid.cpp — АВТОНОМНАЯ эталонная модель трапецеидального профиля
//  скорости ПРОШИВКИ ГСП (CONTROL_TRACKING), она намеренно не линкует
//  motion_profile.cpp: тот теперь — РЕАЛЬНЫЙ 7-фазный S-профиль с постоянным
//  джерком, используемый как ВИРТУАЛЬНАЯ УСТАВКА SETPOS (другой контур, ТЗ 1.1).
//  Это разные контракты, а не «дефектная» и «правильная» версии одного профиля.
//  sample(t) там — чистая функция t, без wall clock и скрытого состояния.
//  Ключевые допуски
//  этой эталонной модели (продублированы здесь для справки, файл не тронут):
//    * v_max  = 30 °/с, a_max = 200 °/с² (fallback sanitizeLimit), D_crit=v_max²/a_max;
//    * 1e-12  — точные аналитические величины (pos/vel/acc на границах фаз,
//               T, vPeak, tAccel, tCruise, симметрия знака);
//    * 1e-9   — потолки |v|<=v_max+1e-9 / |a|<=a_max+1e-9 и формулы треугольника;
//    * 1e-6   — непрерывность перехода trapezoid↔triangle (lo/hi.T(), vPeak);
//    * 1e-3   — интегрированный пройденный путь и 5e-2 — ΔV при dt=1e-4 (0.1 мс);
//    * 1e-15  — вырожденный нулевой переход (T=0, done сразу).
//  Настоящий файл НЕ зависит от этой модели: PositionController — отдельный
//  узел 1.2 (преобразование координат + пределы + запрещённые зоны).
// ═══════════════════════════════════════════════════════════════════════
#include "test_framework.h"
#include "position_controller.h"

#include <cmath>
#include <limits>

namespace {

constexpr float kEps = 1e-4f;
constexpr float kInf = std::numeric_limits<float>::infinity();
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();

// ── 1. Тождественное преобразование по умолчанию ────────────────────────────
void test_default_identity()
{
    std::puts("[default_identity]");
    PositionController pc;
    const AxisTransform &t = pc.transform();
    CHECK_NEAR(t.scale, 1.0f, kEps);
    CHECK_EQ(t.invert, false);
    CHECK_NEAR(t.minDeg, -90.0f, kEps);
    CHECK_NEAR(t.maxDeg,  90.0f, kEps);
    CHECK_EQ(t.forbiddenCount, 0);
    CHECK_EQ(int(AxisTransform::kMaxForbidden), 4);

    bool clamped = true;   // error() обязан ПЕРЕЗАПИСАТЬ флаг
    CHECK_NEAR(pc.error(10.0f, 3.0f, clamped), 7.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(-10.0f, 3.0f, clamped), -13.0f, kEps);   // targetPid - actual
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(0.0f, 0.0f, clamped), 0.0f, kEps);
    CHECK_EQ(clamped, false);

    // Граничные значения ==min/==max НЕ считаются clamped.
    CHECK_NEAR(pc.error(90.0f, 0.0f, clamped), 90.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(-90.0f, 0.0f, clamped), -90.0f, kEps);
    CHECK_EQ(clamped, false);
    // Строго за пределами — кламп до границы и clamped=true.
    CHECK_NEAR(pc.error(100.0f, 0.0f, clamped), 90.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_NEAR(pc.error(-100.0f, 0.0f, clamped), -90.0f, kEps);
    CHECK_EQ(clamped, true);

    // Знак ошибки: targetPid - actualDeg (не actual - target).
    CHECK_NEAR(pc.error(25.0f, 30.0f, clamped), -5.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(-25.0f, -30.0f, clamped), 5.0f, kEps);
    CHECK_EQ(clamped, false);
}

// ── 2. transformTarget(): scale / invert / отсутствие клампа ─────────────────
void test_transform_target()
{
    std::puts("[transform_target]");
    AxisTransform t;
    CHECK_NEAR(t.transformTarget(25.0f), 25.0f, kEps);       // identity
    CHECK_NEAR(t.transformTarget(-25.0f), -25.0f, kEps);

    t.scale = 2.0f;
    CHECK_NEAR(t.transformTarget(25.0f), 50.0f, kEps);       // масштаб
    CHECK_NEAR(t.transformTarget(-25.0f), -50.0f, kEps);

    t.scale = 1.0f; t.invert = true;
    CHECK_NEAR(t.transformTarget(25.0f), -25.0f, kEps);      // инверсия
    CHECK_NEAR(t.transformTarget(-25.0f), 25.0f, kEps);

    t.scale = 2.0f; t.invert = true;
    CHECK_NEAR(t.transformTarget(25.0f), -50.0f, kEps);      // scale + invert
    CHECK_NEAR(t.transformTarget(0.0f), 0.0f, kEps);

    // transformTarget НЕ клампит (диагностическая функция «команда → градусы»).
    t.scale = 2.0f; t.invert = false;
    CHECK_NEAR(t.transformTarget(200.0f), 400.0f, kEps);
}

// ── 3. error() с scale / invert и знаком ────────────────────────────────────
void test_scale_invert_error()
{
    std::puts("[scale_invert_error]");
    AxisTransform t;
    t.scale = 2.0f; t.invert = false;
    PositionController pc;
    pc.setTransform(t);
    bool clamped = false;
    CHECK_NEAR(pc.error(10.0f, 3.0f, clamped), 17.0f, kEps);   // 20 - 3
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(60.0f, 0.0f, clamped), 90.0f, kEps);   // 120 → clamp 90
    CHECK_EQ(clamped, true);

    t.invert = true;
    pc.setTransform(t);
    CHECK_NEAR(pc.error(10.0f, 3.0f, clamped), -23.0f, kEps);  // -20 - 3
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(10.0f, -3.0f, clamped), -17.0f, kEps); // -20 - (-3)
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(-60.0f, 0.0f, clamped), 90.0f, kEps);  // +120 → clamp 90
    CHECK_EQ(clamped, true);

    // setTransform/transform — круговорот без потерь.
    const AxisTransform &back = pc.transform();
    CHECK_NEAR(back.scale, 2.0f, kEps);
    CHECK_EQ(back.invert, true);
}

// ── 4. minDeg/maxDeg: кламп, перестановка пределов, нефинитные пределы ──────
void test_min_max_clamp()
{
    std::puts("[min_max_clamp]");
    AxisTransform t;
    t.minDeg = -45.0f; t.maxDeg = 45.0f;
    PositionController pc;
    pc.setTransform(t);
    bool clamped = false;
    CHECK_NEAR(pc.error(50.0f, 0.0f, clamped), 45.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_NEAR(pc.error(-50.0f, 0.0f, clamped), -45.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_NEAR(pc.error(45.0f, 0.0f, clamped), 45.0f, kEps);
    CHECK_EQ(clamped, false);   // ==max НЕ clamped
    CHECK_NEAR(pc.error(-45.0f, 0.0f, clamped), -45.0f, kEps);
    CHECK_EQ(clamped, false);   // ==min НЕ clamped

    // Перепутанные пределы (minDeg > maxDeg) нормализуются swap-ом.
    t.minDeg = 45.0f; t.maxDeg = -45.0f;
    pc.setTransform(t);
    CHECK_NEAR(pc.error(0.0f, 0.0f, clamped), 0.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(50.0f, 0.0f, clamped), 45.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_NEAR(pc.error(-50.0f, 0.0f, clamped), -45.0f, kEps);
    CHECK_EQ(clamped, true);

    // Нефинитные пределы → безопасный fallback ±90.
    t.minDeg = kNaN; t.maxDeg = kNaN;
    pc.setTransform(t);
    CHECK_NEAR(pc.error(100.0f, 0.0f, clamped), 90.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_NEAR(pc.error(-100.0f, 0.0f, clamped), -90.0f, kEps);
    CHECK_EQ(clamped, true);
}

// ── 5. Нефинитный ввод: уставка и факт. угол не травят контур ──────────────
void test_nonfinite_input()
{
    std::puts("[nonfinite_input]");
    PositionController pc;   // identity
    bool clamped = false;
    const float ePos = pc.error(kInf, 0.0f, clamped);
    CHECK_NEAR(ePos, 90.0f, kEps);        // +inf → ближайший предел (hi)
    CHECK_EQ(clamped, true);
    const float eNeg = pc.error(-kInf, 0.0f, clamped);
    CHECK_NEAR(eNeg, -90.0f, kEps);       // -inf → ближайший предел (lo)
    CHECK_EQ(clamped, true);
    const float eNaN = pc.error(kNaN, 0.0f, clamped);
    CHECK_TRUE(std::isfinite(eNaN));      // NaN → конечная ошибка, без выброса
    CHECK_EQ(clamped, true);

    // Нефинитный фактический угол → 0, уставка не ограничивалась.
    CHECK_NEAR(pc.error(10.0f, kInf, clamped), 10.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(10.0f, kNaN, clamped), 10.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(-10.0f, -kInf, clamped), -10.0f, kEps);
    CHECK_EQ(clamped, false);
}

// ── 6. setZones(): фильтрация, лимит kMaxForbidden, forbiddenCount ──────────
void test_set_zones()
{
    std::puts("[set_zones]");
    AxisTransform t;
    t.setZones(nullptr, 0);
    CHECK_EQ(t.forbiddenCount, 0);

    AxisTransform::Range z3[] = {{10.0f, 20.0f}, {25.0f, 30.0f}, {35.0f, 40.0f}};
    t.setZones(z3, 3);
    CHECK_EQ(t.forbiddenCount, 3);
    CHECK_NEAR(t.forbidden[0].lo, 10.0f, kEps);
    CHECK_NEAR(t.forbidden[0].hi, 20.0f, kEps);
    CHECK_NEAR(t.forbidden[2].lo, 35.0f, kEps);
    CHECK_NEAR(t.forbidden[2].hi, 40.0f, kEps);

    // Больше kMaxForbidden зон → только первые 4 (defensive, без переполнения).
    AxisTransform::Range many[] = {{1,2},{3,4},{5,6},{7,8},{9,10},{11,12}};
    t.setZones(many, 6);
    CHECK_EQ(t.forbiddenCount, int(AxisTransform::kMaxForbidden));

    // Вырожденные (lo==hi) и обратные (lo>hi) зоны отбрасываются.
    AxisTransform::Range degenerate[] = {{10,20},{20,20},{25,15},{30,40}};
    t.setZones(degenerate, 4);
    CHECK_EQ(t.forbiddenCount, 2);
    CHECK_NEAR(t.forbidden[0].lo, 10.0f, kEps);
    CHECK_NEAR(t.forbidden[1].lo, 30.0f, kEps);

    // Нефинитные границы зон отбрасываются ещё на этапе setZones().
    AxisTransform::Range nonfinite[] = {{10,20},{kNaN,30},{30,40},{kInf,kInf}};
    t.setZones(nonfinite, 4);
    CHECK_EQ(t.forbiddenCount, 2);
    CHECK_NEAR(t.forbidden[0].lo, 10.0f, kEps);
    CHECK_NEAR(t.forbidden[1].lo, 30.0f, kEps);
}

// ── 7. Запрещённые зоны: ближайшая граница, пересечения, нефинитный ввод ────
void test_forbidden_zones_nearest()
{
    std::puts("[forbidden_zones_nearest]");
    AxisTransform t;
    AxisTransform::Range one[] = {{10.0f, 20.0f}};
    t.setZones(one, 1);
    PositionController pc;
    pc.setTransform(t);
    bool clamped = false;

    // Внутри зоны → ближайшая допустимая граница.
    CHECK_NEAR(pc.error(12.0f, 0.0f, clamped), 10.0f, kEps);   // ближе 10 (d=2)
    CHECK_EQ(clamped, true);
    CHECK_NEAR(pc.error(18.0f, 0.0f, clamped), 20.0f, kEps);   // ближе 20 (d=2)
    CHECK_EQ(clamped, true);
    // Равноудалённая точка: любая из двух границ — обе допустимы.
    const float mid = pc.error(15.0f, 0.0f, clamped);
    CHECK_TRUE(mid == 10.0f || mid == 20.0f);
    CHECK_EQ(clamped, true);

    // Границы зоны (==lo / ==hi) входят в разрешённую область → НЕ clamped.
    CHECK_NEAR(pc.error(10.0f, 0.0f, clamped), 10.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(20.0f, 0.0f, clamped), 20.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(5.0f, 0.0f, clamped), 5.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(25.0f, 0.0f, clamped), 25.0f, kEps);
    CHECK_EQ(clamped, false);

    // Уставка вне зоны, но за глобальным пределом: кламп предела + флаг.
    CHECK_NEAR(pc.error(100.0f, 0.0f, clamped), 90.0f, kEps);
    CHECK_EQ(clamped, true);
}

void test_forbidden_zones_overlap()
{
    std::puts("[forbidden_zones_overlap]");
    AxisTransform t;
    // Пересекающиеся зоны: (10,20) и (15,25) → запрещено (10,25).
    AxisTransform::Range overlap[] = {{10.0f, 20.0f}, {15.0f, 25.0f}};
    t.setZones(overlap, 2);
    PositionController pc;
    pc.setTransform(t);
    bool clamped = false;

    // Точка в пересечении не должна «пинг-понгить» между зонами: результат —
    // ближайшая точка, НЕ лежащая ни в одной зоне (нижняя граница 10).
    const float e1 = pc.error(17.0f, 0.0f, clamped);
    CHECK_NEAR(e1, 10.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_TRUE(!(e1 > 10.0f && e1 < 20.0f));   // не внутри зоны 0
    CHECK_TRUE(!(e1 > 15.0f && e1 < 25.0f));   // не внутри зоны 1

    // Точка ближе к верхней границе → 25.
    const float e2 = pc.error(22.0f, 0.0f, clamped);
    CHECK_NEAR(e2, 25.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_TRUE(!(e2 > 10.0f && e2 < 20.0f));
    CHECK_TRUE(!(e2 > 15.0f && e2 < 25.0f));

    // Несколько зон: выбирается ближайшая граница СРЕДИ ВСЕХ, а не только
    // первой найденной ((10,20) ближе, но (40,50) содержит уставку 43).
    AxisTransform::Range two[] = {{10.0f, 20.0f}, {40.0f, 50.0f}};
    t.setZones(two, 2);
    pc.setTransform(t);
    CHECK_NEAR(pc.error(43.0f, 0.0f, clamped), 40.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_NEAR(pc.error(47.0f, 0.0f, clamped), 50.0f, kEps);
    CHECK_EQ(clamped, true);
    // Точка между зонами не ограничивается.
    CHECK_NEAR(pc.error(30.0f, 0.0f, clamped), 30.0f, kEps);
    CHECK_EQ(clamped, false);
}

void test_forbidden_zones_defensive()
{
    std::puts("[forbidden_zones_defensive]");
    AxisTransform t;
    // Неактивные записи [forbiddenCount, kMaxForbidden) НЕ должны учитываться:
    // кладём «богусную» зону в слот 1 при forbiddenCount=1.
    t.forbiddenCount = 1;
    t.forbidden[0] = {10.0f, 20.0f};
    t.forbidden[1] = {30.0f, 70.0f};
    PositionController pc;
    pc.setTransform(t);
    bool clamped = false;
    CHECK_NEAR(pc.error(35.0f, 0.0f, clamped), 35.0f, kEps);   // в слот 1, но он выключен
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(15.0f, 0.0f, clamped), 10.0f, kEps);   // слот 0 активен
    CHECK_EQ(clamped, true);

    // -inf..+inf проходит setZones (lo<hi истина), но error() обязан
    // отбросить её как последний рубеж (zoneIsValid → isfinite).
    AxisTransform t2;
    AxisTransform::Range infZone[] = {{-kInf, kInf}};
    t2.setZones(infZone, 1);
    CHECK_EQ(t2.forbiddenCount, 1);        // установлена, но невалидна
    pc.setTransform(t2);
    CHECK_NEAR(pc.error(5.0f, 0.0f, clamped), 5.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.error(-5.0f, 0.0f, clamped), -5.0f, kEps);
    CHECK_EQ(clamped, false);

    // Зона сужается до действующих пределов оси: (100,200) вне [-90,90]
    // ⇒ вырождена ⇒ игнорируется (не «съедает» весь диапазон).
    AxisTransform t3;
    AxisTransform::Range outside[] = {{100.0f, 200.0f}};
    t3.setZones(outside, 1);
    pc.setTransform(t3);
    CHECK_NEAR(pc.error(50.0f, 0.0f, clamped), 50.0f, kEps);
    CHECK_EQ(clamped, false);
}

// ── 8. РЕГРЕСС платы: старт профиля 168.705° НЕ уходит в clamped/HoldPos ─────
void test_profile_start_outside_limits()
{
    std::puts("[profile_start_outside_limits]");
    // Намеренно дефолтный (±90°) transform: именно с ним был зафиксирован
    // неуспешный SETPOS. Виртуальная уставка профиля стартует с ТЕКУЩЕГО угла
    // 168.705° (вне ±90°), а конечная цель 60.4543° — внутри.
    PositionController pc;
    bool clamped = true;   // profileError() обязан ПЕРЕЗАПИСАТЬ флаг
    CHECK_NEAR(pc.profileError(60.4543f, 168.711f, 168.711f, clamped), 0.0f, kEps);
    CHECK_EQ(clamped, false);   // НЕ clamped → профиль реально стартует, без HoldPos

    // Следующие такты: виртуальная точка движется к цели, ошибка адекватна.
    CHECK_NEAR(pc.profileError(60.4543f, 150.0f, 168.711f, clamped), -18.711f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(pc.profileError(60.4543f, 60.4543f, 168.711f, clamped), -108.2567f, 2e-3f);
    CHECK_EQ(clamped, false);

    // Арифметика старого бага: error() клампит ВИРТУАЛЬНУЮ уставку →
    // 90 − 168.711 = −78.711° ровно как в логе контура; clamped=true.
    CHECK_NEAR(pc.error(168.711f, 168.711f, clamped), -78.711f, kEps);
    CHECK_EQ(clamped, true);
    // Профильная ошибка НЕ повторяет эту ошибку (разница ровно 78.711°).
    CHECK_NEAR(pc.error(168.711f, 168.711f, clamped) -
               pc.profileError(60.4543f, 168.711f, 168.711f, clamped), -78.711f, kEps);
}

// ── 9. Ось X без остановов, Z с остановами; явный кламп КОНЕЧНОЙ цели ───────
void test_axis_limits_and_target_clamp()
{
    std::puts("[axis_limits_and_target_clamp]");
    // X/курс: дефолт SettingsManager расширен до рабочего диапазона 0x3C.
    AxisTransform x;
    x.minDeg = -180.0f; x.maxDeg = 180.0f;
    PositionController px;
    px.setTransform(x);
    bool clamped = true;
    CHECK_NEAR(px.clampTarget(168.705f, clamped), 168.705f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(px.clampTarget(180.0f, clamped),  180.0f, kEps);   // граница не clamp
    CHECK_EQ(clamped, false);
    CHECK_NEAR(px.clampTarget(-180.0f, clamped), -180.0f, kEps);
    CHECK_EQ(clamped, false);
    // Профиль начинается из ЛЮБОГО текущего угла (даже 400° после wrap).
    CHECK_NEAR(px.profileError(60.4543f, 400.0f, 400.0f, clamped), 0.0f, kEps);
    CHECK_EQ(clamped, false);
    CHECK_NEAR(px.profileError(60.4543f, 60.4543f, 400.0f, clamped), -339.5457f, 2e-3f);
    CHECK_EQ(clamped, false);

    // Z/тангаж: останова ±90 сохранены; цель вне диапазона клампится ЯВНО,
    // clamped=true (в проде — отдельный лог [SETPOS] target clamped...).
    AxisTransform z;    // дефолт ±90
    PositionController pz;
    pz.setTransform(z);
    CHECK_NEAR(pz.clampTarget(120.0f, clamped),  90.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_NEAR(pz.clampTarget(-120.0f, clamped), -90.0f, kEps);
    CHECK_EQ(clamped, true);
    // Профиль Z планируется до законных 90°: старт 95° (перебег) не даёт
    // ложной ошибки −5° в первом такте; флаг клампа цели сохраняется.
    CHECK_NEAR(pz.profileError(120.0f, 95.0f, 95.0f, clamped), 0.0f, kEps);
    CHECK_EQ(clamped, true);
    CHECK_NEAR(pz.profileError(120.0f, 90.0f, 95.0f, clamped), -5.0f, kEps);
    CHECK_EQ(clamped, true);

    // Нефинитная виртуальная уставка не отравляет контур: fallback на
    // законную конечную цель.
    const float eNan = px.profileError(60.0f, kNaN, 10.0f, clamped);
    CHECK_NEAR(eNan, 50.0f, kEps);
    CHECK_EQ(clamped, false);
}

} // namespace

int main()
{
    RUN(test_default_identity);
    RUN(test_transform_target);
    RUN(test_scale_invert_error);
    RUN(test_min_max_clamp);
    RUN(test_nonfinite_input);
    RUN(test_set_zones);
    RUN(test_forbidden_zones_nearest);
    RUN(test_forbidden_zones_overlap);
    RUN(test_forbidden_zones_defensive);
    RUN(test_profile_start_outside_limits);
    RUN(test_axis_limits_and_target_clamp);
    REPORT_AND_RETURN();
}
