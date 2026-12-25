# Отчет по модулям камер и видеотракта GOEN-220

**Дата:** 25 декабря 2026 г.  
**Исследованные проекты:**

- `/media/user/WORK/Github/220/firefly_goen220`
- `/media/user/WORK/Github/220/220_cross_5`

## 1. Краткий вывод

В проекте GOEN-220 имеются шесть готовых модулей ядра Linux (`.ko`):

1. `ev9500m.ko` — драйвер основной ТВ-камеры Sony FCB-EV9500M.
2. `ov5647.ko` — драйвер сенсора ТПВ в монохромном Y8-режиме.
3. `phy-rockchip-csi2-dphy-hw.ko` — аппаратная часть CSI-2 D-PHY.
4. `phy-rockchip-csi2-dphy.ko` — основной драйвер CSI-2 D-PHY.
5. `video_rkcif.ko` — прием кадров Rockchip CIF.
6. `video_rkisp.ko` — обработка изображения Rockchip ISP.

Отдельного kernel-модуля с именем `mini640.ko`, `tpv.ko` или `ircam.ko` нет. Фактический видеодрайвер ТПВ — `ov5647.ko`, который внутри зарегистрирован как модуль `os08a20` и как I2C-драйвер `ov5647`. Управление регистрами MINI640/Gowin, экспозицией и охлаждением дополнительно реализовано в пользовательском приложении `qgst-goen220` на Qt/C++ через последовательный порт.

Общий видеопуть:

```text
EV9500M или другой MIPI-сенсор
        ↓
CSI-2 D-PHY
        ↓
MIPI CSI-2
        ↓
Rockchip CIF
        ↓
Rockchip ISP
        ↓
V4L2 /dev/video*
        ↓
GStreamer и приложение qgst-goen220
```

## 2. Драйвер основной ТВ-камеры `ev9500m.ko`

### Расположение

```text
firefly_goen220/camera_drv/ev9500m.c
firefly_goen220/camera_drv/Makefile
firefly_goen220/camera_drv/ev9500m.ko
```

### Назначение

Модуль управляет основной камерой Sony FCB-EV9500M. Это I2C-драйвер V4L2 subdevice. Он не создает видеокадры самостоятельно, а настраивает камеру и регистрирует ее источник в media-controller graph.

I2C-адрес и совместимость задаются в Device Tree:

```dts
compatible = "ovti,ev9500m";
reg = <0x37>;
```

### MIPI-интерфейс

Камера использует четыре линии MIPI CSI-2:

```dts
data-lanes = <1 2 3 4>;
```

Драйвер поддерживает два варианта выходного формата:

- RGB888, 24 бита на пиксель;
- UYVY/YUV422, 16 бит на пиксель.

Формат выбирается параметром модуля:

```text
yuv422=0 — RGB888
yuv422=1 — YUV422
```

Частоты MIPI в исходнике:

```text
RGB888: 445.5 MHz
YUV422: 297 MHz
```

Параметр драйвера должен соответствовать настройке Digital Output самой камеры. Если камера физически настроена на YUV422, а драйвер загружен с `yuv422=0`, downstream-компоненты получат неправильный media-bus format.

Пример загрузки:

```bash
sudo insmod ev9500m.ko yuv422=0
```

### Жизненный цикл

При `probe()` драйвер:

1. выделяет структуру состояния камеры;
2. читает свойства Rockchip из Device Tree;
3. получает GPIO и регуляторы;
4. читает MIPI endpoint и количество линий;
5. создает V4L2 controls;
6. включает питание;
7. создает media entity с source pad;
8. регистрирует V4L2 subdevice;
9. включает runtime power management.

При `s_stream(1)`:

1. включается runtime PM;
2. записывается таблица регистров выбранного режима;
3. применяются значения exposure/gain/flip и других controls;
4. камера переводится в streaming.

При `s_stream(0)` камера переводится в standby.

### Controls и ioctl

Драйвер содержит controls для:

- экспозиции;
- аналогового и цифрового усиления;
- horizontal/vertical flip;
- horizontal/vertical blanking;
- link frequency;
- pixel rate;
- test pattern.

Также реализованы Rockchip ioctl для получения информации о модуле, настройки HDR, AWB и quick stream.

### Ограничения

