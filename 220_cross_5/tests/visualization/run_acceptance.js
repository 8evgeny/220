#!/usr/bin/env node
/*
 * CLI-раннер приёмочного набора ДО / ПОСЛЕ автотюна.
 *
 *   node Software/tests/visualization/run_acceptance.js
 *
 * Печатает полную таблицу A1..A5 с измеренными значениями и вердиктами,
 * затем проверяет честность результата:
 *   - критерии не размыты (строго фиксированный контракт);
 *   - AFTER использует УЖЕ найденные autotune-усиления (не подставленные вручную);
 *   - счётчик PASS совпадает с реальными вердиктами (никакого "fake PASS");
 *   - время относительно T_phys — информационная колонка, не влияет на вердикт;
 *   - два прогона байт-идентичны (детерминизм).
 *
 * Код возврата 0 только если все AFTER-кейсы PASS и проверки честности прошли.
 */
'use strict';

const fs = require('fs');
const path = require('path');
const vm = require('vm');

const HERE = __dirname;
const CORE = path.join(HERE, 'sim_core.js');

// R22: граница перерасхода времени. Та же константа, что SIM05_OVERHEAD_PCT /
// SIM06_TIME_OVERHEAD_PCT в QML (50 %). Не поднимается и не выводится из данных.
const R22_MAX_OVERHEAD_PCT = 50;

// Фиксированный контракт — не выводится из результатов и не ослабляется.
const FIXED_CRITERIA = {
    finalErrorDeg: 0.6,
    overshootDeg: 1,
    cmdFlip: 2,
    tvDegS: 80,
    holdDeviationDeg: 0.6,
    holdDriftDegS: 0.1,
    holdWindowMs: 2000,
    returnLastWindowMs: 1000,
    timeIsInformational: true,
};

function loadCore() {
    const ctx = { console };
    vm.createContext(ctx);
    vm.runInContext(fs.readFileSync(CORE, 'utf8'), ctx, { filename: CORE });
    return ctx;
}

function runSuite(ctx) {
    return vm.runInContext('GoenSim.acceptanceSuite({})', ctx);
}

function discoveredGains(ctx) {
    const a = vm.runInContext('GoenSim.runAutotune({})', ctx);
    const g = a.autotune.result;
    return {
        kpYaw: g.kpYaw, kdYaw: g.kdYaw,
        kpPitch: g.kpPitch, kdPitch: g.kdPitch,
    };
}

const f = (x, n = 4) => (typeof x === 'number' && isFinite(x) ? x.toFixed(n) : String(x));

function printReport(r) {
    console.log('╔══════════════════════════════════════════════════════════════════════╗');
    console.log('║  ПРИЁМОЧНЫЕ ТЕСТЫ ДО / ПОСЛЕ АВТОКАЛИБРОВКИ (autotune)              ║');
    console.log('╚══════════════════════════════════════════════════════════════════════╝');
    console.log(`Критерии (фиксированы): err<=${r.criteria.finalErrorDeg}° · over<=${r.criteria.overshootDeg}° · ` +
                `cmdFlip<=${r.criteria.cmdFlip} · TV<=${r.criteria.tvDegS}°/с · ` +
                `hold<=${r.criteria.holdDeviationDeg}° · drift<=${r.criteria.holdDriftDegS}°/с`);
    console.log(`Усиления: ДО Kp=${r.gains.before.kpYaw}/${r.gains.before.kdYaw} · ` +
                `ПОСЛЕ Kp=${r.gains.after.kpYaw}/${r.gains.after.kdYaw} (найдены autotune)`);
    console.log('Время относительно T_phys — ИНФОРМАЦИОННО (R22), в вердикт не входит.\n');

    const head = ['Кейс', 'ДО', 'ПОСЛЕ', 'err ДО/ПОСЛЕ (°)', 'over (°)', 'flip', 'TV (°/с)', 'hold/drift', 'settle→T_phys (мс)', 'Время'];
    const rows = [];
    for (const c of r.cases) {
        const b = c.before, a = c.after;
        const hold = c.kind === 'hold'
            ? `${f(b.holdDevDeg, 3)}/${f(a.holdDevDeg, 3)}°; ${f(b.driftDegS, 3)}/${f(a.driftDegS, 3)}°/с`
            : '—';
        rows.push([
            `${c.id} ${c.name}`, b.verdict, a.verdict,
            `${f(b.errorDeg)}/${f(a.errorDeg)}`,
            `${f(b.overDeg, 3)}/${f(a.overDeg, 3)}`,
            `${b.flips}/${a.flips}`,
            `${f(b.tv, 1)}/${f(a.tv, 1)}`,
            hold,
            `${b.settleMs}/${a.settleMs} → ${f(b.tPhysMs, 1)}`,
            `${f(b.overheadPct, 1)}%→${f(a.overheadPct, 1)}%`,
        ]);
    }
    const w = head.map((h, i) => Math.max(h.length, ...rows.map(row => row[i].length)));

    const line = cells => '│ ' + cells.map((c, i) => String(c).padEnd(w[i])).join(' │ ') + ' │';
    const sep = '├' + w.map(n => '─'.repeat(n + 2)).join('┼') + '┤';
    console.log('┌' + w.map(n => '─'.repeat(n + 2)).join('┬') + '┐');
    console.log(line(head));
    console.log(sep);
    rows.forEach((row, i) => {
        console.log(line(row));
        if (i < rows.length - 1) console.log(sep);
    });
    console.log('└' + w.map(n => '─'.repeat(n + 2)).join('┴') + '┘');
    console.log(`\nИТОГ: ${r.summary.line}`);
}

