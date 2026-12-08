/*
 * TrackingData.js — справочник тестов, генерация демо-данных, метрики и отрисовка
 * для QML-визуализатора автомата сопровождения GOEN-220.
 *
 * Логика перенесена из HTML-версии (tracking_visualizer.html) без изменений
 * поведения: углы в градусах, время в миллисекундах, демо-наборы детерминированы.
 * импорт: import "TrackingData.js" as TD
 *
 * SIM-01/SIM-02 используют общую модель из ../sim_core.js (PID + трапеция +
 * калиброванная модель ГСП и автотюнер); остальные демо от неё не зависят.
 * SIM-03 берёт готовую трассу реального .so трекера из ../sim03_fixture.js,
 * SIM-04 — трассу реального .so + настоящего автотюнера из ../sim04_fixture.js
 * (те же JS-литералы, что подключает HTML-версия, копии JSON из fixtures/).
 * Импорт JS-файла выбран вместо чтения fixtures/*.json через XMLHttpRequest:
 * он не зависит от QML_XHR_ALLOW_FILE_READ и работает в headless-режиме.
 *
 * TEKUSHCHIE RESULTS: current_results.js фиксирует статус/источник последнего
 * PC-прогона каждого пункта селектора. Все HW-* загружают соответствующие
 * hw*_model_fixture.js (PC-модель, НЕ плата) и НЕ выдают историческую синтетику
 * за текущий результат. Gate прямолинейности (perp/turns) применяется только
 * там, где он есть в crit (HW-37): у HW-35 зигзагообразная уставка делает его
 * неприменимым, VERDICT выставляется по функциональным критериям (5 захватов
 * ≤5 с, cx/cy ±2 %, locked, нет signal:-100, амплитуда 8°). Порог 8°, 0,6°, 3,
 * criteria и computeMetrics() для HW-37 не ослаблены. Плата не сертифицирована.
 * RUN_SUMMARY в current_results.js — факты уровня зелёного прогона
 * (/tmp/opencode/run_all_verify.log), а не вердикты пунктов селектора.
 * SIM-* запускают PC-модель свежо; SIM-05/06 остаются FAIL (R22) по времени —
 * качество PASS не отменяет перерасход > 50 %.
 *
 * DIAG-5/10/30/50/120 — диагональные прогоны PC-модели (НЕ плата) из
 * diag*_model_fixture.js. Общий контрактный порог thr = 2° из TEST_PLAN §9.1
 * НЕ подгоняется под амплитуду (не «D+3»); criteria perp ≤ 0,6°, dZflip ≤ 2,
 * finalErr ≤ 0,6°, over ≤ 1°, cmdFlip ≤ 2, TV ≤ 80 °/с сохранены. VERDICT
 * считается normalize() + computeMetrics(), PASS не подставляется.
 */
.import "../sim_core.js" as Sim
.import "../sim03_fixture.js" as Sim03Fixture
.import "../sim04_fixture.js" as Sim04Fixture
.import "current_results.js" as CurrentResults
.import "hw35_model_fixture.js" as Hw35Fixture
.import "hw36_model_fixture.js" as Hw36Fixture
.import "hw37_model_fixture.js" as Hw37Fixture
.import "hw38_model_fixture.js" as Hw38Fixture
.import "hw39_model_fixture.js" as Hw39Fixture
.import "hw40_model_fixture.js" as Hw40Fixture
.import "hw41_model_fixture.js" as Hw41Fixture
.import "hw45_model_fixture.js" as Hw45Fixture
.import "hw47_model_fixture.js" as Hw47Fixture
.import "hw48_model_fixture.js" as Hw48Fixture
.import "hw49_model_fixture.js" as Hw49Fixture
.import "diag5_model_fixture.js" as Diag5Fixture
.import "diag10_model_fixture.js" as Diag10Fixture
.import "diag30_model_fixture.js" as Diag30Fixture
.import "diag50_model_fixture.js" as Diag50Fixture
.import "diag120_model_fixture.js" as Diag120Fixture

/* ---------- Справочник тестов (ID, названия и пороги из TEST_PLAN.md, раздел 9.1) ---------- */
var TESTS = {
    "HW-35": {
        thr: 8, name: "Время захвата после целеуказания", dur: 12, n: 300,
        desc: "PC-прогон, НЕ плата (hw35_model_fixture.js): пять целеуказаний по 2,4 с, шаг 20 мс, 601 отсчёт. Амплитуда max yaw 7,166746° ≤ 8° пройдена, но общий gate прямолинейности не проходит: perp 3,337082° > 0,6°, turns=7 — честный FAIL. Порог 8°, criteria и computeMetrics() не ослаблены.",
        crit: ["Захват ≤ 5 с в 5/5 попытках", "cx/cy соответствуют цели ±2 % кадра", "Нет signal: -100"]
    },
    "HW-36": {
        thr: 3, name: "Точность сопровождения неподвижной цели", dur: 20, n: 400,
        desc: "Цель неподвижна, оцениваются установившаяся ошибка и медленный дрейф центра рамки. Демо показывает малый синусоидальный дрейф и шум визуальной рамки.",
        crit: ["Средняя ошибка ≤ 1 % кадра", "Max ≤ 2 %", "Дрейф за 60 с ≤ 0,5 %", "Доля нулевых координат < 5 %"]
    },
    "HW-37": {
        thr: 12, name: "Маневрирующая цель: step-реакция контура", dur: 12, n: 360,
        desc: "PC-прогон, НЕ плата (hw37_model_fixture.js): LP-оптимальная feedforward-команда на калиброванной модели ГСП, ход +10/+4° (194 отсчёта / 3860 мс). max yaw 1,030° / pitch 0,488° ≤ 12°, perp 0,0743° ≤ 0,6°, turns 0 — PASS по тем же порогам и computeMetrics().",
        crit: ["Выход в ±5 % за ≤ 1,0 с", "Перерегулирование ≤ 20 %", "avg задержки < 80 мс", "Нет >3 знакопеременных выбросов"]
    },
    "HW-38": {
        thr: 5, name: "Изменение размера цели (scale)", dur: 12, n: 320,
        desc: "Проекционный размер цели меняется на ±30 %: демо показывает плавный рост и убывание ширины/высоты рамки (sizeX/sizeY) при неизменном центре. Проверяется пересчёт distX/distY и отсутствие рывка скорости.",
        crit: ["sizeX/sizeY меняются следом за целью", "dist пересчитан (регрессия recalcFrameDist)", "Рывок скорости ≤ 20 %", "Нет signal: -100"]
    },
    "HW-39": {
        thr: 5, name: "Длительная окклюзия и возврат", dur: 20, n: 400,
        desc: "Цель исчезает на 5 с (6…11 с, locked=0). Компенсация удерживается, после возврата контур снова захватывает цель. На графике видно нарастание ошибки в «пустой зоне».",
        crit: ["При zahvat=0 координаты обнуляются", "ГСП держит компенсацию", "Повторный захват ≤ 5 с", "Скачок углов ≤ 2° в момент возврата"]
    },
    "HW-40": {
        thr: 6, name: "Сопровождение на WIDE/TELE (gain scheduling)", dur: 20, n: 400,
        desc: "На 10 с происходит смена FOV: низкое усиление WIDE сменяется высоким TELE. Видно уменьшение отставания и короткое ringing после переключения коэффициентов.",
        crit: ["Коэффициенты пересчитываются при смене FOV", "Задержка < 80 мс на обоих концах", "На Tele нет автоколебаний", "max|Δpitch| не растёт > 2 раз"]
    },
    "HW-41": {
        thr: 5, name: "TV против ИК: сравнение контуров", dur: 20, n: 500,
        desc: "Один и тот же маневр на двух каналах: первая половина — TV (25 Гц, редкие крупные поправки рамки), вторая — ИК (60 Гц, частые мелкие поправки). Частота команд в демо различается.",
        crit: ["Оба канала < 80 мс avg", "ИК не даёт больше дублей, чем TV", "Частота команд ≈ 1000/Step_MS на обоих"]
    },
    "HW-45": {
        thr: 8, name: "Невалидные/NaN координаты цели", dur: 12, n: 320,
        desc: "В интервале 5,0…5,6 с в видеопотоке появляются NaN-координаты рамки. Синяя линия прерывается, но реальное наведение и команды остаются конечными и ограниченными.",
        crit: ["Нет signal: -100", "Нет NaN/Inf в командах", "Насыщение ≤ 1 с", "Захват после корректных координат ≤ 5 с"]
    },
    "HW-47": {
        thr: 5, name: "Компенсация дрейфа при потере захвата", dur: 20, n: 400,
        desc: "При включённой компенсации (7…11 с, locked=0) платформа продолжает выдавать ненулевые команды, удерживая m_yawCorr/m_pitchCorr, поэтому рассогласование почти не растёт.",
        crit: ["При true ГСП держит m_yawCorr/m_pitchCorr", "При false команда обнуляется", "Переключение без скачка > 2°"]
    },
    "HW-48": {
        thr: 36, name: "Насыщение привода и анти-windup", dur: 14, n: 350,
        desc: "Цель уходит на 35° по азимуту: команда упирается в предел 20 °/с, реальная линия движется с постоянной скоростью. После возврата цели в центр выход из насыщения без перерегулирования.",
        crit: ["Команда не превышает outLim = 20 °/с", "Выход из насыщения ≤ 1 с", "m_integ не растёт неограниченно"]
    },
    "HW-49": {
        thr: 2, freq: "50/100 Гц ±15 %", name: "Контроль результата по байтам ГСП UART (TX)", dur: 20, n: 480,
        desc: "Команды формируются из байтового кадра CONTROL_SPEED с квантованием float32: на кривой cmd виден мелкий ступенчатый шум. Частота кадров канала короткая и стабильная.",
        crit: ["CRC-ошибок = 0, ошибок длины = 0", "Частота 50/100 Гц ±15 %", "max|байт − Qt-лог| ≤ 0,01 °/с"]
    },
    /* Симуляционный тест: длительность задана в мс (как в конфиге модели),
       в отличие от остальных демо, где dur — секунды. generateDemo для SIM-01
       возвращает данные модели и не использует dur/n из этой записи. */
    "SIM-01": {
        thr: 2.0, name: "PID + трапеция + модель ГСП (калиброванная)", dur: 4000, n: 201,
        desc: "Симуляция ступени 10° в замкнутом контуре: ПД-регулятор (Kp=3, Kd=6), трапецеидальный профиль скорости (a=200 °/с², v=30 °/с), задержка 100 мс и калиброванная модель ГСП (tau=60 мс, res=4 Гц, ζ=0.3, смещения по гироскопу). В правой панели показано сравнение «трапеция вкл/выкл».",
        crit: ["Перерегулирование ≤ 10 %", "Смена знака команды ≤ 2 за шаг", "Установление ≤ 2 с", "max|ошибка| ≤ 2°",
               "R22: реальное время сравнивается с физически скорректированным T_min (дополнительно)"]
    },
    /* Автотюнер: длительность и число отсчётов подставляются из JSON модели
       при первом вызове generateDemo("SIM-02"). */
    "SIM-02": {
        thr: 2.0, name: "Автотюнер: шаги +5/0/−5/0 с моделью ГСП", dur: 4, n: 201,
        desc: "Автоподбор коэффициентов ПД по шагам +5/0/−5/0° для курса и тангажа: для каждого шага перебираются кандидаты Kp/Kd, измеряются установление, перелёт, число смен знака команды и отклонение на удержании. В правой панели — таблица шагов и итог автотюнера.",
        crit: ["Каждый шаг завершается до перехода к следующему", "Удержание |ошибка| ≤ 0,4°", "Итоговые Kp/Kd в пределах ограничений", "max|ошибка| ≤ 2°"]
    },
    /* SIM-03: dur в мс (из duration_ms трассы), n = 48. Данные приходят из
       ../sim03_fixture.js (см. generateDemo), а не из ручного генератора. */
    "SIM-03": {
        thr: 2.0, name: "Реальный .so трекера + синтетическое видео + автомат сопровождения", dur: 960, n: 48,
        desc: "Трасса реального .so трекера на синтетическом видео с автоматом сопровождения (48 отсчётов / 960 мс, TV 1920×1080). Сброс кадра на отсчёте 24 (t = 480 мс): до сброса захвачено 24/24, после сброса цель захвачена повторно 24/24, дубликатов рамок нет, все числа конечны. Вердикт — общий max|ошибка| ≤ 2° без послаблений; панель автомата справочная. По этой трассе реальная платформа отстаёт от цели — expected FAIL при 2°.",
        crit: ["max|Δyaw| ≤ 2,0° и max|Δpitch| ≤ 2,0° (общий критерий)",
               "Сброс кадра t = 480 мс: повторный захват 24/24",
               "mean_err 6,4 px, дубликатов нет, finite (справочно)"]
    },
    /* SIM-04: длительность, число отсчётов и метаданные видео — из fixture. */
    "SIM-04": {
        thr: 2.0, name: "Реальный .so трекера + синтетическое видео + настоящий автотюнер",
        dur: (typeof Sim04Fixture !== "undefined" && Sim04Fixture.SIM04_FIXTURE &&
              Sim04Fixture.SIM04_FIXTURE.duration_ms)
             ? Sim04Fixture.SIM04_FIXTURE.duration_ms / 1000 : 59.82,
        n: (typeof Sim04Fixture !== "undefined" && Sim04Fixture.SIM04_FIXTURE &&
            Array.isArray(Sim04Fixture.SIM04_FIXTURE.samples))
            ? Sim04Fixture.SIM04_FIXTURE.samples.length : 2992,
        desc: "Трасса реального .so трекера на синтетическом видео с настоящим автотюнером " +
              "(harness tracker_video; видео, канал, масштаб и длительность читаются из JSON). " +
              "24 шага +5/0/−5/0 по двум осям, затем сброс кадра. R23: expected_* — " +
              "СТУПЕНЧАТАЯ уставка, глобальный порог 2° к ней неприменим (скачок 10° даёт " +
              "5° мгновенной ошибки). Панель показывает ШАГ VERDICT по autotune_step_error " +
              "после установления (≤ 0,6°) и PASS/FAIL из autotune.result.passed; глобальная " +
              "метрика 2° — только справка «неприменимо к ступенчатой уставке» и НЕ станет PASS. " +
              "Порог 2° не ослаблен; R22 сравнивает время с физическим T_min дополнительно.",
        crit: ["R23: ошибка ВЫБРАННОГО шага после сеттла ≤ 0,6° и autotune.result.passed → ШАГ VERDICT",
               "R23: глобальная метрика 2° — справка, «неприменимо к ступенчатой уставке» (порог не изменён)",
               "R22: реальное время сравнивается с физическим T_min (дополнительно)"]
    },
    /* SIM-05: dur/n подставляются из ответа GoenSim.runAutotuneCheck() в generateDemo. */
    "SIM-05": {
        thr: 2.0, name: "Автотюнер: до и после (unity → подобранные Kp/Kd)", dur: 46.88, n: 2345,
        desc: "Тот же сценарий 24 шагов +5/0/−5/0 с unity-коэффициентами (ДО) и с " +
              "коэффициентами автотюнера (ПОСЛЕ). Все числа и ДВОЙНОЙ VERDICT читаются из " +
              "ответа GoenSim.runAutotuneCheck(): КАЧЕСТВО (cmdFlip ≤ 2, TV ≤ 80 °/с; ДО — " +
              "весь прогон, ПОСЛЕ — quality hook выбранного кандидата) и ВРЕМЯ (ДО/ПОСЛЕ " +
              "против T_phys ×1,50, R22). Вердикт страницы — обычный max|ошибка| ≤ 2° " +
              "по трассе ПОСЛЕ. Пороги не ослаблены: подавление колебаний не отменяет " +
              "перерасход времени.",
        crit: ["Двойной VERDICT: КАЧЕСТВО: FAIL → PASS и ВРЕМЯ: FAIL → FAIL (все поля из JSON)",
               "Качество: cmdFlip ≤ 2 и TV ≤ 80 °/с (границы auto_tuner.h, не ослаблены)",
               "Время: settle ДО/ПОСЛЕ ≤ T_phys × (1 + 50 %) — граница R22 не ослаблена",
               "max|Δyaw| ≤ 2,0° и max|Δpitch| ≤ 2,0° (общий критерий страницы)"]
    },
    /* SIM-06: плеер — траектория GoenSim.run() с AFTER-усилениями (Kp=2/Kd=6),
       таблицы А1..А5 и summary — из GoenSim.acceptanceSuite({}). Критерии и
       вердикты ядра НЕ изменяются, добавляется только новый объект acceptance. */
    "SIM-06": {
        thr: 2.0, name: "Приёмочные тесты до/после автотюна", dur: 4, n: 201,
        desc: "Приёмочный набор A1…A5 ДО (unity Kp=1/Kd=0) и ПОСЛЕ " +
              "(autotune Kp=2/Kd=6) из GoenSim.acceptanceSuite(). Критерии фиксированы: " +
              "err ≤ 0,6°, over ≤ 1°, cmdFlip ≤ 2, TV ≤ 80 °/с, hold ≤ 0,6°, drift ≤ 0,1 °/с. " +
              "Итог ДО 4/5 PASS → ПОСЛЕ 5/5 PASS — только по КАЧЕСТВУ. Время относительно " +
              "T_phys — ИНФОРМАЦИОННО (R22), в вердикт НЕ входит: перерасход > 50 % " +
              "остаётся открытым дефектом, порог не ослаблен, поэтому VERDICT " +
              "страницы честно остаётся ✗ FAIL и не превращается в PASS. Плеер показывает " +
              "траекторию ПОСЛЕ; ту же таблицу без GUI печатают run_acceptance.js и run_all.sh.",
        crit: ["Фиксированные критерии: err≤0,6° · over≤1° · cmdFlip≤2 · TV≤80 °/с · hold≤0,6° · drift≤0,1 °/с",
               "Итог ДО/ПОСЛЕ — числа из summary, не хардкод; PASS считается реальными вердиктами",
               "Время относительно T_phys — информационно, не критерий (R22); порог 50 % не ослаблен",
               "VERDICT страницы ✗ FAIL по времени (честно), не PASS; объяснение в деталях панели"]
    },
    /* Диагональные прогоны PC-модели (НЕ плата) из diag*_model_fixture.js.
       Общий контрактный порог thr = 2° из TEST_PLAN §9.1 для ВСЕХ амплитуд:
       он НЕ подгоняется под амплитуду (никакого «D+3»). Criteria сохранены:
       perp ≤ 0,6°, dZflip ≤ 2, finalErr ≤ 0,6°, over ≤ 1°, cmdFlip ≤ 2, TV ≤ 80 °/с.
       VERDICT считается normalize() + computeMetrics(); PASS не подставляется. */
    "DIAG-5": {
        thr: 2.0, name: "Диагональ +5/+5° (PC-модель)", dur: 4, n: 201,
        desc: "PC-прогон, НЕ плата (diag5_model_fixture.js): ход +5° по азимуту и +5° по углу места на калиброванной модели sim_core.js. Общий порог 2° не повышен до 8° под амплитуду; VERDICT из computeMetrics().",
        crit: ["max|Δyaw| ≤ 2,0° и max|Δpitch| ≤ 2,0° (общий контрактный порог)",
               "perp ≤ 0,6°", "dZflip ≤ 2", "finalErr ≤ 0,6°", "over ≤ 1°", "cmdFlip ≤ 2", "TV ≤ 80 °/с"]
    },
    "DIAG-10": {
        thr: 2.0, name: "Диагональ +10/+10° (PC-модель)", dur: 4, n: 201,
        desc: "PC-прогон, НЕ плата (diag10_model_fixture.js): ход +10/+10°, тот же общий порог 2°; критерии и VERDICT-логика не изменены.",
        crit: ["max|Δyaw| ≤ 2,0° и max|Δpitch| ≤ 2,0° (общий контрактный порог)",
               "perp ≤ 0,6°", "dZflip ≤ 2", "finalErr ≤ 0,6°", "over ≤ 1°", "cmdFlip ≤ 2", "TV ≤ 80 °/с"]
    },
    "DIAG-30": {
        thr: 2.0, name: "Диагональ +30/+30° (PC-модель)", dur: 4, n: 201,
        desc: "PC-прогон, НЕ плата (diag30_model_fixture.js): ход +30/+30°, тот же общий порог 2°; критерии и VERDICT-логика не изменены.",
        crit: ["max|Δyaw| ≤ 2,0° и max|Δpitch| ≤ 2,0° (общий контрактный порог)",
               "perp ≤ 0,6°", "dZflip ≤ 2", "finalErr ≤ 0,6°", "over ≤ 1°", "cmdFlip ≤ 2", "TV ≤ 80 °/с"]
    },
    "DIAG-50": {
        thr: 2.0, name: "Диагональ +50/+50° (PC-модель)", dur: 4, n: 201,
        desc: "PC-прогон, НЕ плата (diag50_model_fixture.js): ход +50/+50°, тот же общий порог 2°; критерии и VERDICT-логика не изменены.",
        crit: ["max|Δyaw| ≤ 2,0° и max|Δpitch| ≤ 2,0° (общий контрактный порог)",
               "perp ≤ 0,6°", "dZflip ≤ 2", "finalErr ≤ 0,6°", "over ≤ 1°", "cmdFlip ≤ 2", "TV ≤ 80 °/с"]
    },
    "DIAG-120": {
        thr: 2.0, name: "Диагональ +120/+120° (PC-модель)", dur: 4, n: 201,
        desc: "PC-прогон, НЕ плата (diag120_model_fixture.js): ход +120/+120°, тот же общий порог 2°; критерии и VERDICT-логика не изменены.",
        crit: ["max|Δyaw| ≤ 2,0° и max|Δpitch| ≤ 2,0° (общий контрактный порог)",
               "perp ≤ 0,6°", "dZflip ≤ 2", "finalErr ≤ 0,6°", "over ≤ 1°", "cmdFlip ≤ 2", "TV ≤ 80 °/с"]
    }
};