В коде используются внутренние имена и части шаблона `os08a20`. Проверка реального ID сенсора отключена или неполна. Поэтому успешная загрузка `.ko` не является полной гарантией, что по адресу `0x37` подключено именно ожидаемое устройство.

В текущем DTS clock и часть питания камеры закомментированы. Это может повлиять на прохождение `probe()` и запуск потока на конкретной плате.

## 3. Драйвер дополнительной камеры `ov5647.ko`

### Расположение

```text
firefly_goen220/camera_drv/ov5647.c
firefly_goen220/camera_drv/Makefile
firefly_goen220/camera_drv/ov5647.ko
```

### Назначение

`ov5647.ko` — фактически используемый V4L2/I2C-драйвер сенсора ТПВ. Он обслуживает сенсор на I2C-адресе `0x38`, подключенный к третьему CSI-2 D-PHY.

На работающей плате это подтверждено командами:

```text
lsmod:
os08a20  28672  1

/sys/bus/i2c/devices/0-0038/driver:
/sys/bus/i2c/drivers/ov5647
```

Таким образом, имя файла `ov5647.ko`, внутреннее имя загруженного модуля `os08a20` и имя I2C-драйвера `ov5647` различаются. Команда `modinfo ov5647` ничего не выводит, поскольку модуль зарегистрирован в ядре под именем `os08a20`.

Device Tree:

```dts
compatible = "ovti,ov5647";
reg = <0x38>;
```

Камера подключена к двум MIPI CSI-2 линиям:

```dts
data-lanes = <1 2>;
```

В исходнике/рабочем media graph для ТПВ используется формат:

```text
Y8_1X8 (8-битный монохромный поток)
```

Рабочая конфигурация подтверждает:

```text
Сенсор:       m00_b_ov5647 0-0038
Вход MIPI:    Y8_1X8
Разрешение:   1280×512
Частота:      30 FPS
Выход CIF:    /dev/video11
Драйвер CIF:  rkcif-mipi-lvds4
ISP output:   640×512
```

Возможность формата Y8 также подтверждается наличием `Y8_1X8` в `video_rkisp.ko`.

В архиве платы присутствует `ov5647_y8.ko`, но рабочий `load_isp.sh` загружает:

```bash
sudo insmod /home/khadas/Downloads/ov5647.ko
```

Загрузка `ov5647_y8.ko` в скрипте закомментирована. Поэтому по `lsmod` подтвержден работающий модуль `os08a20`; отдельный `ov5647_y8` в работающей системе не загружен.

### Функции

Модуль реализует:

- I2C-настройку камеры;
- включение и выключение питания;
- reset/power-down последовательность;
- выбор режима;
- запуск и остановку MIPI-потока;
- V4L2 controls;
- регистрацию source pad в media graph;
- runtime PM;
- Rockchip module ioctl.

### Controls

В драйвере присутствуют controls для экспозиции, усиления, blanking и test pattern. Однако часть записей регистров для gain, vblank и test pattern отключена. Поэтому заявленный control может не изменять физическое состояние камеры.

### Важная проблема clock

В `ov5647.c` вызывается получение clock с именем `xvclk`, однако соответствующие свойства в Device Tree закомментированы:

```dts
// clocks = <...>;
// clock-names = "xvclk";
```

Если clock не предоставляется другим способом, `probe()` завершится ошибкой, и subdevice не зарегистрируется.

### Происхождение кода

Внутренние структуры и функции имеют имена `os08a10_*`, а таблицы и регистры унаследованы от шаблона OS08A10. Это указывает на адаптацию шаблонного драйвера. Совместимость с реальным сенсором необходимо проверять по аппаратной документации и логам I2C/MIPI.

## 4. `phy-rockchip-csi2-dphy-hw.ko`

### Расположение

```text
firefly_goen220/isp_modules_out/phy-rockchip-csi2-dphy-hw.ko
firefly_goen220/custom_drv/phy/phy-rockchip-csi2-dphy-hw.c
```

### Назначение

Модуль обслуживает аппаратную часть Rockchip CSI-2 D-PHY. D-PHY является физическим уровнем MIPI CSI-2 и отвечает за прием высокоскоростных дифференциальных сигналов от камеры.

Он работает на самом нижнем уровне видеотракта:

```text
MIPI data lanes → D-PHY hardware → CSI-2 controller
```

Модуль не знает, что именно передает камера — ТВ-изображение, RGB или инфракрасный поток. Его задачи:

- включение аппаратного блока D-PHY;
- настройка физического режима;
- управление тактированием и питанием;
- обработка аппаратных состояний PHY;
- взаимодействие с CSI-2 контроллером.

### Сборка

В `build_isp.sh` модуль собирается с:

```text
CONFIG_PHY_ROCKCHIP_CSI2_DPHY=m
```

## 5. `phy-rockchip-csi2-dphy.ko`

### Расположение

```text
firefly_goen220/isp_modules_out/phy-rockchip-csi2-dphy.ko
firefly_goen220/custom_drv/phy/phy-rockchip-csi2-dphy.c
```

### Назначение

Это основной Rockchip-драйвер CSI-2 D-PHY. В отличие от аппаратной части, он представляет PHY как управляемое устройство ядра и связывает его с общей инфраструктурой Linux media/PHY.

Основные функции:

- регистрация PHY-драйвера;
- получение ресурсов из Device Tree;
- настройка количества MIPI-линий;
- включение и выключение PHY;
- настройка режимов приема;
- согласование работы с CSI-2 controller;
- управление несколькими D-PHY экземплярами RK3588.

Для двух камер в DTS задействованы разные цепочки:

```text
ev9500m → csi2_dphy0
ov5647  → csi2_dphy3
```

## 6. `video_rkcif.ko`

### Расположение

```text
firefly_goen220/isp_modules_out/video_rkcif.ko
firefly_goen220/custom_drv/rkcif/
```

Основные исходники:

```text
dev.c
capture.c
mipi-csi2.c
hw.c
subdev-itf.c
videobuf2-cma-sg.c
```

### Назначение

RKCIF — Rockchip Camera Interface. Этот модуль принимает поток после MIPI CSI-2 и формирует буферы видеокадров для V4L2.

Упрощенная схема:

```text
CSI-2 receiver → RKCIF → DMA buffers → V4L2 video node
```

### Основные функции

- регистрация CIF video devices;
- настройка аппаратного захвата;
- конфигурация MIPI CSI-2 input;
- управление DMA;
- работа с videobuf2;
- очереди кадров;
- обработка frame start/frame end;
- обработка ошибок приема;
- взаимодействие с V4L2 subdevice;
- масштабирование и обработка luminance, если включены соответствующие блоки;
- экспорт видеопотока в `/dev/video*`.

RKCIF не управляет экспозицией или фокусом камеры. Он получает уже сформированный MIPI-поток и переносит его в память.

### Сборка альтернативного исходника

В `custom_drv/rkcif/Makefile` модуль собирается как:

```make
obj-m += video_rkcif.o
video_rkcif-objs += dev.o \
    capture.o \
    mipi-csi2.o \
    cif-luma.o \
    hw.o \
    subdev-itf.o \
    procfs.o \
    cif-scale.o \
    common.o \
    cif-tools.o \
    cif-rockit.o
```

В штатном сценарии `build_isp.sh` используется соответствующий каталог ядра:

```text
drivers/media/platform/rockchip/cif
```

## 7. `video_rkisp.ko`

### Расположение

```text
firefly_goen220/isp_modules_out/video_rkisp.ko
firefly_goen220/rk3588_6.1/kernel-6.1/drivers/media/platform/rockchip/isp/
```

### Назначение

RKISP — аппаратный Image Signal Processor Rockchip. Он выполняет обработку принятого изображения перед передачей его приложению или кодеру.

В зависимости от формата и конфигурации pipeline ISP может выполнять:

- debayer для RAW/Bayer;
- коррекцию цвета;
- автоматическую экспозицию и баланс белого;
- шумоподавление;
- коррекцию дефектных пикселей;
- преобразование цветового пространства;
- масштабирование;
- cropping;
- обработку статистики;
- формирование выходных потоков для разных virtual channel;
- передачу потока в V4L2.

В данном проекте используется версия ISP V30:

```text
CONFIG_VIDEO_ROCKCHIP_ISP=m
CONFIG_VIDEO_ROCKCHIP_ISP_VERSION_V30=y
```

В `build_isp.sh` также задается:

```text
-DCONFIG_VIDEO_ROCKCHIP_ISP_VERSION_V30=1
```

### Роль в проекте

В Device Tree предусмотрены два виртуальных выхода ISP:

```text
ev9500m → ... → rkisp0_vir0
ov5647  → ... → rkisp0_vir1
```

Именно через CIF/ISP формируются конечные V4L2 video devices, которые затем используются GStreamer.

## 8. Пользовательское управление ТПВ MINI640/Gowin

### Важное различие

В отличие от видеодрайвера `ov5647.ko`, MINI640/Gowin не является отдельным kernel-модулем. Это часть пользовательского приложения:

```text
220_cross_5/src/app/mini640/
```

Файлы:

```text
mini640_controller.h
mini640_controller.cpp
mini640_qserial.h
mini640_qserial.cpp
mini640_worker.h
mini640_worker.cpp
```

### `MINI640_QSerial`

`mini640_qserial.cpp` открывает последовательный порт через `QSerialPort`, задает baud rate, формат 8N1 и передает байты между приложением и MINI640.

### `MINI640_Controller`

`mini640_controller.cpp` реализует протокол MINI640:

- команды чтения и записи регистров;
- упаковку команд;
- CRC16 MODBUS;
- разбор ответов;
- контроль тайм-аутов;
- получение состояния FPA;
- чтение температур;
- чтение напряжений;
- получение версии FPGA/ПО;
- управление тестовым шаблоном;
- управление периодом кадра;
- управление длительностью интеграции;
- изменение инверсии видео;
- изменение GPOL bias;
- включение и выключение охладителя Gowin.

В заголовке описана карта регистров MINI640. Например, регистры содержат состояния:

```text
CCE_PBIT
CCE_CBIT
CCE_Temp_status
CCE_Power_status
FPA_CONF
INT_PERIOD_TIME
INT_HIGH_LEVEL
```

### `MINI640_Worker`

`mini640_worker.cpp` работает в отдельном потоке и периодически:

1. запрашивает состояние Gowin;
2. читает регистры MINI640;
3. передает состояние в телеметрию;
4. задает период кадра;
5. задает экспозицию;
6. задает инверсию изображения;
7. задает GPOL;
8. повторяет команды при тайм-ауте.

Эти файлы включаются в `qgst-goen220` через `MINI640_SOURCES` в:

```text
220_cross_5/src/app/CMakeLists.txt
```

и связываются с:

```cmake
Qt6::SerialPort
```

Поэтому MINI640 — это пользовательский контроллер аппаратуры ТПВ, а не `video_rkcif.ko` и не `video_rkisp.ko`.

## 9. Как связаны ТВ, дополнительная камера и ТПВ

### ТВ-камера

Основной ТВ-канал связан с:

```text
ev9500m.ko
→ CSI2 D-PHY
→ video_rkcif.ko
→ video_rkisp.ko
→ GStreamer
```

Управление самой камерой выполняется через I2C и VISCA-часть пользовательского приложения.

### Дополнительная MIPI-камера

Дополнительный канал связан с:

```text
ov5647.ko
→ CSI2 D-PHY
→ video_rkcif.ko
→ video_rkisp.ko
→ GStreamer
```

В текущих исходниках он описан как RGB888 MIPI-камера.

### ТПВ

ТПВ имеет следующую совокупную архитектуру:

```text
Сенсор ov5647/os08a20 на I2C 0x38
→ CSI2 D-PHY3
→ rockchip-mipi-csi2
→ rkcif-mipi-lvds4
→ /dev/video11 (Y8 1280×512)
→ RKISP
→ /dev/video31 (обработанный канал 640×512)

qgst-goen220
→ MINI640_Worker
→ MINI640_Controller
→ MINI640_QSerial
→ /dev/ttyS8
→ MINI640/Gowin
```

В рабочем `config.ini` указано:

```text
IRCam.IR_Cam_Device=/dev/video11
IRCam.IR_Cam_ISP_Device=/dev/video31
IRCam.IR_Cam_Width=640
IRCam.IR_Cam_Height=512
IRCam.IR_UART_Device=/dev/ttyS8
IRCam.IR_ExpPeriod=92600
IRCam.IR_Exp=70000
IRCam.IR_GPOL=870.000
```

Название `video_mw`, `IR`, `TPV-С` в приложении описывает инфракрасный видеоканал и телеметрию. Видеодрайвером сенсора этого канала фактически является `ov5647.ko`/`os08a20`, а MINI640/Gowin отвечает за управляющий UART-контур, экспозицию и охлаждение.

