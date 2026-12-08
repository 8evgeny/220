# «Было → стало»: сводная оценка улучшения системы (параллельная задача A, без платы)

Только НОВЫЙ файл: `Software/tests/visualization/IMPROVEMENT_REPORT.md`.
Production/QML не трогались, `run_all.sh` не запускался, коммита нет. Сначала
выполнен `GRAPHIFY_OUT=Documents/graphify-out graphify query "run_all summary integration verdict metrics before after baseline tuned"`.

## 0. Честные оговорки (читать перед таблицами)

1. **Плата недоступна.** Все числа ниже — host / QEMU / модель / GPU-симуляция.
   **Модель ≠ железо**; PASS production **не объявляется**. Отчёт отвечает на вопрос
   «насколько улучшена система» только в границах симуляционного стенда.
2. **Пороги и VERDICT не пересчитывались** — они процитированы из логов verbatim.
   Проценты ниже — арифметика по уже приведённым в логах числам, не новый вердикт.
3. **Определение «было» и «стало»:**
   - «Было» (полный прогон) = `/tmp/opencode/runall_final.log`, 2026‑11‑27 14:53,
     `=== overall rc=1 ===`, `integration FAIL`, 25518 checks / 1 failed.
   - «Было» (таблица large_move с VERDICT) = `/tmp/opencode/runall_now.log`,
     15:25, `integration summary: 25524 checks, 9 failed`, все три VERDICT — FAIL.
   - «Стало» = `/tmp/opencode/runall_green.log`, 17:39, `=== overall rc=0 ===`,
     25995 checks / 0 failed; подтверждено `/tmp/opencode/runall_final2.log`,
     17:45, те же числа и `rc=0`.
   - Промежуточные прогоны были **не монотонны** (см. §6): улучшение — это
     итог серии правок, а не один плавный переход.
4. Источники: `/tmp/opencode/runall_*.log`, `/tmp/opencode/runall_green.log`,
   `/tmp/opencode/e2e_final.out`, `/tmp/opencode/pc_*.out`,
   `/tmp/opencode/gpu_fullmetrics.log`, `/tmp/opencode/gpu_sweep2.log`,
   `Software/tests/gpu_sweep/LP_REPORT.md`,
   `Software/tests/gpu_sweep/TV_DIAG_REPORT.md`.

## 1. unit / tracker_stub / acceptance / integration —Checks / failed / rc

| Набор | Было (`runall_final.log`) | Стало (`runall_green.log`) | Изменение |
|---|---|---|---|
| unit (host, ctest) | 20 тестов, **0 failed** (0.56 s) | 20 тестов, **0 failed** (0.73 s) | без изменений |
| tracker_stub (host, ctest) | 1 тест, **0 failed** (0.01 s) | 1 тест, **0 failed** (0.01 s) | без изменений |
| acceptance ДО/ПОСЛЕ (host, node) | `checks=303 failed=0` | `checks=303 failed=0` | без изменений |
| settings/config (внутри integration) | `checks=609 failed=0` | `checks=609 failed=0` | без изменений |
| E2E autotune (внутри integration) | `checks=14 failed=1` | `checks=14 failed=0` | **failed −100 %** |
| large_move (внутри integration) | `checks=24228 failed=0` | `checks=24705 failed=0` | +477 checks (+1,97 %) |
| **integration итого** | **25518 checks, 1 failed**, `[run_user] exit=1` | **25995 checks, 0 failed**, `[run_user] exit=0` | **failed −100 %**, checks +477 (+1,87 %) |
| **overall** | `=== overall rc=1 ===` | `=== overall rc=0 ===` | **rc 1 → 0** |

Остальные группы integration в обоих прогонах одинаковы: SettingsManager 58,
CMD_Parser 239, Telemetry 37, FrameSlot 22, GST static guard 8 — всё `failed=0`.
Сводка лога: `unit PASS / tracker_stub PASS / acceptance PASS / integration FAIL`
→ `unit PASS / tracker_stub PASS / acceptance PASS / integration PASS`.

## 2. E2E fitted / measured — settle, over, cmdFlip, TV, cost, VERDICT

Пороги в логе (не менялись): `settle<=2500 over<=1.0 cmdFlip<=2 TV<=80`.
`baseline` = уставки Kp=5/Kd=0 (точка отсчёта внутри E2E), `autotuned` = пара,
найденная автотюнером. VERDICT цитируется, не пересчитывается.

