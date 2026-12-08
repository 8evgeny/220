pragma ComponentBehavior: Bound

/* LargeMoveTrajectory.qml — «БОЛЬШИЕ ХОДЫ: траектория X–Z и перерегулирование».
 *
 * Данные: large_move_fixture.js — JS-литерал, сгенерированный из
 * GoenSim.run(cfg) (sim_core.js) генератором /tmp/opencode/gen_large_move.js.
 *   expected_yaw/pitch — виртуальная уставка (трапеция),
 *   real_yaw/pitch     — модель ГСП host/QEMU, НЕ плата;
 *   ось X = pitch (угол места), ось Z = yaw (азимут).
 * Импорт JS вместо XMLHttpRequest: работает из file:// и в headless-режиме
 * без QML_XHR_ALLOW_FILE_READ (как TrapezoidGraph.qml).
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "large_move_fixture.js" as LargeMoveFixture

Window {
    id: root

    title: "БОЛЬШИЕ ХОДЫ: траектория X–Z, перерегулирование, «спираль» (модель GoenSim)"
    width: 1380
    height: 1040
    minimumWidth: 980
    minimumHeight: 760
    color: "#080d13"

    property var dump: LargeMoveFixture.LARGE_MOVE_FIXTURE
    property int activeIndex: 0
    property var currentCase: null
    property var caseNames: []
    property string infoString: ""
    property string statusString: ""
    property bool zoomEnabled: true
    property bool fillEnabled: true
    readonly property string activeCaseId: currentCase ? currentCase.id : ""
    readonly property string disclaimer: "ДАННЫЕ ИЗ МОДЕЛИ GoenSim (host/QEMU), НЕ ДАННЫЕ ПЛАТЫ"
    property alias scenarioCombo: caseCombo
    property alias metricsModel: metricsModel
    property alias compareModel: compareModel
    property alias infoText: infoText
    property alias statusText: statusText

    readonly property string cExp: "#38bdf8"
    readonly property string cReal: "#fb923c"
    readonly property string cLine: "#e2e8f0"
    readonly property string cDev: "#f472b6"
    readonly property string cOver: "#f43f5e"
    readonly property string cDone: "#a3e635"
    readonly property string cStart: "#4ade80"

    ListModel { id: metricsModel }
    ListModel { id: compareModel }

    function fmt(v, digits) {
        if (v === null || v === undefined || isNaN(v) || !isFinite(v)) return "—";
        return v.toFixed(digits === undefined ? 3 : digits);
    }

    function caseAt(idx) {
        var arr = (dump && dump.scenarios) ? dump.scenarios : [];
        return arr.length ? arr[Math.max(0, Math.min(idx, arr.length - 1))] : null;
    }

    /* Первое время, когда ось держится в полосе 0.4° не менее 200 мс. */
    function axisSettle(ss, field, target) {
        var since = -1;
        for (var i = 0; i < ss.length; ++i) {
            if (Math.abs(ss[i][field] - target) <= 0.4) {
                if (since < 0) since = ss[i].t;
                if (ss[i].t - since >= 200 - 1e-6) return ss[i].t;
            } else since = -1;
        }
        return -1;
    }

    function findCase(id) {
        var arr = (dump && dump.scenarios) ? dump.scenarios : [];
        for (var i = 0; i < arr.length; ++i) if (arr[i].id === id) return arr[i];
        return null;
    }

    function fillTables(c) {
        metricsModel.clear();
        compareModel.clear();
        if (!c) return;
        var m = c.metrics;
        function add(label, value) { metricsModel.append({ label: label, value: value, hot: false }); }
        add("overshootX, °", fmt(m.overshootX));
        metricsModel.set(metricsModel.count - 1, { hot: m.overshootX > 1 });
        add("overshootZ, °", fmt(m.overshootZ));
        metricsModel.set(metricsModel.count - 1, { hot: m.overshootZ > 1 });
        add("finalErrX, °", fmt(m.finalErrX));
        add("finalErrZ, °", fmt(m.finalErrZ));
        add("cmdFlip", String(m.cmdFlip));
        add("TV, °/с", fmt(m.TV, 1));
        add("maxDeviationFromLine, °", fmt(m.maxDeviationFromLine, 4) + " @" + m.deviationAtMs + " мс");
        add("numberOfZSignChanges", String(m.numberOfZSignChanges));
        add("settleMs", m.settleMs < 0 ? "не уложился" : String(m.settleMs));
        add("T_phys, мс", fmt(m.T_phys, 1));
        [30, 50, 80].forEach(function (d) {
            var a = findCase("d" + d + "_diag_current"), b = findCase("d" + d + "_diag_pred");
            if (!a || !b) return;
            compareModel.append({
                move: d + "°",
                over: fmt(a.metrics.overshootZ, 2) + " → " + fmt(b.metrics.overshootZ, 2),
                settle: a.metrics.settleMs + " → " + b.metrics.settleMs,
                dev: fmt(a.metrics.maxDeviationFromLine, 3) + " → " + fmt(b.metrics.maxDeviationFromLine, 3)
            });
        });
    }

    function refresh() {
        currentCase = caseAt(activeIndex);
        var c = currentCase;
        if (!c) {
            infoString = "Нет данных: перегенерируйте large_move_fixture.js через GoenSim.run()";
            statusString = "НЕТ ДАННЫХ";
            fillTables(null);
            return;
        }
        var cfg = c.cfg, m = c.metrics;
        var tz = axisSettle(c.samples, "real_yaw", cfg.stepDeg);
        var tx = axisSettle(c.samples, "real_pitch", cfg.diagonal ? cfg.stepDeg : 0);
        infoString = c.name + "\n" +
            "CFG: stepDeg=" + cfg.stepDeg + "°, diagonal=" + cfg.diagonal +
            ", controlLaw=" + cfg.controlLaw + (cfg.leadMs ? ", leadMs=" + cfg.leadMs : "") +
            ", Kp=" + (cfg.kp === undefined ? 2 : cfg.kp) + "/Kd=" + (cfg.kd === undefined ? 6 : cfg.kd) +
            ", dt=" + (dump ? dump.dtMs : 20) + " мс, отсчётов=" + c.samples.length + "\n" +
            c.notes + "\n" +
            "T_phys (RK3588+Mali, справочно) = " + fmt(m.T_phys, 1) + " мс · T_move=" +
            fmt(c.theory.T_move, 1) + " мс · deadTime=" + fmt(c.theory.deadTimeMs, 1) +
            " мс (" + c.theory.regime + ")" + "\n" +
            "Ось X = pitch, ось Z = yaw. " + root.disclaimer;
        statusString = activeCaseId + " · завершение Z=" + (tz < 0 ? "—" : tz + " мс") +
            ", X=" + (!cfg.diagonal ? "пассивно" : (tx < 0 ? "—" : tx + " мс")) +
            (cfg.diagonal && tz >= 0 && tx >= 0 && tz !== tx ? " · T_Z ≠ T_X (разные оси)" : "");
        fillTables(c);
        trajCanvas.requestPaint();
        plotZ.requestPaint();
        plotX.requestPaint();
    }

    onActiveIndexChanged: refresh()
    onZoomEnabledChanged: trajCanvas.requestPaint()
    onFillEnabledChanged: trajCanvas.requestPaint()

    Component.onCompleted: {
        var names = [];
        if (dump && dump.scenarios)
            for (var i = 0; i < dump.scenarios.length; ++i) names.push(dump.scenarios[i].name);
        caseNames = names;
        caseCombo.model = names;
        caseCombo.currentIndex = activeIndex;
        refresh();
    }

    /* ---------- Рисование ---------- */
    function drawGrid(ctx, x0, x1, y0, y1, px, py, w, h, padL, padR, padT, padB) {
        ctx.fillStyle = "#0c141e";
        ctx.fillRect(padL, padT, w - padL - padR, h - padT - padB);
        ctx.strokeStyle = "#1e3042";
        ctx.lineWidth = 1;
        ctx.font = "10px sans-serif";
        ctx.fillStyle = "#7f97b0";
        for (var i = 0; i <= 4; ++i) {
            var vx = x0 + (x1 - x0) * i / 4, gx = px(vx);
            ctx.beginPath(); ctx.moveTo(gx, padT); ctx.lineTo(gx, h - padB); ctx.stroke();
            ctx.textAlign = "center"; ctx.textBaseline = "top";
            ctx.fillText(fmt(vx, Math.abs(vx) < 10 ? 1 : 0), gx, h - padB + 4);
            var vy = y0 + (y1 - y0) * i / 4, gy = py(vy);
            ctx.beginPath(); ctx.moveTo(padL, gy); ctx.lineTo(w - padR, gy); ctx.stroke();
            ctx.textAlign = "right"; ctx.textBaseline = "middle";
            ctx.fillText(fmt(vy, Math.abs(vy) < 10 ? 1 : 0), padL - 6, gy);
        }
    }

    function polyline(ctx, ss, xf, yf, fieldX, fieldY) {
        ctx.beginPath();
        for (var i = 0; i < ss.length; ++i) {
            var x = xf(ss[i][fieldX]), y = yf(ss[i][fieldY]);
            if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
        }
        ctx.stroke();
    }

    /* 2D-траектория + лупа у цели. */
    function drawTraj(ctx, w, h, c) {
        if (!ctx || !c || !c.samples || w < 200 || h < 150) return;
        var ss = c.samples, diag = !!c.cfg.diagonal, d = c.cfg.stepDeg;
        var fx = diag ? d : 0, fz = d;
        var padL = 62, padR = 18, padT = 16, padB = 34;
        var xlo = Infinity, xhi = -Infinity, zlo = Infinity, zhi = -Infinity, i;
        function ext(x, z) {
            xlo = Math.min(xlo, x); xhi = Math.max(xhi, x);
            zlo = Math.min(zlo, z); zhi = Math.max(zhi, z);
        }
        ext(0, 0); ext(fx, fz);
        for (i = 0; i < ss.length; ++i) {
            ext(ss[i].real_pitch, ss[i].real_yaw);
            ext(ss[i].expected_pitch, ss[i].expected_yaw);
        }
        var sx = (xhi - xlo) || 1, sz = (zhi - zlo) || 1;
        xlo -= sx * 0.09; xhi += sx * 0.09;
        zlo -= sz * 0.09; zhi += sz * 0.09;
        var px = function (x) { return padL + (x - xlo) / (xhi - xlo) * (w - padL - padR); };
        var py = function (z) { return h - padB - (z - zlo) / (zhi - zlo) * (h - padT - padB); };
        drawGrid(ctx, xlo, xhi, zlo, zhi, px, py, w, h, padL, padR, padT, padB);

        ctx.fillStyle = "#8ca4bd"; ctx.font = "11px sans-serif";
        ctx.textAlign = "right"; ctx.textBaseline = "top";
        ctx.fillText("Z = yaw, °", w - padR - 4, padT + 2);
        ctx.textAlign = "right"; ctx.textBaseline = "bottom";
        ctx.fillText("X = pitch, ° →", w - padR, h - 4);

        ctx.save(); ctx.setLineDash([7, 5]); ctx.lineWidth = 2; ctx.strokeStyle = cLine;
        ctx.beginPath(); ctx.moveTo(px(0), py(0)); ctx.lineTo(px(fx), py(fz)); ctx.stroke(); ctx.restore();

        if (fillEnabled) {
            ctx.beginPath();
            for (i = 0; i < ss.length; ++i) {
                var ax = px(ss[i].real_pitch), ay = py(ss[i].real_yaw);
                if (i === 0) ctx.moveTo(ax, ay); else ctx.lineTo(ax, ay);
            }
            for (i = ss.length - 1; i >= 0; --i)
                ctx.lineTo(px(ss[i].expected_pitch), py(ss[i].expected_yaw));
            ctx.closePath(); ctx.fillStyle = "rgba(244,63,94,0.22)"; ctx.fill();
        }

        ctx.lineWidth = 2; ctx.strokeStyle = cExp;
        polyline(ctx, ss, px, py, "expected_pitch", "expected_yaw");
        ctx.strokeStyle = cReal; ctx.lineWidth = 2.5;
        polyline(ctx, ss, px, py, "real_pitch", "real_yaw");

        ctx.fillStyle = cStart;
        ctx.beginPath(); ctx.arc(px(0), py(0), 5, 0, 2 * Math.PI); ctx.fill();
        ctx.fillStyle = "#86efac"; ctx.font = "11px sans-serif";
        ctx.textAlign = "left"; ctx.textBaseline = "top";
        ctx.fillText("СТАРТ", px(0) + 8, py(0) + 5);
        ctx.fillStyle = cExp; ctx.fillRect(px(fx) - 5, py(fz) - 5, 10, 10);
        ctx.textAlign = "right"; ctx.textBaseline = "bottom";
        ctx.fillText("ФИНИШ (" + d + "°)", px(fx) - 8, py(fz) - 6);

        if (d > 0) {
            ctx.save(); ctx.setLineDash([4, 4]); ctx.strokeStyle = cOver; ctx.lineWidth = 1;
            ctx.beginPath(); ctx.moveTo(padL, py(d)); ctx.lineTo(w - padR, py(d)); ctx.stroke(); ctx.restore();
            ctx.fillStyle = cOver; ctx.font = "10px sans-serif";
            ctx.textAlign = "left"; ctx.textBaseline = "bottom";
            ctx.fillText("|target|=" + d + "°", padL + 5, py(d) - 3);
        }

        var idxDev = 0;
        for (i = 0; i < ss.length; ++i)
            if (Math.abs(ss[i].t - c.metrics.deviationAtMs) < 1e-6) idxDev = i;
        var pz = ss[idxDev].real_yaw, pxv = ss[idxDev].real_pitch;
        var den = fx * fx + fz * fz;
        var tt = den > 0 ? (pxv * fx + pz * fz) / den : 0;
        ctx.save(); ctx.setLineDash([3, 3]); ctx.strokeStyle = cDev; ctx.lineWidth = 1.5;
        ctx.beginPath(); ctx.moveTo(px(tt * fx), py(tt * fz)); ctx.lineTo(px(pxv), py(pz)); ctx.stroke(); ctx.restore();
        ctx.fillStyle = cDev;
        ctx.beginPath(); ctx.arc(px(pxv), py(pz), 3.5, 0, 2 * Math.PI); ctx.fill();
        ctx.font = "11px sans-serif"; ctx.textAlign = "left"; ctx.textBaseline = "bottom";
        ctx.fillText("max Δ⊥=" + fmt(c.metrics.maxDeviationFromLine, 4) + "° @" +
                     c.metrics.deviationAtMs + " мс", px(pxv) + 7, py(pz) - 4);

        if (c.metrics.numberOfZSignChanges >= 3 || c.metrics.maxDeviationFromLine > 0.5) {
            ctx.fillStyle = "#fde68a"; ctx.font = "11px sans-serif";
            ctx.textAlign = "left"; ctx.textBaseline = "top";
            ctx.fillText("ПЕТЛЯ / ВИТОК у цели — смотрите лупу", padL + 8, padT + 4);
        }

        if (!zoomEnabled) return;
        var tCut = 0.35 * ss[ss.length - 1].t;
        var loX = Infinity, hiX = -Infinity, loZ = Infinity, hiZ = -Infinity;
        for (i = 0; i < ss.length; ++i) {
            if (ss[i].t <= tCut) continue;
            loX = Math.min(loX, ss[i].real_pitch); hiX = Math.max(hiX, ss[i].real_pitch);
            loZ = Math.min(loZ, ss[i].real_yaw); hiZ = Math.max(hiZ, ss[i].real_yaw);
        }
        loX = Math.min(loX, fx - 2); hiX = Math.max(hiX, fx + 2);
        loZ = Math.min(loZ, fz - 2); hiZ = Math.max(hiZ, fz + 2);
        var mg = 0.12 * Math.max(hiX - loX, hiZ - loZ);
        loX -= mg; hiX += mg; loZ -= mg; hiZ += mg;
        var iw = Math.min(330, Math.max(190, w * 0.36)), ih = Math.min(210, Math.max(140, h * 0.44));
        var ix0 = w - padR - iw - 6, iy0 = h - padB - ih - 6;
        ctx.fillStyle = "rgba(8,16,24,0.96)"; ctx.fillRect(ix0, iy0, iw, ih);
        ctx.strokeStyle = "#3d6a92"; ctx.lineWidth = 1.5; ctx.strokeRect(ix0, iy0, iw, ih);
        var ip = 8;
        var zpx = function (x) { return ix0 + ip + (x - loX) / (hiX - loX) * (iw - 2 * ip); };
        var zpy = function (z) { return iy0 + ih - ip - (z - loZ) / (hiZ - loZ) * (ih - 2 * ip); };
        ctx.save();
        ctx.beginPath(); ctx.rect(ix0 + 1, iy0 + 1, iw - 2, ih - 2); ctx.clip();
        ctx.save(); ctx.setLineDash([5, 4]); ctx.strokeStyle = cLine; ctx.lineWidth = 1;
        ctx.beginPath(); ctx.moveTo(zpx(0), zpy(0)); ctx.lineTo(zpx(fx), zpy(fz)); ctx.stroke(); ctx.restore();
        if (fillEnabled) {
            ctx.beginPath();
            for (i = 0; i < ss.length; ++i) {
                var bx = zpx(ss[i].real_pitch), by = zpy(ss[i].real_yaw);
                if (i === 0) ctx.moveTo(bx, by); else ctx.lineTo(bx, by);
            }
            for (i = ss.length - 1; i >= 0; --i)
                ctx.lineTo(zpx(ss[i].expected_pitch), zpy(ss[i].expected_yaw));
            ctx.closePath(); ctx.fillStyle = "rgba(244,63,94,0.30)"; ctx.fill();
        }
        ctx.strokeStyle = cExp; ctx.lineWidth = 1.5;
        polyline(ctx, ss, zpx, zpy, "expected_pitch", "expected_yaw");
        ctx.strokeStyle = cReal; ctx.lineWidth = 2;
        polyline(ctx, ss, zpx, zpy, "real_pitch", "real_yaw");
        ctx.fillStyle = cExp; ctx.fillRect(zpx(fx) - 3, zpy(fz) - 3, 6, 6);
        ctx.restore();
        ctx.fillStyle = "#9fb6ce"; ctx.font = "10px sans-serif";
        ctx.textAlign = "left"; ctx.textBaseline = "top";
        ctx.fillText("ЛУПА У ЦЕЛИ", ix0 + 7, iy0 + 5);
        ctx.textAlign = "left"; ctx.textBaseline = "bottom";
        ctx.fillText("Δ⊥=" + fmt(c.metrics.maxDeviationFromLine, 3) + "°", ix0 + 7, iy0 + ih - 5);
    }

    /* Временной график одной оси с линией |target| и отметкой завершения. */
    function drawTime(ctx, w, h, c, field, axisName, target) {
        if (!ctx || !c || !c.samples || w < 150 || h < 70) return;
        var ss = c.samples, padL = 62, padR = 20, padT = 14, padB = 22, i;
        var tMax = ss[ss.length - 1].t || 1;
        var lo = Infinity, hi = -Infinity;
        for (i = 0; i < ss.length; ++i) {
            lo = Math.min(lo, ss[i][field]); hi = Math.max(hi, ss[i][field]);
        }
        lo = Math.min(lo, -Math.abs(target), 0); hi = Math.max(hi, Math.abs(target), 0);
        var span = (hi - lo) || 1; lo -= span * 0.10; hi += span * 0.10;
        var vx = function (t) { return padL + t / tMax * (w - padL - padR); };
        var vy = function (v) { return padT + (1 - (v - lo) / (hi - lo)) * (h - padT - padB); };
        drawGrid(ctx, 0, tMax, lo, hi, vx, vy, w, h, padL, padR, padT, padB);

        if (Math.abs(target) > 0) {
            ctx.fillStyle = "rgba(244,63,94,0.09)";
            ctx.fillRect(padL, padT, w - padL - padR, Math.max(0, vy(Math.abs(target)) - padT));
            ctx.save(); ctx.setLineDash([5, 4]); ctx.strokeStyle = cOver; ctx.lineWidth = 1;
            ctx.beginPath(); ctx.moveTo(padL, vy(Math.abs(target))); ctx.lineTo(w - padR, vy(Math.abs(target))); ctx.stroke();
            ctx.beginPath(); ctx.moveTo(padL, vy(-Math.abs(target))); ctx.lineTo(w - padR, vy(-Math.abs(target))); ctx.stroke();
            ctx.restore();
            ctx.fillStyle = cOver; ctx.font = "10px sans-serif";
            ctx.textAlign = "left"; ctx.textBaseline = "bottom";
            ctx.fillText("|target|=" + Math.abs(target) + "° (выше — перерегулирование)", padL + 5, vy(Math.abs(target)) - 2);
        }

        var done = axisSettle(ss, field, target);
        var passive = (field === "real_pitch" && !c.cfg.diagonal);
        if (done >= 0 && !passive) {
            ctx.save(); ctx.setLineDash([6, 4]); ctx.strokeStyle = cDone; ctx.lineWidth = 1.5;
            ctx.beginPath(); ctx.moveTo(vx(done), padT); ctx.lineTo(vx(done), h - padB); ctx.stroke(); ctx.restore();
            ctx.fillStyle = cDone; ctx.font = "10px sans-serif";
            var right = vx(done) > w - 130;
            ctx.textAlign = right ? "right" : "left"; ctx.textBaseline = "top";
            ctx.fillText("T_" + axisName + "=" + done + " мс", vx(done) + (right ? -4 : 4), padT + 3);
        } else if (passive) {
            ctx.fillStyle = "#8ca4bd"; ctx.font = "10px sans-serif";
            ctx.textAlign = "left"; ctx.textBaseline = "top";
            ctx.fillText("X: пассивная ось (уставка 0°)", padL + 6, padT + 3);
        }

        var expField = (field === "real_yaw") ? "expected_yaw" : "expected_pitch";
        ctx.strokeStyle = cExp; ctx.lineWidth = 2;
        polyline(ctx, ss, vx, vy, "t", expField);
        // polyline uses ss[i]['t'] as x which equals vx(t) — correct.
        ctx.save(); ctx.setLineDash([7, 4]); ctx.strokeStyle = cReal; ctx.lineWidth = 2;
        polyline(ctx, ss, vx, vy, "t", field);
        ctx.restore();

        var peak = 0, sign = c.cfg.stepDeg < 0 ? -1 : 1;
        for (i = 0; i < ss.length; ++i)
            if (sign * (ss[i][field] - target) > sign * (ss[peak][field] - target)) peak = i;
        var over = sign * (ss[peak][field] - target);
        if (over > 0.01) {
            ctx.fillStyle = cReal;
            ctx.beginPath(); ctx.arc(vx(ss[peak].t), vy(ss[peak][field]), 3.5, 0, 2 * Math.PI); ctx.fill();
            ctx.font = "10px sans-serif"; ctx.textAlign = "right"; ctx.textBaseline = "top";
            ctx.fillText("пик +" + fmt(over, 2) + "° @" + ss[peak].t + " мс",
                         vx(ss[peak].t) - 5, vy(ss[peak][field]) + 5);
        }
        ctx.fillStyle = "#cbd5e1"; ctx.font = "11px sans-serif";
        ctx.textAlign = "left"; ctx.textBaseline = "top";
        ctx.fillText("Ось " + axisName + ": expected (сплошная) vs real (пунктир), °", padL + 7, padT + 2);
    }

    /* ---------- UI ---------- */
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                text: "БОЛЬШИЕ ХОДЫ: 2D-траектория X–Z и перерегулирование"
                color: "#7dd3fc"
                font.pixelSize: 16
            }
            ComboBox {
                id: caseCombo
                objectName: "largeMoveCaseCombo"
                Layout.preferredWidth: 480
                implicitHeight: 40
                model: root.caseNames
                onCurrentIndexChanged: {
                    if (currentIndex >= 0 && currentIndex !== root.activeIndex)
                        root.activeIndex = currentIndex;
                }
            }
            Button {
                objectName: "largeMoveZoomButton"
                text: root.zoomEnabled ? "Лупа: вкл" : "Лупа: выкл"
                implicitHeight: 40
                onClicked: root.zoomEnabled = !root.zoomEnabled
            }
            Button {
                objectName: "largeMoveFillButton"
                text: root.fillEnabled ? "Заливка: вкл" : "Заливка: выкл"
                implicitHeight: 40
                onClicked: root.fillEnabled = !root.fillEnabled
            }
            Item { Layout.fillWidth: true }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            color: "#2a1417"
            border.color: "#7f3038"
            radius: 6
            Text {
                anchors.fill: parent
                anchors.leftMargin: 8
                verticalAlignment: Text.AlignVCenter
                color: "#fecaca"
                font.pixelSize: 11
                text: "⚠ " + root.disclaimer + ". Модель воспроизводит перерегулирование и петлю у цели; " +
                      "пользователь наблюдал «большую спираль» на плате. Кандидат ff_lead_pred — не утверждённое исправление."
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 108
            color: "#0e1620"
            border.color: "#223449"
            radius: 8
            Text {
                id: infoText
                objectName: "largeMoveInfo"
                anchors.fill: parent
                anchors.margins: 10
                color: "#c9dcef"
                font.pixelSize: 12
                wrapMode: Text.Wrap
                text: root.infoString
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 420
                color: "#0e1620"
                border.color: "#223449"
                radius: 8
                Canvas {
                    id: trajCanvas
                    objectName: "largeMoveTrajCanvas"
                    anchors.fill: parent
                    anchors.margins: 6
                    contextType: "2d"
                    onPaint: root.drawTraj(getContext("2d"), width, height, root.currentCase)
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    Connections { target: root; function onActiveIndexChanged() { trajCanvas.requestPaint() } }
                }
            }

            Rectangle {
                Layout.preferredWidth: 340
                Layout.minimumWidth: 300
                Layout.fillHeight: true
                color: "#0e1620"
                border.color: "#223449"
                radius: 8
                Flickable {
                    anchors.fill: parent
                    anchors.margins: 10
                    contentWidth: width
                    contentHeight: sideColumn.implicitHeight
                    clip: true
                    Column {
                        id: sideColumn
                        width: parent.width
                        spacing: 9
                        Text {
                            text: "МЕТРИКИ СЦЕНАРИЯ"
                            color: "#8ca4bd"
                            font.pixelSize: 12
                            font.bold: true
                        }
                        Repeater {
                            model: root.metricsModel
                            delegate: RowLayout {
                                id: metricRow
                                required property string label
                                required property string value
                                required property bool hot
                                width: sideColumn.width
                                spacing: 4
                                Text {
                                    text: metricRow.label
                                    color: "#c4d6e8"
                                    font.pixelSize: 11
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: metricRow.value
                                    color: metricRow.hot ? "#fda4af" : "#e9f4ff"
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                }
                            }
                        }
                        Text {
                            text: "ДО / ПОСЛЕ (диагональ): over Z · settle · Δ⊥, ff → pred"
                            color: "#8ca4bd"
                            font.pixelSize: 11
                            font.bold: true
                            wrapMode: Text.Wrap
                        }
                        Repeater {
                            model: root.compareModel
                            delegate: RowLayout {
                                id: cmpRow
                                required property string move
                                required property string over
                                required property string settle
                                required property string dev
                                width: sideColumn.width
                                spacing: 4
                                Text { text: cmpRow.move; color: "#7dd3fc"; font.pixelSize: 11; Layout.preferredWidth: 34 }
                                Text { text: cmpRow.over; color: "#c4d6e8"; font.pixelSize: 10; Layout.fillWidth: true }
                                Text { text: cmpRow.settle; color: "#c4d6e8"; font.pixelSize: 10; Layout.fillWidth: true }
                                Text { text: cmpRow.dev; color: "#c4d6e8"; font.pixelSize: 10; Layout.fillWidth: true }
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 360
            color: "#0e1620"
            border.color: "#223449"
            radius: 8
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 2
                Canvas {
                    id: plotZ
                    objectName: "largeMovePlotZ"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contextType: "2d"
                    onPaint: root.drawTime(getContext("2d"), width, height, root.currentCase,
                                           "real_yaw", "Z", root.currentCase ? root.currentCase.cfg.stepDeg : 0)
                    onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                    Connections { target: root; function onActiveIndexChanged() { plotZ.requestPaint() } }
                }
                Canvas {
                    id: plotX
                    objectName: "largeMovePlotX"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contextType: "2d"
                    onPaint: root.drawTime(getContext("2d"), width, height, root.currentCase,
                                           "real_pitch", "X",
                                           root.currentCase && root.currentCase.cfg.diagonal ? root.currentCase.cfg.stepDeg : 0)
                    onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                    Connections { target: root; function onActiveIndexChanged() { plotX.requestPaint() } }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text { text: "— expected"; color: root.cExp; font.pixelSize: 11 }
            Text { text: "-- real (модель)"; color: root.cReal; font.pixelSize: 11 }
            Text { text: "| |target| — перерегулирование"; color: root.cOver; font.pixelSize: 11 }
            Text { text: "| T_ось — завершение"; color: root.cDone; font.pixelSize: 11 }
            Text { Layout.fillWidth: true; text: "" }
        }

        Text {
            id: statusText
            objectName: "largeMoveStatus"
            Layout.fillWidth: true
            color: "#7dd3fc"
            font.pixelSize: 11
            wrapMode: Text.Wrap
            text: root.statusString
        }
    }
}
