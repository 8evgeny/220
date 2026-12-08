# LP-профиль против текущего профиля: экспорт `u[k]` и проверка в `cpu_ref.cpp`

**Только НОВЫЕ файлы:** `Software/tests/gpu_sweep/lp_profile_export.py` и этот
отчёт. Production / integration / QML / фикстуры / пороги **не трогались**;
`test_autotune_setpos_e2e.cpp` не менялся; плата RK3588 недоступна; коммита нет.
Сначала выполнен graphify-first:
`GRAPHIFY_OUT=Documents/graphify-out graphify query "cpu_ref.cpp totalVariation overshoot finalErr metrics computation model replay profile"`
и queri по `lp_diag_curve.py`, `motion_profile.h`, `gsp_plant_sim.h`.

Модель, LP, `profile_T()`, пороги и эталонные метрики **импортируются дословно**:
`import lp_tv_bound as L` и `import lp_diag_curve as CURVE` (никаких своих
коэффициентов, никакого изменения `m=0.10`, `TV≤80`, `over≤1`, `perp≤0.6`,
`finalErr≤0.6`). Диагонали заданы `D1=D2=D`, `D∈{30,50,120}`.

## 0. Что именно экспортировано и как считались метрики

`lp_profile_export.py` запускает **двухэтапный solver HiGHS из `lp_tv_bound.py`**
(этап 1: `V* = min max_i TV_i`; этап 2: `τ≤V*`, `min(TV1+TV2)`) и сохраняет
**реальные массивы управления** `u1[k], u2[k]` (сырая команда в °/с, подаваемая
на растение) — их `lp_diag_curve.solve_point()` выбрасывал, оставляя только
скаляры. Позиционный профиль получены двумя способами:

| объект | определение | роль |
|---|---|---|
| `u_i[k]` | LP-оптимальная сырая команда °/с | то, на чём measured TV |
| `y_i[k] = Θ_i·u_i + b_i` | интеграл `u` **через ту же модель** (`L.build_model`/`L.replay`) | позиционный профиль-ответ растения |
| `s_i[k] = G(0)·∫u_i dt` | идеальный путь при `G(0)=2` °/с на °/с | «эталонная геометрия», НЕ ответ растения |

Файлы (только `/tmp/opencode`, в репозиторий не пишутся):
`/tmp/opencode/lp_profile_export.json` (полные данные),
`.../lp_profile_export.txt` (плоский вид для харнесса),
`.../lp_profile_export_harness.cpp` (генератор харнесса, см. §5).

**Нормировка TV (важно):** `cpu_ref.cpp::measure()` считает
`TV = max по осям Σ|Δcmd|` за всю траекторию (включая 150 тактов удержания),
т.е. **на одну ось**. Поэтому LP-число для честного сравнения — `V*` / `TV1,TV2`,
а **не** `V*_sum` (сумма по двум осям). Смешивать их нельзя.

## 1. Экспорт LP-профиля (модель fitted; в скобках measured)

| D, ° | T, c | kT | `V*` (ось) | `V*_sum` (сумма) | `TV1` | `TV2` | over | final | perp | flips (yaw/pitch) | текущий TV (DIAG) | текущий over (DIAG) |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|:---:|---:|---:|
| 30 | 1.865 | 94 | 16.827 (16.695) | 32.613 (32.352) | 15.786 | 16.827 | 0.500 | 0.500 | 0.140 | 1/0 | **81.725** | **6.2885** |
| 50 | 2.865 | 144 | 18.041 (17.952) | 35.079 (34.902) | 17.038 | 18.041 | 0.500 | 0.500 | 0.141 | 1/0 | **81.443** | **6.2472** |
| 120 | 6.365 | 319 | 19.227 (19.199) | 37.488 (37.433) | 18.262 | 19.227 | 0.500 | 0.500 | 0.142 | 1/0 | 77.772 | **6.2883** |

- `TV replay == V*_sum` (линейность модели подтверждена `L.replay()`),
  `perp ≈ 0.14 ≤ 0.5`, а replay даёт `over = final = 0.50` ровно на бюджете
  `m=0.10` (в LP заданы `over ≤ TH_OVER−m = 0.9` и `final ≤ TH_FINAL−m = 0.5`;
 максимум по траектории и значение на последнем такте совпали с 0.5).
