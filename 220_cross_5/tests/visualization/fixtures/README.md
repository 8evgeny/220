# Фикстуры для регрессионных прогонов визуализаторов

Набор переносимых JSON-файлов для проверки обеих реализаций (`tracking_visualizer.html`
и `qml/`). Нормативные правила — в `../VALIDATION_CONTRACT.md` (R01…R18). Все файлы,
кроме `bad_syntax.json`, синтаксически корректны и проходят `python3 -m json.tool`.

## Таблица фикстур

| Фикстура | Правило контракта | QA-ID | Ожидаемый результат |
|---|---|---|---|
| `valid_tv.json` | R15, R06, §1 | HW-37 / QA (проверено без находок) | 4 отсчёта, TV 1920×1080, рамка 96×72; загрузка без ошибок; VERDICT FAIL при 2° (max ≈7.5°) и PASS при 30°; метки «ЗАХВАТ», «ОЖ»/«РП», OSD «1920×1080 · TV» |
| `valid_ir.json` | R15, R09, §1 | HW-41 / QA-09 | 4 отсчёта, ИК 640×512, рамка 52×44, `channel=IR`; OSD показывает ИК, FPS из данных (не хардкод 60); VERDICT PASS при 2° (max 0.4°) |
| `legacy_no_video.json` | R15 | QA (fallback), QA-QML README | Нет `frame_*`/`target_*` → fallback 640×480 и рамка 40×30, координаты центра из углов; ошибок/предупреждений нет |
| `all_invalid_angles.json` | R03 | QA-03, QA-QML-03 | 3 отсчёта, все углы `null`/`"NaN"`/`"Infinity"` → «НЕТ ДАННЫХ» / `✗ FAIL`; avg/max/p95 = «—»; PASS **запрещён**; счётчик невалидных отсчётов > 0 |
| `nan_and_inf.json` | R10, R11, §2.2 | QA-10, QA-11, QA-QML-13 | `1e308` → ±1e5°; строковые `"NaN"/"Infinity"` → невалидные поля; нигде нет `NaN`, `Infinity`, `Infinity мрад`; avg/max/p95 конечны и согласованы; невалидные кадры помечены «НЕВАЛИДНО», не «ЗАХВАТ: ЕСТЬ» |
| `duration_mismatch.json` | R06, R16 | QA-06, QA-QML-11 | `duration_ms=200000`, `t` до 3000 → длительность 3000 мс и предупреждение; «Наибольшая задержка» и частота команд считаются по 3 с, не по 200 с |
| `duration_short.json` | R07, R16 | QA-07, QA-QML-02, QA-QML-11 | `duration_ms=1000`, `t` до 5000 → длительность 5000 мс; все 3 отсчёта доступны слайдеру; VERDICT учитывает отсчёт t=5000 (max 1°); слайдер 1000 в конце |
| `locked_zero.json` | R08, R14 | QA-08, QA-QML-13 | Отсчёты t=1000/2000: `locked=0`, `target_cx=cy=0` **остаются нулями**, не подменяются точкой (976, 544); статус «ПОТЕРЯ» / «ЗАХВАТ: ПОТЕРЯН», красная пунктирная рамка, синяя линия не рисуется |
| `xss_name.json` | R01 | QA-01 | `name` = `<img src=x onerror="window.__qaXssName=1">`; строка показывается текстом; `<img>` в DOM не создаётся; `window.__qaXssName` остаётся undefined |
| `xss_filename.json` | R02, R01 | QA-02 | XSS-payload в `source` и (при переименовании — см. ниже) в имени файла; «Источник» показывает payload **полностью** текстом; `__qaXssFile`undefined, `<img>` не создаётся |
| `empty_samples.json` | R03, R12 | QA-03, QA-QML-05 | `samples: []` → сообщение «Нет корректных отсчётов», VERDICT «НЕТ ДАННЫХ», не PASS; предыдущие данные сохраняются |
| `bad_syntax.json` | R12 | QA-15, QA-QML-05 | **Намеренно битый JSON** (`python3 -m json.tool` обязан упасть) → «Ошибка разбора JSON: …» на русском, без текста внутреннего исключения движка |
| `unknown_test.json` | R13 | QA-QML-10, QA-16 | `test=CUSTOM-77` сохраняется в UI; кнопка «Демо» явно сообщает об отсутствии демо; нет молчаливой подмены на HW-37 |
| `hw49_rate_25.json` | R09, R03 | QA-09 | HW-49, `span=220 мс`, 6 отсчётов → частота ≈25 Гц (интервальный метод 22.7, формула `n/span` 27.3) вне полосы 50±15 % → VERDICT `✗ FAIL`, даже при нулевой ошибке наведения |
| `hw49_rate_50.json` | R09, R03 | QA-09 | HW-49, `span=110 мс`, 6 отсчётов → частота ≈50 Гц (44.4 / 54.5 — обе в полосе 50±15 %) → VERDICT `✓ PASS`; HUD FPS из данных |

> Частотные фикстуры подобраны так, чтобы обе формулы подсчёта частоты
> (`(n−1)/span` и `n/span`) давали один и тот же VERDICT; см. §3.3 контракта.

## Как подставить в HTML-визуализатор

1. Открыть `../tracking_visualizer.html` в браузере.
2. Либо перетащить файл в зону `#jsonZone` («Перетащите JSON сюда»), либо нажать
   «Загрузить JSON» и выбрать файл в системном диалоге.
3. Для проверки QA-01/QA-02 и R01/R02: после загрузки заглянуть в `#testDesc` и в строку
   «Источник» таблицы метрик; в консоли проверить
   `document.getElementsByTagName('img').length === 0`,
   `window.__qaXssName === undefined`, `window.__qaXssFile === undefined`.

Для проверки подмены имени файла (QA-02) скопируйте `xss_filename.json` в файл с XSS-именем
и загрузите именно его:

```bash
cp xss_filename.json '<img src=x onerror=window.__qaXssFile=1>.json'
# затем перетащить этот файл в #jsonZone
```

## Как подставить в QML-визуализатор

Пусть требуется загрузить фикстуру `valid_tv.json` из каталога фикстур:

```bash
cd ../qml
QML_XHR_ALLOW_FILE_READ=1 QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  /CADs/Qt/6.10.3/gcc_64/bin/qml main.qml
# в интерфейсе: «Загрузить JSON» → FileDialog → ../fixtures/valid_tv.json
# либо вставить абсолютный путь в TextField «Путь к JSON» и нажать «Загрузить путь»
```

Альтернатива для headless-драйвера (без GUI):

```qml
root.loadJsonPath("/home/projects/goen-220_firefly/project/goen220_rk3588_daemon/Software/tests/visualization/fixtures/valid_tv.json")
```

`QML_XHR_ALLOW_FILE_READ=1` обязателен только для чтения локального файла; сообщения
об ошибках синтаксиса и пустого массива не должны содержать эту подсказку (R12).

## Проверка синтаксиса

```bash
cd /home/projects/goen-220_firefly/project/goen220_rk3588_daemon/Software/tests/visualization/fixtures
for f in *.json; do
  if [ "$f" = "bad_syntax.json" ]; then
    python3 -m json.tool "$f" >/dev/null 2>&1 && echo "ОШИБКА: $f должен быть битым" || echo "OK (expected failure): $f"
  else
    python3 -m json.tool "$f" >/dev/null && echo "OK: $f" || echo "ОШИБКА: $f"
  fi
done
```