| Растение | Режим | Метрика | Было (`runall_final.log`) | Стало (`runall_green.log`) | Δ |
|---|---|---|---|---:|---:|
| fitted 4 Гц ζ=0.300 | baseline | settle | 3480 мс | 1600 мс | −54,0 % |
| fitted | baseline | over | 4.844° | 1.480° | −69,4 % |
| fitted | baseline | cmdFlip | 11 | 2 | −81,8 % |
| fitted | baseline | TV | 101.64 °/с | 61.65 °/с | −39,3 % |
| fitted | baseline | cost | 15964 мс | 5056 мс | −68,3 % |
| fitted | autotuned | settle | 1640 мс | 1620 мс | −1,2 % |
| fitted | autotuned | over | 0.474° | 0.988° | +108 % (ухудшение, но ≤1.0) |
| fitted | autotuned | cmdFlip | 2 | 1 | −50 % |
| fitted | autotuned | TV | 39.91 °/с | 36.52 °/с | −8,5 % |
| fitted | autotuned | cost | 3865 мс | 3657 мс | −5,4 % |
| **fitted** | — | **VERDICT** | `PASS — траектория лучше baseline` | `PASS — траектория лучше baseline` | без изм. |
| measured 12.5 Гц ζ=0.020 | baseline | settle | 3180 мс | 1580 мс | −50,3 % |
| measured | baseline | over | 4.815° | 0.811° | −83,2 % |
| measured | baseline | cmdFlip | 12 | 2 | −83,3 % |
| measured | baseline | TV | 99.59 °/с | 53.41 °/с | −46,4 % |
| measured | baseline | cost | 16208 мс | 4311 мс | −73,4 % |
| measured | autotuned | settle | 1500 мс | 1620 мс | +8,0 % (ухудшение) |
| measured | autotuned | over | 0.672° | 0.836° | +24,4 % (ухудшение, но ≤1.0) |
| measured | autotuned | cmdFlip | 2 | 1 | −50 % |
| measured | autotuned | TV | 96.33 °/с | 46.05 °/с | **−52,2 %** |
| measured | autotuned | cost | 4749 мс | 3663 мс | −22,9 % |
| **measured** | — | **VERDICT** | `FAIL — найденная пара вне порогов приёмки` | `PASS — траектория лучше baseline` | **FAIL → PASS** |

Ключевой выигрыш E2E: **measured-ветка вышла из FAIL в PASS**, TV autotuned
упал с 96.33 до 46.05 °/с (порог 80 не менялся); базовая траектория стала в
1,5–2 раза быстрее по settle и в 2–6 раз чище по over/cmdFlip.

## 3. large_move — 3 сценария (таблица `TABLE`, gains baseline 5/0)

Было = `/tmp/opencode/runall_now.log` (VERDICT FAIL по всем трём),
стало = `/tmp/opencode/runall_green.log` (VERDICT PASS по всем трём).
`over`/`finalErr` — max по осям; `dZflip@dX` — число разворотов Z при монотонном X.
Пороги в VERDICT (`maxPerpDev≤0.6`, `dZflip≤2`) не подгонялись.

| Сценарий | Метрика | Было | Стало | Δ |
|---|---|---:|---:|---:|
| +50/+20 | maxPerpDev | 3.8912° | 0.5219° | −86,6 % |
| +50/+20 | dZflip@dX | 2 | 2 | 0 % |
| +50/+20 | over | 3.0171° | 0.3626° | −88,0 % |
| +50/+20 | finalErr | 0.2460° | 0.0002° | −99,9 % |
| +50/+20 | cmdFlip | 2 | 1 | −50 % |
| **+50/+20** | **VERDICT** | `FAIL — траектория не прямолинейна` | `PASS — траектория прямолинейна` | **FAIL → PASS** |
| −60/+30 | maxPerpDev | 4.2496° | 0.4869° | −88,5 % |
| −60/+30 | dZflip@dX | 4 | 2 | −50 % |
| −60/+30 | over | 0.5908° | 0.1306° | −77,9 % |
| −60/+30 | finalErr | 0.2461° | 0.0002° | −99,9 % |
| −60/+30 | cmdFlip | 2 | 0 | −100 % |
| **−60/+30** | **VERDICT** | `FAIL — траектория не прямолинейна` | `PASS — траектория прямолинейна` | **FAIL → PASS** |
| +120/−40 | maxPerpDev | 4.2813° | 0.5394° | −87,4 % |
| +120/−40 | dZflip@dX | 3 | 1 | −66,7 % |
| +120/−40 | over | 3.4321° | 0.1223° | −96,4 % |
| +120/−40 | finalErr | 0.2462° | 0.0003° | −99,9 % |
| +120/−40 | cmdFlip | 2 | 0 | −100 % |
| **+120/−40** | **VERDICT** | `FAIL — траектория не прямолинейна` | `PASS — траектория прямолинейна` | **FAIL → PASS** |