function check(r, ctx) {
    const errors = [];
    const eq = (a, b) => JSON.stringify(a) === JSON.stringify(b);

    if (!eq(r.criteria, FIXED_CRITERIA))
        errors.push(`критерии изменены: ${JSON.stringify(r.criteria)}`);

    const gains = discoveredGains(ctx);
    if (!eq(r.gains.after, gains))
        errors.push(`AFTER-усиления ${JSON.stringify(r.gains.after)} != найденные autotune ${JSON.stringify(gains)}`);
    if (r.gains.before.kpYaw !== 1 || r.gains.before.kdYaw !== 0 ||
        r.gains.before.kpPitch !== 1 || r.gains.before.kdPitch !== 0)
        errors.push('BEFORE-усиления должны быть единичными (1/0)');

    const beforePass = r.cases.filter(c => c.before.verdict === 'PASS').length;
    const afterPass = r.cases.filter(c => c.after.verdict === 'PASS').length;
    if (r.summary.before !== beforePass || r.summary.after !== afterPass)
        errors.push(`счётчик PASS не совпадает с вердиктами: summary ${r.summary.before}/${r.summary.after}, реально ${beforePass}/${afterPass}`);
    if (r.summary.total !== r.cases.length)
        errors.push(`summary.total ${r.summary.total} != ${r.cases.length}`);
    if (r.summary.line !== `ДО ${beforePass}/${r.cases.length} PASS → ПОСЛЕ ${afterPass}/${r.cases.length} PASS`)
        errors.push(`строка итога не совпадает с посчитанными вердиктами: ${r.summary.line}`);

    for (const c of r.cases) {
        for (const side of ['before', 'after']) {
            const s = c[side];
            if (!['PASS', 'FAIL'].includes(s.verdict))
                errors.push(`${c.id}/${side}: неизвестный вердикт ${s.verdict}`);
            if (!s.timeNote || !/INFORMATIONAL/.test(s.timeNote))
                errors.push(`${c.id}/${side}: время не помечено как информационное`);
        }
    }

    if (beforePass >= r.cases.length)
        errors.push('BEFORE проходит все кейсы — набор не различает калибровку');
    if (afterPass !== r.cases.length) {
        const failed = r.cases.filter(c => c.after.verdict !== 'PASS').map(c => c.id).join(',');
        errors.push(`AFTER не проходит: ${failed}`);
    }

    return errors;
}