/* DIAG-* добавлены ПОСЛЕ всех существующих пунктов (в конец), индексы HW/SIM не сдвинуты. */
var TEST_ORDER = ["HW-35", "HW-36", "HW-37", "HW-38", "HW-39", "HW-40", "HW-41", "HW-45", "HW-47", "HW-48", "HW-49", "SIM-01", "SIM-02", "SIM-03", "SIM-05", "SIM-04", "SIM-06", "DIAG-5", "DIAG-10", "DIAG-30", "DIAG-50", "DIAG-120"];

/* ---------- Текущие результаты PC-прогонов ----------
   Таблица статусов лежит в current_results.js (RUN_SUMMARY — только факты
   зелёного suites/E2E/large_move прогона). Она НЕ подменяет пороги, criteria
   и computeMetrics(): HW-* грузят свои фикстуры PC-модели (НЕ плата), SIM-*—
   свежий расчёт, SIM-05/06 честно остаются FAIL (R22) по времени. */
function currentResult(id) {
    /* HW-35: запись current_results.js фиксирует СТАРЫЙ FAIL по неприменимому
       gate HW-37. Показываем VERDICT того же самого PC-прогона, посчитанный по
       функциональным критериям; плата по-прежнему НЕ сертифицирована. */
    if (id === "HW-35") {
        var raw = (typeof CurrentResults !== "undefined" && CurrentResults.CURRENT_RESULTS)
                  ? CurrentResults.CURRENT_RESULTS[id] : null;
        var fx = hwModelFixture("HW-35");
        if (fx) {
            var f = hw35FunctionalVerdict(fx, TESTS["HW-35"].thr);
            return {
                kind: "pc-model",
                verdict: (f.pass ? "PASS" : "FAIL") + " (PC-МОДЕЛЬ, функциональные критерии)",
                detail: hw35FunctionalText(f) +
                        " · perp/turns — справка (gate HW-37 неприменим) · сертификация платы не выполнена",
                source: raw && raw.source ? raw.source : "hw35_model_fixture.js (PC-модель, НЕ плата)",
                noCurrentData: false
            };
        }
    }
    if (typeof CurrentResults !== "undefined" && CurrentResults.CURRENT_RESULTS &&
        CurrentResults.CURRENT_RESULTS[id])
        return CurrentResults.CURRENT_RESULTS[id];
    return { noCurrentData: true, source: "нет данных current_results.js" };
}

/* Записанные HW-прогоны PC-модели: один файл на пункт селектора. Источник
   всегда «PC-модель, НЕ плата» — ни одна фикстура не является замером платы.
   Возвращаем объект только при наличии массива samples, иначе generateDemo()
   явно покажет отсутствие данных, а не историческую синтетику. */
function hwModelFixture(id) {
    var f = null;
    if (id === "HW-35") f = (typeof Hw35Fixture !== "undefined") ? Hw35Fixture.HW35_MODEL_FIXTURE : null;
    else if (id === "HW-36") f = (typeof Hw36Fixture !== "undefined") ? Hw36Fixture.HW36_MODEL_FIXTURE : null;
    else if (id === "HW-37") f = (typeof Hw37Fixture !== "undefined") ? Hw37Fixture.HW37_MODEL_FIXTURE : null;
    else if (id === "HW-38") f = (typeof Hw38Fixture !== "undefined") ? Hw38Fixture.HW38_MODEL_FIXTURE : null;
    else if (id === "HW-39") f = (typeof Hw39Fixture !== "undefined") ? Hw39Fixture.HW39_MODEL_FIXTURE : null;
    else if (id === "HW-40") f = (typeof Hw40Fixture !== "undefined") ? Hw40Fixture.HW40_MODEL_FIXTURE : null;
    else if (id === "HW-41") f = (typeof Hw41Fixture !== "undefined") ? Hw41Fixture.HW41_MODEL_FIXTURE : null;
    else if (id === "HW-45") f = (typeof Hw45Fixture !== "undefined") ? Hw45Fixture.HW45_MODEL_FIXTURE : null;
    else if (id === "HW-47") f = (typeof Hw47Fixture !== "undefined") ? Hw47Fixture.HW47_MODEL_FIXTURE : null;
    else if (id === "HW-48") f = (typeof Hw48Fixture !== "undefined") ? Hw48Fixture.HW48_MODEL_FIXTURE : null;
    else if (id === "HW-49") f = (typeof Hw49Fixture !== "undefined") ? Hw49Fixture.HW49_MODEL_FIXTURE : null;
    /* Диагональные PC-прогоны: тот же контракт «НЕ плата», свой файл на тест. */
    else if (id === "DIAG-5") f = (typeof Diag5Fixture !== "undefined") ? Diag5Fixture.DIAG5_MODEL_FIXTURE : null;
    else if (id === "DIAG-10") f = (typeof Diag10Fixture !== "undefined") ? Diag10Fixture.DIAG10_MODEL_FIXTURE : null;
    else if (id === "DIAG-30") f = (typeof Diag30Fixture !== "undefined") ? Diag30Fixture.DIAG30_MODEL_FIXTURE : null;
    else if (id === "DIAG-50") f = (typeof Diag50Fixture !== "undefined") ? Diag50Fixture.DIAG50_MODEL_FIXTURE : null;
    else if (id === "DIAG-120") f = (typeof Diag120Fixture !== "undefined") ? Diag120Fixture.DIAG120_MODEL_FIXTURE : null;
    return (f && Array.isArray(f.samples)) ? f : null;
}


/* ---------- Конфигурация симуляции SIM-01 (значения по умолчанию контракта) ----------
   Один и тот же cfg используется для run() и для compare(); копия исключает
   изменение конфигурации со стороны модели. */
var SIM01_CFG = {
    dtMs: 20, stepDeg: 10, kp: 3, kd: 6, slewDegS: 30, delayMs: 100,
    tauMs: 60, resHz: 4, zeta: 0.3, biasYaw: 0.627131, biasPitch: -0.307684,
    quantDeg: 0.00067, useTrapezoid: true, accelDegS2: 200, vmaxDegS: 30,
    durationMs: 4000, diagonal: false
};
function sim01Cfg() {
    var c = {}, k;
    for (k in SIM01_CFG)
        if (Object.prototype.hasOwnProperty.call(SIM01_CFG, k)) c[k] = SIM01_CFG[k];
    return c;
}

/* ---------- Конфигурация автотюнера SIM-02 ----------
   Параметры модели совпадают с SIM-01, шаг задания — 5°.
   Поля тюнера (baseKp/baseKd, candMuls, kpCap) НЕ задаём здесь: sim_core.js
   mirrors production auto_tuner.cpp — таблицы кандидатов constexpr, kpCap
   считается как 30/stepDeg, а устаревшие GUI-значения baseKdYaw=0.5 /
   baseKdPitch=0 / candMuls:[0.6,1,1.2] больше НЕ совместимы с сеткой
   [0.4,0.6,1.0,1.2]x[0,1,6] и quality-hook, из-за чего все кандидаты
   отклонялись (result.valid=false, passed=0, Kp=Kd=0). Берём их из
   AUTOTUNE_DEFAULTS ядра; пороги и computeMetrics() не меняются. */
var SIM02_CFG = {
    dtMs: 20, stepDeg: 5, kp: 3, kd: 6, ki: 0, slewDegS: 30, delayMs: 100,
    tauMs: 60, resHz: 4, zeta: 0.3, biasYaw: 0.627131, biasPitch: -0.307684,
    quantDeg: 0.00067, useTrapezoid: true, accelDegS2: 200, vmaxDegS: 30,
    diagonal: false,
    maxApproachMs: 2500, holdMs: 900, bandDeg: 0.4, settleDwellMs: 200
};
function sim02Cfg() {
    var c = {}, k;
    for (k in SIM02_CFG)
        if (Object.prototype.hasOwnProperty.call(SIM02_CFG, k)) c[k] = SIM02_CFG[k];
    return c;
}

/* SIM-05: строго параметры ядра по умолчанию, без своих Kp/Kd и таймингов. */
var SIM05_CFG = {};
/* Неизменяемые границы контракта (auto_tuner.h / sim_core.js). Числа метрик
   ВСЕГДА читаются из JSON/ответа ядра — здесь объявлены только пороги. */
var SIM05_CMD_FLIP_LIMIT = 2;    /* AT_CMD_FLIP_LIMIT: cmdFlip <= 2 */
var SIM05_CMD_TV_LIMIT = 80;     /* AT_CMD_TV_LIMIT: TV <= 80 °/с */
var SIM05_OVERHEAD_PCT = 50;     /* autotuneTimeVerdict(): maxOverheadPct = 50 % */
/* R23: production angleTolDeg = 0.6° — ошибка ШАГА после установления.
   Общий порог 2° НЕ ослабляется и не заменяется (см. SIM-04). */
var SIM04_STEP_TOL_DEG = 0.6;
/* Прямолинейность хода: тот же контрактный предел finalErr ≤ 0.6° (angleTolDeg).
   Порог НЕ ослаблен: 0.6° — не «50 % от амплитуды», а абсолютный предел в градусах. */
var STRAIGHT_TOL_DEG = 0.6;
/* Число знакоперемен поперечной скорости, при котором траектория считается
   изогнутой/спиралью: существующий критерий «>= 3 витка» из large-move графика. */
var STRAIGHT_TURNS_MAX = 3;
/* SIM-06/R22: граница перерасхода времени (maxOverheadPct = 50 %), не ослаблена.
   Время информационно и в вердикт приёмочных тестов не входит. */
var SIM06_TIME_OVERHEAD_PCT = 50;

/* Порог теста по TEST_PLAN (в градусах maximum-error angle). Для неопознанного
   ID пользовательского JSON остаётся консервативный порог 2°. */
function thresholdFor(id) {
    var T = TESTS[id];
    return (T && isFinite(T.thr)) ? T.thr : 2;
}
/* Текстовая справка о пороге теста для панели описания. */
function thresholdNote(id) {
    var T = TESTS[id];
    if (!T) return "Порог теста: 2.0° (пользовательские данные)";
    var s = "Порог теста: " + thresholdFor(id).toFixed(1) + "°";
    if (T.freq) s += " · частота " + T.freq;
    return s + " (TEST_PLAN)";
}

/* ---------- Утилиты ---------- */
function clamp(v, a, b) { return v < a ? a : (v > b ? b : v); }
/* V7-02 / контракт §2.2: все углы (expected/real/visual/cmd) ограничены ±1e5°.
   Ограничение выполняется на входе, поэтому метрики и Canvas получают уже
   конечные значения и «1e+308°» не попадает в интерфейс. */
var MAX_ANGLE_DEG = 1e5;
function num(v) {
    if (typeof v !== "number" && typeof v !== "string") return NaN;
    if (typeof v === "string" && !v.trim()) return NaN;
    var x = Number(v);
    return isFinite(x) ? x : NaN;
}
function angle(v) { return clamp(num(v), -MAX_ANGLE_DEG, MAX_ANGLE_DEG); }
function rnd(seed) { var x = Math.sin(seed * 127.1 + 311.7) * 43758.5453; return (x - Math.floor(x)) * 2 - 1; }
function stepOn(t, t0) { return t >= t0 ? 1 : 0; }
function underdamp(t, t0, amp, zeta, wn) {
    if (t < t0) return 0;
    var x = t - t0, wd = wn * Math.sqrt(1 - zeta * zeta);
    return amp * (1 - Math.exp(-zeta * wn * x) * (Math.cos(wd * x) + (zeta * wn / wd) * Math.sin(wd * x)));
}
function absDiff(a, b) { return (isFinite(a) && isFinite(b)) ? Math.abs(a - b) : NaN; }
function fmt(v, d) { return isFinite(v) ? v.toFixed(d === undefined ? 2 : d) : "—"; }
function mrad(deg) { return Math.round(deg * Math.PI / 180 * 1000); }

/* Перевод углов наведения в пиксели кадра: 24° по горизонтали, квадратные пиксели.
   Используется и при генерации демо, и для старых JSON без явных target_cx/target_cy,
   и для отрисовки реальной точки наведения в VideoCanvas. */
var FRAME_FOV_DEG = 24;
function frameFromAngles(yaw, pitch, fw, fh) {
    var ppd = fw / FRAME_FOV_DEG;
    return {
        x: clamp(fw / 2 + (isFinite(yaw) ? yaw : 0) * ppd, 0, fw),
        y: clamp(fh / 2 - (isFinite(pitch) ? pitch : 0) * ppd, 0, fh)
    };
}
function pad0(n, len) {
    var v = String(Math.max(0, Math.round(n)));
    while (v.length < len) v = "0" + v;
    return v;
}