## 10. Сборка и установка

### Камерные модули

```bash
./build_goen.sh cameras
```

Собираются:

```text
camera_drv/ev9500m.ko
camera_drv/ov5647.ko
```

### ISP-модули

```bash
./build_goen.sh isp
```

Собираются:

```text
isp_modules_out/phy-rockchip-csi2-dphy-hw.ko
isp_modules_out/phy-rockchip-csi2-dphy.ko
isp_modules_out/video_rkcif.ko
isp_modules_out/video_rkisp.ko
```

### Все модули

```bash
./build_goen.sh all
```

### Проверка артефактов

```bash
./build_goen.sh check
```

### Передача на плату

`update_kernel.sh` копирует ядро, DTB и `.ko` на целевую плату. Скрипт не выполняет автоматический `insmod`/`modprobe`; загрузка ISP обычно выполняется отдельным скриптом на плате:

```bash
sudo /home/khadas/load_isp.sh
```

После загрузки рекомендуется проверить:

```bash
v4l2-ctl --list-devices
media-ctl -p
lsmod
dmesg | grep -Ei 'ev9500m|ov5647|rkcif|rkisp|dphy|camera'
```

## 11. Потенциальные проблемы

1. **Нет отдельного kernel-модуля с названием MINI640/TPV.**  
   Видеосенсор ТПВ обслуживается `ov5647.ko`, внутреннее имя которого `os08a20`. Управление MINI640/Gowin выполняется из Qt-приложения через UART.

2. **Неполная проверка ID сенсоров.**  
   В драйверах `ev9500m` и `ov5647` проверка фактического идентификатора сенсора отключена или неполна. Поэтому название `ov5647` определяется прежде всего Device Tree/I2C binding.

3. **Имена драйвера вводят в заблуждение.**  
   Рабочий файл называется `ov5647.ko`, список модулей показывает `os08a20`, а I2C sysfs показывает `ov5647`. При диагностике нужно проверять все три имени.

4. **`ov5647` может не получить `xvclk`.**  
   В DTS свойства clock закомментированы, хотя драйвер ожидает clock с именем `xvclk`. На исследованной плате драйвер фактически прошел `probe()`, но это не исключает проблем на другой конфигурации.

5. **Питание описано не полностью.**  
   В DTS часть `*-supply` и clock-свойств камер закомментирована.

6. **Несоответствие формата MIPI.**  
   Для `ev9500m` параметр `yuv422` должен соответствовать реальной конфигурации Digital Output камеры.

7. **Разница между входным и рабочим разрешением.**  
   CIF принимает от ТПВ поток `1280×512`, а приложение использует `640×512`. Это соответствует crop/обработке на ISP и должно учитываться при диагностике.

8. **Нельзя считать наличие `.ko` доказательством работоспособности камеры.**  
   Нужны корректные DTB, питание, clocks, media graph, порядок загрузки и совместимые форматы.

9. **`custom_drv` содержит исходники, но не все они являются текущими артефактами сборки.**  
   Фактическая сборка ISP в `build_isp.sh` выполняется из исходного дерева `rk3588_6.1/kernel-6.1`.

## 12. Итоговая таблица

| Компонент | Тип | Управляет | Является драйвером ТПВ |
|---|---|---|---|
| `ev9500m.ko` | kernel module | Основная ТВ-камера по I2C/MIPI | Нет |
| `ov5647.ko` / `os08a20` | kernel module | Сенсор ТПВ по I2C/MIPI, Y8 1280×512 | Да, видеочасть |
| `phy-rockchip-csi2-dphy-hw.ko` | kernel module | Аппаратный MIPI D-PHY | Нет |
| `phy-rockchip-csi2-dphy.ko` | kernel module | Управление D-PHY | Нет |
| `video_rkcif.ko` | kernel module | Захват кадров CSI/CIF | Нет |
| `video_rkisp.ko` | kernel module | Обработка изображения ISP | Нет |
| `MINI640_Controller` | user-space C++ | Регистры, экспозиция, охлаждение MINI640/Gowin | Да, управление |
| `MINI640_QSerial` | user-space Qt | Последовательный обмен с MINI640 по `/dev/ttyS8` | Да, управление |
| `MINI640_Worker` | user-space Qt | Периодический опрос и команды ТПВ | Да, управление |