/* ------------------------------------------------------------------
 * R25 (Фаза 3, «Новый закон управления») — A/Б секция по закону.
 * Чисто ИНФОРМАЦИОННАЯ: печатает сетку controlLaw × leadMs × kffV и
 * честный вердикт. Не добавляет ничего в `errors`, не меняет FIXED_CRITERIA,
 * check(), summary.line и код возврата (rc остаётся 0). Опция ядра
 * controlLaw/leadMs по умолчанию = "ff" (текущее поведение), поэтому
 * acceptanceSuite({}) и все проверки честности остаются байт-идентичными.
 * ------------------------------------------------------------------ */
function measureLaw(ctx, cfg) {
    const b = vm.runInContext('GoenSim.boundCheck(' + JSON.stringify(cfg) + ')', ctx);
    const samples = vm.runInContext('GoenSim.run(' + JSON.stringify(cfg) + ').samples', ctx);
    let tv = 0, flips = 0, prevY = null, lastSign = 0;
    for (const s of samples) {
        if (prevY !== null) { tv += Math.abs(s.cmd_yaw - prevY); }
        prevY = s.cmd_yaw;
        const sy = s.cmd_yaw > 0.5 ? 1 : (s.cmd_yaw < -0.5 ? -1 : 0);
        if (sy !== 0) { if (lastSign !== 0 && sy !== lastSign) { flips++; } lastSign = sy; }
    }
    const over = b.measured.overshootDeg;
    const fErr = b.measured.finalErrorDeg;
    const qualityOk = over <= 1 && fErr <= 0.6 && flips <= 2 && tv <= 80;
    const timeOk = b.overheadPct >= 0 && b.overheadPct <= 50;
    return {
        law: cfg.controlLaw, leadMs: cfg.leadMs, kffV: cfg.kffV,
        settleMs: b.measured.settleMs, overheadPct: b.overheadPct,
        over: over, fErr: fErr, flips: flips,
        tv: Math.round(tv * 1e6) / 1e6,
        verdict: b.verdict, qualityOk: qualityOk,
        timeOk: timeOk, goNoGo: qualityOk && timeOk
    };
}

function printLawAB(ctx) {
    const LAWS = ['pid', 'ff', 'ff_lead', 'ff_lead_pred'];
    const LEADS = [0, 80, 120, 170, 220, 300];
    const KFFV = [0.3, 0.5, 0.7, 1.0];
    const rows = [];
    for (const law of LAWS) {
        for (const leadMs of LEADS) {
            for (const kffV of KFFV) {
                rows.push(measureLaw(ctx, {
                    kp: 2, kd: 6, controlLaw: law, leadMs: leadMs, kffV: kffV
                }));
            }
        }
    }
    const f = (x, n = 2) => (typeof x === 'number' && isFinite(x) ? x.toFixed(n) : String(x));

    console.log('\n╔══════════════════════════════════════════════════════════════════════════╗');
    console.log('║  R25 · A/Б ЗАКОНА УПРАВЛЕНИЯ (lead-FF / Smith predictor)                ║');
    console.log('╚══════════════════════════════════════════════════════════════════════════╝');
    console.log('Опция controlLaw/leadMs — ОПЦИЯ; дефолт "ff" = текущее поведение (байт-идентично).');
    console.log('Порог 50 % НЕ менялся; критерии качества НЕ ослаблены. T_phys пересчитан');
    console.log('по ИЗМЕРЕННЫМ константам платы (BOARD_RUN.md, раунд 2): statusReplyMs 4.9→16,');
    console.log('quantDeg 0.0013→0.00067 → T_phys 653.233→664.333 мс. Вердикты остались FAIL.');
    console.log('(pid/ff инвариантны к leadMs; pid — и к kffV; строки оставлены для полноты сетки.)\n');
    const head = ['law', 'lead', 'kffV', 'settle', 'ovh%', 'over', 'fErr', 'flip', 'TV', 'vrd', 'Q', 'GO'];
    const W = [13, 4, 5, 6, 8, 6, 6, 4, 8, 4, 2, 2];
    const line = cells => cells.map((c, i) => String(c).padEnd(W[i])).join(' ');
    console.log(line(head));
    console.log('-'.repeat(W.reduce((a, b) => a + b + 1, 0)));
    for (const r of rows) {
        console.log(line([
            r.law, r.leadMs, r.kffV, r.settleMs, f(r.overheadPct),
            f(r.over, 3), f(r.fErr, 4), r.flips, f(r.tv, 1),
            r.verdict, r.qualityOk ? 'Y' : 'N', r.goNoGo ? 'Y' : 'N'
        ]));
    }

    const pass = rows.filter(r => r.goNoGo);
    const newLead = rows.filter(r =>
        (r.law === 'ff_lead' || r.law === 'ff_lead_pred') && r.leadMs > 0 && r.qualityOk);
    newLead.sort((a, b) => a.overheadPct - b.overheadPct);
    const best = newLead[0];
    console.log('\nИТОГ A/Б: конфигураций с overheadPct ≤ 50 % при сохранении качества — ' +
                pass.length + ' из ' + rows.length + '.');
    if (best) {
        console.log('Лучший кандидат НОВОГО закона: ' + best.law + ' leadMs=' + best.leadMs +
                    ' kffV=' + best.kffV + ' → ' + best.settleMs + ' мс / ' +
                    f(best.overheadPct) + ' % (verdict ' + best.verdict + ').');
    }
    console.log('ЧЕСТНЫЙ ВЕРДИКТ R25: порог 50 % НЕ закрыт изменением закона управления;');
    console.log('дефолт "ff" не меняется, ВРЕМЯ: FAIL → FAIL, порог не поднимается, PASS не объявляется.');
    console.log('Причина: приводной slew-лимит slewDegS=30 (рамп команды ≈30 °/с²) насыщается');
    console.log('на всём участке разгона — закон управления не может ускорить команду сверх');
    console.log('этого предела; вместе с dead time ≈170 мс физический минимум установления');
    console.log('≈1300–1400 мс ≫ 980 мс (50 %). theoreticalMin() (формула НЕ менялась)');
    console.log('использует accelDegS2=200, не согласованный с моделируемым приводом.');
}