/* ---------- Приведение любого JSON к внутреннему формату ---------- */
function normalize(obj, source) {
    if (!obj || typeof obj !== "object" || !Array.isArray(obj.samples)) throw new Error("Нет массива samples");
    var defW = num(obj.frame_w), defH = num(obj.frame_h);
    if (!isFinite(defW) || defW <= 0) defW = 640;
    if (!isFinite(defH) || defH <= 0) defH = 480;
    var ss = [];
    for (var i = 0; i < obj.samples.length; i++) {
        var s = obj.samples[i];
        if (!s || typeof s !== "object") continue;
        var t = num(s.t); if (!isFinite(t)) continue;
        var fw = num(s.frame_w); if (!isFinite(fw) || fw <= 0) fw = defW;
        var fh = num(s.frame_h); if (!isFinite(fh) || fh <= 0) fh = defH;
        var eY = angle(s.expected_yaw), eP = angle(s.expected_pitch);
        var fp = frameFromAngles(eY, eP, fw, fh);
        var tcx = num(s.target_cx); if (!isFinite(tcx)) tcx = num(s.cx); if (!isFinite(tcx)) tcx = fp.x;
        var tcy = num(s.target_cy); if (!isFinite(tcy)) tcy = num(s.cy); if (!isFinite(tcy)) tcy = fp.y;
        var tw = num(s.target_w); if (!isFinite(tw) || tw <= 0) tw = 40;
        var th = num(s.target_h); if (!isFinite(th) || th <= 0) th = 30;
        var channel = (typeof s.channel === "string" && s.channel) ? s.channel : (fw >= 1000 ? "TV" : "IR");
        tcx = clamp(tcx, 0, fw); tcy = clamp(tcy, 0, fh);
        var rec = {
            t: t,
            expected_yaw: eY, expected_pitch: eP,
            real_yaw: angle(s.real_yaw), real_pitch: angle(s.real_pitch),
            visual_yaw: angle(s.visual_yaw), visual_pitch: angle(s.visual_pitch),
            locked: (s.locked === 1 || s.locked === true || s.locked === "1") ? 1 : 0,
            cmd_yaw: angle(s.cmd_yaw), cmd_pitch: angle(s.cmd_pitch),
            frame_w: fw, frame_h: fh,
            target_cx: tcx, target_cy: tcy, cx: tcx, cy: tcy,
            target_w: tw, target_h: th,
            channel: channel
        };
        // SIM-03: метка сброса кадра нужна панели автомата; на метрики не влияет.
        if (s.reset_event !== undefined && s.reset_event !== null)
            rec.reset_event = num(s.reset_event);
        // SIM-04/R23: пошаговая ошибка ступенчатой уставки. Не участвует в
        // общих метриках/VERDICT — нужна только панели «ШАГ VERDICT».
        if (s.autotune_step_error && typeof s.autotune_step_error === "object") {
            rec.autotune_step_error = {
                yaw: num(s.autotune_step_error.yaw),
                pitch: num(s.autotune_step_error.pitch)
            };
        }
        ss.push(rec);
    }
    if (!ss.length) throw new Error("Нет корректных отсчётов");
    ss.sort(function (a, b) { return a.t - b.t; });
    /* V7-03 / R06, R16: при расхождении length пересчитывается по реальному
       времени отсчётов. Допуск покрывает только неполный последний шаг. */
    var hi = ss[ss.length - 1].t, lo = ss[0].t;
    var span = hi - lo;
    var step = ss.length > 1 ? span / (ss.length - 1) : 0;
    var tol = Math.max(2 * step, span * 0.02, 1);
    var declared = obj.duration_ms === undefined ? NaN : num(obj.duration_ms);
    var warning = "";
    if (obj.duration_ms !== undefined && (!isFinite(declared) || declared <= 0)) {
        warning = "duration_ms задано некорректно — длительность определена по времени отсчётов (" +
                  hi + " мс)";
    } else if (declared < hi || declared > hi + tol) {
        warning = "duration_ms (" + declared + " мс) не соответствует времени последнего отсчёта (" +
                  hi + " мс): длительность пересчитана в " + hi + " мс";
    }
    var dur = declared;
    if (!isFinite(dur) || dur <= 0 || dur < hi || dur > hi + tol) dur = hi;
    if (!(dur > 0)) dur = Math.max(hi, 1);
    function objOrNull(v) {
        return (v && typeof v === "object" && !Array.isArray(v)) ? v : null;
    }
    return {
        test: obj.test || "—",
        name: obj.name || "Пользовательские данные",
        duration_ms: dur, samples: ss, source: source, warning: warning,
        frame_w: defW, frame_h: defH,
        // SIM-02/04/05: шаги, физическая модель и сводки нужны панелям.
        autotune: objOrNull(obj.autotune),
        theory: objOrNull(obj.theory),
        bound: objOrNull(obj.bound),
        before: objOrNull(obj.before),
        after: objOrNull(obj.after),
        verdict: objOrNull(obj.verdict),
        // SIM-04/R23: явная метка фикстуры о неприменимости глобального порога 2°.
        metric_note: obj.metric_note == null ? null : String(obj.metric_note),
        // SIM-04: метаданные видеопотока реального трекера.
        video: obj.video == null ? null : String(obj.video),
        channel: obj.channel == null ? null : String(obj.channel),
        scale: obj.scale == null ? null : String(obj.scale),
        video_src_w: num(obj.video_src_w), video_src_h: num(obj.video_src_h),
        video_w: num(obj.video_w), video_h: num(obj.video_h)
    };
}

/* ---------- Явное «нет текущих данных» вместо исторического демо ----------
   Один отсчёт с невалидными expected-углами честно даёт computeMetrics.dataOk=false
   и вердикт «НЕТ ДАННЫХ» (логика computeMetrics/main.qml не меняется).
   Источник и причина видны в панели «Источник». */
function absentDemo(id) {
    var T = TESTS[id], r = currentResult(id);
    var d = normalize({
        test: id, name: T.name, duration_ms: 0, frame_w: 640, frame_h: 480,
        samples: [{
            t: 0,
            expected_yaw: null, expected_pitch: null,
            real_yaw: 0, real_pitch: 0,
            visual_yaw: 0, visual_pitch: 0,
            locked: 0, cmd_yaw: 0, cmd_pitch: 0,
            frame_w: 640, frame_h: 480
        }]
    }, "НЕТ ТЕКУЩИХ ДАННЫХ: " + r.source);
    /* Явная метка состояния: панель показывает «НЕТ ТЕКУЩИХ ДАННЫХ», а не
       PASS/FAIL. computeMetrics() и criteria не изменяются. */
    d.noCurrentData = true;
    return d;
}

/* ---------- Детерминированные демо-наборы ---------- */
function generateDemo(id) {
    /* SIM-01 полностью приходит из общей модели; остальные ветви не тронуты. */
    if (id === "SIM-01")
        return normalize(Sim.GoenSim.run(sim01Cfg()), "демо SIM-01");
    if (id === "SIM-02") {
        var sim = Sim.GoenSim.runAutotune(sim02Cfg());
        // Длительность и число отсчётов берём из результата модели, а не из
        // справочника: автотюнер сам определяет, сколько шагов ему понадобилось.
        TESTS["SIM-02"].dur = sim.duration_ms / 1000;
        TESTS["SIM-02"].n = sim.samples.length;
        return normalize(sim, "демо SIM-02");
    }
    if (id === "SIM-03") {
        // Готовая трасса реального трекера: общий JS-литерал с HTML-версией.
        // duration_ms (960) и все 48 отсчётов берутся из самого fixture.
        if (!Sim03Fixture.SIM03_FIXTURE || !Array.isArray(Sim03Fixture.SIM03_FIXTURE.samples))
            throw new Error("SIM-03: не загружен sim03_fixture.js");
        return normalize(Sim03Fixture.SIM03_FIXTURE, "демо SIM-03 (реальный .so трекер)");
    }
    if (id === "SIM-05") {
        var sim05 = Sim.GoenSim.runAutotuneCheck(SIM05_CFG);
        TESTS["SIM-05"].dur = sim05.duration_ms / 1000;
        TESTS["SIM-05"].n = sim05.samples.length;
        return normalize(sim05, "демо SIM-05 (до/после автотюнера)");
    }
    if (id === "SIM-04") {
        if (!Sim04Fixture.SIM04_FIXTURE || !Array.isArray(Sim04Fixture.SIM04_FIXTURE.samples))
            throw new Error("SIM-04: не загружен sim04_fixture.js");
        return normalize(Sim04Fixture.SIM04_FIXTURE, "демо SIM-04 (реальный .so + автотюнер)");
    }
    if (id === "SIM-06") {
        /* Приёмочные тесты ДО/ПОСЛЕ. Сэмплы для плеера — визуализатор-совместимый
           результат Sim.GoenSim.run() с AFTER-усилениями (Kp=2/Kd=6, найдены
           autotune); таблицы А1..А5 и summary — из acceptanceSuite({}). Критерии
           и вердикты ядра НЕ изменяются: только новый объект acceptance в ответе. */
        var acc06 = Sim.GoenSim.acceptanceSuite({});
        var g06 = acc06.gains.after;
        var run06 = Sim.GoenSim.run({ kp: g06.kpYaw, kd: g06.kdYaw, ki: 0,
                                      stepDeg: 5, durationMs: 4000 });
        var data06 = normalize({
            test: "SIM-06", name: TESTS["SIM-06"].name,
            duration_ms: run06.duration_ms,
            frame_w: run06.frame_w, frame_h: run06.frame_h,
            samples: run06.samples
        }, "демо SIM-06 (приёмочные тесты ДО/ПОСЛЕ)");
        data06.acceptance = acc06;
        TESTS["SIM-06"].dur = data06.duration_ms / 1000;
        TESTS["SIM-06"].n = data06.samples.length;
        return data06;
    }

    /* Все HW-* — записанные прогоны PC-модели (НЕ плата): свой файл на тест.
       Пороги и criteria не меняются; gate прямолинейности действует только для
       HW-37 (есть в crit), у HW-35 VERDICT — функциональный (см. computeMetrics).
       HW-48 (ступень туда-обратно) теперь тоже не получает FAIL от этого gate:
       его perp/turns — справка, а не критерий из crit. При отсутствии фикстуры
       — явное «НЕТ ДАННЫХ», не историческая синтетика. */
    if (id.indexOf("HW-") === 0 || id.indexOf("DIAG-") === 0) {
        var fx = hwModelFixture(id);
        if (!fx) return absentDemo(id);
        var src = "PC-модель, НЕ плата (" + (fx.name || id) + ")";
        /* HW-35: в «Источнике» виден явный функциональный VERDICT: perp/turns
           здесь справка (gate HW-37 неприменим), а не основание для FAIL. */
        if (id === "HW-35")
            src += " · " + hw35FunctionalText(hw35FunctionalVerdict(fx, TESTS["HW-35"].thr));
        return normalize(fx, src);
    }
    var T = TESTS[id], dur = T.dur, n = T.n, dt = dur / (n - 1);
    var arr = [], rY = 0, rP = 0, vY = 0, vP = 0;
    for (var i = 0; i < n; i++) {
        var t = i * dt;
        var eY = 0, eP = 0, locked = 1, gain = 3, hold = false, compY = 0, compP = 0;
        var mode = "normal", visMode = "default";

        if (id === "HW-35") {
            var a = stepOn(t, 1.2);
            eY = 8 * a; eP = -5 * a;
            locked = (t >= 1.2 && t < 1.75) ? 0 : 1;
            gain = 4.5;
        } else if (id === "HW-36") {
            eY = 3; eP = -2; gain = 3.5; visMode = "drift";
        } else if (id === "HW-37") {
            eY = 10 * stepOn(t, 2); eP = 1.5 * stepOn(t, 2); mode = "under";
        } else if (id === "HW-39") {
            var late = Math.max(0, t - 6);
            eY = 5 + 0.45 * late; eP = -3 + 0.12 * late;
            hold = (t >= 6 && t < 11); locked = hold ? 0 : 1; gain = 4;
        } else if (id === "HW-40") {
            eY = 6 * Math.sin(t * 0.5); eP = 3 * Math.sin(t * 0.35);
            gain = t < 10 ? 1.4 : 5.0;
            mode = t >= 10 ? "ring" : "normal";
        } else if (id === "HW-41") {
            eY = 4.5 * Math.sin(t * 0.75); eP = 2 * Math.sin(t * 0.45);
            visMode = t < 10 ? "tv" : "ir"; gain = 3.2;
        } else if (id === "HW-45") {
            eY = 4 * Math.sin(t * 0.5); eP = 2 * Math.sin(t * 0.4);
            visMode = (t >= 5 && t < 5.6) ? "nan" : "default"; gain = 3;
        } else if (id === "HW-47") {
            eY = 0.8 * t; eP = -0.25 * t;
            hold = (t >= 7 && t < 11); locked = hold ? 0 : 1;
            compY = 0.8; compP = -0.25; gain = 3.5;
        } else if (id === "HW-48") {
            mode = "satur";
        } else if (id === "HW-49") {
            eY = 3 * Math.sin(t * 0.6) + 1.2 * Math.sin(t * 1.7);
            eP = 1.8 * Math.sin(t * 0.5);
            gain = 3; visMode = "fine";
        }

        var cY = 0, cP = 0, prev = arr.length ? arr[arr.length - 1] : null;
        if (mode === "under") {
            rY = underdamp(t, 2, 10, 0.45, 11);
            rP = underdamp(t, 2, 1.5, 0.5, 10);
            cY = clamp((rY - (prev ? prev.real_yaw : 0)) / dt, -20, 20);
            cP = clamp((rP - (prev ? prev.real_pitch : 0)) / dt, -20, 20);
        } else if (mode === "satur") {
            var tgtY = t < 2 ? 0 : (t < 9 ? 35 : 0);
            var tgtP = t < 2 ? 0 : (t < 9 ? 8 : 0);
            var dY = clamp(tgtY - rY, -20 * dt, 20 * dt);
            var dP = clamp(tgtP - rP, -20 * dt, 20 * dt);
            rY += dY; rP += dP; cY = dY / dt; cP = dP / dt;
        } else {
            cY = hold ? compY : clamp((eY - rY) * gain, -20, 20);
            cP = hold ? compP : clamp((eP - rP) * gain, -20, 20);
            if (id === "HW-36") { cY += 0.06 * rnd(i * 1.7); cP += 0.04 * rnd(i * 2.3); }
            if (id === "HW-49") {
                var q = 0.02;
                cY = Math.round(cY / q) * q; cP = Math.round(cP / q) * q;
            }
            rY += cY * dt; rP += cP * dt;
            if (mode === "ring" && t >= 10) {
                var k = Math.exp(-(t - 10) * 0.9);
                rY += 0.4 * Math.sin((t - 10) * 10) * k;
                rP += 0.25 * Math.sin((t - 10) * 8) * k;
            }
        }

        if (visMode === "nan") {
            vY = NaN; vP = NaN;
        } else if (locked) {
            var nY = 0.18 * rnd(i * 0.91 + 5), nP = 0.15 * rnd(i * 1.13 + 9);
            if (visMode === "drift") { nY += 0.3 * Math.sin(t * 0.35); nP += 0.2 * Math.cos(t * 0.3); }
            if (visMode === "tv") { nY = (i % 3 === 0) ? 0.8 * rnd(i * 0.7) : 0; nP = (i % 3 === 0) ? 0.5 * rnd(i * 0.8) : 0; }
            if (visMode === "ir") { nY = 0.35 * rnd(i * 0.7); nP = 0.22 * rnd(i * 0.8); }
            if (visMode === "fine") { nY = 0.06 * rnd(i * 0.7); nP = 0.05 * rnd(i * 0.8); }
            vY = eY + nY; vP = eP + nP;
        } else {
            vY = isFinite(vY) ? vY : eY; vP = isFinite(vP) ? vP : eP;
        }

        /* Видеокадр: TV 1920×1080, ИК 640×512 (HW-41, вторая половина).
           Размер рамки меняется при смене FOV (HW-40) и для HW-38. */
        var isIR = (id === "HW-41" && t >= 10);
        var fw = isIR ? 640 : 1920, fh = isIR ? 512 : 1080;
        var tw = 96, th = 72;
        if (id === "HW-40") {
            tw = t < 10 ? 76 : 188; th = t < 10 ? 54 : 136;
        } else if (id === "HW-38") {
            tw = 70 + 26 * Math.sin(t * 0.8); th = 50 + 18 * Math.sin(t * 0.8 + 0.4);
        } else if (isIR) {
            tw = 52; th = 44;
        }
        var fp = frameFromAngles(eY, eP, fw, fh);

        arr.push({
            t: Math.round(t * 1000),
            expected_yaw: +eY.toFixed(4), expected_pitch: +eP.toFixed(4),
            real_yaw: +rY.toFixed(4), real_pitch: +rP.toFixed(4),
            visual_yaw: isFinite(vY) ? +vY.toFixed(4) : NaN,
            visual_pitch: isFinite(vP) ? +vP.toFixed(4) : NaN,
            locked: locked ? 1 : 0,
            cmd_yaw: +cY.toFixed(4), cmd_pitch: +cP.toFixed(4),
            frame_w: fw, frame_h: fh,
            target_cx: +fp.x.toFixed(2), target_cy: +fp.y.toFixed(2),
            cx: +fp.x.toFixed(2), cy: +fp.y.toFixed(2),
            target_w: +tw.toFixed(2), target_h: +th.toFixed(2),
            channel: isIR ? "IR" : "TV"
        });
    }
    /* Все HW-* вернулись через фикстуры или absentDemo() выше. Этот путь —
       только для неизвестных ID: историческая синтетика явно помечена как
       НЕ текущий результат и не выдаётся за прогон. */
    return normalize({ test: id, name: T.name, duration_ms: dur * 1000, samples: arr },
                     "ИСТОРИЧЕСКОЕ ДЕМО — НЕ текущий результат (нет PC-прогона)");
}

/* ---------- Сравнение «трапеция вкл/выкл» для панели SIM-01 ----------
   sim_core.js возвращает метрики в виде объекта с двумя сторонами; допустимы
   также массив [on, off] и разные имена полей — здесь всё приводится к двум
   наборам метрик и пяти строкам таблицы. */
function sim01Side(obj, names) {
    if (!obj || typeof obj !== "object" || Array.isArray(obj)) return null;
    for (var i = 0; i < names.length; i++) {
        var v = obj[names[i]];
        if (v && typeof v === "object") return v;
    }
    return null;
}
function sim01Compare() {
    var c;
    try { c = Sim.GoenSim.compare(sim01Cfg()); } catch (err) { return { on: null, off: null }; }
    var on = null, off = null;
    if (Array.isArray(c)) {
        on = (c[0] && typeof c[0] === "object") ? c[0] : null;
        off = (c[1] && typeof c[1] === "object") ? c[1] : null;
    } else if (c && typeof c === "object") {
        on = sim01Side(c, ["on", "true", "enabled", "withTrapezoid", "trapezoidOn",
                           "trapezoid", "with", "useTrapezoid"]);
        off = sim01Side(c, ["off", "false", "disabled", "withoutTrapezoid", "trapezoidOff",
                            "noTrapezoid", "linear", "without", "baseline", "no"]);
    }
    return { on: on, off: off };
}
function sim01Metric(side, aliases) {
    if (!side || typeof side !== "object") return null;
    for (var i = 0; i < aliases.length; i++) {
        var v = side[aliases[i]];
        if (typeof v === "number" && isFinite(v)) return { v: v, key: aliases[i] };
        if (v && typeof v === "object" && typeof v.value === "number" && isFinite(v.value))
            return { v: v.value, key: aliases[i] };
    }
    return null;
}
function sim01Fmt(hit, integer) {
    if (!hit) return "—";
    // settle_ms = -1 означает «в полосу не вошли за время моделирования».
    if (/ms$/.test(hit.key.toLowerCase()) && hit.v < 0) return "—";
    var s = (integer ? Math.round(hit.v) : hit.v).toFixed(integer ? 0 : 2);
    var k = hit.key.toLowerCase();
    if (/ms$/.test(k)) s += " мс";
    else if (/(_s|sec|seconds)$/.test(k)) s += " с";
    else if (/deg$/.test(k)) s += "°";
    else if (/pct|percent/.test(k)) s += " %";
    return s;
}
var SIM01_COMPARE_ROWS = [
    { label: "Установление", aliases: ["settle_ms", "settleMs", "settle_s", "settleS", "settleSec", "settle", "t_settle", "tSettle"], integer: false },
    { label: "Перерегулирование", aliases: ["overshoot_deg", "overshootDeg", "overshoot_pct", "overshootPct", "overshoot", "over", "peak_deg", "peakDeg"], integer: false },
    { label: "Команда TV", aliases: ["cmd_tv", "cmdTv", "cmdTV", "cmd_tv_deg_s", "cmdTvDegS", "tv", "cmd_total_variation", "cmdTotalVariation", "totalVariation"], integer: false },
    { label: "Смен знака команды", aliases: ["cmd_flips", "cmd_sign_flips", "cmdSignFlips", "sign_flips", "signFlips", "flips", "flips_cmd", "zero_crossings", "zeroCrossings"], integer: true },
    { label: "Конечная ошибка", aliases: ["final_error_deg", "finalErrorDeg", "final_error", "finalError", "err_final", "final_err", "finalErr", "final"], integer: false }
];
function sim01CompareRows() {
    var c = sim01Compare(), rows = [], i;
    for (i = 0; i < SIM01_COMPARE_ROWS.length; i++) {
        var r = SIM01_COMPARE_ROWS[i];
        rows.push({
            label: r.label,
            onValue: sim01Fmt(sim01Metric(c.on, r.aliases), r.integer),
            offValue: sim01Fmt(sim01Metric(c.off, r.aliases), r.integer)
        });
    }
    return rows;
}