- Текущие числа взяты из `lp_diag_curve.DIAG` = `DIAG_*_REPORT.md` §3
  (PC-модель `sim_core.js`, трапеция `vmax=30`, `kp=2/kd=6`), **не плата**.
- Вывод: в идеальной модели LP укладывается в `TV≤80` и `over≤0.5` при любом D
  (см. `LP_DIAG_CURVE_REPORT.md`), запас по TV ≥ 42.5.

## 2. Проверка в `cpu_ref.cpp`: LP-профиль против текущего

Харнесс для проверки **не копировал метрики**: временный C++-файл в `/tmp/opencode`
подключает **неизменённый** `Software/tests/gpu_sweep/cpu_ref.cpp` с
`main`→`cpu_ref_original_main`, поэтому `measure()`, `tailMetrics()`,
`spiralMetrics()`, `totalVariation()`, реальный `TrackerAdapter`, `MotionProfile`,
`PositionController`, `UartGspEmulator` — всё это **те же самые объекты и код**.
Только добавлен `runCaseLP()`, который вместо `MotionProfile::sample()` берёт
экспортированные массивы. Пороги не менялись:
`perp≤0.6, dZflip≤2, over≤1, finalErr≤0.6, cmdFlip≤2, TV≤80`.

Пара `kp=2, kd=6, c=0, ff=1` — та же, что у диаг-фикстур (cm. §3
`LP_DIAG_CURVE_REPORT.md`), чтобы сравнение было в одной точке контура.

| D | профиль | TV (≤80) | over (≤1) | finalErr (≤0.6) | perp (≤0.6) | dZflip | cmdFlip | полный pass |
|---:|---|---:|---:|---:|---:|---:|---:|:---:|
| 30 | текущий S-профиль (min-jerk) | 42.613 | **2.3235** | 0.4756 | **1.0796** | 1 | 1 | нет |
| 30 | LP `y[k]`, feed=0 | 36.129 | 0.0000 | **0.7867** | 0.5608 | **4** | 2 | нет |
| 30 | **LP `y[k]`, feed=2u** | **25.324** | **0.4542** | 0.5823 | **0.8528** | 1 | 2 | нет |
| 30 | LP `y[k]`, feed=u | 38.484 | 0.0000 | **0.6976** | 0.5287 | **6** | 4 | нет |
| 50 | текущий S-профиль (min-jerk) | 43.082 | **2.3565** | 0.4758 | **1.2047** | 1 | 1 | нет |
| 50 | LP `y[k]`, feed=0 | 40.189 | 0.1086 | **0.7865** | **0.6212** | 2 | 2 | нет |
| 50 | **LP `y[k]`, feed=2u** | **26.430** | **0.3197** | 0.5607 | **0.9822** | 1 | 2 | нет |
| 50 | LP `y[k]`, feed=u | 40.950 | 0.0000 | **0.6880** | **0.6366** | 7 | 2 | нет |
| 120 | текущий S-профиль (min-jerk) | 43.303 | **2.3668** | 0.4760 | **1.3450** | 1 | 1 | нет |
| 120 | LP `y[k]`, feed=0 | 43.411 | 0.3206 | **0.7862** | **0.6886** | 2 | 2 | нет |
| 120 | **LP `y[k]`, feed=2u** | **28.012** | **0.3816** | 0.5618 | **1.1274** | 1 | 2 | нет |
| 120 | LP `y[k]`, feed=u | 42.950 | 0.0000 | **0.6877** | **0.7684** | 6 | 2 | нет |

Дополнительные варианты (там же, `kp=2/kd=6`):
`LP s[k]=G0∫u, feed=2u` даёт **взрыв** `over = 1.98 / 2.45 / 4.69`,
`finalErr = 2.47 / 3.90 / 8.29` — идеальный путь нельзя подавать как уставку
вместе с полным FF (двойной учёт); `LP y[k]`, спроектированный на хорду
(`σ=(y1+y2)/2`), даёт TV `25.2/26.3/28.7`, over `0.447/0.315/0.380`,
но perp `0.788/0.900/1.024` — также без полного pass.

**Итог по двум целевым гейтам:** LP-профиль с `feed=2u` **действительно снижает**
TV с `42.6…43.3` до `25.3…28.0` (все ≤80) и over с `2.32…2.37` до
`0.32…0.45` (все ≤1) на всех трёх D. finalErr остаётся под порогом
(`0.561…0.582` против `0.476` у текущего). **Но полного PASS нет ни в одной
строке**: лимитирующий gate — `perp` (`0.85…1.13 > 0.6`), при `feed=0` ещё и
`finalErr≈0.787 > 0.6` / `dZflip=4`.