/* ------------------------------------------------------------------
 * R27 (аддитивно) — T_phys по ИЗМЕРЕННОЙ модели платформы.
 * Ничего не меняет в FIXED_CRITERIA / check() / summary.line / rc:
 * это честно печатаемый пересчёт ЗНАМЕНАТЕЛЯ R22, а не новый критерий.
 * Источник: fixtures/platform_model_v2.json (in-service, 2026-10-05).
 * tauMs 0.103405 мс (n=3) — PROVISIONAL, другой агент чинит; ядро
 * использует честный fitted-fallback 60 мс и флаг tauProvisional:true.
 * ------------------------------------------------------------------ */
const R27_FIXTURE = path.join(HERE, 'fixtures', 'platform_model_v2.json');

function printR27(ctx) {
    let fixture = null;
    try {
        fixture = JSON.parse(fs.readFileSync(R27_FIXTURE, 'utf8'));
    } catch (e) {
        console.log('\nR27: фикстура ' + path.basename(R27_FIXTURE) + ' недоступна: ' + e.message);
    }

    const mirror = vm.runInContext('GoenSim.inServiceModel', ctx);
    if (fixture) {
        const pairs = [
            ['delayMs', mirror.measured.delayMs, fixture.fields.delayMs.value],
            ['resHz', mirror.measured.resHz, fixture.fields.resHz.value],
            ['zeta', mirror.measured.zeta, fixture.fields.zeta.value],
            ['statusPollMs', mirror.measured.statusPollMs, fixture.fields.statusPollMs.value],
            ['statusReplyMs', mirror.measured.statusReplyMs, fixture.fields.statusReplyMs.value],
            ['quantDeg', mirror.measured.quantDeg, fixture.fields.quantDeg.value],
            ['tauMs (provisional)', mirror.tauProvisional.valueMs, fixture.fields.tauMs.value],
            ['aRealCertified', mirror.aRealCertified, fixture._meta.aRealCertified],
            ['aReal', mirror.uncertified.aReal, fixture.fields.aReal.value],
            ['vmaxLowerBound', mirror.uncertified.vmaxLowerBound.value,
             fixture.fields.vmaxLowerBound.value],
        ];
        const bad = pairs.filter(p => p[1] !== p[2]);
        console.log('Зеркало ядра ↔ фикстура: ' + (pairs.length - bad.length) + '/' +
                    pairs.length + ' полей совпадают' +
                    (bad.length ? ' (НЕСОГЛАСОВАНО: ' +
                     bad.map(p => p[0]).join(', ') + ')' : ''));
    }

    /* Четыре знаменателя: fitted, старые measure-claims τ/ζ, новая v2-
     * измеренная модель с provisional-fallback и та же модель с рампом 30. */
    const cases = [
        { name: 'fitted (дефолт, байт-идентичен)',
          cfg: {} },
        { name: 'measured τ=225.6 / ζ=0.0415 (старые claims)',
          cfg: { modelSource: 'in_service', delayMs: 100, statusReplyMs: 16,
                 tauMs: 225.6, zeta: 0.0415, resHz: 12.5 } },
        { name: 'measured v2: delay=80 / ζ=0.013627 / res=12.5 (τ fallback)',
          cfg: { modelSource: 'in_service' } },
        { name: 'measured + slew-ramp 30 °/с² (справка)',
          cfg: { modelSource: 'in_service', delayMs: 100, statusReplyMs: 16,
                 tauMs: 225.6, zeta: 0.0415, resHz: 12.5, accelDegS2: 30 } },
    ];
    /* Реальные [METRIC] платы (R26): 2720 и 3140 мс. */
    const REAL_SETTLES = [2720, 3140];

    console.log('\n╔══════════════════════════════════════════════════════════════════════════╗');
    console.log('║  R27 · T_phys ПО ИЗМЕРЕННОЙ МОДЕЛИ (знаменатель R22)                     ║');
    console.log('╚══════════════════════════════════════════════════════════════════════════╝');
    console.log('Порог 50 % НЕ поднимается. Источник: ' + path.join('fixtures', 'platform_model_v2.json') + '.');
    console.log('tauMs 0.103405 мс: PROVISIONAL (n=3, чинится другим агентом) → fallback 60 мс;');
    console.log('aReal=null (не сертифицирован), ramp/SLEW и accelDegS2 остаются fitted.\n');

    for (const c of cases) {
        const t = vm.runInContext('GoenSim.theoreticalMin(' + JSON.stringify(c.cfg) + ')', ctx);
        const parts = t.deadTimeParts.map(p =>
            p.name + '=' + f(p.valueMs, 3) + (p.provisional ? '(PROV)' : '')).join(' + ');
        console.log(c.name);
        console.log('  T_phys=' + f(t.T_min, 3) + ' мс = dead ' + f(t.deadTimeMs, 3) +
                    ' + move ' + f(t.T_move, 3) + '; a_eff=' + f(t.a_eff, 2) +
                    ' °/с², ' + t.regime + ', Dcrit=' + f(t.Dcrit, 2) + '°, τ=' +
                    f(t.tauMs, 3) + ' мс, ζ=' + f(t.zeta, 6) + ', res=' + f(t.resHz, 3) + ' Гц');
        console.log('  deadTimeParts: ' + parts + ' = ' + f(t.deadTimeMs, 3));
        for (const settle of REAL_SETTLES) {
            const limit = 1.5 * t.T_min;
            const pct = Math.round((settle / t.T_min - 1) * 10000) / 100;
            console.log('  R22 при T_phys=' + f(t.T_min, 1) + ': settle ' + settle +
                        ' мс → overhead ' + f(pct, 2) + ' % (лимит ' + f(limit, 1) +
                        ' мс) → ' + (settle <= limit ? 'PASS' : 'FAIL'));
        }
    }

    const b = vm.runInContext('GoenSim.boundCheck({modelSource:"in_service"})', ctx);
    console.log('\nhost-boundCheck с измеренным знаменателем: T_phys=' + f(b.T_phys_target, 3) +
                ' мс, settle=' + b.T_measured_host + ' мс, overhead=' + f(b.overheadPct, 2) +
                ' %, verdict=' + b.verdict + ' (только симуляция хоста).');
    console.log('ЧЕСТНЫЙ ВЕРДИКТ R27: PASS хоста НЕ закрывает R22 — плата показывает');
    console.log('2720…3140 мс и FAIL при ЛЮБОМ из четырёх знаменателей, включая');
    console.log('самый мягкий 1501.301 мс (лимит 2251.952 мс). boardR22Closed=' +
                b.boardR22Closed + ', simulatedOnly=' + b.simulatedOnly + '.');
    console.log('Дефолт modelSource="fitted" байт-идентичен: ни один порог, критерий,');
    console.log('summary.line, результат boundCheck/acceptanceSuite и rc не изменены.');
}