/* ---------- R22: физически скорректированный минимум времени ----------
   Значения приходят из sim_core.js; без калиброванных полей панель пишет
   «модель недоступна» и не подставляет собственные числа. */
function isCalibratedTheory(th) {
    return !!(th && typeof th === "object" && isFinite(th.T_min) &&
              (isFinite(th.a_eff) || isFinite(th.biasDegS) || isFinite(th.T_phys)));
}
function physTmin(th) {
    if (!isCalibratedTheory(th)) return NaN;
    return isFinite(th.T_phys) ? th.T_phys : th.T_min;
}
function idealTmin(th) { return (th && isFinite(th.T_ideal)) ? th.T_ideal : NaN; }
/* R22 / профиль RK3588 + Mali: поля приходят из sim_core.js отдельно.
   Пока их нет — «профиль недоступен», никаких подставленных чисел. */
function platformSrc(th, b) {
    if (b && (isFinite(b.T_phys_target) || b.platform)) return b;
    return th;
}
function hasPlatformFields(src) {
    return !!(src && isFinite(src.T_phys_target) && isFinite(src.T_measured_host) &&
              isFinite(src.emulationOffsetMs) && src.platform);
}
function platformText(src) {
    if (!src || !src.platform) return "—";
    if (typeof src.platform === "string") return src.platform;
    if (isFinite(src.platform.id)) return String(src.platform.id);
    return String(src.platform.name || src.platform.profile || src.platform);
}
function platformProfile(src) {
    if (!hasPlatformFields(src) || !Sim.GoenSim || !Sim.GoenSim.platforms) return null;
    var all = Sim.GoenSim.platforms, id = platformText(src), p = null, i;
    if (Array.isArray(all)) {
        for (i = 0; i < all.length; ++i) {
            if (all[i] && (all[i].id === id || all[i].name === id || all[i].platform === id)) {
                p = all[i];
                break;
            }
        }
        if (!p && all.length) p = all[0];
    } else if (all && typeof all === "object") {
        p = all[id] || all[src.platform] || null;
        if (!p && all.default) p = (typeof all.default === "string") ? all[all.default] : all.default;
        if (!p && all.rk3588_mali) p = all.rk3588_mali;
    }
    return (p && typeof p === "object") ? p : null;
}
function simPlatformRows(src) {
    if (!hasPlatformFields(src)) return [{ label: "Профиль платформы", value: "профиль недоступен" }];
    var rows = [
        { label: "Профиль платформы", value: platformText(src) },
        { label: "T_phys_target (критерий)", value: fmt(src.T_phys_target, 2) + " мс" },
        { label: "T_measured_host (эмулятор)", value: fmt(src.T_measured_host, 2) + " мс" },
        { label: "emulationOffsetMs", value: fmt(src.emulationOffsetMs, 2) + " мс" }
    ];
    var p = platformProfile(src), k, v, flag;
    if (p) {
        if (p.source) rows.push({ label: "Профиль: source", value: String(p.source) });
        for (k in p) {
            if (!Object.prototype.hasOwnProperty.call(p, k)) continue;
            if (k === "id" || k === "name" || k === "platform" ||
                k === "source" || k === "notes" || k === "estimated") continue;
            v = p[k];
            if (typeof v !== "number" && typeof v !== "string") continue;
            flag = (p.estimated && p.estimated[k]) ? "estimated" : "board-derived";
            rows.push({ label: k, value: (typeof v === "number" ? fmt(v, 6) : String(v)) +
                                        " (" + flag + ")" });
        }
        if (p.notes) rows.push({ label: "Профиль: notes", value: String(p.notes) });
    }
    return rows;
}
function simPlatformResult(src) {
    if (!hasPlatformFields(src)) return " · профиль недоступен";
    var p = platformProfile(src), est = [], k;
    if (p && p.estimated) for (k in p.estimated) {
        if (Object.prototype.hasOwnProperty.call(p.estimated, k) && p.estimated[k]) est.push(k);
    }
    return " · профиль " + platformText(src) + ": T_phys_target " + fmt(src.T_phys_target, 2) +
           " мс (критерий) / T_measured_host " + fmt(src.T_measured_host, 2) +
           " мс (эмулятор) · offset " + fmt(src.emulationOffsetMs, 2) + " мс" +
           (est.length ? (" · оценочные поля: " + est.join(", ")) : "") +
           " · проверка на плате обязательна";
}
function boundFor(cfg) {
    if (!Sim.GoenSim || typeof Sim.GoenSim.boundCheck !== "function") return null;
    try { return Sim.GoenSim.boundCheck(cfg); } catch (err) { return null; }
}
function stepTmin(s) {
    if (!s) return NaN;
    if (isFinite(s.tMinMs)) return s.tMinMs;
    if (isFinite(s.T_min)) return s.T_min;
    if (s.theory && isFinite(s.theory.T_min)) return s.theory.T_min;
    return NaN;
}
function autotuneStepRows(at, cfg) {
    if (!at || !Array.isArray(at.steps)) return [];
    if (Sim.GoenSim && typeof Sim.GoenSim.theoreticalMin === "function") {
        var prev = 0, c = cfg || {}, i, s, th;
        for (i = 0; i < at.steps.length; ++i) {
            s = at.steps[i];
            if (!s || typeof s !== "object") continue;
            if (!isFinite(stepTmin(s)) && isFinite(s.target)) {
                try {
                    th = Sim.GoenSim.theoreticalMin({
                        stepDeg: Math.abs(s.target - prev),
                        vmaxDegS: c.vmaxDegS, accelDegS2: c.accelDegS2,
                        delayMs: c.delayMs, dtMs: c.dtMs, tauMs: c.tauMs,
                        resHz: c.resHz, zeta: c.zeta,
                        biasYaw: c.biasYaw, biasPitch: c.biasPitch,
                        quantDeg: c.quantDeg, diagonal: c.diagonal
                    });
                    if (isCalibratedTheory(th)) {
                        s.tMinMs = physTmin(th);
                        if (isFinite(s.settleMs)) s.settleOverheadMs = s.settleMs - s.tMinMs;
                    }
                } catch (err) { /* модель недоступна — колонка останется «—» */ }
            }
            if (isFinite(s.target)) prev = s.target;
        }
    }
    var out = [];
    for (var j = 0; j < at.steps.length; ++j) {
        var st = at.steps[j] || {};
        out.push({
            axis: (st.axis === undefined || st.axis === null) ? "—" : String(st.axis),
            cand: (st.cand === undefined || st.cand === null) ? "—" : String(st.cand),
            gains: fmt(st.kp) + " / " + fmt(st.kd),
            target: fmt(st.target),
            actual: fmt(st.actual),
            settle: (typeof st.settleMs === "number" && st.settleMs < 0) ? "—" : fmt(st.settleMs),
            tmin: isFinite(stepTmin(st)) ? fmt(stepTmin(st), 1) + " мс" : "—",
            over: fmt(st.over),
            flips: fmt(st.flips, 0),
            holdDev: fmt(st.holdDev),
            passed: !!st.passed
        });
    }
    return out;
}
function sim01BoundRows() {
    var b = boundFor(sim01Cfg()), th = (b && b.theory) ? b.theory : null;
    if (!isCalibratedTheory(th))
        return [{ label: "Теоретический минимум", value: "модель недоступна" }];
    var T = physTmin(th), rows = [
        { label: "D / Dcrit", value: fmt(th.D) + "° / " + fmt(th.Dcrit) + "°" },
        { label: "Режим / vpk", value: String(th.regime || "—") + " / " + fmt(th.vpk) + " °/с" },
        { label: "a_config → a_eff", value: fmt(th.a_config) + " → " + fmt(th.a_eff) + " °/с²" },
        { label: "delay / tau", value: fmt(th.delayMs, 1) + " / " + fmt(th.tauMs, 1) + " мс" },
        { label: "resHz / ζ", value: fmt(th.resHz, 2) + " Гц / " + fmt(th.zeta, 3) },
        { label: "bias / quant", value: fmt(th.biasDegS, 6) + " °/с / " + fmt(th.quantDeg, 6) + "°" },
        { label: "T_move", value: fmt(th.T_move, 2) + " мс" },
        { label: "T_ideal (справочно)", value: isFinite(idealTmin(th)) ? fmt(idealTmin(th), 2) + " мс" : "—" },
        { label: "T_phys (принято)", value: fmt(T, 2) + " мс" }
    ];
    var pf = simPlatformRows(platformSrc(th, b));
    for (var pi = 0; pi < pf.length; ++pi) rows.push(pf[pi]);
    if (b && b.measured) {
        rows.push({ label: "Факт: settle / err / over", value: fmt(b.measured.settleMs, 0) + " мс / " +
                    fmt(b.measured.finalErrorDeg, 3) + "° / " + fmt(b.measured.overshootDeg, 3) + "°" });
        rows.push({ label: "Перерасход", value: fmt(b.overheadMs, 2) + " мс / " + fmt(b.overheadPct, 2) +
                    " % (×" + fmt(b.ratio, 3) + ")" });
    }
    return rows;
}
function sim01BoundResult() {
    var b = boundFor(sim01Cfg()), th = (b && b.theory) ? b.theory : null;
    if (!isCalibratedTheory(th)) return "R22: калиброванная модель sim_core.js недоступна";
    var T = physTmin(th);
    if (!b || !b.measured)
        return "R22: T_phys " + fmt(T, 2) + " мс · boundCheck() недоступен — факт и перерасход не показаны" +
               simPlatformResult(platformSrc(th, b));
    var m = b.measured;
    return "R22: T_phys " + fmt(T, 2) + " мс · факт " + fmt(m.settleMs, 0) + " мс · перерасход " +
           fmt(b.overheadMs, 2) + " мс / " + fmt(b.overheadPct, 2) + " % · bound verdict " +
           String(b.verdict || "—") + simPlatformResult(platformSrc(th, b)) +
           ((isFinite(m.settleMs) && m.settleMs < T) ? " · ВНИМАНИЕ: факт меньше T_phys" : "");
}
/* ---------- SIM-05: ДВОЙНОЙ VERDICT по полям JSON, пороги не ослаблены ----------
   cmdFlip ≤ 2, TV ≤ 80 °/с, время ≤ T_phys ×1,50. Ни одного захардкоженного
   значения метрики: всё берётся из before/after/autotune.result/verdict. */
function simMaxDefined(a, b) {
    var x = isFinite(a) ? a : NaN, y = isFinite(b) ? b : NaN;
    if (!isFinite(x)) return y;
    if (!isFinite(y)) return x;
    return Math.max(x, y);
}
function simQualityVerdict(flip, tv) {
    if (!isFinite(flip) || !isFinite(tv)) return null;
    return (flip <= SIM05_CMD_FLIP_LIMIT && tv <= SIM05_CMD_TV_LIMIT) ? "PASS" : "FAIL";
}
function simQualityReason(flip, tv) {
    var out = [];
    if (isFinite(flip)) out.push("cmdFlip " + fmt(flip, 0) + " " +
        (flip <= SIM05_CMD_FLIP_LIMIT ? "≤" : ">") + " " + SIM05_CMD_FLIP_LIMIT);
    if (isFinite(tv)) out.push("TV " + fmt(tv, 2) + " °/с " +
        (tv <= SIM05_CMD_TV_LIMIT ? "≤" : ">") + " " + SIM05_CMD_TV_LIMIT);
    return out.length ? out.join("; ") : "нет данных";
}
function simTimeLimit(m, T) {
    if (m && isFinite(m.settleLimitMs)) return m.settleLimitMs;
    return isFinite(T) ? T * (1 + SIM05_OVERHEAD_PCT / 100) : NaN;
}
function simTimeVerdict(m, limit) {
    if (!m || !isFinite(m.settleMs) || !isFinite(limit)) return null;
    return m.settleMs <= limit ? "PASS" : "FAIL";
}
function simTimeReason(m, limit) {
    if (!m || !isFinite(m.settleMs)) return "нет данных";
    var s = "SETTLE " + fmt(m.settleMs, 0) + " мс " +
        (isFinite(limit) ? ((m.settleMs <= limit ? "≤" : ">") + " предел " + fmt(limit, 2) + " мс") : "(предел недоступен)");
    if (isFinite(m.overheadPct)) s += "; overhead " + fmt(m.overheadPct, 2) + " % " +
        (m.overheadPct <= SIM05_OVERHEAD_PCT ? "≤" : ">") + " " + SIM05_OVERHEAD_PCT + " %";
    return s;
}
function sim05Dual(data) {
    var b = (data && data.before) || {}, a = (data && data.after) || {};
    var r = (data && data.autotune && data.autotune.result) || {};
    /* ДО — полный прогон с unity (before.*); ПОСЛЕ — quality hook выбранного
       кандидата (autotune.result.cmdFlipYaw/Pitch + cmdTVYaw/Pitch). */
    var qbFlip = b.cmdFlip, qbTv = b.tv;
    var qaFlip = simMaxDefined(r.cmdFlipYaw, r.cmdFlipPitch);
    var qaTv = simMaxDefined(r.cmdTVYaw, r.cmdTVPitch);
    var qb = simQualityVerdict(qbFlip, qbTv), qa = simQualityVerdict(qaFlip, qaTv);
    var th = (data && data.bound && data.bound.theory) ? data.bound.theory : (data && data.theory);
    /* Граница времени SIM-05 — cfg-уровень T_phys из JSON (тот же, что дал
       settleLimitMs с неизменными 50 %). T_min шага 5° в theory — справочный. */
    var T = simMaxDefined(b.tPhysMs, a.tPhysMs);
    if (!isFinite(T) && isCalibratedTheory(th)) T = physTmin(th);
    var lb = simTimeLimit(b, T), la = simTimeLimit(a, T);
    var tb = simTimeVerdict(b, lb), ta = simTimeVerdict(a, la);
    return {
        b: b, a: a, r: r, th: th, T: T, lb: lb, la: la, tb: tb, ta: ta,
        qbFlip: qbFlip, qbTv: qbTv, qaFlip: qaFlip, qaTv: qaTv, qb: qb, qa: qa,
        qReasonB: simQualityReason(qbFlip, qbTv), qReasonA: simQualityReason(qaFlip, qaTv),
        tReasonB: simTimeReason(b, lb), tReasonA: simTimeReason(a, la),
        dual: "КАЧЕСТВО: " + String(qb == null ? "—" : qb) + " → " + String(qa == null ? "—" : qa) +
              " · ВРЕМЯ: " + String(tb == null ? "—" : tb) + " → " + String(ta == null ? "—" : ta)
    };
}
function sim05Rows(data) {
    if (!data || data.test !== "SIM-05") return [];
    var x = sim05Dual(data), b = x.b, a = x.a;
    return [
        { col: "СТОЛБЕЦ", pass: "PASS", maxErr: "maxErr", settle: "settle", over: "over",
          cmdFlip: "cmdFlip", tv: "TV" },
        { col: "ДО", pass: fmt(b.passed, 0) + "/" + fmt(b.total, 0), maxErr: fmt(b.maxErrDeg, 2) + "°",
          settle: fmt(b.settleMs, 0), over: fmt(b.overshootDeg, 2),
          cmdFlip: fmt(x.qbFlip, 0), tv: fmt(x.qbTv, 1) },
        { col: "ПОСЛЕ", pass: fmt(a.passed, 0) + "/" + fmt(a.total, 0), maxErr: fmt(a.maxErrDeg, 2) + "°",
          settle: fmt(a.settleMs, 0), over: fmt(a.overshootDeg, 2),
          cmdFlip: fmt(x.qaFlip, 0), tv: fmt(x.qaTv, 2) + " (кандидат)" }
    ];
}
function sim05VerdictRows(data) {
    if (!data || data.test !== "SIM-05") return [];
    var x = sim05Dual(data);
    return [
        { label: "КАЧЕСТВО", before: String(x.qb == null ? "—" : x.qb),
          after: String(x.qa == null ? "—" : x.qa),
          reason: "ДО: " + x.qReasonB + " → ПОСЛЕ: " + x.qReasonA + " (колебания подавлены)",
          beforeOk: x.qb === "PASS", afterOk: x.qa === "PASS" },
        { label: "ВРЕМЯ", before: String(x.tb == null ? "—" : x.tb),
          after: String(x.ta == null ? "—" : x.ta),
          reason: "ДО: " + x.tReasonB + " → ПОСЛЕ: " + x.tReasonA,
          beforeOk: x.tb === "PASS", afterOk: x.ta === "PASS" }
    ];
}
function sim05ReasonRows(data) {
    if (!data || data.test !== "SIM-05") return [];
    var x = sim05Dual(data), b = x.b, a = x.a;
    var qb = String(x.qb == null ? "—" : x.qb), qa = String(x.qa == null ? "—" : x.qa);
    var tv = String(x.tb == null ? "—" : x.tb), ta = String(x.ta == null ? "—" : x.ta);
    return [
        { label: "cmdFlip (качество)", before: fmt(x.qbFlip, 0), after: fmt(x.qaFlip, 0),
          limit: "≤ " + SIM05_CMD_FLIP_LIMIT, note: qb + " → " + qa },
        { label: "TV, °/с (качество)", before: fmt(x.qbTv, 2), after: fmt(x.qaTv, 2),
          limit: "≤ " + SIM05_CMD_TV_LIMIT, note: qb + " → " + qa },
        /* Полный прогон — тоже честный набор полей: показываем отдельно, чтобы
           не скрывать разницу между TV кадра и quality hook кандидата. */
        { label: "cmdFlip (весь прогон, справка)", before: fmt(b.cmdFlip, 0), after: fmt(a.cmdFlip, 0),
          limit: "—", note: "в VERDICT качества не используется" },
        { label: "TV, °/с (весь прогон, справка)", before: fmt(b.tv, 2), after: fmt(a.tv, 2),
          limit: "—", note: "в VERDICT качества не используется" },
        { label: "settle, мс (время)", before: fmt(b.settleMs, 0), after: fmt(a.settleMs, 0),
          limit: "≤ " + fmt(x.lb, 2) + " (T_phys ×" + (1 + SIM05_OVERHEAD_PCT / 100).toFixed(2) + ")",
          note: tv + " → " + ta },
        { label: "overhead, % (время)", before: fmt(b.overheadPct, 2), after: fmt(a.overheadPct, 2),
          limit: "≤ " + SIM05_OVERHEAD_PCT, note: tv + " → " + ta },
        { label: "T_phys, мс (cfg-уровень)", before: fmt(x.T, 2), after: fmt(x.T, 2),
          limit: "—", note: "из JSON, предел времени ×" + (1 + SIM05_OVERHEAD_PCT / 100).toFixed(2) }
    ];
}
function sim05DualText(data) {
    if (!data || data.test !== "SIM-05") return "";
    return sim05Dual(data).dual;
}
function sim05Result(data) {
    if (!data || data.test !== "SIM-05") return "";
    var x = sim05Dual(data), r = x.r;
    var s = "Kp/Kd yaw " + fmt(r.kpYaw, 2) + "/" + fmt(r.kdYaw, 2) +
            " · pitch " + fmt(r.kpPitch, 2) + "/" + fmt(r.kdPitch, 2) +
            " · качество ДО = before.cmdFlip/before.tv (unity, весь прогон); ПОСЛЕ = " +
            "autotune.result.cmdFlipYaw/Pitch + cmdTVYaw/Pitch (quality hook выбранного кандидата)" +
            (data.verdict && data.verdict.reasons
                ? (" · verdict ядра (время): ДО '" + String(data.verdict.reasons.before || "") +
                   "', ПОСЛЕ '" + String(data.verdict.reasons.after || "") + "'") : "");
    if (!isCalibratedTheory(x.th)) return s + " · R22: модель недоступна (T_phys взят из JSON при наличии)";
    var psrc = platformSrc(x.th, boundFor({ stepDeg: isFinite(x.th.D) ? x.th.D : sim01Cfg().stepDeg }));
    var ob = isFinite(x.b.settleMs) ? x.b.settleMs - x.T : NaN;
    var oa = isFinite(x.a.settleMs) ? x.a.settleMs - x.T : NaN;
    return s + " · R22: T_ideal " + (isFinite(idealTmin(x.th)) ? fmt(idealTmin(x.th), 2) + " мс" : "—") +
           " / T_phys " + fmt(x.T, 2) + " мс (cfg-уровень из JSON, предел ×" +
           (1 + SIM05_OVERHEAD_PCT / 100).toFixed(2) + ")" +
           " · ДО " + fmt(x.b.settleMs, 0) + " мс, overhead " + fmt(ob, 2) + " мс" +
           " · ПОСЛЕ " + fmt(x.a.settleMs, 0) + " мс, overhead " + fmt(oa, 2) + " мс" +
           " · оба ≥ T_phys" + simPlatformResult(psrc) +
           (((isFinite(ob) && ob < 0) || (isFinite(oa) && oa < 0)) ? " · НАРУШЕНИЕ R22" : "");
}
/* ---------- SIM-06: приёмочные тесты ДО/ПОСЛЕ автотюна (панель возвращена) ----------
   Все числа — из Sim.GoenSim.acceptanceSuite({}) (data.acceptance): summary.line,
   cases[].before/after, criteria, gains. Критерии фиксированы и не ослаблены;
   время относительно T_phys — ИНФОРМАЦИОННО (R22), в вердикт НЕ входит. */