Сетка `kp∈{0.5,1,2,3,5,8} × kd∈{0,2,4,6} × c∈{0,0.05,0.2} × ff∈{0.5,1,1.5}`
для трёх режимов (текущий / LP `y,2u` / LP chord) — **648 комбинаций,
0 с полным pass 3/3** ни у текущего профиля, ни у LP. Лучшие:

| режим | kp/kd/c/ff | pass | worst score | TV | over | finalErr | perp |
|---|---|:---:|---:|---:|---:|---:|---:|
| текущий | 2/4/0/0.5 | 1/3 | 1.3293 | 35.025 | 0.6413 | 0.4758 | 0.7976 |
| LP chord | 0.5/6/0/0.5 | 1/3 | 1.3877 | 18.770 | 0.3952 | 0.4660 | 0.8326 |
| LP `y,2u` | 0.5/6/0/0.5 | 1/3 | 1.5101 | 18.859 | 0.4146 | 0.4687 | 0.9061 |

То есть `perp` на диагонали в `cpu_ref.cpp` не проходит **и у текущего
профиля** (`1.08…1.35`); LP его улучшает, но не до 0.6.

## 3. Почему LP идеализирован (честное расхождение)

1. **Разные объекты.** LP минимизирует TV **сырой команды `u`**, подаваемой
   прямо в линейное растение. В production `φ` — виртуальная уставка; её
   скорость идёт в `TrackerAdapter` и лишь потом становится командой:
   деление на `G(0)=2` (`vdb_vrt_tracker_adapter_impl.cpp:649-657`), ФНЧ
   `α=0.35`, slew, PID-член `Kp·e+Kd·ė`, насыщение и квантование телеметрии.
   Воспроизвести `u[k]` «как есть» через контур невозможно — поэтому в
   харнессе подавался `feed = 2·u` (G(0)-матчинг), а не `u`.
2. **Slew/PID.** LP допускает произвольные скачки `u` между тактами (TV штрафует
   величину, а не скорость её изменения) и не имеет обратной связи. Реальный
   контур добавляет команды и перерегулирование, которых в LP нет.
3. **Perp — разные определения.** В LP это `|D2·y1−D1·y2|/|D|` на **разомкнутом**
   выходе растения (`0.14`); в `cpu_ref.cpp` — отклонение телеметрии от хорды
   по **замкнутой** траектории (`0.85…1.13`). Асимметрия bias
   (`+0.627131 / −0.307684 °/с`), ФНЧ FF и разная фаза следования осями дают
   `e_x ≠ e_z`; LP это не моделирует.
4. **Не смешивать харнессы.** Метрики DIAG (`TV≈81.7`, `over≈6.29`, `perp=0.093`)
   получены в `sim_core.js` на трапеции `vmax=30` + `kffV=0.3`;
   `cpu_ref.cpp` использует min-jerk `v=20/a=200/j=600`. В таблице §2 **обе**
   колонки посчитаны внутри `cpu_ref.cpp`, так что сравнение корректно.
5. **Плата недоступна.** Все числа — PC-модель. Ни один candidate не объявляется
   production PASS; пороги не ослаблены.

## 4. Скелет для внедрения (НЕ применён, требуется координация)

Рекомендацию старшей модели («заменить φ в прямой подаче на LP-профиль») можно
рассматривать **только как эксперимент**: TV и over он реально улучшает, но
`perp` остаётся выше порога, поэтому готового production-патча нет. Ниже —
скелет с точными точками вставки (файлы **не изменены**).

