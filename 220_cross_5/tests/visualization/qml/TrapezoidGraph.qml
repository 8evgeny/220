/* TrapezoidGraph.qml — «ВИРТУАЛЬНАЯ ЦЕЛЬ vs ФАКТИЧЕСКИЙ УГОЛ ДВИГАТЕЛЯ».
 *
 * Данные: trapezoid_fixture.js — JS-литерал, сгенерированный юнит-тестом
 * Software/tests/unit/test_motion_profile.cpp с GOEN_PROFILE_DUMP=1.
 *   pos_deg     — РЕАЛЬНЫЙ MotionProfile (виртуальная уставка);
 *   actual_deg  — МОДЕЛЬ ГСП host/QEMU, НЕ плата; реальные константы не
 *                 измерены (identify.py ждёт лог). НЕ выдавать за железо.
 *   err_deg     = pos_deg - actual_deg.
 * Импорт JS вместо XMLHttpRequest выбран по образцу sim03/sim04: работает
 * из file:// и в headless-режиме без QML_XHR_ALLOW_FILE_READ.
 */
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "trapezoid_fixture.js" as TrapezoidFixture

Window {
    id: root

    title: "ВИРТУАЛЬНАЯ ЦЕЛЬ vs ФАКТ ДВИГАТЕЛЯ (MotionProfile + модель ГСП)"
    width: 1320
    height: 1010
    minimumWidth: 920
    minimumHeight: 760
    color: "#080d13"

    property var dump: TrapezoidFixture.TRAPEZOID_FIXTURE
    property int activeIndex: 0
    // Set explicitly in refresh(): relying on a binding here can leave the
    // info text one scenario behind when ComboBox.currentIndex changes.
    property var currentCase: null
    property var caseNames: []
    property string infoString: ""
    readonly property string activeCaseId: currentCase ? currentCase.id : ""
    property alias scenarioCombo: caseCombo
    property alias summaryText: summary.text

    readonly property string cVirtual: "#38bdf8"   // сплошная: виртуальная цель
    readonly property string cActual:  "#fb7185"   // пунктир: факт (модель)
    readonly property string cErr:     "#f472b6"   // линия ошибки (правая шкала)
    readonly property string cHold:    "#f43f5e"   // HoldPos @ t=T
    readonly property string disclaimer: "модель ГСП host/QEMU, НЕ плата; реальные константы не измерены (identify.py ждёт лог)"

    function phaseColor(label) {
        if (label === "jerk+") return "#f59e0b";
        if (label === "const accel") return "#facc15";
        if (label === "jerk-") return "#22d3ee";
        if (label === "cruise") return "#34d399";
        if (label === "const decel") return "#a78bfa";
        if (label === "HoldPos") return "#ef4444";
        return "#94a3b8";
    }
    function fmt(v, digits) {
        if (isNaN(v) || !isFinite(v)) return "—";
        return v.toFixed(digits === undefined ? 2 : digits);
    }

    /* Вертикальная линия «конец профиля → HoldPos» на каждом графике. */
    function drawHoldLine(ctx, px, padT, h, padB, w, c) {
        var t = c.t_hold_ms;
        if (!(t > 0)) return;
        var x = px(t);
        ctx.save();
        ctx.setLineDash([5, 4]);
        ctx.strokeStyle = cHold;
        ctx.lineWidth = 2;
        ctx.beginPath(); ctx.moveTo(x, padT); ctx.lineTo(x, h - padB); ctx.stroke();
        ctx.restore();
        var label = "HoldPos @ t=T (" + t + "мс)";
        var lx = (x + 175 > w - 22) ? (x - 175) : (x + 5);
        var ly = h - padB - 18;
        ctx.fillStyle = "rgba(8,13,19,0.85)";
        ctx.fillRect(lx - 2, ly - 1, 172, 13);
        ctx.fillStyle = cHold;
        ctx.font = "10px sans-serif";
        ctx.textAlign = "left"; ctx.textBaseline = "top";
        ctx.fillText(label, lx, ly);
    }

    /* 4 согласованных графика + полоса фаз. Всё на Canvas, без библиотек.
     * opts (только для pos): secondCurve, fillBetween, errField, errColor. */
    function drawPlot(ctx, w, h, c, field, title, color, showX, showAnn, opts) {
        if (!ctx || !c || !c.samples || !c.samples.length || w < 120 || h < 50) return;
        opts = opts || {};
        var ss = c.samples;
        var xMax = ss[ss.length - 1].t_ms || 1;
        var lo = Infinity, hi = -Infinity, i;
        for (i = 0; i < ss.length; ++i) {
            lo = Math.min(lo, ss[i][field]);
            hi = Math.max(hi, ss[i][field]);
            if (opts.secondCurve) {
                lo = Math.min(lo, ss[i][opts.secondCurve.field]);
                hi = Math.max(hi, ss[i][opts.secondCurve.field]);
            }
        }
        lo = Math.min(lo, 0); hi = Math.max(hi, 0);
        var span = (hi - lo) || 1;
        lo -= span * 0.08; hi += span * 0.08;
        var padL = 80, padR = 22, padT = 16, padB = showX ? 26 : 12;
        var px = function (t) { return padL + (t / xMax) * (w - padL - padR); };
        var py = function (v) { return padT + (1 - (v - lo) / (hi - lo)) * (h - padT - padB); };

        ctx.fillStyle = "#0c141e";
        ctx.fillRect(padL, padT, w - padL - padR, h - padT - padB);

        // Фоновые полосы фаз из того же дампа (интервалы t0_ms..t1_ms).
        var phases = c.phases || [];
        for (i = 0; i < phases.length; ++i) {
            var x0 = px(phases[i].t0_ms), x1 = px(phases[i].t1_ms);
            if (x1 <= x0) continue;
            ctx.globalAlpha = 0.13;
            ctx.fillStyle = phaseColor(phases[i].label);
            ctx.fillRect(x0, padT, x1 - x0, h - padT - padB);
            ctx.globalAlpha = 1.0;
        }

        ctx.lineWidth = 1;
        ctx.font = "11px sans-serif";
        ctx.fillStyle = "#7f97b0";
        for (i = 0; i <= 4; ++i) {
            var v = lo + (hi - lo) * i / 4, y = py(v);
            ctx.strokeStyle = "#1e3042";
            ctx.beginPath(); ctx.moveTo(padL, y); ctx.lineTo(w - padR, y); ctx.stroke();
            ctx.textAlign = "right"; ctx.textBaseline = "middle";
            ctx.fillText(fmt(v, Math.abs(v) < 10 ? 1 : 0), padL - 8, y);
        }
        if (lo < 0 && hi > 0) {
            ctx.strokeStyle = "#3a5269";
            ctx.beginPath(); ctx.moveTo(padL, py(0)); ctx.lineTo(w - padR, py(0)); ctx.stroke();
        }

        // Вертикальные линии границ фаз + подписи Tj / plateau / cruise.
        var seen = {};
        var anns = c.annotations || [];
        for (i = 0; i < phases.length; ++i) {
            var b = phases[i].t1_ms;
            if (seen[b]) continue;
            seen[b] = true;
            var bx = px(b);
            ctx.setLineDash([]);
            ctx.strokeStyle = "#64809b";
            ctx.beginPath(); ctx.moveTo(bx, padT); ctx.lineTo(bx, h - padB); ctx.stroke();
            if (showAnn) {
                var labels = [];
                for (var k = 0; k < anns.length; ++k)
                    if (Math.abs(anns[k].t_ms - b) <= 2) labels.push(String(anns[k].label).trim());
                if (labels.length) {
                    ctx.fillStyle = "#cbd5e1";
                    ctx.font = "10px sans-serif";
                    ctx.textAlign = bx > w - 140 ? "right" : "left";
                    ctx.textBaseline = "top";
                    ctx.fillText(labels.join("/") + " · " + b + "мс",
                                 bx + (bx > w - 140 ? -4 : 4), padT + 2);
                }
            }
        }

        // HoldPos @ t=T (конец виртуального профиля → удержание).
        drawHoldLine(ctx, px, padT, h, padB, w, c);

        // Заливка ошибки: площадь МЕЖДУ уставкой и фактом.
        if (opts.fillBetween && opts.secondCurve) {
            ctx.beginPath();
            for (i = 0; i < ss.length; ++i) {
                var fx = px(ss[i].t_ms), fy = py(ss[i][field]);
                if (i === 0) ctx.moveTo(fx, fy); else ctx.lineTo(fx, fy);
            }
            for (i = ss.length - 1; i >= 0; --i)
                ctx.lineTo(px(ss[i].t_ms), py(ss[i][opts.secondCurve.field]));
            ctx.closePath();
            ctx.fillStyle = "rgba(244,63,94,0.16)";
            ctx.fill();
        }

        // Основная (виртуальная) кривая — сплошная.
        ctx.setLineDash([]);
        ctx.strokeStyle = color;
        ctx.lineWidth = 2;
        ctx.beginPath();
        for (i = 0; i < ss.length; ++i) {
            var x = px(ss[i].t_ms), y2 = py(ss[i][field]);
            if (i === 0) ctx.moveTo(x, y2); else ctx.lineTo(x, y2);
        }
        ctx.stroke();

        // Факт двигателя — пунктир, другой цвет.
        if (opts.secondCurve) {
            ctx.save();
            ctx.setLineDash([7, 4]);
            ctx.strokeStyle = opts.secondCurve.color;
            ctx.lineWidth = 2;
            ctx.beginPath();
            for (i = 0; i < ss.length; ++i) {
                var ax = px(ss[i].t_ms), ay = py(ss[i][opts.secondCurve.field]);
                if (i === 0) ctx.moveTo(ax, ay); else ctx.lineTo(ax, ay);
            }
            ctx.stroke();
            ctx.restore();
        }

        // Линия err_deg на собственной (правой) шкале.
        if (opts.errField) {
            var elo = Infinity, ehi = -Infinity;
            for (i = 0; i < ss.length; ++i) {
                elo = Math.min(elo, ss[i][opts.errField]);
                ehi = Math.max(ehi, ss[i][opts.errField]);
            }
            elo = Math.min(elo, 0); ehi = Math.max(ehi, 0);
            var es = (ehi - elo) || 1; elo -= es * 0.1; ehi += es * 0.1;
            var epy = function (v) { return padT + (1 - (v - elo) / (ehi - elo)) * (h - padT - padB); };
            ctx.save();
            ctx.setLineDash([2, 3]);
            ctx.strokeStyle = opts.errColor;
            ctx.lineWidth = 1.5;
            ctx.beginPath();
            for (i = 0; i < ss.length; ++i) {
                var ex = px(ss[i].t_ms), ey = epy(ss[i][opts.errField]);
                if (i === 0) ctx.moveTo(ex, ey); else ctx.lineTo(ex, ey);
            }
            ctx.stroke();
            ctx.restore();
            ctx.fillStyle = opts.errColor;
            ctx.font = "10px sans-serif";
            ctx.textAlign = "right"; ctx.textBaseline = "middle";
            ctx.fillText("err +" + fmt(ehi, 2), w - padR - 4, padT + 8);
            ctx.fillText(fmt(elo, 2), w - padR - 4, h - padB - 8);
        }

        ctx.fillStyle = color;
        ctx.font = "12px sans-serif";
        ctx.textAlign = "left"; ctx.textBaseline = "top";
        ctx.fillText(title, padL + 8, padT + (showAnn ? 18 : 4));

        if (showX) {
            ctx.fillStyle = "#7f97b0";
            ctx.font = "10px sans-serif";
            ctx.textBaseline = "top";
            for (i = 0; i <= 4; ++i) {
                var tm = xMax * i / 4;
                ctx.textAlign = i === 0 ? "left" : (i === 4 ? "right" : "center");
                ctx.fillText(fmt(tm, 0) + " мс", px(tm), h - padB + 6);
            }
        }
    }

    function drawStrip(ctx, w, h, c) {
        if (!ctx || !c || !c.samples || !c.samples.length || w < 120) return;
        var xMax = c.samples[c.samples.length - 1].t_ms || 1;
        var px = function (t) { return 80 + (t / xMax) * (w - 102); };
        ctx.fillStyle = "#0c141e";
        ctx.fillRect(0, 0, w, h);
        var phases = c.phases || [];
        for (var i = 0; i < phases.length; ++i) {
            var x0 = px(phases[i].t0_ms), x1 = px(phases[i].t1_ms);
            ctx.globalAlpha = 0.78;
            ctx.fillStyle = phaseColor(phases[i].label);
            ctx.fillRect(x0, 4, Math.max(1, x1 - x0 - 1), h - 10);
            ctx.globalAlpha = 1.0;
            if (x1 - x0 > 56) {
                ctx.fillStyle = "#08111a";
                ctx.font = "11px sans-serif";
                ctx.textAlign = "center"; ctx.textBaseline = "middle";
                ctx.fillText(phases[i].label, (x0 + x1) / 2, h / 2);
            }
        }
        var hx = px(c.t_hold_ms);
        ctx.save();
        ctx.setLineDash([4, 3]); ctx.strokeStyle = cHold; ctx.lineWidth = 2;
        ctx.beginPath(); ctx.moveTo(hx, 0); ctx.lineTo(hx, h); ctx.stroke();
        ctx.restore();
        ctx.fillStyle = "#7f97b0";
        ctx.font = "10px sans-serif";
        ctx.textAlign = "left"; ctx.textBaseline = "middle";
        ctx.fillText("ФАЗЫ", 8, h / 2);
    }

    function caseAt(idx) {
        return (dump && dump.cases && dump.cases.length)
               ? dump.cases[Math.max(0, Math.min(idx, dump.cases.length - 1))] : null;
    }

    function refresh() {
        currentCase = caseAt(activeIndex);
        var c = currentCase;
        if (!c) {
            infoString = "Нет данных: перегенерируйте trapezoid_fixture.js через GOEN_PROFILE_DUMP=1";
        } else {
            var t = c.phase_times_s, s = c.samples, last = s[s.length - 1], p = c.plant;
            var chain = (c.phases || []).map(function (b) { return b.label; }).join(" → ");
            var keepsUp = p.err_at_hold_deg < 0.5;
            var verdict = keepsUp ? "УСПЕВАЕТ за трапецией" : "ДОЕЗЖАЕТ в HoldPos";
            infoString = c.name + "   |   v≤" + fmt(c.limits.maxSpeed, 0) + " °/с, a≤" +
                fmt(c.limits.maxAccel, 0) + " °/с², j≤" + fmt(c.limits.maxJerk, 0) + " °/с³" +
                (c.front_series ? "   |   jerkScale=" + fmt(c.jerkScale, 2) + " (только maxJerk)" : "") +
                "   |   Tj=" + fmt(t.Tj, 3) + " c, plateau=" + fmt(t.plateau, 3) +
                " c, Tv=" + fmt(t.Tv, 3) + " c, T=" + fmt(t.T, 3) + " c" +
                "   |   HoldPos @ t=T=" + c.t_hold_ms + "мс" +
                "   |   точек=" + s.length + "   |   финал цели pos=" + fmt(last.pos_deg, 6) +
                ", v=" + fmt(last.vel_deg_s, 6) + ", a=" + fmt(last.acc_deg_s2, 6) +
                "\nМОДЕЛЬ host/QEMU (НЕ плата): err@t=T=" + fmt(p.err_at_hold_deg, 3) +
                "°, err@конец=" + fmt(p.err_at_end_deg, 4) + "°, max|err|=" +
                fmt(p.max_err_deg, 3) + "° → " + verdict +
                "\nФазы: " + chain;
        }
        plotPos.requestPaint();
        plotVel.requestPaint();
        plotAcc.requestPaint();
        plotJerk.requestPaint();
        phaseStrip.requestPaint();
    }

    onActiveIndexChanged: refresh()

    Component.onCompleted: {
        var names = [];
        if (dump && dump.cases)
            for (var i = 0; i < dump.cases.length; ++i) names.push(dump.cases[i].name);
        caseNames = names;
        caseCombo.model = names;
        caseCombo.currentIndex = activeIndex;
        refresh();
        var front = 0;
        for (var j = 0; j < (dump ? dump.cases.length : 0); ++j)
            if (dump.cases[j].front_series) front++;
        summary.text = "READY: " + (dump ? dump.cases.length : 0) + " сценариев (" + front +
                       " «фронт→завал») из " + dump.generator + " | " + root.disclaimer;
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                text: "ЦЕЛЬ vs ФАКТ (MotionProfile + модель ГСП), 1 мс"
                color: "#7dd3fc"
                font.pixelSize: 15
            }
            ComboBox {
                id: caseCombo
                objectName: "trapezoidCaseCombo"
                Layout.preferredWidth: 470
                implicitHeight: 40
                model: root.caseNames
                onCurrentIndexChanged: {
                    if (currentIndex >= 0 && currentIndex !== root.activeIndex)
                        root.activeIndex = currentIndex;
                }
            }
            Item { Layout.fillWidth: true }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 22
            color: "#2a1417"
            border.color: "#7f3038"
            radius: 6
            Text {
                anchors.fill: parent
                anchors.leftMargin: 8
                verticalAlignment: Text.AlignVCenter
                color: "#fecaca"
                font.pixelSize: 11
                text: "⚠ " + root.disclaimer + ". actual_deg — open-loop модель БЕЗ регулятора; не выдавать за железо."
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 82
            color: "#0e1620"
            border.color: "#223449"
            radius: 8
            Text {
                anchors.fill: parent
                anchors.margins: 10
                color: "#c9dcef"
                font.pixelSize: 12
                wrapMode: Text.Wrap
                text: root.infoString
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#0e1620"
            border.color: "#223449"
            radius: 8

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 6

                Rectangle {
                    Layout.fillWidth: true; Layout.fillHeight: true; color: "transparent"
                    Canvas {
                        id: plotPos; anchors.fill: parent; contextType: "2d"
                        onPaint: root.drawPlot(getContext("2d"), width, height, root.currentCase,
                                 "pos_deg", "Позиция: ЦЕЛЬ (сплошная) vs ФАКТ (пунктир) + err_deg",
                                 root.cVirtual, false, true,
                                 { secondCurve: { field: "actual_deg", color: root.cActual },
                                   fillBetween: true, errField: "err_deg", errColor: root.cErr })
                        onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                        Connections { target: root; function onActiveIndexChanged() { plotPos.requestPaint() } }
                    }
                }
                Rectangle {
                    Layout.fillWidth: true; Layout.fillHeight: true; color: "transparent"
                    Canvas {
                        id: plotVel; anchors.fill: parent; contextType: "2d"
                        onPaint: root.drawPlot(getContext("2d"), width, height, root.currentCase, "vel_deg_s", "Velocity [deg/s]", "#a3e635", false, false, null)
                        onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                        Connections { target: root; function onActiveIndexChanged() { plotVel.requestPaint() } }
                    }
                }
                Rectangle {
                    Layout.fillWidth: true; Layout.fillHeight: true; color: "transparent"
                    Canvas {
                        id: plotAcc; anchors.fill: parent; contextType: "2d"
                        onPaint: root.drawPlot(getContext("2d"), width, height, root.currentCase, "acc_deg_s2", "Acceleration [deg/s²]", "#fb923c", false, false, null)
                        onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                        Connections { target: root; function onActiveIndexChanged() { plotAcc.requestPaint() } }
                    }
                }
                Rectangle {
                    Layout.fillWidth: true; Layout.fillHeight: true; color: "transparent"
                    Canvas {
                        id: plotJerk; anchors.fill: parent; contextType: "2d"
                        onPaint: root.drawPlot(getContext("2d"), width, height, root.currentCase, "jerk_deg_s3", "Jerk (finite difference) [deg/s³]", "#f472b6", true, false, null)
                        onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                        Connections { target: root; function onActiveIndexChanged() { plotJerk.requestPaint() } }
                    }
                }

                Canvas {
                    id: phaseStrip
                    objectName: "trapezoidPhaseStrip"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    contextType: "2d"
                    onPaint: root.drawStrip(getContext("2d"), width, height, root.currentCase)
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    Connections { target: root; function onActiveIndexChanged() { phaseStrip.requestPaint() } }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            Text { text: "— ЦЕЛЬ pos_deg"; color: root.cVirtual; font.pixelSize: 11 }
            Text { text: "-- ФАКТ actual_deg (модель)"; color: root.cActual; font.pixelSize: 11 }
            Text { text: "▨/— err_deg (правая шкала)"; color: root.cErr; font.pixelSize: 11 }
            Text { text: "| HoldPos @ t=T"; color: root.cHold; font.pixelSize: 11 }
            Text { text: "■ jerk+"; color: "#f59e0b"; font.pixelSize: 11 }
            Text { text: "■ const accel"; color: "#facc15"; font.pixelSize: 11 }
            Text { text: "■ jerk−"; color: "#22d3ee"; font.pixelSize: 11 }
            Text { text: "■ cruise"; color: "#34d399"; font.pixelSize: 11 }
            Text { text: "■ const decel"; color: "#a78bfa"; font.pixelSize: 11 }
            Text { text: "■ HoldPos"; color: "#ef4444"; font.pixelSize: 11 }
            Text { Layout.fillWidth: true; text: "пунктир = границы фаз"; color: "#7f97b0"; font.pixelSize: 11 }
        }

        Text {
            id: summary
            objectName: "trapezoidSummary"
            Layout.fillWidth: true
            color: "#7dd3fc"
            font.pixelSize: 11
            wrapMode: Text.Wrap
            text: ""
        }
    }
}