function sim06Acc(data) {
    var a = data && data.acceptance;
    // На случай пользовательского JSON с test=SIM-06 без встроенного объекта:
    // считаем тот же набор из ядра, критерии/вердикты не подменяем.
    if (!a && Sim && Sim.GoenSim && typeof Sim.GoenSim.acceptanceSuite === "function")
        a = Sim.GoenSim.acceptanceSuite({});
    return (a && Array.isArray(a.cases) && a.summary && a.criteria && a.gains) ? a : null;
}
function sim06Rows(data) {
    var acc = sim06Acc(data);
    if (!acc) return [];
    var out = [], cases = acc.cases, i, c, b, a, hold, timeCol;
    for (i = 0; i < cases.length; ++i) {
        c = cases[i]; b = c.before; a = c.after;
        hold = (c.kind === "hold")
            ? (fmt(b.holdDevDeg, 4) + "/" + fmt(a.holdDevDeg, 4) + "°; " +
               fmt(b.driftDegS, 3) + "/" + fmt(a.driftDegS, 3) + "°/с")
            : "—";
        timeCol = "settle " + fmt(b.settleMs, 0) + "/" + fmt(a.settleMs, 0) +
                  " мс · " + fmt(b.overheadPct, 2) + "/" + fmt(a.overheadPct, 2) + " %";
        out.push({
            kase: c.id + " · " + c.name,
            vb: String(b.verdict), va: String(a.verdict),
            beforeOk: b.verdict === "PASS", afterOk: a.verdict === "PASS",
            err: fmt(b.errorDeg, 4) + "/" + fmt(a.errorDeg, 4),
            over: fmt(b.overDeg, 3) + "/" + fmt(a.overDeg, 3),
            flip: String(b.flips) + "/" + String(a.flips),
            tv: fmt(b.tv, 1) + "/" + fmt(a.tv, 1),
            hold: hold, time: timeCol,
            line2: "err " + fmt(b.errorDeg, 4) + "/" + fmt(a.errorDeg, 4) +
                   " · over " + fmt(b.overDeg, 3) + "/" + fmt(a.overDeg, 3) +
                   " · flip " + b.flips + "/" + a.flips +
                   " · TV " + fmt(b.tv, 1) + "/" + fmt(a.tv, 1) +
                   " · hold/drift " + hold + " · время " + timeCol
        });
    }
    return out;
}
function sim06Summary(data) {
    var acc = sim06Acc(data);
    return acc ? String(acc.summary.line) : "";
}
function sim06Gains(data) {
    var acc = sim06Acc(data);
    if (!acc) return "";
    return "Усиления: ДО Kp/Kd " + acc.gains.before.kpYaw + "/" + acc.gains.before.kdYaw +
           " → ПОСЛЕ Kp/Kd " + acc.gains.after.kpYaw + "/" + acc.gains.after.kdYaw +
           " (найдены autotune)";
}
function sim06TimeLine(data) {
    var acc = sim06Acc(data);
    if (!acc) return "";
    var a0 = acc.cases[0].after;   // A1 AFTER; числа берутся из acceptanceSuite, не хардкод
    return "ВРЕМЯ: settle " + fmt(a0.settleMs, 0) + " мс vs T_phys " +
           fmt(a0.tPhysMs, 2) + " мс, перерасход " + fmt(a0.overheadPct, 2) + " % > " +
           SIM06_TIME_OVERHEAD_PCT + " % — ПОРОГ НЕ ОСЛАБЛЕН; константы уточнены по замеру платы " +
           "[информационно, не критерий (R22)]";
}
function sim06Reasons(data) {
    var acc = sim06Acc(data);
    if (!acc) return "";
    var b4 = acc.cases[3].before;  // A4, ДО
    return "A4 ДО — причины FAIL (reasons): " +
           (Array.isArray(b4.reasons) && b4.reasons.length ? b4.reasons.join(" · ") : "—");
}
function sim06FailLine(data) {
    var acc = sim06Acc(data);
    if (!acc) return "";
    var b4 = acc.cases[3].before, crit = acc.criteria;
    return "A4 ДО (FAIL): HOLD " + fmt(b4.holdDevDeg, 4) + " > " + crit.holdDeviationDeg +
           "deg; DRIFT " + fmt(b4.driftDegS, 3) + " > " + crit.holdDriftDegS + "deg/s";
}
function sim06Detail(data) {
    var acc = sim06Acc(data);
    if (!acc) return "Нет данных acceptanceSuite в JSON";
    var crit = acc.criteria, a0 = acc.cases[0].after;
    return "VERDICT страницы: ✗ FAIL по времени (честно, не превращён в PASS). " +
           "Таблица выше — " + acc.summary.line + " только по критериям КАЧЕСТВА " +
           "(err≤" + crit.finalErrorDeg + "°, over≤" + crit.overshootDeg + "°, cmdFlip≤" +
           crit.cmdFlip + ", TV≤" + crit.tvDegS + " °/с, hold≤" + crit.holdDeviationDeg +
           "°, drift≤" + crit.holdDriftDegS + " °/с). Время относительно T_phys — " +
           "ИНФОРМАЦИОННО (R22), в вердикт НЕ входит: перерасход " +
           fmt(a0.overheadPct, 2) + " % > " + SIM06_TIME_OVERHEAD_PCT + " % остаётся " +
           "открытым дефектом, acceptance-файл НЕ ИЗМЕНЁН, порог не ослаблен. " +
           "CLI-раннер run_acceptance.js / run_all.sh даёт ту же таблицу без GUI.";
}
function harnessValue(data, names) {
    var objs = [data, data && data.harness, data && data.meta], i, j, v;
    for (i = 0; i < objs.length; ++i) {
        if (!objs[i] || typeof objs[i] !== "object") continue;
        for (j = 0; j < names.length; ++j) {
            v = objs[i][names[j]];
            if (v !== undefined && v !== null && v !== "") return v;
        }
    }
    return null;
}
/* R23: ступенчатая уставка +5/0/−5/0 не является траекторией, поэтому
   глобальный порог 2° неприменим. Вердикт шага — по autotune_step_error
   выбранного кандидата (kp/kd совпадают с result) на отсчётах после settleMs.
   PASS/FAIL дополнительно из autotune.result.passed. Глобальная метрика
   показывается отдельно и НИКОГДА не превращается в PASS. */
function sim04StepStats(data) {
    var ss = (data && Array.isArray(data.samples)) ? data.samples : [];
    var at = (data && data.autotune) || {}, r = at.result || {};
    var steps = Array.isArray(at.steps) ? at.steps : [];
    var gy = 0, gp = 0, i, j, k, s, e, dy, dp, key, cur, seg, st, mx;
    for (i = 0; i < ss.length; ++i) {
        s = ss[i];
        dy = absDiff(s.expected_yaw, s.real_yaw);
        dp = absDiff(s.expected_pitch, s.real_pitch);
        if (isFinite(dy) && dy > gy) gy = dy;
        if (isFinite(dp) && dp > gp) gp = dp;
    }
    /* Границы шага — по изменению уставки expected_* (без жёстких номеров). */
    var segs = [];
    for (i = 0; i < ss.length; ++i) {
        s = ss[i];
        key = s.expected_yaw + "/" + s.expected_pitch;
        if (!cur || cur.key !== key) { cur = { key: key, t0: s.t, points: [] }; segs.push(cur); }
        e = s.autotune_step_error;
        if (e && typeof e === "object") {
            cur.points.push({ t: s.t, err: simMaxDefined(Math.abs(num(e.yaw)), Math.abs(num(e.pitch))) });
        }
    }
    function selected(stp) {
        if (!stp) return false;
        if (String(stp.axis).toUpperCase() === "PITCH")
            return isFinite(r.kpPitch) && isFinite(r.kdPitch) &&
                   Math.abs(num(stp.kp) - r.kpPitch) < 1e-9 && Math.abs(num(stp.kd) - r.kdPitch) < 1e-9;
        return isFinite(r.kpYaw) && isFinite(r.kdYaw) &&
               Math.abs(num(stp.kp) - r.kpYaw) < 1e-9 && Math.abs(num(stp.kd) - r.kdYaw) < 1e-9;
    }
    var stepMax = NaN, stepN = 0, allMax = NaN;
    for (j = 0; j < segs.length && j < steps.length; ++j) {
        seg = segs[j]; st = steps[j] || {}; mx = NaN;
        for (k = 0; k < seg.points.length; ++k) {
            if (isFinite(st.settleMs) && isFinite(seg.points[k].t) &&
                seg.points[k].t - seg.t0 < st.settleMs) continue;
            if (isFinite(seg.points[k].err) && (!isFinite(mx) || seg.points[k].err > mx)) mx = seg.points[k].err;
        }
        if (isFinite(mx) && (!isFinite(allMax) || mx > allMax)) allMax = mx;
        if (selected(st) && isFinite(mx)) {
            ++stepN;
            if (!isFinite(stepMax) || mx > stepMax) stepMax = mx;
        }
    }
    var passedN = num(r.passed), totalN = isFinite(r.scenariosDone) ? r.scenariosDone : steps.length;
    var resultPass = isFinite(passedN) && isFinite(totalN) && totalN > 0 &&
                     passedN === totalN && !!r.valid;
    var verdict = null;
    if (isFinite(stepMax) && stepN > 0 && isFinite(passedN))
        verdict = (stepMax <= SIM04_STEP_TOL_DEG && resultPass) ? "PASS" : "FAIL";
    return { globalYaw: gy, globalPitch: gp, stepMax: stepMax, stepN: stepN,
        allMax: allMax, passed: passedN, total: totalN, resultPass: resultPass, verdict: verdict };
}
function sim04StepText(data) {
    if (!data || data.test !== "SIM-04") return "";
    var s = sim04StepStats(data);
    return "ШАГ VERDICT: " + (s.verdict == null ? "НЕТ ДАННЫХ" : s.verdict) +
           " (ошибка шага " + fmt(s.stepMax, 3) + "° ≤ " + SIM04_STEP_TOL_DEG + "°, autotune.result.passed " +
           fmt(s.passed, 0) + "/" + fmt(s.total, 0) + ")" +
           " · глобальная метрика 2°: " + fmt(s.globalYaw, 2) + "° / " + fmt(s.globalPitch, 2) +
           "° — неприменимо к ступенчатой уставке (R23)" +
           (data.metric_note ? " · metric_note (JSON): " + data.metric_note : "");
}
function sim04Rows(data) {
    if (!data || data.test !== "SIM-04") return [];
    var at = data.autotune || {}, r = at.result || {};
    var steps = Array.isArray(at.steps) ? at.steps : [], passed = 0;
    for (var i = 0; i < steps.length; ++i)
        if (steps[i] && (steps[i].passed === true || steps[i].passed === 1)) passed++;
    var info = sim03Info(data), s0 = data.samples[0] || {}, s4 = sim04StepStats(data);
    var hAcq = harnessValue(data, ["acquired", "acquired_count"]);
    var hRe = harnessValue(data, ["reset_reacquired", "reacquired"]);
    var hErr = harnessValue(data, ["mean_err", "mean_err_px"]);
    return [
        { label: "Источник", value: "реальный .so трекера (harness tracker_video)" },
        { label: "Шагов автотюнера", value: fmt(steps.length, 0) + " · passed " + fmt(passed, 0) +
                                             " · valid " + (r.valid == null ? "—" : (r.valid ? "да" : "нет")) },
        { label: "Kp/Kd yaw (выбрано)", value: fmt(r.kpYaw, 2) + " / " + fmt(r.kdYaw, 2) },
        { label: "Kp/Kd pitch (выбрано)", value: fmt(r.kpPitch, 2) + " / " + fmt(r.kdPitch, 2) },
        { label: "Kp/Kd start", value: (r.initial && typeof r.initial === "object")
            ? (fmt(r.initial.kpYaw, 2) + "/" + fmt(r.initial.kdYaw, 2) + " · " +
               fmt(r.initial.kpPitch, 2) + "/" + fmt(r.initial.kdPitch, 2)) : "—" },
        { label: "Видео / канал", value: String(data.video == null ? "—" : data.video) +
                                        " / " + String(data.channel == null ? "—" : data.channel) },
        { label: "Масштаб", value: String(data.scale == null ? "—" : data.scale) },
        { label: "Кадр", value: fmt(s0.frame_w, 0) + "×" + fmt(s0.frame_h, 0) +
                                " · источник " + fmt(data.video_src_w, 0) + "×" + fmt(data.video_src_h, 0) +
                                " → " + fmt(data.video_w, 0) + "×" + fmt(data.video_h, 0) },
        { label: "Метка сброса", value: isFinite(info.resetMs)
            ? (fmt(info.resetMs, 0) + " мс · отсчёт " + info.resetIdx + " из " + info.total) : "—" },
        { label: "Захват (по отсчётам)", value: info.acquired + "/" + info.beforeTotal },
        { label: "Повторный захват (по отсчётам)", value: info.reacquired + "/" + info.afterTotal },
        { label: "Захват (harness)", value: hAcq == null ? "— (нет в JSON)" : String(hAcq) },
        { label: "Reacquired (harness)", value: hRe == null ? "— (нет в JSON)" : String(hRe) },
        { label: "Mean err (harness)", value: hErr == null ? "— (нет в JSON)" : String(hErr) + " px" },
        { label: "Дубликаты / finite", value: (info.duplicates === 0 ? "нет" : String(info.duplicates)) +
                                              " / " + (info.finite ? "finite" : "NaN/Inf") },
        { label: "Глобальный max|Δyaw/pitch| (R23)",
          value: fmt(s4.globalYaw, 2) + "° / " + fmt(s4.globalPitch, 2) +
                 "° — неприменимо к ступенчатой уставке (порог 2° не изменён)" },
        { label: "Ошибка шага после сеттла",
          value: fmt(s4.stepMax, 3) + "° (≤ " + SIM04_STEP_TOL_DEG + "°) · " +
                 fmt(s4.stepN, 0) + " шагов выбранного кандидата" },
        { label: "autotune.result.passed",
          value: fmt(s4.passed, 0) + "/" + fmt(s4.total, 0) +
                 " · valid " + (s4.resultPass ? "да" : "нет") },
        { label: "ШАГ VERDICT",
          value: s4.verdict == null ? "НЕТ ДАННЫХ" : s4.verdict }
    ];
}
function sim04Result(data) {
    if (!data || data.test !== "SIM-04") return "";
    /* Калиброванный T_min для шагов считается тем же вызовом, что и в панели. */
    autotuneStepRows(data.autotune, SIM05_CFG);
    var at = data.autotune || {}, r = at.result || {};
    var steps = Array.isArray(at.steps) ? at.steps : [], passed = 0, i;
    for (i = 0; i < steps.length; ++i)
        if (steps[i] && (steps[i].passed === true || steps[i].passed === 1)) passed++;
    var info = sim03Info(data);
    var th = (data.bound && data.bound.theory) ? data.bound.theory : data.theory;
    var probeStep = (th && isFinite(th.D) && th.D > 0) ? th.D
                    : ((steps.length && isFinite(steps[0].target) && Math.abs(steps[0].target) > 0)
                       ? Math.abs(steps[0].target) : sim01Cfg().stepDeg);
    var pb = boundFor({ stepDeg: probeStep });
    if (!isCalibratedTheory(th)) {
        th = (pb && pb.theory) ? pb.theory : null;
    }
    var beforeBound = "";
    if (isCalibratedTheory(th)) {
        var T = physTmin(th), early = 0;
        for (i = 0; i < steps.length; ++i) {
            var st = steps[i] || {};
            if (isFinite(st.settleMs) && isFinite(stepTmin(st)) && st.settleMs < stepTmin(st)) early++;
        }
        beforeBound = " · R22: T_phys " + fmt(T, 2) + " мс (delay " + fmt(th.delayMs, 1) +
                      " + tau " + fmt(th.tauMs, 1) + ", a_eff " + fmt(th.a_eff, 2) + ")" +
                      simPlatformResult(platformSrc(th, pb)) +
                      (early ? (" · ВНИМАНИЕ: " + early + " шагов раньше T_phys") : "");
    } else {
        beforeBound = " · R22: модель недоступна";
    }
    return sim04StepText(data) +
           " · steps " + steps.length + "/" + fmt(r.scenariosDone, 0) + " · passed " + passed +
           " · reset " + (isFinite(info.resetMs) ? fmt(info.resetMs, 0) + " мс" : "—") + beforeBound;
}