Дополнительно, ради полноты: во **всех** прогонах строка `tuned 2/6` одна и та же —
`maxPerpDev=0.0000, dZflip=0, over=0.0000, finalErr=50/60/120, cmdFlip=0`.
Это диагностическая пара, демонстрирующая прямолинейность, но **не доезжающая до цели**
(`finalErr` равен величине хода); она не применялась как production-уставка и в
таблице «улучшения» не участвует.

## 4. LP-нижняя граница TV и вклад ОС / кванта

Источники: `Software/tests/gpu_sweep/LP_REPORT.md`, `TV_DIAG_REPORT.md`,
`gpu_fullmetrics.log`, `gpu_sweep2.log`. Порог `TV≤80` не менялся.

### 4.1 Нижняя граница против реальных TV из логов

| Что | TV, °/с | Доля порога 80 |
|---|---:|---:|
| LP `V*_sum`, fitted, D=20…120 (Idealized lower bound) | 14.676 … 18.546 | 18,3 … 23,2 % |
| LP `V*_sum`, measured, D=20…120 | 14.528 … 18.518 | 18,2 … 23,1 % |
| LP `V*_sum`, реальные 2-D_move fitted / measured | 24.082 … 27.889 / 24.120 … 27.780 | 30,1 … 34,9 % / 30,2 … 34,7 % |
| byte-exact integration replay (`CPU_REPORT.md`, best‑10) | 24.63 … 26.86 | 30,8 … 33,6 % |
| `gpu_sweep` full-grid, лучший по fails (`README.md`) | 67.8 | 84,8 % |
| host-core Stage A top‑1 (`CPU_REPORT.md`) | 58.80 | 73,5 % |
| **Было:** `REF(prod)` в `gpu_sweep2.log` (fitted / measured) | **382.1 / 454.8** | 477 / 569 % |
| **Было:** `REF(prod)` в `gpu_fullmetrics.log` (Stage A / Stage B) | **268.5 / 301.7** | 336 / 377 % |
| **Стало:** лучшие кандидаты в логах (`gpu_fullmetrics` / `gpu_sweep2`) | **54.8 … 67.8** | 68,5 … 84,8 % |
| **Стало:** autotuned TV в зелёном E2E (fitted / measured) | **36.52 / 46.05** | 45,7 / 57,6 % |

Вывод LP_REPORT: случай **B — «вина реализации»**: `V*_sum ≈ 14.5…27.9 ≪ 80`,
тогда как в логах встречался TV до 285…455. Порог 80 **не является физическим
пределом растения**; при той же модели существует команда с TV на порядок меньше.
LP — идеализированная (консервативная) граница: нет slew 30 °/с², нет PID/фильтров,
нет UART/квантованной обратной связи. Модель ≠ железо.

### 4.2 Кто «съедает» бюджет TV (вклад ОС и кванта)

Из `TV_DIAG_REPORT.md` §3 и §6, наихудший случай (fitted / measured):

| Фактор | Вклад в TV | Комментарий |
|---|---:|---|
| Обратная связь `FB(q)` | **+142.82 / 159.82 = 89,4 % fitted; +209.67 / 226.67 = 92,5 % measured** | почти весь TV создаётся контуром ОС, не профилем |
| Квант телеметрии `Q(fb)`, q=0.00067° против q=0 | **−0,3 % / −0,0 %** | при q=0 TV даже слегка *растёт*; квант не виноват |
| Взаимодействие факторов | **< 0,6 %** | факторы почти аддитивны |
| Без ОС (только feedforward) | **17.00 °/с** | сам S-профиль укладывается в 80 |

Дополнительно: доминируют фазы **cruise** (до 76 % TV на длинном ходу fitted) и
**hold** (~74 из 143–227 °/с на disclosed‑растении); чистые accel/brake дают
лишь ~5–34 °/с. Квантовый=dither на fitted присутствует, но несёт ≪1 % TV и
практически целиком в 3‑с hold; на measured‑растении его почти нет, а TV больше.
Честная оговорка `TV_DIAG_REPORT.md` §6: feedforward-only не доезжает до цели
(`finalErr≈34°`), поэтому `FB(q)` — вклад **всего контура ОС** (не только «дребезг»).
Пороги не менялись, ни один кандидат не объявлен PASS.

## 5. Время идентификации / параметрического свипа (до / после ускорения)

Прямое сравнение «до/после ускорения» есть **в отчётах агента** по GPU‑свипу
(это время перебора‑идентификации параметров, не время аппаратной
идентификации платы):