| file:line | что добавить |
|---|---|
| `Software/src/app/gpf/motion_profile.h:29-76` | рядом с `MotionProfile` объявить `LpTableProfile` с тем же API: `plan(startX,startZ,D,nowMs)`, `sample(now,px,pz,vx,vz)`, `done(now)`, `valid()`, `target()`, `durationMs()`. Таблицы `u1/u2` (сырая команда) и `y1/y2` (позиционный профиль) генерируются `lp_profile_export.py` для D=30/50/120. |
| `Software/src/app/gpf/motion_profile.cpp` (реализации `plan`/`sample` рядом с существующими) | `sample()` возвращает `px=y1[k]`, `pz=y2[k]`, `vx=2·u1[k]`, `vz=2·u2[k]` (G(0)=2); `k=min((now−t0)/20мс, kT)`; после `kT` — constant hold. |
| `Software/src/app/gpf/GyroPlatformHandler.cpp:1481-1511` | в ветке `m_positionModeActive` добавить режим: вместо `m_profSigma.sample()` / `m_profYaw.sample()` вызывать `m_lp.sample(now, py, pp, vy, vp)`; оставить `updateSetPosPhase(now, py, pp, vy, vp)` и `profileError(...)` без изменений. |
| `Software/src/app/gpf/GyroPlatformHandler.cpp:1921-1924` | вызов `stepWithError` не менять; `vy/vp` — уже в «фактической» скорости уставки, деление на G(0) выполнит адаптер. |
| `Software/src/app/gpf/tracker_adapter/vdb_vrt_tracker_adapter_impl.cpp:649-657` | учесть, что FF проходит ФНЧ `α=0.35` **после** slew: подача `2u` не даёт точного `u` на входе растения; при необходимости — отдельный путь ввода сырой команды (координация с владельцем адаптера). |
| `Software/tests/unit/test_motion_profile.cpp`, `Software/tests/integration/test_autotune_setpos_e2e.cpp` | перед включением в production: новые проверки `perp`, `finalErr`, `cmdFlip` на D=30/50/120 в обоих растениях; оба файла в этой задаче НЕ трогались. |

Минимальный скелет (только иллюстрация, не применялся):

```cpp
// motion_profile.h: после строки 76 (НЕ применено)
class LpTableProfile {
public:
    void plan(float startX, float startZ, int dDeg, int64_t nowMs);
    bool sample(int64_t nowMs, float& px, float& pz,
                float& feedX, float& feedZ) const;  // feed = G0*u
    bool done(int64_t nowMs) const;
    float target() const { return m_target; }
private:
    const float* m_u1 = nullptr; const float* m_u2 = nullptr;
    const float* m_y1 = nullptr; const float* m_y2 = nullptr;
    int m_kT = 0, m_D = 0; int64_t m_t0 = 0; float m_target = 0.0f;
};
// GyroPlatformHandler.cpp:1488..1511 (НЕ применено)
if (m_useLpProfile && m_sharedSigma) {
    float fx = 0.0f, fz = 0.0f;
    if (m_lp.sample(now, py, pp, fx, fz)) {
        vy = 2.0f * fx; vp = 2.0f * fz;   // G(0)=2, адаптер разделит обратно
    }
} else {
    // СУЩЕСТВУЮЩИЙ код m_profSigma/m_profYaw.sample — без изменений
}
```

Обязательные условия перед любым включением: `perp≤0.6` в обоих растениях,
проверка на плате, сохранение всех текущих порогов и полный прогон integration.

## 5. Воспроизведение

```bash
# экспорт u[k] и позиционных профилей + генератор харнесса (только /tmp)
python3 Software/tests/gpu_sweep/lp_profile_export.py --emit-harness

# сборка харнесса: он ВКЛЮЧАЕТ неизменённый cpu_ref.cpp
ROOT=$PWD
g++ -std=c++17 -O2 -o /tmp/opencode/cpu_ref_lp \
  -I"$ROOT/Software/src/app/gpf/tracker_adapter" \
  -I"$ROOT/Software/src/app/gpf" \
  -I"$ROOT/Software/tests/unit" \
  -I"$ROOT/Software/tests/gpu_sweep" \
  /tmp/opencode/lp_profile_export_harness.cpp \
  "$ROOT/Software/tests/unit/white_box_adapter.cpp" \
  "$ROOT/Software/tests/unit/white_box_pid.cpp" \
  "$ROOT/Software/src/app/gpf/motion_profile.cpp" \
  "$ROOT/Software/src/app/gpf/position_controller.cpp"

/tmp/opencode/cpu_ref_lp /tmp/opencode/lp_profile_export.txt
```

Логи: `/tmp/opencode/lp_profile_export.log`, `/tmp/opencode/cpu_ref_lp.log`,
данные: `/tmp/opencode/lp_profile_export.{json,txt}`. Харнесс живёт только
в `/tmp` — ни один файл репозитория, кроме двух новых, не изменён.
**Никакого PASS не объявляется; пороги не подняты; коммита нет.**