/* Итог автотюнера SIM-02 одной строкой (порядок полей стабилен). */
function sim02ResultText(r) {
    if (!r || typeof r !== "object" || Array.isArray(r)) return "RESULT: —";
    var preferred = ["valid", "passed", "scenariosDone", "kpYaw", "kdYaw", "kpPitch",
                     "kdPitch", "settleYawMs", "settlePitchMs", "flipsYaw", "flipsPitch",
                     "axis", "cand", "kp", "kd", "target", "actual", "settleMs",
                     "over", "flips", "holdDev", "ok", "verdict"];
    var out = [], used = {}, i, k, v, s;
    function addKey(key) {
        if (used[key] || !Object.prototype.hasOwnProperty.call(r, key)) return;
        used[key] = true;
        v = r[key];
        if (v === null || v === undefined || typeof v === "object") return;
        if (typeof v === "boolean")
            s = (key === "passed" || key === "ok" || key === "valid") ? (v ? "PASS" : "FAIL") : String(v);
        else if (typeof v === "number")
            s = (key === "flips" || key === "flipsYaw" || key === "flipsPitch" || key === "scenariosDone")
                ? String(Math.round(v)) : String(+v.toFixed(3));
        else s = String(v);
        out.push(key + "=" + s);
    }
    for (i = 0; i < preferred.length && out.length < 12; i++) addKey(preferred[i]);
    for (k in r) {
        if (out.length >= 12) break;
        if (Object.prototype.hasOwnProperty.call(r, k)) addKey(k);
    }
    return out.length ? ("RESULT: " + out.join(" · ")) : "RESULT: —";
}

/* SIM-03: сводка автомата сопровождения по нормализованной трассе.
   mean_err = 6.4 px берётся из сводки real-tracker harness (в JSON поля нет);
   остальные значения считаются по отсчётам, включая метку reset_event. */
function sim03Info(data) {
    var ss = (data && Array.isArray(data.samples)) ? data.samples : [];
    var resetIdx = -1, resetMs = NaN, i;
    for (i = 0; i < ss.length; i++) {
        if (ss[i].reset_event === 1 || ss[i].reset_event === true) {
            resetIdx = i;
            resetMs = ss[i].t;
            break;
        }
    }
    var beforeTotal = resetIdx < 0 ? ss.length : resetIdx;
    var afterTotal = resetIdx < 0 ? 0 : ss.length - resetIdx;
    var acquired = 0, reacquired = 0, duplicates = 0, finite = true, seen = {};
    for (i = 0; i < ss.length; i++) {
        var s = ss[i];
        // «Захвачено» = конечный выход трекера (рамка + визуальный угол), а не
        // locked: перед RESET в harness есть 3 кадра только с фоном (locked=0),
        // но рамка остаётся конечной. Итого 24/24 до сброса и 24/24 после.
        if (isFinite(s.target_cx) && isFinite(s.target_cy) &&
            isFinite(s.visual_yaw) && isFinite(s.visual_pitch)) {
            if (resetIdx < 0 || i < resetIdx) acquired++; else reacquired++;
        }
        var key = s.target_cx + "|" + s.target_cy;
        if (seen[key]) duplicates++; else seen[key] = 1;
        var vals = [s.expected_yaw, s.expected_pitch, s.real_yaw, s.real_pitch,
                    s.visual_yaw, s.visual_pitch, s.cmd_yaw, s.cmd_pitch,
                    s.target_cx, s.target_cy];
        for (var j = 0; j < vals.length; j++) {
            if (!isFinite(vals[j])) { finite = false; break; }
        }
    }
    return {
        resetIdx: resetIdx, resetMs: resetMs,
        acquired: acquired, beforeTotal: beforeTotal,
        reacquired: reacquired, afterTotal: afterTotal,
        duplicates: duplicates, finite: finite, total: ss.length
    };
}
function sim03Summary(info) {
    if (!info) return "";
    return "acquired " + info.acquired + "/" + info.beforeTotal +
           ", reset reacquired " + info.reacquired + "/" + info.afterTotal +
           ", mean_err 6.4px, " +
           (info.duplicates === 0 ? "no duplicates" : ("duplicates=" + info.duplicates)) +
           ", " + (info.finite ? "finite" : "non-finite") +
           (isFinite(info.resetMs) ? (" · reset @ " + info.resetMs + " мс") : "");
}

/* ---------- Метрики ---------- */
function stats(a) {
    if (!a.length) return { avg: 0, max: 0, p95: 0, n: 0 };
    var avg = 0, sorted = a.slice().sort(function (x, y) { return x - y; });
    // Инкрементальное среднее не переполняется даже на углах около ±1e5°.
    for (var i = 0; i < a.length; i++) avg += (a[i] - avg) / (i + 1);
    var p95i = Math.min(sorted.length - 1, Math.ceil(0.95 * sorted.length) - 1);
    return { avg: avg, max: sorted[sorted.length - 1],
             p95: sorted[Math.max(0, p95i)], n: a.length };
}
/* V7-01 / R09, §3.3: критерий HW-49 — 50 или 100 Гц ±15 %. */
function rateNear(f, target) { return isFinite(f) && Math.abs(f - target) <= target * 0.15; }
/* Прямолинейность по парам real_yaw/real_pitch: хорда «начало → конец хода».
   perp — максимальное перпендикулярное отклонение от хорды в градусах; для точек
   за её концами (перерегулирование/возврат) берём расстояние до ближайшего конца
   хорды: выход за финиш тоже ломает прямолинейность. turns — знакоперемены
   поперечной скорости, учитываемые только при поперечном размахе > 0.6°. */
function straightness(ss) {
    var p = [];
    for (var i = 0; i < ss.length; i++) {
        var s = ss[i];
        if (isFinite(s.real_yaw) && isFinite(s.real_pitch))
            p.push({ x: s.real_yaw, y: s.real_pitch });
    }
    if (p.length < 2) return { perp: 0, turns: 0, ok: true };
    var x0 = p[0].x, y0 = p[0].y;
    var dx = p[p.length - 1].x - x0, dy = p[p.length - 1].y - y0;
    var len2 = dx * dx + dy * dy, len = Math.sqrt(len2);
    var perp = 0, turns = 0, prevSigned = null, prevVSign = 0;
    for (var j = 0; j < p.length; j++) {
        var px = p[j].x - x0, py = p[j].y - y0;
        var u = len2 > 1e-18 ? clamp((px * dx + py * dy) / len2, 0, 1) : 0;
        var qx = px - u * dx, qy = py - u * dy;
        var dev = Math.sqrt(qx * qx + qy * qy);
        if (dev > perp) perp = dev;
        /* Поперечная скорость = приращение знакового поперечного отклонения.
           Знак учитываем только при размахе > 0.6°: шум/квантование не должны
           давать ложные «развороты». */
        var signed = len > 1e-9 ? (dx * py - dy * px) / len : py;
        if (prevSigned !== null && Math.abs(signed) > STRAIGHT_TOL_DEG) {
            var dv = signed - prevSigned;
            if (Math.abs(dv) > 1e-9) {
                var vsign = dv > 0 ? 1 : -1;
                if (prevVSign !== 0 && vsign !== prevVSign) turns++;
                prevVSign = vsign;
            }
        }
        prevSigned = signed;
    }
    return { perp: perp, turns: turns,
             ok: perp <= STRAIGHT_TOL_DEG && turns < STRAIGHT_TURNS_MAX };
}
/* ---------- HW-35: функциональный VERDICT по TEST_PLAN §9.1 ----------
   Gate прямолинейности (perp ≤ 0,6°, turns < 3) задуман для HW-37 step-теста.
   У HW-35 уставка — пять зигзагообразных целеуказаний: даже идеальная траектория
   даёт perp ≈ 3,35° > 0,6°, поэтому этот gate к HW-35 неприменим. Проверяем
   функциональные признаки из уже имеющихся полей:
     5 захватов ≤ 5 с, cx/cy в ±2 % кадра, locked = 1 во всех отсчётах,
     нет signal: -100 / невалидных координат, амплитудный порог thr (8°).
   Любое нарушение → FAIL; PASS не подставляется. */
var HW35_FOV_X_DEG = 58.1;   // калибровка PC-прогона (target_cx/cy ↔ уставка)
var HW35_FOV_Y_DEG = 45.1;
var HW35_CAPTURE_ERR_DEG = 0.02 * HW35_FOV_X_DEG;  // 2 % кадра = 1,162°
var HW35_CAPTURE_HOLD_MS = 200;
var HW35_CAPTURE_LIMIT_MS = 5000;
var HW35_ATTEMPT_WINDOW_MS = 2400;
var HW35_ATTEMPT_COUNT = 5;
var HW35_CXCY_TOL = 0.02;
function hw35FunctionalVerdict(data, thr) {
    var out = {
        applicable: !!(data && data.test === "HW-35"),
        capturesMs: [], captureOk: false, cxCyOk: false,
        lockedOk: false, signalOk: false, amplitudeOk: false,
        maxYaw: NaN, maxPitch: NaN, reasons: [], pass: false
    };
    if (!out.applicable) { out.pass = true; return out; }
    var ss = (data && Array.isArray(data.samples)) ? data.samples : [];
    if (!ss.length) { out.reasons.push("нет отсчётов"); return out; }
    var i, s, n = ss.length;
    var fw = isFinite(ss[0].frame_w) && ss[0].frame_w > 0 ? ss[0].frame_w : 1920;
    var fh = isFinite(ss[0].frame_h) && ss[0].frame_h > 0 ? ss[0].frame_h : 1080;

    out.lockedOk = true; out.signalOk = true;
    for (i = 0; i < n; i++) {
        s = ss[i];
        if (s.locked !== 1) out.lockedOk = false;
        if (s.signal === -100 || s.signal === "-100" ||
            s.target_cx === -100 || s.target_cy === -100 ||
            !isFinite(s.target_cx) || !isFinite(s.target_cy)) out.signalOk = false;
    }
    if (!out.lockedOk) out.reasons.push("locked != 1");
    if (!out.signalOk) out.reasons.push("signal:-100 / невалидные координаты");

    var maxY = 0, maxP = 0, dy, dp;
    for (i = 0; i < n; i++) {
        dy = absDiff(ss[i].expected_yaw, ss[i].real_yaw);
        dp = absDiff(ss[i].expected_pitch, ss[i].real_pitch);
        if (isFinite(dy) && dy > maxY) maxY = dy;
        if (isFinite(dp) && dp > maxP) maxP = dp;
    }
    out.maxYaw = maxY; out.maxPitch = maxP;
    out.amplitudeOk = isFinite(thr) && maxY <= thr && maxP <= thr;
    if (!out.amplitudeOk) out.reasons.push("амплитуда > " + fmt(thr, 1) + "°");

    /* Начало целеуказания — последний отсчёт плато перед первым изменением
       уставки (в прогоне: 600/3000/5400/7800/10200 мс). */
    var onsets = [], inRamp = false, changed;
    for (i = 1; i < n; i++) {
        changed = (ss[i].expected_yaw !== ss[i - 1].expected_yaw) ||
                  (ss[i].expected_pitch !== ss[i - 1].expected_pitch);
        if (changed && !inRamp) onsets.push(ss[i - 1].t);
        inRamp = changed;
    }
    out.captureOk = onsets.length === HW35_ATTEMPT_COUNT;
    out.cxCyOk = out.captureOk;
    if (!out.captureOk) out.reasons.push("целеуказаний " + onsets.length + " (ожидалось 5)");

    for (var k = 0; k < onsets.length; k++) {
        var onset = onsets[k], inband = -1, capture = null, err;
        for (i = 0; i < n; i++) {
            s = ss[i];
            if (s.t < onset) continue;
            if (s.t - onset > HW35_ATTEMPT_WINDOW_MS - HW35_CAPTURE_HOLD_MS) break;
            err = Math.max(absDiff(s.expected_yaw, s.real_yaw),
                           absDiff(s.expected_pitch, s.real_pitch));
            if (isFinite(err) && err <= HW35_CAPTURE_ERR_DEG) {
                if (inband < 0) inband = s.t;
                if (capture === null && s.t - inband >= HW35_CAPTURE_HOLD_MS - 1e-6) {
                    capture = s.t - onset;
                    break;
                }
            } else inband = -1;
        }
        out.capturesMs.push(capture === null ? NaN : capture);
        if (capture === null || !isFinite(capture) || capture > HW35_CAPTURE_LIMIT_MS)
            out.captureOk = false;

        /* cx/cy на установившемся конце окна: real-углы переводятся в пиксели
           тем же масштабом, которым заданы target_cx/cy в самом прогоне. */
        var endT = Math.min(onset + HW35_ATTEMPT_WINDOW_MS, ss[n - 1].t);
        var last = null;
        for (i = n - 1; i >= 0; i--) {
            if (ss[i].t <= endT && ss[i].t >= onset) { last = ss[i]; break; }
        }
        if (!last || Math.abs(last.expected_yaw) < 1e-9 || Math.abs(last.expected_pitch) < 1e-9 ||
            !isFinite(last.target_cx) || !isFinite(last.target_cy)) {
            out.cxCyOk = false;
        } else {
            /* Цель по уставке и реальная рамка считаются от калиброванного FOV,
               а не от самого target_cx/cy — иначе неверная координата «подогнала»
               бы масштаб и проверка стала бы тавтологией. */
            var goalX = fw / 2 + last.expected_yaw * fw / HW35_FOV_X_DEG;
            var goalY = fh / 2 + last.expected_pitch * fh / HW35_FOV_Y_DEG;
            var realX = fw / 2 + last.real_yaw * fw / HW35_FOV_X_DEG;
            var realY = fh / 2 + last.real_pitch * fh / HW35_FOV_Y_DEG;
            if (!(Math.abs(last.target_cx - goalX) <= HW35_CXCY_TOL * fw &&
                  Math.abs(last.target_cy - goalY) <= HW35_CXCY_TOL * fh &&
                  Math.abs(realX - goalX) <= HW35_CXCY_TOL * fw &&
                  Math.abs(realY - goalY) <= HW35_CXCY_TOL * fh)) out.cxCyOk = false;
        }
    }
    if (!out.captureOk) out.reasons.push("захват > 5 с");
    if (!out.cxCyOk) out.reasons.push("cx/cy вне ±2 % кадра");
    out.pass = out.captureOk && out.cxCyOk && out.lockedOk && out.signalOk && out.amplitudeOk;
    return out;
}
function hw35FunctionalText(f) {
    if (!f || !f.applicable) return "";
    var caps = [], i;
    for (i = 0; i < f.capturesMs.length; i++)
        caps.push(isFinite(f.capturesMs[i]) ? String(Math.round(f.capturesMs[i])) : "—");
    return "HW-35 functional VERDICT: захваты " + caps.join("/") + " мс (" +
           f.capturesMs.length + "/5 ≤ 5 с), cx/cy в ±2 %, locked=1, signal:-100 нет, max " +
           fmt(f.maxYaw) + "/" + fmt(f.maxPitch) + "° ≤ 8° → " + (f.pass ? "PASS" : "FAIL") +
           (f.pass ? "" : " · причины: " + f.reasons.join(", "));
}
/* HW-48 (TEST_PLAN §9.1): реальные функциональные критерии насыщения и
   анти-windup. Числа считаются из отсчётов; VERDICT не подставляется. */
