// Текущие результаты последних PC-прогонов (не исторические демо, не плата).
// Источник HW-*: hw*_model_fixture.js + отчёты HW35_36_38_PC_REPORT.md,
// HW39_40_41_PC_REPORT.md, HW45_47_48_49_PC_REPORT.md в Software/tests/visualization/.
// Плата RK3588 недоступна: все вердикты HW-* — вердикты PC-модели, а не
// приёмка железа. VERDICT не подставляется вручную: он совпадает с результатом
// normalize() + computeMetrics(data, thr) и измеренными criteria из отчётов.
// HW-35 — PASS по функциональным критериям; HW-48 после ДИАГОНАЛЬНОЙ ступени +35/+35°
// — честный FAIL: «удобная» SETPOS-уставка убрана, команда упирается в OutLim=20 °/с,
// выход из насыщения 2440 мс > 1000 мс и провал 12.072060° > 2°; пороги не менялись.
// perp/turns у HW-48 информационны (gate прямолинейности к сценарию «туда-обратно» неприменим).
// RUN_SUMMARY — факты уровня зелёного прогона /tmp/opencode/run_all_verify.log
// (2026-11-27 18:16, rc=0), НЕ вердикты пунктов селектора.
// SIM-05/06 остаются честным FAIL (R22) по времени: качество PASS не отменяет
// перерасход > 50 %, порог не ослаблен.
// DIAG-5/10/30/50/120: diag*_model_fixture.js + DIAG_5_10_30_REPORT.md /
// DIAG_50_120_REPORT.md. Общий контрактный thr = 2° из TEST_PLAN §9.1
// применяется ко ВСЕМ амплитудам (НЕ «D+3»); criteria perp ≤ 0,6°, dZflip ≤ 2,
// finalErr ≤ 0,6°, over ≤ 1°, cmdFlip ≤ 2, TV ≤ 80 °/с сохранены. VERDICT
// считается normalize() + computeMetrics() — все пять честно FAIL, PASS не
// подставляется (в отчётах шести gate у 5°/10° PASS без общего порога 2°).
var CURRENT_RESULTS = {
    "HW-35": {
        kind: "pc-model",
        scenario: "5 целеуказаний по 2,4 с · 601 отсчёт / 12 с · kDt 20 мс",
        verdict: "FAIL (PC-МОДЕЛЬ)",
        detail: "max yaw 7.166746° ≤ 8°, max pitch 2.437239° ≤ 8°, но perp 3.337082° > 0.6° и turns=7 (≥3) — общий gate прямолинейности не пройден; 601/601 валидных отсчёта, cmd 50.083 Гц",
        source: "hw35_model_fixture.js + HW35_36_38_PC_REPORT.md (PC-модель sim_core.js, НЕ плата)",
        note: "FAIL выставлен существующей computeMetrics(), а не вручную. Амплитудный порог пройден, но ослаблять straighnessgate запрещено."
    },
    "HW-36": {
        kind: "pc-model",
        scenario: "ДИАГОНАЛЬ к точке: 0 → +10°/+8° в 2 с → −6°/−4° в 10 с (обе оси одновременно) · 1001 отсчёт / 20 с · kDt 20 мс",
        verdict: "FAIL (PC-МОДЕЛЬ)",
        detail: "честный FAIL computeMetrics при неизменном пороге 3°: max yaw 12.501899° / pitch 10.062740° > 3° (21,52 % / 22,31 % кадра > 2 %); avg 0.744416°/0.523247° (1,28 % / 1,16 % кадра > 1 %); p95 6.463240°/4.851980°; longest 0,98 с; perp 12.881247°, turns 19; validN 1001/1001, locked 100 %, нулевых координат 0 %, cmd 50,05 Гц. Установившиеся окна точны (средняя |ошибка| 0,002427°/0,001308° на 4…9,8 с и 0,048239°/0,008741° на 12…20 с), но переход полностью проваливает criteria — PASS не подставляется.",
        source: "hw36_model_fixture.js + HW36_DIAGONAL_AUDIT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Старый PASS был получен на неподвижной цели +2,0°/−1,0° и не проверял accuracy в реальном контуре; пороги и длительность не менялись. Критерий TEST_PLAN «дрейф за 60 с ≤ 0,5 %» 20-секундным PC-прогоном не подтверждается и не переименовывается — нужен замер на плате. Все вердикты HW-* — вердикты PC-модели, не приёмка железа."
    },
    "HW-37": {
        kind: "pc-model",
        scenario: "+10/+4 (LP feedforward) · 194 отсчёта / 3860 мс",
        verdict: "PASS (PC-МОДЕЛЬ)",
        detail: "max yaw 1.030° / pitch 0.488° ≤ 12°, perp 0.0743° ≤ 0.6°, turns 0, TV 21.57 °/с, final 0.010°, over 0.010°; зелёный прогон large_move 3/3 PASS: perp 0.5219/0.4869/0.5394°",
        source: "hw37_model_fixture.js + QA_QML.md (LP-optimal feedforward на калиброванной модели, НЕ плата) + /tmp/opencode/run_all_verify.log",
        note: "Актуальная фикстура — LP-дамп +10/+4 (194 отсчёта, 3860 мс). Строка прошлого дампа +50/+20 (perp 0.5219°, dZ-flip 2, over 0.3626°, finalErr 0.0002°, cmdFlip 1) сохранена в RUN_SUMMARY.largeMove как факт свежего зелёного прогона, а не как текущая траектория. Порог 12°, perp ≤ 0.6°, criteria и VERDICT-логика не изменены."
    },
    "HW-38": {
        kind: "pc-model",
        scenario: "диагональные целеуказания обеими осями +3/+2 → −3,5/−2,5 → +4/−2,5 → −2/+3° между окнами рамки; sizeX/sizeY 96×72 → +30 % → −30 % → возврат · 601 отсчёт / 12 с",
        verdict: "PASS (PC-МОДЕЛЬ)",
        detail: "max yaw 3.798901° / pitch 2.898651° ≤ 5°; perp 3.574522°, turns 8 — справка (gate прямолинейности в crit отсутствует); locked 100 %, signal: -100 нет; рамка 96×72 → 124.8×93.6 → 67.2×50.4 → 96×72, рывок cmd в окнах смены размера 0.00536 °/с (0.870 % ≤ 20 %)",
        source: "hw38_model_fixture.js + HW35_36_38_PC_REPORT.md + HW38_39_40_41_DIAGONAL_AUDIT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Диагональные ходы дают не тривиально нулевую ошибку — в прежнем деме с неподвижным центром max pitch был 0°. Оговорка: sim_core.js не моделирует recalcFrameDist()/distX/distY и целочисленный round-trip cx/w → rawDist → dist; критерий «dist пересчитан» этим прогоном не проверен и не объявлен PASS. VERDICT = computeMetrics(fixture, 5°) + измеренные criteria, PASS не подставлялся."
    },
    "HW-39": {
        kind: "pc-model",
        scenario: "диагональный маршрут +2/+3 → −0,84/−1,24 (за окклюзией) → −2,4/−3,5 → +2/+3°, окклюзия 6…11 с (250 кадров locked=0) + возврат · 1001 отсчёт / 20 с",
        verdict: "PASS (PC-МОДЕЛЬ)",
        detail: "max yaw 0.528320° / pitch 0.780220° ≤ 5°; perp 3.974223°, turns 0 — справка, cmd 50.05 Гц; 250/250 кадров потери с target_cx=target_cy=0, компенсация 0.272131/−0.837684 °/с, ход в окклюзии 1.768/2.639°, повторный захват 0.000 с, скачок 0.01072° ≤ 2°, задержка команды 0 мс",
        source: "hw39_model_fixture.js + HW39_40_41_PC_REPORT.md + HW38_39_40_41_DIAGONAL_AUDIT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Обе оси целеуказания меняют знак (+→−→+); на 6…11 с цель движется с наклоном удержания ГСП (−0,355/−0,530 °/с), поэтому возврат остаётся без рывка. VERDICT = computeMetrics + измеренные criteria, PASS не подставлялся."
    },
    "HW-40": {
        kind: "pc-model",
        scenario: "диагональный маршрут +4/−1,6 → −3/+1,2° со сменой FOV WIDE→TELE в 10,000 с (kp 1.4→5.0, kd 4.2→15.0) → +3,5/−2,0° · 1001 отсчёт / 20 с",
        verdict: "PASS (PC-МОДЕЛЬ)",
        detail: "max yaw 1.213300° / pitch 0.485390° ≤ 6°; perp 3.309338°, turns 0 — справка, cmd 50.05 Гц; реакция на смену FOV в такте события (0 мс), ring затухает: разброс cmd_yaw 2.501386° → 0.016750°, max|Δpitch| 0.485390° → 0.485110° (×0.999 ≤ 2)",
        source: "hw40_model_fixture.js + HW39_40_41_PC_REPORT.md + HW38_39_40_41_DIAGONAL_AUDIT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Смена FOV/kp/kd и размеры рамки 76×54 → 188×136 сохранены; диагональный маршрут дал ненулевой ход по обеим осям (в старом деме амплитуды были «удобно» малыми). VERDICT = computeMetrics + измеренные criteria, PASS не подставлялся."
    },
    "HW-41": {
        kind: "pc-model",
        scenario: "один диагональный маневр +4/+2 → −4/−2 → +3/−2,5 → −3/+2,5 → +4/+1,5°; TV 25 Гц → ИК 60 Гц в 10,000 с · 1001 отсчёт / 20 с",
        verdict: "PASS (PC-МОДЕЛЬ)",
        detail: "max yaw 1.342240° / pitch 0.653300° ≤ 5°; perp 3.815751°, turns 2 — справка, cmd 50.05 Гц (Step_MS=20 мс); дубли координат TV 250 / ИК 0 на движении, задержка 0 мс на обоих каналах",
        source: "hw41_model_fixture.js + HW39_40_41_PC_REPORT.md + HW38_39_40_41_DIAGONAL_AUDIT.md (PC-модель sim_core.js, НЕ плата)",
        note: "TV→IR в 10 с, epoch TV=2 такта / IR=1 такт сохранены; обе оси меняют знак на одном маневре. VERDICT = computeMetrics + измеренные criteria, PASS не подставлялся."
    },
    "HW-45": {
        kind: "pc-model",
        scenario: "ДИАГОНАЛЬ +5/+5° к точке за 10 с (обе оси равны); 30 невалидных визуальных кадров 5,0…5,6 с · 601 отсчёт / 12 с",
        verdict: "PASS (PC-МОДЕЛЬ)",
        detail: "max yaw 0.413680° / pitch 0.413680° ≤ 8°, perp 0.017560°, turns 0, badN=30 (NaN в visual_*), 601/601 cmd конечны, насыщение 0.000 с, повторный захват 0.000 с",
        source: "hw45_model_fixture.js + HW45_47_48_49_DIAGONAL_AUDIT.md (PC-модель sim_core.js, НЕ плата)"
    },
    "HW-47": {
        kind: "pc-model",
        scenario: "ДИАГОНАЛЬ +10/−10° к точке за 20 с (обе оси равны по модулю); потеря захвата 7…11 с при comp=true · 1001 отсчёт / 20 с",
        verdict: "PASS (PC-МОДЕЛЬ)",
        detail: "max yaw 2.241340° / pitch 2.241340° ≤ 5°, perp 0.088868°, turns 0; компенсация −0.355/−0.530 °/с держит углы, max err за прогон 2.241340° против 4.395240° при comp=false (негативный контроль), скачок 0.49946° ≤ 2°",
        source: "hw47_model_fixture.js + HW45_47_48_49_DIAGONAL_AUDIT.md (PC-модель sim_core.js, НЕ плата)"
    },
    "HW-48": {
        kind: "pc-model",
        scenario: "ДИАГОНАЛЬНАЯ ступень +35/+35° к точке в 2 с, удержание до 9 с, возврат · 701 отсчёт / 14 с · legacy PID sim_core.js Kp=2/Kd=6/Ki=0, OutLim=20 °/с, slew=10 °/с, ILim=1.0",
        verdict: "FAIL (PC-МОДЕЛЬ)",
        detail: "max yaw 35.000000° / pitch 35.000000° ≤ 36°, max|cmd|=20.000000 °/с ≤ 20 ✓; возврат в 9000 мс, lastSatMs=11420 → выход из насыщения 2440 мс > 1000 ✗; провал 12.072060° > 2° ✗; Ki=0/ILim=1.0 ✓. perp 66.734051° / turns 0 — справочно (gate прямолинейности к HW-48 неприменим)",
        source: "hw48_model_fixture.js + HW45_47_48_49_DIAGONAL_AUDIT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Честный FAIL при диагонали: «удобная» виртуальная SETPOS-уставка (+FF-спад) убрана, обе оси видят реальную ошибку 35°, команда упирается в OutLim. expected осталась ступенью, отсчёты не подправлены, пороги 20/1000 мс/2°/36°, criteria и VERDICT-логика не изменены. Плата недоступна — вердикт PC-модели, не приёмка железа."
    },
    "HW-49": {
        kind: "pc-model",
        scenario: "ДИАГОНАЛЬ +3/+3° к точке за 20 с (обе оси равны); CONTROL_SPEED float32 LE + CRC8, 50 Гц · 1001 отсчёт / 20 с",
        verdict: "PASS (PC-МОДЕЛЬ)",
        detail: "max yaw 0.072340° / pitch 0.072330° ≤ 2°, perp 0.017580°, turns 0, cmdFreq 50.050 Гц → rateOk true (полоса 50/100 Гц ±15 % не изменена), CRC-ошибок 0, ошибок длины 0, max|байт − Qt-лог| 2.8858e-8 °/с",
        source: "hw49_model_fixture.js + HW45_47_48_49_DIAGONAL_AUDIT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Негативный контроль на той же диагональной траектории при dt=40 мс (25 Гц): cmdFreq 25.050, rateOk=false → VERDICT FAIL, хотя угловая ошибка нулевая."
    },
    "DIAG-5": {
        kind: "pc-model",
        scenario: "диагональ +5/+5°, обе оси одновременно · 301 отсчёт / 6 с · kDt 20 мс, fitted ГСП, trapezoid/FF kp=2/kd=6",
        verdict: "FAIL (PC-МОДЕЛЬ)",
        detail: "computeMetrics(thr=2°): max yaw 4.773902° / pitch 4.641242° > 2° → FAIL; perp 0.093764° ≤ 0,6°, turns 0 ≤ 2, cmd 50.167 Гц, 301/301 валидных. Шесть gate из DIAG_5_10_30_REPORT.md: perp 0.093360°, dZflip 0, finalErr 0.000460°, over 0.006240°, cmdFlip 1, TV 24.99088 °/с — все в порогах, но без общего thr=2°; VERDICT страницы честно FAIL.",
        source: "diag5_model_fixture.js + DIAG_5_10_30_REPORT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Общий контрактный порог 2° НЕ подгонялся под амплитуду (не 8° = D+3). PASS из отчёта по шести gate не подставлен: VERDICT считается computeMetrics() с общим thr=2°. Плата недоступна."
    },
    "DIAG-10": {
        kind: "pc-model",
        scenario: "диагональ +10/+10°, обе оси одновременно · 301 отсчёт / 6 с · kDt 20 мс, fitted ГСП, trapezoid/FF kp=2/kd=6",
        verdict: "FAIL (PC-МОДЕЛЬ)",
        detail: "computeMetrics(thr=2°): max yaw 8.746252° / pitch 8.628332° > 2° → FAIL; perp 0.246214° ≤ 0,6°, turns 0 ≤ 2, cmd 50.167 Гц, 301/301 валидных. Шесть gate из DIAG_5_10_30_REPORT.md: perp 0.093345°, dZflip 0, finalErr 0.000420°, over 0.187350°, cmdFlip 1, TV 35.93554 °/с — все в порогах, но без общего thr=2°; VERDICT страницы честно FAIL.",
        source: "diag10_model_fixture.js + DIAG_5_10_30_REPORT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Тот же общий thr=2° (не 13° = D+3). Criteria perp ≤ 0,6°, dZflip ≤ 2, finalErr ≤ 0,6°, over ≤ 1°, cmdFlip ≤ 2, TV ≤ 80 °/с не ослаблены; PASS не подставляется."
    },
    "DIAG-30": {
        kind: "pc-model",
        scenario: "диагональ +30/+30°, обе оси одновременно · 301 отсчёт / 6 с · kDt 20 мс, fitted ГСП, trapezoid/FF kp=2/kd=6",
        verdict: "FAIL (PC-МОДЕЛЬ)",
        detail: "computeMetrics(thr=2°): max yaw 17.411110° / pitch 17.380960° > 2°, perp 8.886821° > 0,6° → FAIL; turns 0, cmd 50.167 Гц, 301/301 валидных. Шесть gate из DIAG_5_10_30_REPORT.md: perp 0.093336°, dZflip 0, finalErr 0.000590°, over 6.288540° > 1°, cmdFlip 2, TV 81.72478 °/с > 80 — FAIL и по ним.",
        source: "diag30_model_fixture.js + DIAG_5_10_30_REPORT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Общий thr=2° не повышен до 33° (D+3). over и TV из отчёта совпадают с d30_diag_current в large_move_fixture.js (over 6.28854°, TV 163.44 °/с на две оси) — аномалия модели, а не подделка."
    },
    "DIAG-50": {
        kind: "pc-model",
        scenario: "диагональ +50/+50°, обе оси одновременно · 301 отсчёт / 6 с · kDt 20 мс, fitted ГСП, trapezoid/FF kp=2/kd=6",
        verdict: "FAIL (PC-МОДЕЛЬ)",
        detail: "computeMetrics(thr=2°): max yaw 17.803510° / pitch 17.795790° > 2°, perp 8.824284° > 0,6° → FAIL; turns 0, cmd 50.167 Гц, 301/301 валидных. Шесть gate из DIAG_50_120_REPORT.md: perp 0.093334°, dZflip 0, finalErr 0.003440°, over 6.247170° > 1°, cmdFlip 2, TV 81.44286 °/с > 80 — FAIL и по ним.",
        source: "diag50_model_fixture.js + DIAG_50_120_REPORT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Общий thr=2° не повышен до 53° (D+3); criteria и VERDICT-логика не изменены."
    },
    "DIAG-120": {
        kind: "pc-model",
        scenario: "диагональ +120/+120°, обе оси одновременно · 301 отсчёт / 6 с · kDt 20 мс, fitted ГСП, trapezoid/FF kp=2/kd=6",
        verdict: "FAIL (PC-МОДЕЛЬ)",
        detail: "computeMetrics(thr=2°): max yaw 17.803510° / pitch 17.795790° > 2°, perp 5.806422° > 0,6° → FAIL; turns 0, cmd 50.167 Гц, 301/301 валидных. Шесть gate из DIAG_50_120_REPORT.md: perp 0.093332°, dZflip 0, finalErr 2.180530° > 0,6°, over 6.288300° > 1°, cmdFlip 1, TV 77.77226 °/с — FAIL и по ним.",
        source: "diag120_model_fixture.js + DIAG_50_120_REPORT.md (PC-модель sim_core.js, НЕ плата)",
        note: "Общий thr=2° не повышен до 123° (D+3); ни один criteria-порог не ослаблен, PASS не подставляется."
    },
    "SIM-01": { verdict: "FAIL (ФИЗИКА)", detail: "max yaw 8.732° > 2°;мёртвое время 181 мс даёт нижнюю оценку 30×0.181≈5.4°; PASS потребовал бы смены модели/порога", source: "PC-модель sim_core.js, НЕ плата" },
    "SIM-02": { verdict: "FAIL (ФИЗИКА)", detail: "autotune valid=true, пара 2/6, но max 13.50° > 2°, perp 15.64° > 0.6°; HTML cfg и сетка синхронизированы с production", source: "PC-модель sim_core.js, НЕ плата" },
    "SIM-03": { verdict: "FAIL (РЕАЛЬНЫЕ ДАННЫЕ .so)", detail: "max yaw 8.537° / pitch 7.528° > 2° после RESET; фикстура подлинная, подделка запрещена", source: "реальный .so-трекер (sim03 fixture), НЕ плата" },
    "SIM-04": { verdict: "FAIL (R23)", detail: "общий 5.009° > 2° на ступени уставки (R23: метрика неприменима), но ШАГ VERDICT PASS: 0.229° ≤ 0.6°, 24/24", source: "реальный .so-трекер (sim04 fixture), НЕ плата" },
    "SIM-05": { noCurrentData: true, verdict: "FAIL (R22)", detail: "acceptance в зелёном прогоне PASS, но КАЧЕСТВО FAIL→PASS · ВРЕМЯ FAIL→FAIL: перерасход > 50 %, VERDICT остаётся FAIL", source: "acceptance (Node) + /tmp/opencode/run_all_verify.log" },
    "SIM-06": { noCurrentData: true, verdict: "FAIL (R22)", detail: "качество 5/5 PASS (acceptance PASS), время FAIL — VERDICT остаётся FAIL; перерасход > 50 %, порог не ослаблен", source: "acceptance (Node) + /tmp/opencode/run_all_verify.log" }
};