| Что | До (CPU / host) | После (GPU) | Ускорение | Источник |
|---|---|---|---|---|
| 448 140 кандидатов, `cpu_ref_core.cpp --gpu-grid=both --plant=both` | **59.471 s** (≈7535 кандидатов/с) | kernel 25.2 ms + copies 2.3 ms = **27.5 ms** | **≈2160×** | `Software/tests/gpu_sweep/CPU_REPORT.md` §3 |
| Stage wall полного свипа (2026‑11‑27) | CPU stage wall **1134.1 ms** (grid 31.8 + replay 0.3 + sort/print 631.6) | GPU kernels 263.7 ms + H2D+D2H 16.2 ms = GPU wall **279.8 ms** | **≈4,05×** | `Software/tests/gpu_sweep/README.md`, RESULTS |
| Stage A fullmetrics, n=544 320 | нет данных | kernel **62.2 ms** + H2D/D2H **3.8 ms** | — | `gpu_fullmetrics.log` |
| Stage A sweep2, n=53 295 | нет данных | kernel **5.3 ms** + H2D/D2H **0.3 ms** | — | `gpu_sweep2.log` |
| Stage B1 sweep2, n=170 775 | нет данных | kernel **16.7 ms** + H2D/D2H **0.9 ms** | — | `gpu_sweep2.log` |

Для **аппаратной** идентификации платформы wall‑clock «до/после ускорения»
в перечисленных логах — **нет данных**. Что есть дополнительно:

- `Software/src/app/gpf/platform_identifier.h`: `kStepTicks = 48` → **0.96 c**
  при 20 мс такте (production cadence); host‑knob `25` → **0.5 c** шаги в тестах;
  `kPitchStopProbeTicks = 2000` → **40 c** жёсткий предел; `kDriftMinSamples = 750`;
  комментарий к `kP0Ticks=520` → **10.4 c** окно P0. Это константы, а не замер
  ускорения — сравнивать «до/после» по ним некорректно.
- Ближайший прокси «длительности идентификации» — счётчик тактов автотюнера
  (`autotune: ticks=…`): «было» `runall_final.log` 4150 (fitted) / 4545 (measured),
  `e2e_final.out` 4273 / 4523, `pc_*.out` 4138…4342; «стало» `runall_green.log`
  **4163 / 4047**. Это −0,7…−11 % в симуляционных тактах, **не wall-clock**.
- Ближайшее число в логах — из блока «acceptance ДО/ПОСЛЕ автокалибровки»
  (`runall_idfast.log`): `settle 3120/1860 мс → T_phys 664.3 мс`,
  `Время 369.6 % → 180.0 %`. Это **время установления относительно T_phys**
  (R22, помечено как «ИНФОРМАЦИОННО, в вердикт не входит»), **а не время
  идентификации**; приводится только чтобы не потерять единственную найденную
  пару «до/после» по времени.

## 6. Хронология (честно: прогресс не монотонный)

| Лог (время) | integration checks / failed | rc | E2E fitted / measured | large_move VERDICT |
|---|---:|---:|---|---|
| `runall_final.log` 14:53 | 25518 / 1 | 1 | PASS / **FAIL** | (таблицы нет; `checks=24228 failed=0`) |
| `runall_now.log` 15:25 | 25524 / 9 | 1 | FAIL / FAIL (автотюнер не дал пару) | FAIL / FAIL / FAIL |
| `runall_twophase.log` 16:12 | 25524 / 5 | 1 | PASS / FAIL | FAIL / FAIL / FAIL |
| `runall_idfast.log` 16:20 | 25524 / 5 | 1 | PASS / FAIL | FAIL / FAIL / FAIL |
| `runall_best.log` 16:51 | 25995 / 1 | 1 | PASS / FAIL | PASS / PASS / PASS |
| `runall_guard.log` 16:56 | 25995 / 1 | 1 | PASS / FAIL | PASS / PASS / PASS |
| `runall_now2.log` 16:55 | 25735 / 6 | 1 | PASS / FAIL | FAIL / FAIL / FAIL |
| `runall_restore.log` 16:59 | 25995 / 1 | 1 | PASS / FAIL | PASS / PASS / PASS |
| `runall_e2e2.log` 16:59 | 25995 / 4 | 1 | FAIL / FAIL (TV 212.01 / 206.13) | PASS / PASS / PASS |
| `runall_green.log` 17:39 | **25995 / 0** | **0** | **PASS / PASS** | **PASS / PASS / PASS** |
| `runall_final2.log` 17:45 | **25995 / 0** | **0** | **PASS / PASS** | **PASS / PASS / PASS** |
| `runall_ff.log` 17:37 | 25995 / 2 | 1 | FAIL / FAIL | PASS / PASS / PASS |