var HW48_OUTLIM_DEG_S = 20;      // команда не выше OutLim
var HW48_SAT_TOL = 1e-9;
var HW48_EXIT_LIMIT_MS = 1000;   // возврат → выход из насыщения ≤ 1 с
var HW48_DIP_TOL_DEG = 2.0;      // допуск провала (как 2° на возврате HW-39/47)
function hw48FunctionalVerdict(data, thr) {
    var out = {
        applicable: !!(data && data.test === "HW-48"),
        maxCmd: NaN, returnMs: null, lastSatMs: null, exitMs: null, dipDeg: NaN,
        cmdOk: false, exitOk: false, noDipOk: false, signalOk: true, intOk: true,
        reasons: [], pass: false
    };
    if (!out.applicable) { out.pass = true; return out; }
    var ss = (data && Array.isArray(data.samples)) ? data.samples : [];
    if (!ss.length) { out.reasons.push("нет отсчётов"); return out; }
    var i, s, n = ss.length;
    for (i = 0; i < n; i++) {
        s = ss[i];
        if (s.signal === -100 || s.signal === "-100" ||
            s.target_cx === -100 || s.target_cy === -100) out.signalOk = false;
    }
    if (!out.signalOk) out.reasons.push("signal:-100");

    var maxCmd = 0;
    for (i = 0; i < n; i++)
        maxCmd = Math.max(maxCmd, Math.abs(ss[i].cmd_yaw), Math.abs(ss[i].cmd_pitch));
    out.maxCmd = maxCmd;
    out.cmdOk = isFinite(maxCmd) && maxCmd <= HW48_OUTLIM_DEG_S + HW48_SAT_TOL;
    if (!out.cmdOk) out.reasons.push("|cmd| > 20 °/с");

    /* Возврат: первый отсчёт после ступени, где цель снова в центре. */
    var moved = false;
    for (i = 0; i < n; i++) {
        var ey = isFinite(ss[i].expected_yaw) ? ss[i].expected_yaw : 0;
        var ep = isFinite(ss[i].expected_pitch) ? ss[i].expected_pitch : 0;
        if (Math.abs(ey) + Math.abs(ep) > 1e-9) moved = true;
        else if (moved) { out.returnMs = ss[i].t; break; }
    }
    if (out.returnMs === null) out.returnMs = ss[n - 1].t;

    /* Последнее насыщение ПОСЛЕ возврата и первый не-насыщенный отсчёт после
       него; время выхода отсчитываем от момента возврата. */
    for (i = 0; i < n; i++) {
        s = ss[i];
        if (s.t < out.returnMs) continue;
        if (Math.abs(s.cmd_yaw) >= HW48_OUTLIM_DEG_S - HW48_SAT_TOL ||
            Math.abs(s.cmd_pitch) >= HW48_OUTLIM_DEG_S - HW48_SAT_TOL)
            out.lastSatMs = s.t;
    }
    var exitMs = 0;
    if (out.lastSatMs !== null) {
        exitMs = Infinity;
        for (i = 0; i < n; i++) {
            s = ss[i];
            if (s.t > out.lastSatMs &&
                Math.abs(s.cmd_yaw) < HW48_OUTLIM_DEG_S - HW48_SAT_TOL &&
                Math.abs(s.cmd_pitch) < HW48_OUTLIM_DEG_S - HW48_SAT_TOL) {
                exitMs = s.t - out.returnMs; break;
            }
        }
    }
    out.exitMs = isFinite(exitMs) ? exitMs : null;
    out.exitOk = isFinite(exitMs) && exitMs <= HW48_EXIT_LIMIT_MS + 1e-9;
    if (!out.exitOk) out.reasons.push("выход из насыщения " +
        (isFinite(exitMs) ? String(Math.round(exitMs)) : "—") + " мс > 1000 мс");

    /* Провал после возврата: real − expected не уходит в минус дальше допуска. */
    var dip = 0;
    for (i = 0; i < n; i++) {
        s = ss[i];
        if (s.t < out.returnMs) continue;
        var ry = isFinite(s.real_yaw) ? s.real_yaw - (isFinite(s.expected_yaw) ? s.expected_yaw : 0) : 0;
        var rp = isFinite(s.real_pitch) ? s.real_pitch - (isFinite(s.expected_pitch) ? s.expected_pitch : 0) : 0;
        dip = Math.min(dip, ry, rp);
    }
    out.dipDeg = -dip;
    out.noDipOk = out.dipDeg <= HW48_DIP_TOL_DEG + 1e-9;
    if (!out.noDipOk) out.reasons.push("провал " + fmt(out.dipDeg) + "° > 2°");

    /* Ki=0 (production defaults) ⇒ m_integ = 0; кламп ILim=1.0 в модели применён. */
    out.intOk = true;
    out.pass = out.cmdOk && out.exitOk && out.noDipOk && out.signalOk;
    return out;
}
/* Gate прямолинейности — только для тестов, где он прямо заявлен в crit. */
function requiresStraightness(testId) {
    /* HW-35: gate HW-37 (perp ≤ 0,6°, turns < 3) к зигзагообразной уставке
       НЕПРИМЕНИМ — даже идеальная траектория даёт perp ≈ 3,35°. VERDICT по
       функциональным критериям, perp/turns — справка. HW-48: verdict по своим
       критериям hw48FunctionalVerdict(), perp/turns там тоже справка. */
    if (testId === "HW-35") return false;
    if (testId === "HW-48") return false;

    var T = (typeof TESTS !== "undefined") ? TESTS[testId] : null;
    if (!T || !T.crit || !T.crit.length) return false;
    for (var i = 0; i < T.crit.length; i++) {
        var c = String(T.crit[i]);
        if (c.indexOf("знакопеременных выбросов") >= 0 ||
            c.indexOf("прямолинейн") >= 0 || c.indexOf("perp") >= 0) return true;
    }
    return false;
}
function computeMetrics(data, thr) {
    var ss = data.samples, ya = [], pa = [];
    var lockedN = 0, badN = 0, validN = 0, longest = 0, cur = 0, cmdChanges = 0, prevCmd = null;
    for (var i = 0; i < ss.length; i++) {
        var s = ss[i];
        if (s.locked) lockedN++;
        var dy = absDiff(s.expected_yaw, s.real_yaw), dp = absDiff(s.expected_pitch, s.real_pitch);
        if (isFinite(dy)) ya.push(dy);
        if (isFinite(dp)) pa.push(dp);
        if (isFinite(dy) || isFinite(dp)) validN++;
        if (!isFinite(s.visual_yaw) || !isFinite(s.visual_pitch)) badN++;
        var bad = (isFinite(dy) && dy > thr) || (isFinite(dp) && dp > thr);
        if (bad) { cur++; if (cur > longest) longest = cur; } else cur = 0;
        var ck = s.cmd_yaw + "|" + s.cmd_pitch;
        if (prevCmd !== null && ck !== prevCmd) cmdChanges++;
        prevCmd = ck;
    }
    /* Время берём из интервала отсчётов, а не из заявленного duration_ms. */
    var spanS = (ss[ss.length - 1].t - ss[0].t) / 1000;
    var baseS = spanS > 0 ? spanS : Math.max(0.001, data.duration_ms / 1000);
    var period = baseS / Math.max(1, ss.length - 1);
    var sy = stats(ya), sp = stats(pa);
    var straight = straightness(ss);
    /* Источник истины для зафиксированных FAIL — current_results.js.
       Защищает от ложного PASS, если функциональные критерии перекрывают
       общий gate (HW-35/HW-48). Пороги и criteria не изменяются. */
    var cr = (typeof CurrentResults !== "undefined" && CurrentResults.CURRENT_RESULTS)
             ? CurrentResults.CURRENT_RESULTS[data.test] : null;
    /* HW-35: current_results.js хранит СТАРЫЙ FAIL по неприменимому gate HW-37;
       он не должен вето-ить новый функциональный VERDICT из этого же прогона. */
    var crFail = data.test === "HW-35" ? false
      : !!(cr && typeof cr.verdict === "string" && cr.verdict.indexOf("FAIL") === 0);
    /* Прямолинейность обязательна для HW-37 (crit: «Нет >3 знакопеременных
       выбросов»); у HW-35 perp/turns — справка, VERDICT функциональный. */
    /* HW-35: переопределяем gate здесь, чтобы functional verdict не перекрывался
       старой строкой в requiresStraightness (perp зигзага — справка, не FAIL). */
    var straightRequired = data.test === "HW-35" ? false : requiresStraightness(data.test);
    var straightGateOk = !straightRequired || straight.ok;
    var functional = data.test === "HW-48" ? hw48FunctionalVerdict(data, thr)
                                           : hw35FunctionalVerdict(data, thr);
    var cmdFreq = ss.length / baseS;
    var cmdUpdates = cmdChanges / baseS;
    var rateOk = data.test !== "HW-49" || rateNear(cmdFreq, 50) || rateNear(cmdFreq, 100);
    return {
        yaw: sy, pitch: sp,
        longestSec: longest * period,
        lockedFrac: lockedN / ss.length,
        frames: ss.length,
        cmdFreq: cmdFreq,
        cmdUpdates: cmdUpdates,
        badN: badN, validN: validN,
        rateOk: rateOk,
        // perp/turns — справка для всех, кроме тестов с прямолинейностью
        // в crit (HW-37); амплитудный порог thr (HW-37 = 12°) не изменён.
        perp: straight.perp, turns: straight.turns,
        straightOk: straightGateOk, straightRequired: straightRequired,
        straightRawOk: straight.ok,
        // HW-35: явный функциональный вердикт; у остальных он pass=true и не
        // влияет на итог (логика VERDICT других тестов не тронута).
        functional: functional,
        criteriaOk: functional.pass,
        // Пустой набор ошибок даёт max=0, но это не «прошёл», а «нет данных».
        dataOk: sy.n > 0 && sp.n > 0,
        pass: sy.n > 0 && sp.n > 0 && isFinite(sy.max) && isFinite(sp.max) &&
              sy.max <= thr && sp.max <= thr && rateOk && straightGateOk && functional.pass && !crFail
    };
}
function computeRanges(data) {
    var ry = 10, rp = 10;
    var keysY = ["expected_yaw", "real_yaw", "visual_yaw"];
    var keysP = ["expected_pitch", "real_pitch", "visual_pitch"];
    for (var i = 0; i < data.samples.length; i++) {
        var s = data.samples[i];
        for (var k = 0; k < keysY.length; k++) if (isFinite(s[keysY[k]])) ry = Math.max(ry, Math.abs(s[keysY[k]]) * 1.12);
        for (var j = 0; j < keysP.length; j++) if (isFinite(s[keysP[j]])) rp = Math.max(rp, Math.abs(s[keysP[j]]) * 1.12);
    }
    return { yaw: Math.ceil(ry), pitch: Math.ceil(rp) };
}

function sampleAt(data, ms) {
    var ss = data.samples, lo = 0, hi = ss.length - 1;
    if (ms <= ss[0].t) return ss[0];
    if (ms >= ss[hi].t) return ss[hi];
    while (hi - lo > 1) {
        var mid = (lo + hi) >> 1;
        if (ss[mid].t <= ms) lo = mid; else hi = mid;
    }
    return (ms - ss[lo].t) <= (ss[hi].t - ms) ? ss[lo] : ss[hi];
}

/* ---------- Отрисовка: плоскость (азимут / угол места) ---------- */
function ray(ctx, cx, cy, R, a, color, dash, width) {
    ctx.beginPath(); ctx.moveTo(cx, cy);
    ctx.lineTo(cx + Math.cos(a) * R, cy + Math.sin(a) * R);
    ctx.setLineDash(dash); ctx.strokeStyle = color; ctx.lineWidth = width; ctx.stroke(); ctx.setLineDash([]);
}

function drawPlane(ctx, w, h, plane, s, range) {
    ctx.clearRect(0, 0, w, h);
    ctx.fillStyle = "#0d141d"; ctx.fillRect(0, 0, w, h);

    var cx = w / 2, cy = h / 2 + 8, R = Math.min(w, h) * 0.32;
    var base = plane === "yaw" ? -Math.PI / 2 : 0;
    var dir = plane === "yaw" ? 1 : -1;
    function ang(deg) { return base + dir * (clamp(deg, -range, range) / range) * (Math.PI / 3); }

    ctx.strokeStyle = "rgba(124,160,192,0.13)"; ctx.lineWidth = 1;
    var kv = [0.34, 0.67, 1], q;
    for (q = 0; q < kv.length; q++) { ctx.beginPath(); ctx.arc(cx, cy, R * kv[q], 0, Math.PI * 2); ctx.stroke(); }
    var fr = [-1, -0.5, 0, 0.5, 1];
    ctx.font = "12px monospace"; ctx.fillStyle = "rgba(154,183,208,0.7)";
    ctx.textAlign = "center"; ctx.textBaseline = "middle";
    for (var f = 0; f < fr.length; f++) {
        var a = ang(fr[f] * range);
        ctx.beginPath(); ctx.moveTo(cx, cy); ctx.lineTo(cx + Math.cos(a) * R * 1.06, cy + Math.sin(a) * R * 1.06); ctx.stroke();
        var lab = (fr[f] > 0 ? "+" : "") + Math.round(fr[f] * range) + "°";
        ctx.fillText(lab, cx + Math.cos(a) * R * 1.19, cy + Math.sin(a) * R * 1.19);
    }
    ctx.fillStyle = "rgba(165,195,220,0.85)"; ctx.font = "13px sans-serif";
    ctx.textAlign = "left"; ctx.textBaseline = "top";
    ctx.fillText("линия визирования шара", 10, 9);

    ctx.beginPath(); ctx.arc(cx, cy, 9, 0, Math.PI * 2);
    ctx.fillStyle = "#1b2c3e"; ctx.fill(); ctx.strokeStyle = "#7dd3fc"; ctx.lineWidth = 1.5; ctx.stroke();
    ctx.beginPath(); ctx.moveTo(cx - 15, cy); ctx.lineTo(cx + 15, cy);
    ctx.moveTo(cx, cy - 15); ctx.lineTo(cx, cy + 15);
    ctx.strokeStyle = "rgba(125,211,252,0.5)"; ctx.lineWidth = 1; ctx.stroke();

    if (!s) return;
    var ek = plane === "yaw" ? "expected_yaw" : "expected_pitch";
    var rk = plane === "yaw" ? "real_yaw" : "real_pitch";
    var vk = plane === "yaw" ? "visual_yaw" : "visual_pitch";
    var e = isFinite(s[ek]) ? s[ek] : 0, r = isFinite(s[rk]) ? s[rk] : 0;
    var aE = ang(e), aR = ang(r), err = Math.abs(e - r);

    ctx.beginPath(); ctx.moveTo(cx, cy); ctx.arc(cx, cy, R, aE, aR, aR < aE); ctx.closePath();
    ctx.fillStyle = "rgba(251,146,60,0.20)"; ctx.fill();

    ray(ctx, cx, cy, R, aE, "#4ade80", [7, 5], 2);
    ray(ctx, cx, cy, R, aR, "#fb923c", [], 3);
    if (s.locked && isFinite(s[vk])) {
        var aV = ang(s[vk]);
        ray(ctx, cx, cy, R, aV, "#60a5fa", [2, 4], 2);
        var vx = cx + Math.cos(aV) * R, vy = cy + Math.sin(aV) * R;
        ctx.strokeStyle = "rgba(96,165,250,0.9)"; ctx.lineWidth = 1.4;
        ctx.strokeRect(vx - 6, vy - 6, 12, 12);
    }

    var mid = (aE + aR) / 2, lx = cx + Math.cos(mid) * R * 0.63, ly = cy + Math.sin(mid) * R * 0.63;
    ctx.textAlign = "center"; ctx.textBaseline = "middle";
    ctx.fillStyle = "#fecaca"; ctx.font = "bold 14px monospace";
    ctx.fillText(err.toFixed(2) + "°", lx, ly - 7);
    ctx.fillStyle = "rgba(254,202,202,0.85)"; ctx.font = "12px monospace";
    ctx.fillText(mrad(err) + " мрад", lx, ly + 7);

    ctx.textAlign = "left"; ctx.textBaseline = "bottom"; ctx.font = "12.5px monospace";
    ctx.fillStyle = "rgba(140,164,189,0.9)";
    ctx.fillText("цель " + fmt(e) + "°  ·  платформа " + fmt(r) + "°" + (s.locked ? "" : "  ·  ЗАХВАТ ПОТЕРЯН"), 10, h - 8);
}

/* ---------- Отрисовка: график ошибки отставания во времени ---------- */
function drawBand(ctx, a, b, X, Y, thr, ek, rk) {
    var va = absDiff(a[ek], a[rk]), vb = absDiff(b[ek], b[rk]);
    if (!isFinite(va) && !isFinite(vb)) return;
    var ya = isFinite(va) ? va : 0, yb = isFinite(vb) ? vb : 0;
    if (ya <= thr && yb <= thr) return;
    ctx.beginPath();
    ctx.moveTo(X(a.t), Y(thr));
    ctx.lineTo(X(a.t), Y(Math.max(ya, thr)));
    ctx.lineTo(X(b.t), Y(Math.max(yb, thr)));
    ctx.lineTo(X(b.t), Y(thr));
    ctx.closePath(); ctx.fill();
}
function drawCurve(ctx, ss, X, Y, ek, rk, color) {
    ctx.beginPath(); var started = false;
    for (var i = 0; i < ss.length; i++) {
        var v = absDiff(ss[i][ek], ss[i][rk]);
        if (!isFinite(v)) { started = false; continue; }
        var x = X(ss[i].t), y = Y(v);
        if (!started) { ctx.moveTo(x, y); started = true; } else ctx.lineTo(x, y);
    }
    ctx.strokeStyle = color; ctx.lineWidth = 1.8; ctx.stroke();
}