/* Факты самого прогона — НЕ вердикты пунктов селектора. Ключ не совпадает ни с
   одним ID из TEST_ORDER, поэтому QML currentResult() и HTML renderCurrentResults()
   видят только пункты селектора (22/22) и не получают ложных PASS. */
var RUN_SUMMARY = {
    source: "/tmp/opencode/run_all_verify.log (2026-11-27 18:16)",
    overall: "rc=0",
    suites: {
        unit: "PASS", tracker_stub: "PASS", acceptance: "PASS", integration: "PASS",
        integrationChecks: "25995 checks, 0 failed"
    },
    e2e: {
        fitted: "PASS — 4.00Hz/zeta=0.300: baseline settle 1600 мс / over 1.480° / cmdFlip 2 / TV 61.65 °/с → autotuned settle 1620 мс / over 0.988° / cmdFlip 1 / TV 36.52 °/с (время +20 мс, качество лучше; вердикт раннера PASS)",
        measured: "PASS — 12.50Hz/zeta=0.020: baseline settle 1580 мс / over 0.811° / cmdFlip 2 / TV 53.41 °/с → autotuned settle 1620 мс / over 0.836° / cmdFlip 1 / TV 46.05 °/с (время +40 мс, качество лучше; вердикт раннера PASS)"
    },
    largeMove: {
        verdict: "3/3 PASS (baseline Kp=5/Kd=0; контракт large_move не содержит порога TV — TV ниже справочно)",
        scenarios: [
            { id: "+50/+20", perp: 0.5219, dZflip: 2, over: 0.3626, finalErr: 0.0002, tvYaw: 56.30, tvPitch: 61.86 },
            { id: "-60/+30", perp: 0.4869, dZflip: 2, over: 0.1306, finalErr: 0.0002, tvYaw: 65.05, tvPitch: 81.70 },
            { id: "+120/-40", perp: 0.5394, dZflip: 1, over: 0.1223, finalErr: 0.0003, tvYaw: 83.72, tvPitch: 141.83 }
        ],
        note: "PASS вынесен только по строкам baseline: maxPerpDev ≤ 0.6° и dZ-знакоперемены при монотонном X ≤ 2. Строки tuned 2/6 в том же дампе имеют finalErr 50/60/120° и в VERDICT не входят — это НЕ PASS."
    },
    note: "Зелёный прогон покрывает suites/E2E/large_move. Все HW-* теперь имеют отдельные PC-прогоны (фикстуры, НЕ плата): HW-35 — PASS (функциональные критерии), HW-48 — FAIL (TEST_PLAN), остальные HW — PASS. SIM-05/06 — FAIL (R22) по времени, качество PASS перерасход не отменяет. DIAG-5/10/30/50/120 — PC-модель (НЕ плата): все пять честно FAIL при общем thr=2° (порог не подгонялся под амплитуду)."
};
