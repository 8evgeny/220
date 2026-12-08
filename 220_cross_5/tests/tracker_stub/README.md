# Синтетическая модель трекера и интеграционный тест

Каталог содержит заглушку библиотеки `lib_trac_tmml_8_CL.so` (трекер Шатского)
и интеграционный тест, который собирает **реальный** `Software/src/app/track/trsh_wrapper.cpp`,
но линкует заглушку вместо реального `.so`. Qt не требуется — только host g++,
C++17 и OpenCV 4.

## Файлы

| Файл | Назначение |
|------|------------|
| `trac_stub.hpp` / `trac_stub.cpp` | Реализация `create_track()` / `get_trac()` + API управления сценарием (`goen220::tracker_stub`) |
| `test_tracker_stub.cpp` | Интеграционный тест `TrShWrapper` с синтетической целью |
| `CMakeLists.txt` | Сборка `.so`, статической библиотеки и теста |

## Что моделирует заглушка

* Трекер хранит указатель на тот же `trac_struct`, что и `create_track()` —
  поля `obj_xy_x/y`, `obj_wh_2_w/h`, `ok_match` обновляются «на месте».
* Цель движется по траектории

  ```
  cx(n) = cx0 + vx * t + ax * sin(2*pi*fx*t + phase_x)
  cy(n) = cy0 + vy * t + ay * sin(2*pi*fy*t + phase_y)
  ```

  где `t = n / fps`, а `n` — номер обработанного кадра после захвата.
  По умолчанию `cx0/cy0` и размер берутся из того, что записала обёртка
  в `obj_xy_*` / `obj_wh_2_*` при инициализации (`setTargetObject`),
  то есть из **центра** рамки.
* Интерпретируются поля `work_number` (frameId) и `new_frame`: повтор кадра
  не двигает модель и выдаёт `ok_match = 0`; `key == 27` (`stopTracking()`)
  снимает захват; `rect_ok == 2` — команда захвата/перезахвата.
* Читается `tracking.ini`: секции в порядке приоритета
  `[tracking_stub]`, `[webcamera]`, `[video]`, `[folder]`, любая;
  параметры `frame_w`, `frame_h`, `fps`. Комментарии `;` отбрасываются.
  Если файла нет — используются значения по умолчанию 1920x1080@25.

### API управления сценарием

```cpp
#include "trac_stub.hpp"

goen220::tracker_stub::Trajectory tr;
tr.vx = 0.08;          // 0.08 ширины кадра в секунду
tr.ax = 0.01; tr.fx = 2.0;  // синусоида 2 Гц
goen220::tracker_stub::setTrajectory(tr);
goen220::tracker_stub::setLoss(5, 3);  // ok_match=0 на шагах 5,6,7
goen220::tracker_stub::resetModel();
// std::shared_ptr<trac_tmml> теперь можно получить обычным create_track(...)
```

## Сборка и запуск

```bash
cd Software/tests/tracker_stub
cmake -S . -B build
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
# либо напрямую:
./build/test_tracker_stub
```

Результат сборки:

* `build/libtracshats_stub.so` — разделяемая заглушка;
* `build/libtracshats_stub.a` — статическая заглушка (линкуется в тест по умолчанию);
* `build/test_tracker_stub` — тест.

Чтобы проверить вариант с динамической линковкой:

```bash
cmake -S . -B build-shared -DTRACKER_STUB_USE_SHARED=ON
cmake --build build-shared -j"$(nproc)"
LD_LIBRARY_PATH=build-shared ./build-shared/test_tracker_stub
```

## Что проверяет тест

1. **Семантика центра.** `setTargetObject({320,240,40,30})` даёт
   `objectRect() == {320,240,40,30}`, `objectRectF().cx == 0.5`;
   `left()/top()` равны 300/225, то есть в обёртку действительно пишется центр,
   а не левый верхний угол. Проверяется и геометрия ROI, и разбор `tracking.ini`.
2. **Движение и новые кадры.** Линейная скорость + синусоида: позиция
   после 25 кадров совпадает с формулой; повтор того же `work_number`
   не сдвигает модель (проверка напрямую через `create_track`/`get_trac`).
3. **Потеря захвата.** На окне `ok_match = 0` `trackFrame()` возвращает `false`,
   `lockedOn() == false`, и сама обёртка, и потребитель (аналог `TrackerThread`)
   обнуляют `m_obj/m_roi/m_objF` — stale-рамки больше нет; после окна захват
   восстанавливается.
4. **Сброс и перезахват.** `reset()` обнуляет счётчик, результат и состояние
   захвата (`zahvat`, `key`, `rect_ok`), поэтому после пересоздания трекера
   `active()` не даёт ложного `true`; `setTargetObject()` с невалидной рамкой
   не создаёт цель; валидная рамка переинициализирует модель в новой точке;
   `stopTracking()` снимает захват и последующий `setTargetObject()` снова его возвращает.
5. **Цель до первого кадра.** Если `setTargetObject()` вызван до первого
   `trackFrame()`, размер кадра ещё неизвестен: цель сохраняется и применяется
   на первом же кадре (после создания трекера), с сохранением семантики центра
   `cx/cy`. Невалидная рамка (`cx < w/2`) отклоняется и в этом случае.

> Обнуление результата при `ok_match == 0` выполняется теперь внутри
> `TrShWrapper::trackFrame()` (каждый кадр начинается с пустого результата,
> рамки заполняются только при успешном совпадении). `TrackerThread`
> по-прежнему обнуляет свои `m_obj/m_roi` в ветке `if (m_locked)` — эти две
> проверки в тесте не противоречат, а страхуют друг друга.
