#!/usr/bin/env bash
# Декодирование РЕАЛЬНЫХ байт ГСП UART (TX) из лога демона.
#
# Включается ключом GyroPlatform.UART_Debug=true (при остановленном демоне!).
# В логе появляются строки вида:
#   ... [DEBUG] GSP  TX: 00 80 00 01 03 01 08 00 00 00 80 3f ...
# Формат кадра VDB: [8 Б заголовок][payload][CRC8]
#   cmd(1) status(1) src.func(1) src.dev(1) dst.func(1) dst.dev(1) byteCount(2 LE)
#   CONTROL_SPEED: cmd=0x00, dst.func=0x03, byteCount=8,
#                  payload = float32 yaw LE + float32 pitch LE.
# CRC8: poly=0x31 init=0xFF xor=0x00 (неотражённый, табличный).
#
# Переменные: LOG_FILE, JOURNAL_UNIT, OUT_DIR, EXPECTED_RATE, VERBOSE.
# Код: 0 PASS, 1 FAIL (ошибки CRC/длины/значений), 2 нет данных.
set -uo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR="${OUT_DIR:-/tmp/hw_uart_bytes}"
JOURNAL_UNIT="${JOURNAL_UNIT:-qgst-goen220}"
EXPECTED_RATE="${EXPECTED_RATE:-50}"   # 1000/Step_MS,Step_MS=20 → 50
mkdir -p "$OUT_DIR"

RAW="$OUT_DIR/gsp_tx.raw.txt"
SRC_LOG="$OUT_DIR/source.log"
REPORT="$OUT_DIR/uart_bytes_report.txt"
: > "$RAW"
: > "$SRC_LOG"

if [[ -n "${LOG_FILE:-}" ]]; then
    [[ -f "$LOG_FILE" ]] || { echo "нет лога: $LOG_FILE" >&2; exit 2; }
    cp -f "$LOG_FILE" "$SRC_LOG"
else
    journalctl --no-pager -u "$JOURNAL_UNIT" -n 20000 2>/dev/null > "$SRC_LOG" || true
fi
grep -E "GSP.*TX: " "$SRC_LOG" > "$RAW" || true

if [[ ! -s "$RAW" ]]; then
    echo "НЕТ TX-кадров. Включите GyroPlatform.UART_Debug=true при ОСТАНОВЛЕННОМ демоне," >&2
    echo "перезапустите его и повторите замер с Trace_Speed_Cmd=true." >&2
    exit 2
fi

python3 - "$RAW" "$SRC_LOG" "$REPORT" "$EXPECTED_RATE" <<'PY'
import re, sys, struct, math

raw_path, src_path, report_path, expected_rate = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])

CRC_TABLE = []
for i in range(256):
    v = i
    for _ in range(8):
        v = ((v << 1) ^ 0x31) & 0xFF if (v & 0x80) else (v << 1) & 0xFF
    CRC_TABLE.append(v)

def crc8(data):
    c = 0xFF
    for b in data:
        c = CRC_TABLE[c ^ b]
    return c & 0xFF

lines = open(raw_path, 'r', errors='replace').read().splitlines()
frames = []
for ln in lines:
    m = re.search(r'TX:\s*((?:[0-9a-fA-F]{2}\s*)+)', ln)
    if not m:
        continue
    bs = bytes(int(x, 16) for x in m.group(1).split())
    frames.append((ln, bs))

speed = []          # (yaw, pitch)
status_req = 0
other = 0
crc_bad = 0
len_bad = 0
timestamps = []

for ln, bs in frames:
    if len(bs) < 9:
        len_bad += 1
        continue
    cmd, status, sfunc, sdev, dstfunc, dstddev = bs[0:6]
    count = bs[6] | (bs[7] << 8)
    need = 8 + count + 1
    if len(bs) != need:
        len_bad += 1
        continue
    if crc8(bs[:-1]) != bs[-1]:
        crc_bad += 1
    if cmd == 0x00 and dstfunc == 0x03 and count == 8:
        yaw, pitch = struct.unpack('<ff', bs[8:16])
        speed.append((yaw, pitch, ln))
    elif cmd == 0x01:
        status_req += 1
    else:
        other += 1
    tm = re.match(r'(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d+)', ln)
    if tm:
        timestamps.append(tm.group(1))

def stats(vals):
    if not vals:
        return "—"
    return f"min={min(vals):.4f} max={max(vals):.4f} avg={sum(vals)/len(vals):.4f}"

yaws = [v[0] for v in speed if math.isfinite(v[0])]
pitchs = [v[1] for v in speed if math.isfinite(v[1])]
nan_cnt = len(speed) - len(yaws)

# Сравнение с Qt-логом [PLATFORM] onTrackerSpeed pitch=.. yaw=..
logged = []
try:
    txt = open(src_path, 'r', errors='replace').read()
    for m in re.finditer(r'onTrackerSpeed pitch=(-?[\d.]+) yaw=(-?[\d.]+)', txt):
        logged.append((float(m.group(2)), float(m.group(1))))
except Exception:
    pass

max_delta = None
if logged and speed:
    pairs = min(len(logged), len(speed))
    deltas = [max(abs(speed[i][0] - logged[i][0]), abs(speed[i][1] - logged[i][1]))
              for i in range(pairs)]
    max_delta = max(deltas)

rate = None
if len(timestamps) > 1:
    from datetime import datetime
    try:
        ts = [datetime.strptime(t, '%Y-%m-%d %H:%M:%S.%f').timestamp() for t in timestamps]
        span = ts[-1] - ts[0]
        if span > 0:
            rate = len(speed) / span
    except Exception:
        pass

out = []
out.append("=== ГСП UART TX: декодирование байт ===")
out.append(f"всего кадров TX        : {len(frames)}")
out.append(f"CONTROL_SPEED (cmd00/f03): {len(speed)}")
out.append(f"STATUS request (cmd01) : {status_req}")
out.append(f"прочие                 : {other}")
out.append(f"CRC8 ошибок            : {crc_bad}")
out.append(f"длина/формат ошибок    : {len_bad}")
out.append(f"NaN/Inf в yaw/pitch    : {nan_cnt}")
out.append(f"yaw   : {stats(yaws)}")
out.append(f"pitch : {stats(pitchs)}")
out.append(f"частота CONTROL_SPEED  : {rate:.2f} /с (ожидалось ~{expected_rate:.0f})" if rate else "частота CONTROL_SPEED  : нет таймстемпов")
if max_delta is not None:
    out.append(f"max|байт − Qt-лог|      : {max_delta:.4f} °/с")
else:
    out.append("max|байт − Qt-лог|      : нет пар для сравнения (включите Trace_Speed_Cmd)")

verdict = "PASS"
if crc_bad or len_bad or nan_cnt:
    verdict = "FAIL"
if rate is not None and (rate < expected_rate * 0.85 or rate > expected_rate * 1.15):
    verdict = "FAIL" if verdict != "FAIL" else verdict
if max_delta is not None and max_delta > 0.01:
    verdict = "FAIL"
out.append(f"VERDICT: {verdict}")
open(report_path, 'w').write("\n".join(out) + "\n")
print("\n".join(out))
sys.exit(0 if verdict == "PASS" else 1)
PY
rc=$?
echo "отчёт: $REPORT"
exit "$rc"