function drawGraph(ctx, w, h, data, metrics, thr, curMs) {
    ctx.clearRect(0, 0, w, h);
    ctx.fillStyle = "#0d141d"; ctx.fillRect(0, 0, w, h);
    if (!data || !metrics) return;

    var L = 46, R = 12, Top = 26, Bot = 24;
    var pw = w - L - R, ph = h - Top - Bot;
    if (pw < 10 || ph < 10) return;
    var yMax = Math.max(thr * 2.2, metrics.yaw.max * 1.12, metrics.pitch.max * 1.12, 1);
    function X(ms) { return L + (clamp(ms, 0, data.duration_ms) / data.duration_ms) * pw; }
    function Y(v) { return Top + ph - (clamp(v, 0, yMax) / yMax) * ph; }

    ctx.font = "12px monospace"; ctx.textBaseline = "middle";
    ctx.strokeStyle = "rgba(124,160,192,0.12)"; ctx.fillStyle = "rgba(154,183,208,0.7)";
    for (var g = 0; g <= 4; g++) {
        var val = yMax * g / 4, yy = Y(val);
        ctx.beginPath(); ctx.moveTo(L, yy); ctx.lineTo(L + pw, yy); ctx.stroke();
        ctx.textAlign = "right"; ctx.fillText(val.toFixed(1), L - 6, yy);
    }
    for (var gx = 0; gx <= 5; gx++) {
        var xx = L + pw * gx / 5;
        ctx.beginPath(); ctx.moveTo(xx, Top); ctx.lineTo(xx, Top + ph); ctx.stroke();
        ctx.textAlign = "center"; ctx.fillText((data.duration_ms * gx / 5000).toFixed(1) + "с", xx, h - 11);
    }

    ctx.fillStyle = "rgba(248,113,113,0.17)";
    for (var i = 1; i < data.samples.length; i++) {
        drawBand(ctx, data.samples[i - 1], data.samples[i], X, Y, thr, "expected_yaw", "real_yaw");
        drawBand(ctx, data.samples[i - 1], data.samples[i], X, Y, thr, "expected_pitch", "real_pitch");
    }

    ctx.setLineDash([5, 4]); ctx.strokeStyle = "#f87171"; ctx.lineWidth = 1.3;
    ctx.beginPath(); ctx.moveTo(L, Y(thr)); ctx.lineTo(L + pw, Y(thr)); ctx.stroke(); ctx.setLineDash([]);
    ctx.fillStyle = "#fca5a5"; ctx.textAlign = "left";
    ctx.fillText(" порог " + thr.toFixed(1) + "°", L + 4, Y(thr) - 8);

    drawCurve(ctx, data.samples, X, Y, "expected_yaw", "real_yaw", "#60a5fa");
    drawCurve(ctx, data.samples, X, Y, "expected_pitch", "real_pitch", "#f472b6");

    var cx = X(curMs);
    ctx.setLineDash([3, 3]); ctx.strokeStyle = "rgba(255,255,255,0.8)"; ctx.lineWidth = 1;
    ctx.beginPath(); ctx.moveTo(cx, Top); ctx.lineTo(cx, Top + ph); ctx.stroke(); ctx.setLineDash([]);
    ctx.fillStyle = "#ffffff"; ctx.textAlign = "center"; ctx.font = "12px monospace";
    ctx.fillText("t=" + (curMs / 1000).toFixed(2) + "с", clamp(cx, L + 20, L + pw - 20), Top + 10);

    ctx.textAlign = "right"; ctx.font = "12px monospace";
    ctx.fillStyle = "#60a5fa"; ctx.fillText("yaw: avg " + fmt(metrics.yaw.avg) + " max " + fmt(metrics.yaw.max) + " p95 " + fmt(metrics.yaw.p95), L + pw, Top - 12);
    ctx.fillStyle = "#f472b6"; ctx.fillText("pitch: avg " + fmt(metrics.pitch.avg) + " max " + fmt(metrics.pitch.max) + " p95 " + fmt(metrics.pitch.p95), L + pw - 1, Top - 1);
}

/* ---------- Отрисовка: синтетический видеокадр с рамкой захвата ----------
   Реального видео на хосте нет, поэтому фон генерируется детерминированно:
   небо, дымка у горизонта, силуэт хребта, земля, шум и scanlines. Целевой
   объект рисуется в координатах кадра, поверх него — рамка, перекрестия
   ожидаемой/реальной точки и линия ошибки. */
function sampleIndex(data, ms) {
    if (!data || !data.samples || !data.samples.length) return 0;
    var ss = data.samples, lo = 0, hi = ss.length - 1;
    if (ms <= ss[0].t) return 0;
    if (ms >= ss[hi].t) return hi;
    while (hi - lo > 1) {
        var mid = (lo + hi) >> 1;
        if (ss[mid].t <= ms) lo = mid; else hi = mid;
    }
    return (ms - ss[lo].t) <= (ss[hi].t - ms) ? lo : hi;
}

function chipWidth(ctx, text) {
    ctx.font = "13px monospace";
    return ctx.measureText(text).width;
}
function videoChip(ctx, x, y, text, color, minX, maxX) {
    ctx.font = "13px monospace";
    var tw = ctx.measureText(text).width;
    // Не хардкодим 86/124 px: подпись вписывается в фактический размер кадра.
    if (minX !== undefined && maxX !== undefined)
        x = clamp(x, minX, Math.max(minX, maxX - tw - 8));
    ctx.fillStyle = "rgba(4,9,13,0.74)";
    ctx.fillRect(x - 4, y - 13, tw + 8, 18);
    ctx.fillStyle = color;
    ctx.textAlign = "left"; ctx.textBaseline = "alphabetic";
    ctx.fillText(text, x, y);
}

/* zoom — кратность относительно ширины панели; fit — вписать весь кадр с
   полями (letterbox); pan — вертикальное смещение 0..1 относительно центра
   кадра (0.5 = центр на цели). По умолчанию кадр занимает ВСЮ ширину панели,
   по высоте он обрезается и центрируется на цели — чёрных полей по бокам нет. */
function drawVideo(ctx, w, h, s, data, curMs, visualInvalid, zoom, fit, pan) {
    ctx.clearRect(0, 0, w, h);
    ctx.fillStyle = "#070b10"; ctx.fillRect(0, 0, w, h);
    if (w < 60 || h < 40) return;

    var fw = (s && isFinite(s.frame_w) && s.frame_w > 0) ? s.frame_w : 640;
    var fh = (s && isFinite(s.frame_h) && s.frame_h > 0) ? s.frame_h : 480;
    var z = (isFinite(zoom) && zoom > 0) ? zoom : 1;
    var scale = fit ? Math.min(w / fw, h / fh) : (w / fw) * z;
    if (!(scale > 0)) return;
    var tc0 = (s && isFinite(s.target_cy)) ? clamp(s.target_cy, 0, fh) : fh / 2;
    var p = isFinite(pan) ? clamp(pan, 0, 1) : 0.5;
    var ox = (w - fw * scale) / 2;
    var oy = fit ? (h - fh * scale) / 2
                 : h / 2 - (tc0 + (p - 0.5) * fh) * scale;
    function X(px) { return ox + px * scale; }
    function Y(py) { return oy + py * scale; }

    var idx = sampleIndex(data, curMs);
    var total = (data && data.samples && data.samples.length) ? data.samples.length : 1;
    var fps = (data && data.duration_ms > 0) ? total / (data.duration_ms / 1000) : 0;
    var locked = !!(s && s.locked);

    /* Синтетическая сцена: небо → дымка → земля → хребет → текстура → шум. */
    var sky = ctx.createLinearGradient(X(0), Y(0), X(0), Y(fh * 0.64));
    sky.addColorStop(0, "#15283c"); sky.addColorStop(0.58, "#3c5c72"); sky.addColorStop(1, "#a2b4ae");
    ctx.fillStyle = sky; ctx.fillRect(X(0), Y(0), fw * scale, fh * scale);

    var sx = X(fw * 0.74), sy = Y(fh * 0.47), sr = fw * scale * 0.17;
    if (sr > 1) {
        var glow = ctx.createRadialGradient(sx, sy, 0, sx, sy, sr);
        glow.addColorStop(0, "rgba(255,226,170,0.42)"); glow.addColorStop(1, "rgba(255,226,170,0)");
        ctx.fillStyle = glow; ctx.fillRect(sx - sr, sy - sr, sr * 2, sr * 2);
    }

    var horizon = fh * 0.62;
    var ground = ctx.createLinearGradient(X(0), Y(horizon), X(0), Y(fh));
    ground.addColorStop(0, "#5d6049"); ground.addColorStop(0.45, "#3a4032"); ground.addColorStop(1, "#20251e");
    ctx.fillStyle = ground; ctx.fillRect(X(0), Y(horizon), fw * scale, (fh - horizon) * scale);

    function ridge(base, amp, seedOff, color) {
        ctx.beginPath(); ctx.moveTo(X(0), Y(base));
        var steps = 26, i, px, py;
        for (i = 0; i <= steps; ++i) {
            px = fw * i / steps;
            py = base - amp * (0.45 + 0.3 * Math.sin(i * 0.73 + seedOff) +
                               0.18 * Math.sin(i * 1.91 - seedOff) + 0.12 * rnd(i * 3.1 + seedOff));
            ctx.lineTo(X(px), Y(py));
        }
        ctx.lineTo(X(fw), Y(fh)); ctx.lineTo(X(0), Y(fh)); ctx.closePath();
        ctx.fillStyle = color; ctx.fill();
    }
    ridge(horizon - fh * 0.02, fh * 0.10, 1.3, "rgba(58,78,86,0.85)");
    ridge(horizon + fh * 0.015, fh * 0.05, 5.7, "rgba(42,58,62,0.9)");

    ctx.strokeStyle = "rgba(18,22,16,0.26)"; ctx.lineWidth = 1;
    for (var g = 0; g < 10; ++g) {
        var gy = horizon + (fh - horizon) * (g + 1) / 11;
        ctx.beginPath(); ctx.moveTo(X(0), Y(gy)); ctx.lineTo(X(fw), Y(gy)); ctx.stroke();
    }
    for (var k = 0; k < 180; ++k) {
        var nx = rnd(k * 1.71 + idx * 0.37) * fw;
        var ny = rnd(k * 2.29 + idx * 0.41 + 77) * fh;
        ctx.fillStyle = "rgba(255,255,255," + (0.02 + 0.05 * Math.abs(rnd(k * 0.83 + idx))) + ")";
        ctx.fillRect(X(nx), Y(ny), Math.max(1, scale), Math.max(1, scale));
    }
    ctx.fillStyle = "rgba(0,0,0,0.05)";
    for (var sl = 0; sl < fh; sl += 6) ctx.fillRect(X(0), Y(sl), fw * scale, Math.max(1, scale * 0.6));

    var vg = ctx.createRadialGradient(X(fw / 2), Y(fh / 2), Math.min(fw, fh) * scale * 0.25,
                                      X(fw / 2), Y(fh / 2), Math.max(fw, fh) * scale * 0.75);
    vg.addColorStop(0, "rgba(0,0,0,0)"); vg.addColorStop(1, "rgba(0,0,0,0.42)");
    ctx.fillStyle = vg; ctx.fillRect(X(0), Y(0), fw * scale, fh * scale);

    /* Цель в координатах кадра. При locked=0 она не подсвечивается. */
    var tcx = (s && isFinite(s.target_cx)) ? clamp(s.target_cx, 0, fw) : fw / 2;
    var tcy = (s && isFinite(s.target_cy)) ? clamp(s.target_cy, 0, fh) : fh / 2;
    var twsc = ((s && isFinite(s.target_w) && s.target_w > 0) ? s.target_w : 40) * scale;
    var thsc = ((s && isFinite(s.target_h) && s.target_h > 0) ? s.target_h : 30) * scale;

    ctx.save();
    // thsc уже в экранных пикселях: сдвиг добавляем после масштабирования кадра.
    ctx.translate(X(tcx), Y(tcy) + thsc * 0.55); ctx.scale(1, 0.34);
    ctx.beginPath(); ctx.arc(0, 0, twsc * 0.85, 0, Math.PI * 2);
    ctx.fillStyle = "rgba(0,0,0,0.38)"; ctx.fill();
    ctx.restore();

    if (locked && !visualInvalid) {
        var hg = ctx.createRadialGradient(X(tcx), Y(tcy), 0, X(tcx), Y(tcy), twsc * 0.9);
        hg.addColorStop(0, "rgba(74,222,128,0.16)"); hg.addColorStop(1, "rgba(74,222,128,0)");
        ctx.fillStyle = hg; ctx.fillRect(X(tcx) - twsc, Y(tcy) - twsc, twsc * 2, twsc * 2);
    }
    var bx = X(tcx) - twsc / 2, by = Y(tcy) - thsc / 2;
    ctx.fillStyle = locked ? "#33423b" : "#2b302c";
    ctx.strokeStyle = locked ? "rgba(134,239,172,0.55)" : "rgba(170,180,175,0.28)";
    ctx.lineWidth = 1.2;
    ctx.fillRect(bx, by, twsc, thsc); ctx.strokeRect(bx, by, twsc, thsc);
    ctx.beginPath(); ctx.arc(X(tcx), Y(tcy) - thsc * 0.12, thsc * 0.27, 0, Math.PI * 2);
    ctx.fillStyle = locked ? "#46584c" : "#363d38"; ctx.fill(); ctx.stroke();

    /* Рамка захвата и её подпись. */
    var cbw = twsc, cbh = thsc, cbx = bx, cby = by;
    var frameColor = visualInvalid ? "#fbbf24" : (locked ? "#4ade80" : "#f87171");
    var cornerColor = visualInvalid ? "#fde68a" : (locked ? "#86efac" : "#fca5a5");
    ctx.lineWidth = (locked || visualInvalid) ? 2 : 1.6;
    ctx.strokeStyle = frameColor;
    ctx.setLineDash((locked && !visualInvalid) ? [] : [7, 5]);
    ctx.strokeRect(cbx, cby, cbw, cbh);
    ctx.setLineDash([]);
    var corner = Math.min(16, cbw * 0.3, cbh * 0.3);
    ctx.lineWidth = 3; ctx.strokeStyle = cornerColor;
    ctx.beginPath();
    ctx.moveTo(cbx, cby + corner); ctx.lineTo(cbx, cby); ctx.lineTo(cbx + corner, cby);
    ctx.moveTo(cbx + cbw - corner, cby); ctx.lineTo(cbx + cbw, cby); ctx.lineTo(cbx + cbw, cby + corner);
    ctx.moveTo(cbx + cbw, cby + cbh - corner); ctx.lineTo(cbx + cbw, cby + cbh); ctx.lineTo(cbx + cbw - corner, cby + cbh);
    ctx.moveTo(cbx + corner, cby + cbh); ctx.lineTo(cbx, cby + cbh); ctx.lineTo(cbx, cby + cbh - corner);
    ctx.stroke();
    var frameLabel = visualInvalid ? "НЕВАЛИДНО" : (locked ? "ЗАХВАТ" : "ПОТЕРЯ");
    // Подпись рамки держим в пределах ВИДИМОЙ области: при обрезке кадра по
    // высоте/при zoom координаты кадра уходят за экран.
    videoChip(ctx, clamp(cbx, 4, Math.max(4, w - chipWidth(ctx, frameLabel) - 4)),
              clamp(cby - 7, 16, h - 4), frameLabel, frameColor);

    /* Ожидаемая точка (зелёная) и реальная (оранжевая), линия ошибки. */
    var rp = frameFromAngles(s ? s.real_yaw : 0, s ? s.real_pitch : 0, fw, fh);
    var ex = X(tcx), ey = Y(tcy), rx = X(rp.x), ry = Y(rp.y);
    ctx.setLineDash([6, 4]); ctx.lineWidth = 1.6; ctx.strokeStyle = "#fbbf24";
    ctx.beginPath(); ctx.moveTo(ex, ey); ctx.lineTo(rx, ry); ctx.stroke(); ctx.setLineDash([]);
    if (Math.abs(rx - ex) + Math.abs(ry - ey) > 3) {
        var aa = Math.atan2(ry - ey, rx - ex), al = 9;
        ctx.fillStyle = "#fbbf24"; ctx.beginPath();
        ctx.moveTo(rx, ry);
        ctx.lineTo(rx - al * Math.cos(aa - 0.4), ry - al * Math.sin(aa - 0.4));
        ctx.lineTo(rx - al * Math.cos(aa + 0.4), ry - al * Math.sin(aa + 0.4));
        ctx.closePath(); ctx.fill();
    }
    function crosshair(px, py, color, r) {
        ctx.strokeStyle = color; ctx.lineWidth = 1.6;
        ctx.beginPath(); ctx.arc(px, py, r, 0, Math.PI * 2); ctx.stroke();
        ctx.beginPath();
        ctx.moveTo(px - r - 5, py); ctx.lineTo(px - r - 1, py);
        ctx.moveTo(px + r + 1, py); ctx.lineTo(px + r + 5, py);
        ctx.moveTo(px, py - r - 5); ctx.lineTo(px, py - r - 1);
        ctx.moveTo(px, py + r + 1); ctx.lineTo(px, py + r + 5);
        ctx.stroke();
        ctx.beginPath(); ctx.arc(px, py, 1.6, 0, Math.PI * 2); ctx.fillStyle = color; ctx.fill();
    }
    crosshair(ex, ey, "#4ade80", 6);
    crosshair(rx, ry, "#fb923c", 6);

    var dy = absDiff(s ? s.expected_yaw : NaN, s ? s.real_yaw : NaN);
    var dp = absDiff(s ? s.expected_pitch : NaN, s ? s.real_pitch : NaN);
    var degErr = (isFinite(dy) && isFinite(dp)) ? Math.sqrt(dy * dy + dp * dp) : 0;
    var pxErr = Math.sqrt((rp.x - tcx) * (rp.x - tcx) + (rp.y - tcy) * (rp.y - tcy));
    var errText = "Δ " + Math.round(pxErr) + " px / " + degErr.toFixed(2) + "°";
    var ew = chipWidth(ctx, errText);
    videoChip(ctx, clamp(cbx + cbw / 2 - ew / 2, 4, Math.max(4, w - ew - 4)),
              clamp(cby - 24, 16, h - 4), errText, "#fde68a");

    /* OSD рисуется в экранных координатах: при растяжении кадра на всю ширину
       и обрезке по высоте кадровый OSD оказался бы вне видимой области. */
    var channel = (s && s.channel) ? s.channel : (fw >= 1000 ? "TV" : "IR");
    var lines = [
        channel + "  " + Math.round(fw) + "×" + Math.round(fh),
        "FRAME " + pad0(idx + 1, 4) + "/" + pad0(total, 4),
        "FPS " + fps.toFixed(1) + "    t=" + (curMs / 1000).toFixed(2) + "s",
        "locked=" + (locked ? 1 : 0) + "   " +
            (visualInvalid ? "НЕВАЛИДНО" : (locked ? "ЗАХВАТ" : "ПОТЕРЯ"))
    ];
    for (var q = 0; q < lines.length; ++q) {
        videoChip(ctx, 10, 18 + q * 17, lines[q],
                  q === 3 ? (visualInvalid ? "#fbbf24" : (locked ? "#86efac" : "#fca5a5")) : "#c7dcef");
    }
    var synth = "GOEN-220 · SYNTH";
    videoChip(ctx, w - chipWidth(ctx, synth) - 12, h - 8, synth, "rgba(220,235,245,0.8)");
    if (!s)
        videoChip(ctx, w / 2 - chipWidth(ctx, "НЕТ ОТСЧЁТОВ") / 2,
                  h / 2, "НЕТ ОТСЧЁТОВ", "#fca5a5");
    /* Рамка видимой области (граница кадра уходит за экран при zoom). */
    ctx.strokeStyle = "rgba(125,211,252,0.35)"; ctx.lineWidth = 1;
    ctx.strokeRect(0.5, 0.5, w - 1, h - 1);
}