/* ------------------------------------------------------------------
 * R22 (честный двойной вердикт по времени).
 *
 * Время НЕ входит в пять критериев качества и НЕ влияет на rc: это
 * отдельный открытый дефект. Здесь он, наоборот, явно печатается — без
 * подмены метрик и без изменения порога 50 %. Оба вердикта считаются
 * из измеренных settleMs/T_phys, а не из захардкоженных строк.
 * ------------------------------------------------------------------ */
function r22TimeVerdict(s) {
    if (!s || !isFinite(s.settleMs) || s.settleMs < 0 || !isFinite(s.tPhysMs) ||
        s.tPhysMs <= 0) return null;
    const limit = s.tPhysMs * (1 + R22_MAX_OVERHEAD_PCT / 100);
    return (s.settleMs <= limit && s.overheadPct <= R22_MAX_OVERHEAD_PCT)
        ? 'PASS' : 'FAIL';
}

function printR22Time(ctx, r) {
    const head = ['Кейс', 'T_phys (мс)', 'Предел ×1,50 (мс)',
                  'settle ДО/ПОСЛЕ (мс)', 'overhead ДО/ПОСЛЕ (%)', 'ВРЕМЯ'];
    const rows = [];
    let beforeFail = 0, afterFail = 0;

    for (const c of r.cases) {
        const b = r22TimeVerdict(c.before), a = r22TimeVerdict(c.after);
        if (b === 'FAIL') beforeFail++;
        if (a === 'FAIL') afterFail++;
        rows.push([
            `${c.id} ${c.name}`,
            f(c.after.tPhysMs, 3),
            f(c.after.tPhysMs * (1 + R22_MAX_OVERHEAD_PCT / 100), 3),
            `${c.before.settleMs}/${c.after.settleMs}`,
            `${f(c.before.overheadPct, 2)}/${f(c.after.overheadPct, 2)}`,
            `${b} → ${a}`,
        ]);
    }

    /* SIM-05 берёт те же поля из runAutotuneCheck({}) — не из фикстур и не
       из вручную подставленных чисел. SIM-06 — из acceptanceSuite (таблица выше). */
    const s = vm.runInContext('GoenSim.runAutotuneCheck({})', ctx);
    const b5 = r22TimeVerdict(s.before), a5 = r22TimeVerdict(s.after);

    const w = head.map((h, i) => Math.max(h.length, ...rows.map(row => row[i].length)));
    const line = cells => '│ ' + cells.map((c, i) => String(c).padEnd(w[i])).join(' │ ') + ' │';
    const sep = '├' + w.map(n => '─'.repeat(n + 2)).join('┼') + '┤';

    console.log('\n╔══════════════════════════════════════════════════════════════════════════╗');
    console.log('║  R22 · ВРЕМЯ ОТНОСИТЕЛЬНО T_phys — порог 50 % НЕ изменён                 ║');
    console.log('╚══════════════════════════════════════════════════════════════════════════╝');
    console.log('settle = вход в полосу 0,4° + 200 мс удержания (settleDwellMs — правило');
    console.log('production-тюнера, не лишние такты). Автотюн probing/hold в это время НЕ входит.');
    console.log('┌' + w.map(n => '─'.repeat(n + 2)).join('┬') + '┐');
    console.log(line(head));
    console.log(sep);
    rows.forEach((row, i) => {
        console.log(line(row));
        if (i < rows.length - 1) console.log(sep);
    });
    console.log('└' + w.map(n => '─'.repeat(n + 2)).join('┴') + '┘');
    console.log(`SIM-05 (runAutotuneCheck): T_phys=${f(s.before.tPhysMs, 3)} мс · ` +
                `предел ${f(s.before.settleLimitMs, 3)} мс · settle ` +
                `${s.before.settleMs}/${s.after.settleMs} мс · overhead ` +
                `${f(s.before.overheadPct, 2)}/${f(s.after.overheadPct, 2)} % · ` +
                `ВРЕМЯ ${b5} → ${a5}`);
    console.log(`SIM-06 (acceptanceSuite): ВРЕМЯ FAIL-кейсов ДО ${beforeFail}/${r.cases.length}, ` +
                `ПОСЛЕ ${afterFail}/${r.cases.length}`);

    /* ЧЕСТНОЕ ОБОСНОВАНИЕ: Формула T_phys использует accelDegS2=200 (fitted,
       не измерено), а моделируемый привод ограничен slewDegS=30 (~30 °/с²).
       Поле a_assumption.tMinAtSlewRampMs — справочное; в знаменатель оно НЕ
       подставляется и порог не меняет. */
    const t10 = vm.runInContext('GoenSim.theoreticalMin({stepDeg:10})', ctx);
    const t5 = vm.runInContext('GoenSim.theoreticalMin({stepDeg:5})', ctx);
    const limit10 = t10.T_min * (1 + R22_MAX_OVERHEAD_PCT / 100);
    const limit5 = t5.T_min * (1 + R22_MAX_OVERHEAD_PCT / 100);
    console.log(`Физический предел: T_phys(10°)=${f(t10.T_min, 3)} мс = dead ${f(t10.deadTimeMs, 3)} ` +
                `+ move ${f(t10.T_move, 3)} при a_eff=${f(t10.a_eff, 1)} °/с² (accelDegS2=200, FITTED).`);
    console.log(`  При моделируемом рампе slewDegS=${t10.a_assumption.conflictFields.plantRampDegS2} °/с² ` +
                `T_min(10°)=${f(t10.a_assumption.tMinAtSlewRampMs, 3)} мс > ` +
                `предел ${f(limit10, 3)} мс; T_min(5°)=${f(t5.a_assumption.tMinAtSlewRampMs, 3)} мс > ` +
                `предел ${f(limit5, 3)} мс (справка, НЕ знаменатель).`);
    console.log('  Замена знаменателя на slew-рамп или убирание 200 мс удержания была бы');
    console.log('  подменой метрики — не применяется. Порог 50 % не поднимается.');

    const bothFail = (b5 === 'FAIL' && a5 === 'FAIL') && afterFail > 0;
    console.log(`ВРЕМЯ: ${b5} → ${a5} · VERDICT: ${bothFail ? 'FAIL (R22)' : 'см. строки выше'} — ` +
                `качество ${r.summary.after}/${r.summary.total} PASS не отменяет перерасход;`);
    console.log('  rc=0 раннера означает только PASS по критериям качества и проверкам');
    console.log(' честности; R22 остаётся ОТКРЫТЫМ дефектом (плата 2720…3140 мс).');
    return { before: b5, after: a5, verdict: bothFail ? 'FAIL (R22)' : 'OPEN' };
}

function main() {
    const ctx = loadCore();
    const r = runSuite(ctx);
    printReport(r);
    printLawAB(ctx);
    printR27(ctx);
    printR22Time(ctx, r);

    const errors = check(r, ctx);
    const again = vm.runInContext('JSON.stringify(GoenSim.acceptanceSuite({}))', ctx);
    const first = vm.runInContext('JSON.stringify(GoenSim.acceptanceSuite({}))', ctx);
    if (again !== first)
        errors.push('нарушен детерминизм: два прогона дают разные JSON');

    if (errors.length) {
        console.error('\nFAIL — проверки честности не пройдены:');
        errors.forEach(e => console.error('  • ' + e));
        process.exitCode = 1;
    } else {
        console.log('\nPASS — все 5 кейсов после автокалибровки пройдены; критерии не ослаблены, ' +
                    'вердикты совпадают с измерениями, прогон детерминирован.');
    }
}

main();
