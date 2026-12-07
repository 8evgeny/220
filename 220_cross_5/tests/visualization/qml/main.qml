pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs
import "TrackingData.js" as TD

ApplicationWindow {
    id: root

    title: "GOEN-220 — визуализация автомата сопровождения"
    visible: true
    width: 1600
    height: 980
    minimumWidth: 1180
    minimumHeight: 760
    color: "#0a0e14"

    Material.theme: Material.Dark
    Material.accent: Material.Cyan
    Material.foreground: "#dbe7f4"

    /* ---------- Состояние ---------- */
    property var data: null
    property var metrics: null
    property var ranges: ({ yaw: 12, pitch: 12 })
    property var currentSample: null
    property real curMs: 0
    property bool playing: false
    property real speed: 1
    property real thr: 2
    property string testId: "HW-37"
    // Масштаб видеокадра: по умолчанию — на всю ширину панели.
    property real videoZoom: 1
    property bool videoFit: false
    property real videoPan: 0.5
    property string source: "demo"
    // Окно графика РЕАЛЬНОГО MotionProfile (данные из trapezoid_fixture.js).
    property var trapezoidWindow: null
    property alias trapezoidGraphButton: trapezoidGraphButton
    // Окно «Большие ходы (спираль)»: данные из large_move_fixture.js (GoenSim.run, host/QEMU НЕ плата).
    property var largeMoveWindow: null
    property alias largeMoveGraphButton: largeMoveGraphButton
    property bool suppressCombo: false
    property bool initializing: true
    /* Тексты VERDICT-панелей как свойства: headless-проба и QA читают их напрямую. */
    property alias verdictMainText: verdictText.text
    property alias verdictDetailText: verdictDetail.text
    property alias simCheckDualText: simCheckDual.text
    property alias simCheckResultText: simCheckResult.text
    property alias sim04StepText: sim04StepResult.text
    property alias sim04ResultText: sim04Result.text
    property alias sim06SummaryText: sim06Summary.text
    property alias sim06TimeText: sim06Time.text
    property alias sim06VerdictDetailText: verdictDetail.text

    /* QA4-01: при высоте окна 720–800 px (1180×760, 1500×800) сумма
       preferred-высот панелей и отступов после U2 превышала вьюпорт, и
       плеер уходил за нижнюю кромку до прокрутки. В этом диапазоне
       уплотняем отступы и доли панелей; шрифты и высоты кнопок (≥44 px)
       не меняются. Диапазон продолжен до 900 px, чтобы скролл не
       возвращался сразу выше 800; при 800×600 уплотнение не применяется
       и Flickable по-прежнему прокручивается. */
    property bool compactLayout: root.height >= 720 && root.height <= 900
    property int outerSpacing: compactLayout ? 10 : 12
    property int panelSpacing: compactLayout ? 10 : 12

    onVideoPanChanged: { if (video) video.pan = root.videoPan; }

    /* ---------- Модели ---------- */
    // Отдельное окно с графиком реального MotionProfile (QML-версия HTML-графика).
    Component {
        id: trapezoidGraphComponent
        TrapezoidGraph { }
    }

    // Окно 2D-траектории X–Z и перерегулирования при больших ходах.
    Component {
        id: largeMoveGraphComponent
        LargeMoveTrajectory { }
    }

    ListModel { id: testsModel }
    ListModel { id: metricsModel }
    ListModel { id: critModel }
    ListModel { id: legendModel }
    // Сравнение трапеция вкл/выкл заполняется только для SIM-01.
    ListModel { id: simCompareModel }
    // Шаги автотюнера заполняются только для SIM-02.
    ListModel { id: simAutotuneModel }
    // Сводка автомата сопровождения заполняется только для SIM-03.
    ListModel { id: simResetModel }
    // R22 / SIM-01: физически скорректированный минимум времени.
    ListModel { id: simBoundModel }
    // SIM-05: таблица «ДО / ПОСЛЕ», ДВОЙНОЙ VERDICT, причины и шаги автотюнера.
    ListModel { id: simCheckModel }
    ListModel { id: simCheckVerdictModel }
    ListModel { id: simCheckReasonModel }
    ListModel { id: simCheckStepsModel }
    // SIM-04: сводка реального .so + автотюнера и его шаги.
    ListModel { id: sim04Model }
    ListModel { id: sim04StepsModel }
    // SIM-06: таблица A1..A5 приёмочных тестов ДО/ПОСЛЕ автотюна.
    ListModel { id: sim06Model }
    ListModel {
        id: speedModel
        ListElement { caption: "0.5×"; value: 0.5 }
        ListElement { caption: "1×"; value: 1 }
        ListElement { caption: "2×"; value: 2 }
    }

    /* ---------- Вспомогательные функции ---------- */
    function findTestIndex(id) {
        for (var i = 0; i < testsModel.count; ++i)
            if (testsModel.get(i).tid === id)
                return i;
        return -1;
    }

    function selectTest(id) {
        var idx = findTestIndex(id);
        if (idx >= 0) {
            suppressCombo = true;
            testCombo.currentIndex = idx;
            suppressCombo = false;
        }
        root.testId = id;
    }

    function updatePlayButton() {
        playButton.text = root.playing ? "⏸ Пауза" : "▶ Воспроизвести";
    }

    // Открыть отдельное окно с S-профилем из production MotionProfile.
    function openTrapezoidGraph() {
        if (!root.trapezoidWindow)
            root.trapezoidWindow = trapezoidGraphComponent.createObject(root);
        if (root.trapezoidWindow)
            root.trapezoidWindow.show();   // no raise(): offscreen platform has no window manager
        return root.trapezoidWindow;
    }

    // Открыть окно «Большие ходы (спираль)»: траектория X–Z + перерегулирование
    // по данным GoenSim.run() (модель host/QEMU, НЕ плата). Аналог openTrapezoidGraph.
    function openLargeMoveGraph() {
        if (!root.largeMoveWindow)
            root.largeMoveWindow = largeMoveGraphComponent.createObject(root);
        if (root.largeMoveWindow)
            root.largeMoveWindow.show();   // без raise(): offscreen не имеет window manager
        return root.largeMoveWindow;
    }

    /* Порог теста из TEST_PLAN подставляется при каждом выборе теста.
       Пользователь может изменить его вручную — до следующей смены теста. */
    function applyTestThreshold(id) {
        root.thr = TD.thresholdFor(id);
        thresholdField.text = root.thr.toFixed(1);
    }
    function setVideoZoom(z, fit) {
        root.videoZoom = z;
        root.videoFit = !!fit;
        root.videoPan = 0.5;
        videoPanSlider.value = 0.5;
        if (root.data)
            redraw();
    }

    /* V7-07 / контракт §4.2: Space — аналог кнопки play/pause. */
    function togglePlay() {
        if (!root.data)
            return;
        if (root.playing) {
            root.playing = false;
        } else {
            if (root.curMs >= root.data.duration_ms)
                root.curMs = 0;
            root.playing = true;
        }
        root.updatePlayButton();
    }

    // Не перехватываем Space у текстового ввода и кнопок (у Button Space уже
    // вызывает click — иначе переключение произойдёт дважды).
    function spaceKeyTargetIsText() {
        var f = root.activeFocusItem;
        if (!f)
            return false;
        return (f instanceof TextField) || (f instanceof TextArea) ||
               (f instanceof TextInput) || (f instanceof Button);
    }

    function fmtMetric(v, ok) { return ok ? TD.fmt(v) : "—"; }

    /* Панель сравнения показываем только для загруженного SIM-01. Таблица
       лежит внутри уже прокручиваемой правой панели, поэтому не меняет
       высоту основного ColumnLayout (регрессия QA-QML-01 не затрагивается). */
    function updateSimCompare() {
        var isSim = !!root.data && root.data.test === "SIM-01";
        simComparePanel.visible = isSim;
        simCompareModel.clear();
        if (!isSim)
            return;
        var rows = TD.sim01CompareRows();
        for (var i = 0; i < rows.length; ++i)
            simCompareModel.append(rows[i]);
    }

    /* Шаги автотюнера (SIM-02/04/05). T_min берётся из калиброванной модели
       sim_core.js через TD.autotuneStepRows(), где он есть; старая колонка
       «установление» остаётся на месте. */
    function fillTuneSteps(model, resultItem, at, cfg) {
        model.clear();
        var rows = TD.autotuneStepRows(at, cfg);
        for (var i = 0; i < rows.length; ++i)
            model.append(rows[i]);
        resultItem.text = TD.sim02ResultText(at && at.result);
    }
    function updateSimAutotune() {
        var isTune = !!root.data && root.data.test === "SIM-02";
        simAutotunePanel.visible = isTune;
        if (!isTune) {
            simAutotuneModel.clear();
            simAutotuneResult.text = "";
            return;
        }
        fillTuneSteps(simAutotuneModel, simAutotuneResult, root.data.autotune, TD.SIM02_CFG);
    }

    /* Сводка автомата SIM-03 — только для загруженной трассы реального трекера.
       Как и таблицы SIM-01/SIM-02, лежит внутри уже прокручиваемой правой
       панели: новых Layout.minimumHeight нет, QA-QML-01 не затрагивается. */
    function updateSimReset() {
        var isReset = !!root.data && root.data.test === "SIM-03";
        simResetPanel.visible = isReset;
        simResetModel.clear();
        if (!isReset) {
            simResetResult.text = "";
            return;
        }
        var info = TD.sim03Info(root.data);
        function addRow(label, value) { simResetModel.append({ label: label, value: value }); }
        addRow("Захват до сброса", info.acquired + "/" + info.beforeTotal);
        addRow("Повторный захват после сброса", info.reacquired + "/" + info.afterTotal);
        addRow("Средняя ошибка рамки (harness)", "6.4 px");
        addRow("Дубликаты рамок", info.duplicates === 0 ? "нет" : String(info.duplicates));
        addRow("Координаты и углы", info.finite ? "конечные (finite)" : "есть NaN/Inf");
        addRow("Метка сброса кадра", isFinite(info.resetMs)
               ? (info.resetMs + " мс · индекс " + info.resetIdx + " из " + info.total) : "—");
        simResetResult.text = TD.sim03Summary(info);
    }

    /* SIM-01: физически скорректированный минимум против реального времени. */
    function updateSimBound() {
        var isSim = !!root.data && root.data.test === "SIM-01";
        simBoundPanel.visible = isSim;
        simBoundModel.clear();
        if (!isSim) { simBoundResult.text = ""; return; }
        var rows = TD.sim01BoundRows();
        for (var i = 0; i < rows.length; ++i)
            simBoundModel.append(rows[i]);
        simBoundResult.text = TD.sim01BoundResult();
    }

    /* SIM-05: «ДО / ПОСЛЕ», ДВОЙНОЙ VERDICT (качество/время) и физический предел. */
    function updateSimCheck() {
        var isCheck = !!root.data && root.data.test === "SIM-05";
        simCheckPanel.visible = isCheck;
        simCheckModel.clear();
        simCheckVerdictModel.clear();
        simCheckReasonModel.clear();
        simCheckStepsModel.clear();
        if (!isCheck) {
            simCheckDual.text = "";
            simCheckResult.text = "";
            simCheckStepsResult.text = "";
            return;
        }
        var rows = TD.sim05Rows(root.data);
        for (var i = 0; i < rows.length; ++i)
            simCheckModel.append(rows[i]);
        var vr = TD.sim05VerdictRows(root.data);
        for (i = 0; i < vr.length; ++i)
            simCheckVerdictModel.append(vr[i]);
        var rr = TD.sim05ReasonRows(root.data);
        for (i = 0; i < rr.length; ++i)
            simCheckReasonModel.append(rr[i]);
        simCheckDual.text = TD.sim05DualText(root.data);
        simCheckResult.text = TD.sim05Result(root.data);
        fillTuneSteps(simCheckStepsModel, simCheckStepsResult, root.data.autotune, TD.SIM05_CFG);
    }

    /* SIM-04: реальный .so + настоящий автотюнер; R23 — ШАГ VERDICT отдельно
       от неприменимой глобальной метрики 2°. */
    function updateSim04() {
        var is04 = !!root.data && root.data.test === "SIM-04";
        sim04Panel.visible = is04;
        sim04Model.clear();
        sim04StepsModel.clear();
        if (!is04) { sim04StepResult.text = ""; sim04Result.text = ""; sim04StepsResult.text = ""; return; }
        var rows = TD.sim04Rows(root.data);
        for (var i = 0; i < rows.length; ++i)
            sim04Model.append(rows[i]);
        sim04StepResult.text = TD.sim04StepText(root.data);
        sim04Result.text = TD.sim04Result(root.data);
        fillTuneSteps(sim04StepsModel, sim04StepsResult, root.data.autotune, TD.SIM05_CFG);
    }

    /* SIM-06: приёмочные тесты ДО/ПОСЛЕ автотюна (панель возвращена). Все
       строки читаются из data.acceptance (GoenSim.acceptanceSuite) через TD. */
    function updateSim06() {
        var is06 = !!root.data && root.data.test === "SIM-06";
        sim06Panel.visible = is06;
        sim06Model.clear();
        if (!is06) {
            sim06Gains.text = "";
            sim06Summary.text = "";
            sim06Time.text = "";
            sim06Reasons.text = "";
            sim06FailLine.text = "";
            sim06Detail.text = "";
            return;
        }
        var rows = TD.sim06Rows(root.data);
        for (var i = 0; i < rows.length; ++i)
            sim06Model.append(rows[i]);
        sim06Gains.text = TD.sim06Gains(root.data);
        sim06Summary.text = TD.sim06Summary(root.data);
        sim06Time.text = TD.sim06TimeLine(root.data);
        sim06Reasons.text = TD.sim06Reasons(root.data);
        sim06FailLine.text = TD.sim06FailLine(root.data);
        sim06Detail.text = TD.sim06Detail(root.data);
    }

    function updatePanel() {
        var d = root.data, m = root.metrics;
        if (!d || !m)
            return;

        // Если в данных нет ни одного валидного expected-угла, max=0 не является
        // доказательством прохождения теста — показываем вердикт «нет данных».
        var noAngles = (m.dataOk === false);
        /* HW-* без актуального прогона получают явное состояние «НЕТ ТЕКУЩИХ
           ДАННЫХ»: ни PASS, ни FAIL. Историческая синтетика сюда не попадает.
           QA-03 (пользовательские JSON с невалидными углами) сохраняет прежний
           вердикт «✗ FAIL — НЕТ ДАННЫХ». */
        var noCurrent = (d.noCurrentData === true);
        var cr = TD.currentResult(d.test);
        var is06 = d.test === "SIM-06";
        /* SIM-06: VERDICT страницы честно остаётся ✗ FAIL по времени (R22) —
           перерасход > 50 % открытый дефект, страницу НЕ превращаем в PASS, хотя
           таблица приёмочных тестов даёт 5/5 PASS по КАЧЕСТВУ. Траектория плеера
           тоже показывает реальное отставание (общая метрика FAIL). */
        var pass = (m.pass && !noAngles) && !is06;
        verdictText.text = noCurrent ? "НЕТ ТЕКУЩИХ ДАННЫХ"
                                     : (noAngles ? "✗ FAIL — НЕТ ДАННЫХ" : (pass ? "✓ PASS" : "✗ FAIL"));
        verdictBox.color = noCurrent ? "#2d2718" : (pass ? "#10291c" : "#2d1414");
        verdictBox.border.color = noCurrent ? "#8d6b2f" : (pass ? "#2f7d4f" : "#8d3b3b");
        verdictText.color = noCurrent ? "#fcd34d" : (pass ? "#86efac" : "#fca5a5");
        verdictDetail.text = noCurrent
            ? "Отдельного актуального прогона по " + d.test + " нет; исторические метрики не выдаются за текущие. PASS/FAIL не выставляется.\n" +
              "ТЕКУЩИЙ PC-ПРОГОН: " + cr.verdict + " — " + cr.detail
            : (noAngles
            ? "Нет валидных expected_yaw/expected_pitch: метрики углов не рассчитаны"
            : "Порог " + root.thr.toFixed(1) + "° · max yaw " +
              TD.fmt(m.yaw.max) + "° / pitch " + TD.fmt(m.pitch.max) + "°" +
              (m.rateOk === false ? " · частота команд вне полосы 50/100 Гц ±15 %" : "") +
              (m.straightOk === false ? " · perp=" + TD.fmt(m.perp) + "° (>0.6° → FAIL)" +
                                         " · знакоперемены поперечной скорости=" + m.turns : "") +
              (d.test === "SIM-04" ? " · R23: глобальная метрика неприменима к ступенчатой уставке, см. «ШАГ VERDICT»" : "") +
              (d.test === "SIM-05" ? " · двойной VERDICT (качество/время) в панели SIM-05" : "") +
              (is06 ? " · VERDICT ✗ FAIL по времени (R22): перерасход > 50 % — информационно, не критерий; 5/5 PASS — только качество; порог не ослаблен, константы уточнены по замеру платы (панель SIM-06)" : "") +
              "\nТЕКУЩИЙ PC-ПРОГОН: " + cr.verdict +
              " — " + cr.detail);

        var okY = m.yaw.n > 0, okP = m.pitch.n > 0;
        metricsModel.clear();
        metricsModel.append({ label: "Азимут avg/max/p95",
            value: fmtMetric(m.yaw.avg, okY) + " / " + fmtMetric(m.yaw.max, okY) + " / " + fmtMetric(m.yaw.p95, okY) + " °" });
        metricsModel.append({ label: "Угол места avg/max/p95",
            value: fmtMetric(m.pitch.avg, okP) + " / " + fmtMetric(m.pitch.max, okP) + " / " + fmtMetric(m.pitch.p95, okP) + " °" });
        metricsModel.append({ label: "Наибольшая задержка", value: m.longestSec.toFixed(2) + " с" });
        metricsModel.append({ label: "Доля locked", value: (m.lockedFrac * 100).toFixed(1) + " %" });
        metricsModel.append({ label: "Число кадров", value: String(m.frames) });
        metricsModel.append({ label: "Частота команд", value: m.cmdFreq.toFixed(1) + " Гц" });
        metricsModel.append({ label: "Обновления команд", value: m.cmdUpdates.toFixed(1) + " Гц" });
        metricsModel.append({ label: "Невалидных отсчётов", value: String(m.badN) });
        metricsModel.append({ label: "Источник", value: d.source });

        var T = TD.TESTS[d.test];
        var note = TD.thresholdNote(d.test);
        if (T && Math.abs(root.thr - TD.thresholdFor(d.test)) > 0.001)
            note += " · текущий порог " + root.thr.toFixed(1) + "°";
        descText.text = d.test + " · " + d.name + "   [" + (d.duration_ms / 1000).toFixed(1) + " с]\n" +
                        (d.noCurrentData
                            ? "НЕТ ТЕКУЩИХ ДАННЫХ: отдельного прогона нет; описание ниже — историческая справка, не текущий результат.\n"
                            : "") +
                        note + "\n" +
                        (T ? T.desc : "Данные загружены пользователем. Показаны три линии визирования и критерии выбранного теста (если ID распознан).");
        critModel.clear();
        var crit = T ? T.crit : ["Сверьте метрики с критериями TEST_PLAN для указанного ID"];
        for (var j = 0; j < crit.length; ++j)
            critModel.append({ line: crit[j] });
        updateSimBound();
        updateSimCompare();
        updateSimAutotune();
        updateSimReset();
        updateSimCheck();
        updateSim04();
        updateSim06();
    }

    function redraw() {
        if (!root.data)
            return;
        var s = TD.sampleAt(root.data, root.curMs);
        root.currentSample = s;

        planeYaw.sample = s;
        planeYaw.range = root.ranges.yaw;
        planeYaw.requestPaint();

        planePitch.sample = s;
        planePitch.range = root.ranges.pitch;
        planePitch.requestPaint();

        var visualOk = !!s && isFinite(s.visual_yaw) && isFinite(s.visual_pitch);
        video.sample = s;
        video.data = root.data;
        video.curMs = root.curMs;
        video.visualInvalid = !!s && !visualOk;
        video.zoom = root.videoZoom;
        video.fit = root.videoFit;
        video.pan = root.videoPan;
        video.requestPaint();
        if (!s) {
            videoStatusText.text = "НЕТ ОТСЧЁТОВ";
            videoStatusText.color = "#7dd3fc";
        } else if (!visualOk) {
            videoStatusText.text = "НЕВАЛИДНО · КООРДИНАТЫ РАМКИ";
            videoStatusText.color = "#fbbf24";
        } else if (s.locked) {
            videoStatusText.text = "ЗАХВАТ · ЗЕЛЁНАЯ РАМКА";
            videoStatusText.color = "#4ade80";
        } else {
            videoStatusText.text = "ПОТЕРЯ · КРАСНАЯ РАМКА";
            videoStatusText.color = "#f87171";
        }

        graph.data = root.data;
        graph.metrics = root.metrics;
        graph.threshold = root.thr;
        graph.curMs = root.curMs;
        graph.requestPaint();

        timeLabel.text = (root.curMs / 1000).toFixed(2) + " / " +
                         (root.data.duration_ms / 1000).toFixed(2) + " с";
        var dur = root.data.duration_ms;
        var target = dur > 0 ? Math.round(TD.clamp(root.curMs / dur, 0, 1) * 1000) : 0;
        // Синхронизируем всегда: условие «> 1» пропускало последний шаг (999 вместо 1000).
        if (timeSlider.value !== target)
            timeSlider.value = target;
    }

    function applyThreshold() {
        // Строгий разбор (контракт §3.1): «2.5», «2,5», «+2», «2.», «-5» допустимы
        // и клампятся; «3abc», «abc», пустая строка отклоняются с сообщением.
        var raw = thresholdField.text.trim().replace(",", ".");
        var valid = /^[+-]?(\d+(\.\d*)?|\.\d+)$/.test(raw);
        var v = valid ? Number(raw) : NaN;
        if (!valid || !isFinite(v)) {
            thresholdField.text = root.thr.toFixed(1);
            statusText.text = "Некорректный порог: введите число от 0.1 до 100";
            return;
        }
        // Верхняя граница 100° покрывает порог HW-48 (36°) из TEST_PLAN.
        root.thr = TD.clamp(v, 0.1, 100);
        thresholdField.text = root.thr.toFixed(1);
        statusText.text = "Порог: " + root.thr.toFixed(1) + "°";
        if (root.data) {
            root.metrics = TD.computeMetrics(root.data, root.thr);
            updatePanel();
            root.redraw();
        }
    }

    function loadData(data, keepTest) {
        root.data = data;
        root.ranges = TD.computeRanges(data);
        // Незафиксированный ввод в поле порога не должен молча применяться
        // при смене теста/загрузке данных: возвращаем отображение к root.thr.
        thresholdField.text = root.thr.toFixed(1);
        root.metrics = TD.computeMetrics(data, root.thr);
        root.curMs = 0;
        root.playing = false;
        root.updatePlayButton();
        if (!keepTest && TD.TESTS[data.test]) {
            selectTest(data.test);
        } else if (!TD.TESTS[data.test]) {
            // Неизвестный ID: не выдаём его за предыдущий демо-тест.
            root.testId = data.test;
            suppressCombo = true;
            testCombo.currentIndex = -1;
            suppressCombo = false;
        }
        updatePanel();
        redraw();
    }

    function loadDemo(id) {
        if (!TD.TESTS[id]) {
            statusText.text = "Демо для '" + id + "' недоступно";
            return;
        }
        root.source = "demo";
        applyTestThreshold(id);
        // Число отсчётов берём из сгенерированных данных: для SIM-02 его
        // определяет модель автотюнера, а не справочник тестов.
        var demo = TD.generateDemo(id);
        demoHint.text = "Демо: " + id + " · " + demo.samples.length +
                        " отсчётов · Порог " + root.thr.toFixed(1) + "° (TEST_PLAN)";
        statusText.text = "";
        loadData(demo, false);
    }

    function loadJsonUrl(url) {
        var textUrl = "" + url;
        var shown = textUrl.replace(/^file:\/\//, "");
        var status = 0, body = "";
        try {
            var xhr = new XMLHttpRequest();
            xhr.open("GET", textUrl, false);
            xhr.send();
            // При отключённом QML_XHR_ALLOW_FILE_READ доступ к status/responseText
            // тоже может бросить «Invalid state» — ловим всё в одном блоке.
            status = xhr.status;
            body = "" + (xhr.responseText || "");
        } catch (err) {
            statusText.text = "Ошибка чтения файла: " + err +
                              " (нужен QML_XHR_ALLOW_FILE_READ=1 или проверьте путь)";
            return;
        }
        if (status !== 0 && (status < 200 || status >= 300)) {
            statusText.text = "Ошибка чтения файла: HTTP " + status + " (проверьте путь)";
            return;
        }
        if (!body.trim()) {
            statusText.text = "Ошибка чтения файла: пустой ответ " +
                              "(нужен QML_XHR_ALLOW_FILE_READ=1 или проверьте путь)";
            return;
        }
        var obj;
        try {
            obj = JSON.parse(body);
        } catch (err) {
            // R12: внутренний текст исключения движка не показываем.
            statusText.text = "Ошибка разбора JSON: проверьте синтаксис файла";
            return;
        }
        var data;
        try {
            data = TD.normalize(obj, "JSON: " + shown);
        } catch (err) {
            statusText.text = "Ошибка данных: " + err;
            return;
        }
        root.source = "json";
        // Неизвестный ID получает порог 2°, известный — порог из TEST_PLAN.
        applyTestThreshold(data.test);
        demoHint.text = "JSON: " + shown + " · " + data.samples.length + " отсчётов · " +
                        TD.thresholdNote(data.test);
        statusText.text = data.warning ? ("Внимание: " + data.warning)
                                       : ("Загружено: " + data.samples.length + " отсчётов");
        if (TD.TESTS[data.test])
            selectTest(data.test);
        loadData(data, true);
    }

    function loadJsonPath(path) {
        var p = path.trim();
        if (!p)
            return;
        loadJsonUrl(Qt.resolvedUrl(p));
    }

    /* ---------- Инициализация ---------- */
    Component.onCompleted: {
        for (var i = 0; i < TD.TEST_ORDER.length; ++i) {
            var id = TD.TEST_ORDER[i];
            testsModel.append({ tid: id, label: id + " — " + TD.TESTS[id].name });
        }
        legendModel.append({ lineColor: "#4ade80", caption: "ожидаемая линия визирования (цель)" });
        legendModel.append({ lineColor: "#fb923c", caption: "реальное наведение платформы" });
        legendModel.append({ lineColor: "#60a5fa", caption: "визуальная (по рамке трекера)" });
        legendModel.append({ lineColor: "#f87171", caption: "порог ошибки" });
        legendModel.append({ lineColor: "#fbbf24", caption: "линия ошибки в кадре (px / °)" });

        testCombo.currentIndex = findTestIndex("HW-37");
        root.testId = "HW-37";
        root.initializing = false;
        loadDemo("HW-37");
    }

    /* ---------- Плеер: тик по времени ---------- */
    Timer {
        id: playTimer
        interval: 16
        repeat: true
        running: root.playing
        property real lastTs: 0
        onTriggered: {
            var now = Date.now();
            if (!lastTs)
                lastTs = now;
            var dt = Math.min(100, now - lastTs);
            lastTs = now;
            root.curMs += dt * root.speed;
            if (root.curMs >= root.data.duration_ms) {
                root.curMs = root.data.duration_ms;
                root.playing = false;
                root.updatePlayButton();
            }
            root.redraw();
        }
        onRunningChanged: { if (!running) lastTs = 0; }
    }

    FileDialog {
        id: fileDialog
        title: "Выберите JSON-файл с отсчётами"
        nameFilters: ["JSON files (*.json)", "All files (*)"]
        onAccepted: root.loadJsonUrl(selectedFile)
    }

    /* ---------- Интерфейс ----------
       Вся рабочая область помещена в Flickable. При 1180×760/1500×800
       включено уплотнение (compactLayout): плеер и слайдер видны без
       прокрутки при сохранении Layout.minimumHeight панелей. При
       небольшой высоте (800×600) контент больше вьюпорта и Flickable
       остаётся доступным для прокрутки. */
    Flickable {
        id: mainFlick
        anchors.fill: parent
        anchors.margins: 14
        clip: true
        // Keys нельзя присоединить к Window/ApplicationWindow (не Item), поэтому
        // обработчик Space висит на корневом Flickable и получает не поглощённые
        // дочерними элементами нажатия; focus даёт ему клавиатурный фокус.
        focus: true
        Keys.onSpacePressed: {
            if (root.spaceKeyTargetIsText())
                return;
            root.togglePlay();
        }
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: mainColumn.width
        contentHeight: mainColumn.height
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: mainColumn
            width: Math.max(mainFlick.width, 1100)
            height: Math.max(mainFlick.height, implicitHeight)
            spacing: root.outerSpacing

        /* Шапка */
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 80
            color: "#122033"
            radius: 12
            border.color: "#23354a"
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 16

                Rectangle {
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    Layout.alignment: Qt.AlignVCenter
                    radius: 19
                    color: "transparent"
                    border.color: "#7dd3fc"
                    border.width: 2
                    Text {
                        anchors.centerIn: parent
                        text: "◎"
                        color: "#7dd3fc"
                        font.pixelSize: 26
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: "Визуализатор тестов автомата сопровождения"
                        color: "#dbe7f4"
                        font.pixelSize: 21
                        font.bold: true
                    }
                    Text {
                        text: "GOEN-220 / RK3588 · азимут, угол места, ошибка отставания контура"
                        color: "#8ca4bd"
                        font.pixelSize: 14
                    }
                }

                ColumnLayout {
                    Layout.preferredWidth: 380
                    spacing: 2
                    Text {
                        text: "ВЫБОР ТЕСТА"
                        color: "#8ca4bd"
                        font.pixelSize: 13
                        font.letterSpacing: 1
                    }
                    ComboBox {
                        id: testCombo
                        objectName: "testCombo"   // identifiers for headless probes
                        Layout.fillWidth: true
                        implicitHeight: 44
                        font.pixelSize: 14
                        model: testsModel
                        textRole: "label"
                        onCurrentIndexChanged: {
                            if (root.initializing || root.suppressCombo || currentIndex < 0 || testsModel.count === 0)
                                return;
                            var tid = testsModel.get(currentIndex).tid;
                            root.testId = tid;
                            root.loadDemo(tid);
                        }
                    }
                }
            }
        }

        /* Панель источника данных */
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 64
            color: "#111a25"
            radius: 10
            border.color: "#23354a"
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Button {
                    implicitHeight: 44
                    font.pixelSize: 14
                    id: demoButton
                    text: "Демо"
                    highlighted: root.source === "demo"
                    onClicked: root.loadDemo(root.testId)
                }
                Button {
                    implicitHeight: 44
                    font.pixelSize: 14
                    id: jsonButton
                    text: "Загрузить JSON"
                    highlighted: root.source === "json"
                    onClicked: {
                        // Источник переключается только после успешной загрузки,
                        // чтобы отмена диалога не меняла подсветку/данные.
                        fileDialog.open();
                    }
                }
                Button {
                    implicitHeight: 44
                    font.pixelSize: 14
                    id: trapezoidGraphButton
                    objectName: "trapezoidGraphButton"
                    text: "График трапеции"
                    onClicked: root.openTrapezoidGraph()
                }
                Button {
                    implicitHeight: 44
                    font.pixelSize: 14
                    id: largeMoveGraphButton
                    objectName: "largeMoveGraphButton"
                    text: "Большие ходы (спираль)"
                    onClicked: root.openLargeMoveGraph()
                }
                Text {
                    id: demoHint
                    Layout.fillWidth: true
                    color: "#8ca4bd"
                    font.pixelSize: 13
                    elide: Text.ElideRight
                    text: ""
                }
                TextField {
                    id: filePathField
                    Layout.preferredWidth: 270
                    implicitHeight: 44
                    placeholderText: "путь к .json (необязательно)"
                    font.pixelSize: 14
                    onAccepted: root.loadJsonPath(text)
                }
                Button {
                    implicitHeight: 44
                    font.pixelSize: 14
                    text: "Загрузить путь"
                    onClicked: root.loadJsonPath(filePathField.text)
                }
                Text {
                    id: statusText
                    Layout.preferredWidth: 260
                    color: "#7dd3fc"
                    font.pixelSize: 13
                    elide: Text.ElideRight
                    text: ""
                }
            }
        }

        /* Основная область */
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: root.panelSpacing

                /* Синтетический видеокадр с рамкой захвата */
                Rectangle {
                    Layout.fillWidth: true
                    // Кадр занимает всю ширину панели; по высоте — обрезка
                    // и центрирование на цели, при zoom > 1 — прокрутка.
                    Layout.preferredHeight: Math.max(root.compactLayout ? 160 : 180, Math.min(320, Math.round(mainFlick.height * (root.compactLayout ? 0.22 : 0.25))))
                    Layout.minimumHeight: 160
                    color: "#111a25"
                    radius: 11
                    border.color: "#23354a"
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            spacing: 8
                            Text {
                                text: "ВИДЕОКАДР — рамка захвата / линия визирования"
                                color: "#bcd3e8"
                                font.pixelSize: 15
                                font.bold: true
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Text {
                                id: videoStatusText
                                text: "СИНТЕТИЧЕСКИЙ КАДР"
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                font.letterSpacing: 1
                                Layout.maximumWidth: 230
                                elide: Text.ElideRight
                            }
                            Button {
                                id: fitButton
                                text: "Вписать"
                                implicitHeight: 44
                                font.pixelSize: 13
                                leftPadding: 12
                                rightPadding: 12
                                Layout.preferredWidth: 96
                                Layout.minimumWidth: 96
                                highlighted: root.videoFit
                                onClicked: root.setVideoZoom(1, true)
                            }
                            Button {
                                id: zoom1Button
                                text: "1×"
                                implicitHeight: 44
                                font.pixelSize: 13
                                leftPadding: 12
                                rightPadding: 12
                                Layout.preferredWidth: 56
                                Layout.minimumWidth: 56
                                highlighted: !root.videoFit && root.videoZoom === 1
                                onClicked: root.setVideoZoom(1, false)
                            }
                            Button {
                                id: zoom2Button
                                text: "2×"
                                implicitHeight: 44
                                font.pixelSize: 13
                                leftPadding: 12
                                rightPadding: 12
                                Layout.preferredWidth: 56
                                Layout.minimumWidth: 56
                                highlighted: !root.videoFit && root.videoZoom === 2
                                onClicked: root.setVideoZoom(2, false)
                            }
                            Button {
                                id: zoom3Button
                                text: "3×"
                                implicitHeight: 44
                                font.pixelSize: 13
                                leftPadding: 12
                                rightPadding: 12
                                Layout.preferredWidth: 56
                                Layout.minimumWidth: 56
                                highlighted: !root.videoFit && root.videoZoom === 3
                                onClicked: root.setVideoZoom(3, false)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 6
                            VideoCanvas {
                                id: video
                                objectName: "videoCanvas"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                MouseArea {
                                    anchors.fill: parent
                                    acceptedButtons: Qt.NoButton
                                    onWheel: {
                                        if (!root.videoFit && root.videoZoom > 1) {
                                            root.videoPan = TD.clamp(root.videoPan - wheel.angleDelta.y / 6000, 0, 1);
                                            videoPanSlider.value = root.videoPan;
                                            video.pan = root.videoPan;
                                            wheel.accepted = true;
                                        }
                                    }
                                }
                            }
                            Slider {
                                id: videoPanSlider
                                orientation: Qt.Vertical
                                Layout.preferredWidth: 32
                                Layout.fillHeight: true
                                from: 0
                                to: 1
                                stepSize: 0.01
                                value: 0.5
                                visible: !root.videoFit && root.videoZoom > 1
                                onMoved: {
                                    root.videoPan = value;
                                    video.pan = value;
                                    video.requestPaint();
                                }
                            }
                        }
                    }
                }

                /* Две плоскости */
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(root.compactLayout ? 140 : 150, Math.min(220, Math.round(mainFlick.height * (root.compactLayout ? 0.19 : 0.22))))
                    Layout.minimumHeight: 140
                    spacing: 12

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: "#111a25"
                        radius: 11
                        border.color: "#23354a"
                        border.width: 1
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6
                            Text {
                                text: "АЗИМУТ (yaw / ось Z) — вид сверху"
                                color: "#bcd3e8"
                                font.pixelSize: 15
                                font.bold: true
                            }
                            PlaneCanvas {
                                id: planeYaw
                                plane: "yaw"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: "#111a25"
                        radius: 11
                        border.color: "#23354a"
                        border.width: 1
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6
                            Text {
                                text: "УГОЛ МЕСТА (pitch / ось X) — вид сбоку"
                                color: "#bcd3e8"
                                font.pixelSize: 15
                                font.bold: true
                            }
                            PlaneCanvas {
                                id: planePitch
                                plane: "pitch"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                            }
                        }
                    }
                }

                /* График ошибки */
                Rectangle {
                    Layout.fillWidth: true
                    // График сохраняет предпочтительную высоту: при canvas < 60 px
                    // TD.drawGraph не рисует сетку и кривые (ph = h - 50 < 10).
                    Layout.preferredHeight: Math.max(150, Math.min(200, Math.round(mainFlick.height * 0.21)))
                    Layout.minimumHeight: 110
                    color: "#111a25"
                    radius: 11
                    border.color: "#23354a"
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 4

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "ОШИБКА ОТСТАВАНИЯ ВО ВРЕМЕНИ"
                                color: "#bcd3e8"
                                font.pixelSize: 15
                                font.bold: true
                                Layout.fillWidth: true
                            }
                            Text { text: "Порог"; color: "#8ca4bd"; font.pixelSize: 13 }
                            TextField {
                                id: thresholdField
                                Layout.preferredWidth: 80
                                implicitHeight: 44
                                text: "2.0"
                                font.pixelSize: 14
                                onEditingFinished: root.applyThreshold()
                                onAccepted: root.applyThreshold()
                            }
                            Text { text: "°"; color: "#8ca4bd"; font.pixelSize: 13 }
                        }

                        GraphCanvas {
                            id: graph
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            Text { text: "▬ |Δyaw|, °"; color: "#60a5fa"; font.pixelSize: 13 }
                            Text { text: "▬ |Δpitch|, °"; color: "#f472b6"; font.pixelSize: 13 }
                            Text { text: "-- порог"; color: "#f87171"; font.pixelSize: 13 }
                            Text { Layout.fillWidth: true; text: "" }
                        }
                    }
                }

                /* Плеер */
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 72
                    Layout.minimumHeight: 64
                    color: "#111a25"
                    radius: 11
                    border.color: "#23354a"
                    border.width: 1

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 10

                        Button {
                            implicitHeight: 44
                            font.pixelSize: 14
                            Layout.minimumWidth: 150
                            id: resetButton
                            text: "⏮ В начало"
                            onClicked: {
                                root.playing = false;
                                root.curMs = 0;
                                root.updatePlayButton();
                                root.redraw();
                            }
                        }
                        Button {
                            id: playButton
                            objectName: "playButton"
                            text: "▶ Воспроизвести"
                            highlighted: true
                            implicitHeight: 44
                            font.pixelSize: 14
                            Layout.minimumWidth: 210
                            Layout.preferredWidth: 210
                            onClicked: root.togglePlay()
                        }
                        Slider {
                            id: timeSlider
                            Layout.fillWidth: true
                            implicitHeight: 44
                            from: 0
                            to: 1000
                            stepSize: 1
                            value: 0
                            onMoved: {
                                if (!root.data)
                                    return;
                                root.curMs = value / 1000 * root.data.duration_ms;
                                root.redraw();
                            }
                        }
                        Text {
                            id: timeLabel
                            Layout.preferredWidth: 170
                            color: "#7dd3fc"
                            font.pixelSize: 15
                            font.family: "monospace"
                            horizontalAlignment: Text.AlignRight
                            text: "0.00 / 0.00 с"
                        }
                        Text { text: "Скорость"; color: "#8ca4bd"; font.pixelSize: 13 }
                        ComboBox {
                            id: speedCombo
                            Layout.preferredWidth: 100
                            implicitHeight: 44
                            font.pixelSize: 14
                            model: speedModel
                            textRole: "caption"
                            currentIndex: 1
                            onCurrentIndexChanged: {
                                if (currentIndex >= 0 && currentIndex < speedModel.count)
                                    root.speed = speedModel.get(currentIndex).value;
                            }
                        }
                    }
                }
            }

            /* Правая панель */
            Rectangle {
                Layout.preferredWidth: 380
                Layout.fillHeight: true
                color: "#111a25"
                radius: 11
                border.color: "#23354a"
                border.width: 1

                Flickable {
                    anchors.fill: parent
                    anchors.margins: 12
                    contentWidth: width
                    contentHeight: sideColumn.implicitHeight
                    clip: true

                    Column {
                        id: sideColumn
                        width: parent.width
                        spacing: 12

                        Rectangle {
                            id: verdictBox
                            width: parent.width
                            height: verdictColumn.implicitHeight + 20
                            radius: 9
                            color: "#10291c"
                            border.color: "#2f7d4f"
                            border.width: 1
                            Column {
                                id: verdictColumn
                                anchors.centerIn: parent
                                width: parent.width - 20
                                Text {
                                    id: verdictText
                                    width: parent.width
                                    text: "—"
                                    color: "#86efac"
                                    font.pixelSize: 20
                                    font.bold: true
                                }
                                Text {
                                    id: verdictDetail
                                    width: parent.width
                                    color: "#c4d6e8"
                                    font.pixelSize: 14
                                    wrapMode: Text.WordWrap
                                    text: ""
                                }
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 6
                            Text {
                                text: "МЕТРИКИ"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            Repeater {
                                model: metricsModel
                                delegate: RowLayout {
                                    id: metricRow
                                    required property string label
                                    required property string value
                                    width: sideColumn.width
                                    spacing: 4
                                    Text {
                                        text: metricRow.label
                                        color: "#8ca4bd"
                                        font.pixelSize: 14
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: metricRow.value
                                        color: "#e9f4ff"
                                        font.pixelSize: 14
                                        font.family: "monospace"
                                    }
                                }
                            }
                        }

                        /* SIM-01: comparison table (trapezoid ON vs OFF).
                           Inside the existing side-panel Flickable: no new
                           minimum heights, so QA-QML-01 main layout is intact. */
                        Column {
                            id: simComparePanel
                            objectName: "simComparePanel"
                            width: parent.width
                            visible: false
                            spacing: 5

                            Text {
                                text: "СРАВНЕНИЕ: ТРАПЕЦИЯ ВКЛ / ВЫКЛ (SIM-01)"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            RowLayout {
                                width: sideColumn.width
                                spacing: 4
                                Text {
                                    text: "Метрика"
                                    color: "#8ca4bd"
                                    font.pixelSize: 12
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: "ВКЛ"
                                    color: "#7dd3fc"
                                    font.pixelSize: 12
                                    font.bold: true
                                    Layout.preferredWidth: 76
                                    horizontalAlignment: Text.AlignRight
                                }
                                Text {
                                    text: "ВЫКЛ"
                                    color: "#7dd3fc"
                                    font.pixelSize: 12
                                    font.bold: true
                                    Layout.preferredWidth: 76
                                    horizontalAlignment: Text.AlignRight
                                }
                            }
                            Repeater {
                                model: simCompareModel
                                delegate: RowLayout {
                                    id: simCompareRow
                                    required property string label
                                    required property string onValue
                                    required property string offValue
                                    width: sideColumn.width
                                    spacing: 4
                                    Text {
                                        text: simCompareRow.label
                                        color: "#c4d6e8"
                                        font.pixelSize: 12
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: simCompareRow.onValue
                                        color: "#e9f4ff"
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                        Layout.preferredWidth: 76
                                        horizontalAlignment: Text.AlignRight
                                    }
                                    Text {
                                        text: simCompareRow.offValue
                                        color: "#e9f4ff"
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                        Layout.preferredWidth: 76
                                        horizontalAlignment: Text.AlignRight
                                    }
                                }
                            }
                        }

                        /* SIM-02: one row per autotune step + result line.
                           Inside the existing side-panel Flickable; no new
                           minimum heights, so QA-QML-01 is not affected. */
                        Column {
                            id: simAutotunePanel
                            objectName: "simAutotunePanel"
                            width: parent.width
                            visible: false
                            spacing: 4

                            Text {
                                text: "ШАГИ АВТОТЮНЕРА (SIM-02)"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            Repeater {
                                model: simAutotuneModel
                                delegate: Column {
                                    id: tuneStepRow
                                    required property string axis
                                    required property string cand
                                    required property string gains
                                    required property string target
                                    required property string actual
                                    required property string settle
                                    required property string tmin
                                    required property string over
                                    required property string flips
                                    required property string holdDev
                                    required property bool passed
                                    width: simAutotunePanel.width
                                    spacing: 1

                                    RowLayout {
                                        width: parent.width
                                        spacing: 4
                                        Text {
                                            text: tuneStepRow.axis + " · cand " + tuneStepRow.cand
                                            color: "#bcd3e8"
                                            font.pixelSize: 12
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: "Kp/Kd " + tuneStepRow.gains
                                            color: "#e9f4ff"
                                            font.pixelSize: 12
                                            font.family: "monospace"
                                        }
                                        Text {
                                            text: tuneStepRow.passed ? "PASS" : "FAIL"
                                            color: tuneStepRow.passed ? "#86efac" : "#fca5a5"
                                            font.pixelSize: 12
                                            font.bold: true
                                        }
                                    }
                                    Text {
                                        text: "t/a " + tuneStepRow.target + "/" + tuneStepRow.actual +
                                              " · set " + tuneStepRow.settle +
                                              " · Tmin " + tuneStepRow.tmin +
                                              " · over " + tuneStepRow.over +
                                              " · flips " + tuneStepRow.flips +
                                              " · hold " + tuneStepRow.holdDev
                                        width: parent.width
                                        color: "#8ca4bd"
                                        font.pixelSize: 11
                                        font.family: "monospace"
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                            Text {
                                id: simAutotuneResult
                                objectName: "simAutotuneResult"
                                width: parent.width
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                        }

                        /* SIM-03: automaton summary for the real-tracker trace.
                           Inside the existing side-panel Flickable; no new
                           minimum heights, so QA-QML-01 is not affected. */
                        Column {
                            id: simResetPanel
                            objectName: "simResetPanel"
                            width: parent.width
                            visible: false
                            spacing: 5

                            Text {
                                text: "АВТОМАТ СОПРОВОЖДЕНИЯ: СБРОС КАДРА (SIM-03)"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            Repeater {
                                model: simResetModel
                                delegate: RowLayout {
                                    id: simResetRow
                                    required property string label
                                    required property string value
                                    width: sideColumn.width
                                    spacing: 4
                                    Text {
                                        text: simResetRow.label
                                        color: "#c4d6e8"
                                        font.pixelSize: 12
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: simResetRow.value
                                        color: "#e9f4ff"
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                        Layout.preferredWidth: 190
                                        horizontalAlignment: Text.AlignRight
                                    }
                                }
                            }
                            Text {
                                id: simResetResult
                                objectName: "simResetResult"
                                width: parent.width
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                        }

                        /* SIM-01 / R22: физически скорректированный минимум времени. */
                        Column {
                            id: simBoundPanel
                            objectName: "simBoundPanel"
                            width: parent.width
                            visible: false
                            spacing: 5
                            Text {
                                text: "ТЕОРЕТИЧЕСКИЙ МИНИМУМ (ФИЗИЧЕСКАЯ МОДЕЛЬ ГСП)"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            Repeater {
                                model: simBoundModel
                                delegate: RowLayout {
                                    id: simBoundRow
                                    required property string label
                                    required property string value
                                    width: sideColumn.width
                                    spacing: 4
                                    Text {
                                        text: simBoundRow.label
                                        color: "#8ca4bd"
                                        font.pixelSize: 12
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: simBoundRow.value
                                        color: "#e9f4ff"
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                        Layout.preferredWidth: 220
                                        horizontalAlignment: Text.AlignRight
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                            Text {
                                id: simBoundResult
                                objectName: "simBoundResult"
                                width: parent.width
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                        }

                        /* SIM-05: ДО / ПОСЛЕ автотюнера и тот же физический предел. */
                        Column {
                            id: simCheckPanel
                            objectName: "simCheckPanel"
                            width: parent.width
                            visible: false
                            spacing: 5
                            Text {
                                text: "АВТОТЮНЕР: ДО / ПОСЛЕ (SIM-05)"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            Repeater {
                                model: simCheckModel
                                delegate: RowLayout {
                                    id: simCheckRow
                                    required property string col
                                    required property string pass
                                    required property string maxErr
                                    required property string settle
                                    required property string over
                                    required property string cmdFlip
                                    required property string tv
                                    width: sideColumn.width
                                    spacing: 2
                                    Text {
                                        text: simCheckRow.col
                                        color: "#8ca4bd"
                                        font.pixelSize: 11
                                        Layout.fillWidth: true
                                    }
                                    Text { text: simCheckRow.pass; color: "#e9f4ff"; font.pixelSize: 11; font.family: "monospace"; Layout.preferredWidth: 56 }
                                    Text { text: simCheckRow.maxErr; color: "#e9f4ff"; font.pixelSize: 11; font.family: "monospace"; Layout.preferredWidth: 50 }
                                    Text { text: simCheckRow.settle; color: "#e9f4ff"; font.pixelSize: 11; font.family: "monospace"; Layout.preferredWidth: 48 }
                                    Text { text: simCheckRow.over; color: "#e9f4ff"; font.pixelSize: 11; font.family: "monospace"; Layout.preferredWidth: 44 }
                                    Text { text: simCheckRow.cmdFlip; color: "#e9f4ff"; font.pixelSize: 11; font.family: "monospace"; Layout.preferredWidth: 50 }
                                    Text { text: simCheckRow.tv; color: "#e9f4ff"; font.pixelSize: 11; font.family: "monospace"; Layout.preferredWidth: 44 }
                                }
                            }
                            /* ДВА вердикта: качество и время. Оба читаются из JSON. */
                            Repeater {
                                model: simCheckVerdictModel
                                delegate: RowLayout {
                                    id: simCheckVerdictRow
                                    required property string label
                                    required property string before
                                    required property string after
                                    required property string reason
                                    required property bool beforeOk
                                    required property bool afterOk
                                    width: sideColumn.width
                                    spacing: 4
                                    Text { text: simCheckVerdictRow.label; color: "#8ca4bd"; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 90 }
                                    Text { text: simCheckVerdictRow.before; color: simCheckVerdictRow.beforeOk ? "#86efac" : "#fca5a5"; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 48 }
                                    Text { text: "→ " + simCheckVerdictRow.after; color: simCheckVerdictRow.afterOk ? "#86efac" : "#fca5a5"; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 64 }
                                    Text { text: simCheckVerdictRow.reason; color: "#c7dcef"; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                }
                            }
                            Text {
                                id: simCheckDual
                                objectName: "simCheckDual"
                                width: parent.width
                                color: "#fde68a"
                                font.pixelSize: 12
                                font.bold: true
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                            Repeater {
                                model: simCheckReasonModel
                                delegate: RowLayout {
                                    id: simCheckReasonRow
                                    required property string label
                                    required property string before
                                    required property string after
                                    required property string limit
                                    required property string note
                                    width: sideColumn.width
                                    spacing: 4
                                    Text { text: simCheckReasonRow.label; color: "#8ca4bd"; font.pixelSize: 11; Layout.preferredWidth: 150 }
                                    Text { text: simCheckReasonRow.before; color: "#e9f4ff"; font.pixelSize: 11; font.family: "monospace"; Layout.preferredWidth: 60 }
                                    Text { text: simCheckReasonRow.after; color: "#e9f4ff"; font.pixelSize: 11; font.family: "monospace"; Layout.preferredWidth: 80 }
                                    Text { text: simCheckReasonRow.limit; color: "#fbbf24"; font.pixelSize: 11; font.family: "monospace"; Layout.preferredWidth: 126 }
                                    Text { text: simCheckReasonRow.note; color: "#c7dcef"; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                }
                            }
                            Text {
                                id: simCheckResult
                                objectName: "simCheckResult"
                                width: parent.width
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                            Text {
                                text: "ШАГИ АВТОТЮНЕРА (SIM-05, T_min из калиброванной модели)"
                                color: "#8ca4bd"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            Repeater {
                                model: simCheckStepsModel
                                delegate: Column {
                                    id: simCheckStepRow
                                    required property string axis
                                    required property string cand
                                    required property string gains
                                    required property string target
                                    required property string actual
                                    required property string settle
                                    required property string tmin
                                    required property string over
                                    required property string flips
                                    required property string holdDev
                                    required property bool passed
                                    width: simCheckPanel.width
                                    spacing: 1
                                    RowLayout {
                                        width: parent.width
                                        spacing: 4
                                        Text {
                                            text: simCheckStepRow.axis + " · cand " + simCheckStepRow.cand
                                            color: "#bcd3e8"
                                            font.pixelSize: 12
                                            Layout.fillWidth: true
                                        }
                                        Text { text: "Kp/Kd " + simCheckStepRow.gains; color: "#e9f4ff"; font.pixelSize: 12; font.family: "monospace" }
                                        Text {
                                            text: simCheckStepRow.passed ? "PASS" : "FAIL"
                                            color: simCheckStepRow.passed ? "#86efac" : "#fca5a5"
                                            font.pixelSize: 12
                                            font.bold: true
                                        }
                                    }
                                    Text {
                                        text: "t/a " + simCheckStepRow.target + "/" + simCheckStepRow.actual +
                                              " · set " + simCheckStepRow.settle +
                                              " · Tmin " + simCheckStepRow.tmin +
                                              " · over " + simCheckStepRow.over +
                                              " · flips " + simCheckStepRow.flips
                                        width: parent.width
                                        color: "#8ca4bd"
                                        font.pixelSize: 11
                                        font.family: "monospace"
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                            Text {
                                id: simCheckStepsResult
                                objectName: "simCheckStepsResult"
                                width: parent.width
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                        }

                        /* SIM-04: реальный .so трекер + настоящий автотюнер. */
                        Column {
                            id: sim04Panel
                            objectName: "sim04Panel"
                            width: parent.width
                            visible: false
                            spacing: 5
                            Text {
                                text: "РЕАЛЬНЫЙ .so + АВТОТЮНЕР (SIM-04)"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            Repeater {
                                model: sim04Model
                                delegate: RowLayout {
                                    id: sim04Row
                                    required property string label
                                    required property string value
                                    width: sideColumn.width
                                    spacing: 4
                                    Text {
                                        text: sim04Row.label
                                        color: "#c4d6e8"
                                        font.pixelSize: 12
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: sim04Row.value
                                        color: "#e9f4ff"
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                        Layout.preferredWidth: 220
                                        horizontalAlignment: Text.AlignRight
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                            /* R23: ШАГ VERDICT + глобальная 2° как справка (не PASS). */
                            Text {
                                id: sim04StepResult
                                objectName: "sim04StepResult"
                                width: parent.width
                                color: "#fde68a"
                                font.pixelSize: 12
                                font.bold: true
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                            Text {
                                id: sim04Result
                                objectName: "sim04Result"
                                width: parent.width
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                            Text {
                                text: "ШАГИ АВТОТЮНЕРА (SIM-04, реальный .so)"
                                color: "#8ca4bd"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            Repeater {
                                model: sim04StepsModel
                                delegate: Column {
                                    id: sim04StepRow
                                    required property string axis
                                    required property string cand
                                    required property string gains
                                    required property string target
                                    required property string actual
                                    required property string settle
                                    required property string tmin
                                    required property string over
                                    required property string flips
                                    required property string holdDev
                                    required property bool passed
                                    width: sim04Panel.width
                                    spacing: 1
                                    RowLayout {
                                        width: parent.width
                                        spacing: 4
                                        Text {
                                            text: sim04StepRow.axis + " · cand " + sim04StepRow.cand
                                            color: "#bcd3e8"
                                            font.pixelSize: 12
                                            Layout.fillWidth: true
                                        }
                                        Text { text: "Kp/Kd " + sim04StepRow.gains; color: "#e9f4ff"; font.pixelSize: 12; font.family: "monospace" }
                                        Text {
                                            text: sim04StepRow.passed ? "PASS" : "FAIL"
                                            color: sim04StepRow.passed ? "#86efac" : "#fca5a5"
                                            font.pixelSize: 12
                                            font.bold: true
                                        }
                                    }
                                    Text {
                                        text: "t/a " + sim04StepRow.target + "/" + sim04StepRow.actual +
                                              " · set " + sim04StepRow.settle +
                                              " · Tmin " + sim04StepRow.tmin +
                                              " · over " + sim04StepRow.over +
                                              " · flips " + sim04StepRow.flips
                                        width: parent.width
                                        color: "#8ca4bd"
                                        font.pixelSize: 11
                                        font.family: "monospace"
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                            Text {
                                id: sim04StepsResult
                                objectName: "sim04StepsResult"
                                width: parent.width
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                        }

                        /* SIM-06: приёмочные тесты ДО/ПОСЛЕ автотюна (панель возвращена).
                           Таблица A1..A5 + итог из summary + строка времени (R22). */
                        Column {
                            id: sim06Panel
                            objectName: "sim06Panel"
                            width: parent.width
                            visible: false
                            spacing: 5
                            Text {
                                text: "ПРИЁМОЧНЫЕ ТЕСТЫ ДО / ПОСЛЕ АВТОТЮНА (SIM-06)"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                                width: parent.width
                                wrapMode: Text.WordWrap
                            }
                            Text {
                                text: "Кейс | ДО verdict | ПОСЛЕ verdict | err ДО/ПОСЛЕ | over | cmdFlip | TV | hold/drift | время (инф.)"
                                color: "#7dd3fc"
                                font.pixelSize: 10
                                font.family: "monospace"
                                width: parent.width
                                wrapMode: Text.WordWrap
                            }
                            Repeater {
                                model: sim06Model
                                delegate: Column {
                                    id: sim06Row
                                    required property string kase
                                    required property string vb
                                    required property string va
                                    required property bool beforeOk
                                    required property bool afterOk
                                    required property string line2
                                    width: sim06Panel.width
                                    spacing: 1
                                    RowLayout {
                                        width: parent.width
                                        spacing: 4
                                        Text {
                                            text: sim06Row.kase
                                            color: "#bcd3e8"
                                            font.pixelSize: 11
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: "ДО " + sim06Row.vb
                                            color: sim06Row.beforeOk ? "#86efac" : "#fca5a5"
                                            font.pixelSize: 11
                                            font.bold: true
                                        }
                                        Text {
                                            text: "→ " + sim06Row.va
                                            color: sim06Row.afterOk ? "#86efac" : "#fca5a5"
                                            font.pixelSize: 11
                                            font.bold: true
                                        }
                                    }
                                    Text {
                                        text: sim06Row.line2
                                        width: parent.width
                                        color: "#8ca4bd"
                                        font.pixelSize: 10
                                        font.family: "monospace"
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                            Text {
                                id: sim06Gains
                                objectName: "sim06Gains"
                                width: parent.width
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                            Text {
                                id: sim06Summary
                                objectName: "sim06Summary"
                                width: parent.width
                                color: "#86efac"
                                font.pixelSize: 13
                                font.bold: true
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                            Text {
                                id: sim06Time
                                objectName: "sim06Time"
                                width: parent.width
                                color: "#7dd3fc"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                            Text {
                                id: sim06Reasons
                                objectName: "sim06Reasons"
                                width: parent.width
                                color: "#fb923c"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                            Text {
                                id: sim06FailLine
                                objectName: "sim06FailLine"
                                width: parent.width
                                color: "#fca5a5"
                                font.pixelSize: 12
                                font.bold: true
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                            Text {
                                id: sim06Detail
                                objectName: "sim06Detail"
                                width: parent.width
                                color: "#c7dcef"
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 5
                            Text {
                                text: "ОБОЗНАЧЕНИЯ"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            Repeater {
                                model: legendModel
                                delegate: RowLayout {
                                    id: legendRow
                                    required property string lineColor
                                    required property string caption
                                    width: sideColumn.width
                                    spacing: 8
                                    Rectangle {
                                        Layout.preferredWidth: 24
                                        Layout.preferredHeight: 4
                                        color: legendRow.lineColor
                                    }
                                    Text {
                                        text: legendRow.caption
                                        color: "#a8bed4"
                                        font.pixelSize: 13
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 4
                            Text {
                                text: "ОПИСАНИЕ ТЕСТА"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            Text {
                                id: descText
                                width: parent.width
                                color: "#c4d6e8"
                                font.pixelSize: 15
                                wrapMode: Text.WordWrap
                                text: ""
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 3
                            Text {
                                text: "КРИТЕРИИ PASS/FAIL (TEST_PLAN)"
                                color: "#8ca4bd"
                                font.pixelSize: 13
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            Repeater {
                                model: critModel
                                delegate: Text {
                                    required property string line
                                    width: sideColumn.width
                                    text: "• " + line
                                    color: "#c4d6e8"
                                    font.pixelSize: 14
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    }
}