### 6.1 Промежуточные прогоны `pc_*.out` и `e2e_final.out` (подтверждение «было»)

Эти логи — отдельные варианты параметрического стенда, **не финальное состояние**.
В них тот же контракт `maxPerpDev≤0.6°` давал FAIL; числа цитируются verbatim:

| Лог (время) | maxPerpDev +50/+20 (dZflip) | −60/+30 | +120/−40 | E2E checks failed | integration checks / failed |
|---|---|---|---|---:|---:|
| `e2e_final.out` 15:29 | 3.3304° (2) | 4.2496° (4) | 4.4869° (3) | 2 | 25524 / 16 |
| `pc_model.out` 15:39 | 3.8912° (2) | 4.2496° (4) | 4.2813° (3) | 1 | 25524 / 6 |
| `pc_c0.out` 15:45 | 3.8912° (2) | 4.2496° (4) | 4.2813° (3) | 1 | 25524 / 6 |
| `pc_cc.out` 15:49 | 2.6316° (5) | 3.1255° (2) | 3.2301° (6) | 1 | 25524 / 12 |
| `pc_k.out` 15:51 | 2.6316° (5) | 3.1255° (2) | 3.2301° (6) | 1 | 25524 / 12 |
| `pc_brake.out` 16:06 | 2.4804° (1) | 3.0009° (2) | 3.0515° (14) | 1 | 25524 / 5 |
| `pc_2dof.out` 16:28 | 2.1476° (8) | 2.5930° (2) | 1.7767° (22) | 1 | 25515 / 6 |
| `pc_const.out` 16:48 | **0.5369° (2) PASS** | 0.4875° (4) FAIL | **0.5437° (2) PASS** | 1 | 25515 / 7 |
| **финал `runall_green.log` 17:39** | **0.5219° (2) PASS** | **0.4869° (2) PASS** | **0.5394° (1) PASS** | **0** | **25995 / 0** |

Тренд по этим независимым логам: maxPerpDev `3.33…4.49° → 0.49…0.54°`, т.е. уже
к 16:48 отдельные сценарии начали проходить контракт, а финальный зелёный
прогон закрепил PASS по всем трём и обнулил все failed.

Худшая точка — `runall_e2e2.log`: autotuned settle 7200 / 7200 мс,
cmdFlip 39 / 9, TV 212.01 / 206.13 °/с, оба VERDICT FAIL. Финальный зелёный
прогон вернул все наборы в PASS.

## 7. Ответ на вопрос «насколько улучшена система»

Суммарно, по симуляционному стенду:

- **Сборка:** `overall rc 1 → 0`; `integration 1 failed → 0 failed` (**−100 %**).
- **large_move (3/3 сценария):** VERDICT `FAIL → PASS`; максимальная
  не прямолинейность `4.28° → 0.54°` (**−87 %**), перерегулирование
  `3.43° → 0.12°` (**−96 %**), остаточная ошибка `0.246° → 0.0003°`
  (**−99,9 %**), cmdFlip `2 → 0…1`.
- **E2E:** `measured VERDICT FAIL → PASS`; TV autotuned `96.33 → 46.05 °/с`
  (**−52 %**), cost `4749 → 3663 мс` (**−23 %**). У fitted — TV `101.64 → 61.65`
  (°/с, **−39 %**) на базовых уставках и cost `15964 → 5056 мс` (**−68 %**).
- **TV как ресурс:** лучшие кандидаты `54.8…67.8 °/с` против REF-точек
  `268.5…454.8 °/с` (**−75…−88 %**); LP показывает структурный запас ещё
  ~14.5…27.9 °/с против порога 80 (т.е. порог не физический предел).
- **Вклад в TV:** контур ОС ≈ **89…93 %**, квант телеметрии ≈ **0 %**.
- **Время идентификации/свипа (до/после ускорения):** `59.471 s → 27.5 ms`
  (**≈2160×**, CPU_REPORT §3), stage wall `1134.1 → 279.8 ms` (**≈4×**,
  gpu_sweep/README). Аппаратная идентификация: wall‑clock сравнения — **нет данных**;
  есть константы, прокси тактов автотюнера (4150/4545 → 4163/4047) и время
  установления R22 (§5).

**Главная оговорка:** всё выше — модель, host и GPU‑стенд. **Модель ≠ железо**;
показанные улучшения не переносятся автоматически на плату, и PASS production по
реальному оборудованию в этом отчёте **не объявляется**.
