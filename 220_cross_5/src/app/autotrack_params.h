#ifndef AUTOTRACK_PARAMS_H
#define AUTOTRACK_PARAMS_H

#include <cstdint>

// Параметры автомата сопровождения (ПИД, скорости, тайминги), передаваемые
// между монитором и демоном через TCP-команды по порту 52516.
// Пакет фиксированного размера, POD, выравнивание 1 байт — протокольный контракт.
#pragma pack(push, 1)
struct AutotrackParamsPacket {
    uint16_t magic;        // 0x4154 = "AT" (автомат сопровождения)
    uint16_t version;      // 1
    // ТВ: ПИД по осям X (курс) и Y (тангаж)
    float tvKpX, tvKiX, tvKdX, tvILimX, tvOutLimX;
    float tvKpY, tvKiY, tvKdY, tvILimY, tvOutLimY;
    // ТПВ: ПИД по осям X и Y
    float tpvKpX, tpvKiX, tpvKdX, tpvILimX, tpvOutLimX;
    float tpvKpY, tpvKiY, tpvKdY, tpvILimY, tpvOutLimY;
    // Тайминги / ограничения
    float slewLimit, stepMs, pollFastMs, trackerFps;
    float statusPollMs, responseTimeoutMs;
    // Опорные FOV
    float tvWideFov, tvTeleFov, tpvWideFov, tpvTeleFov;
    float trapAccelYaw, trapAccelPitch;   // °/с², ограничения ускорения для CONTROL_TRACKING
    uint32_t flags;        // биты см. AUTOTRACK_FLAG_*
};
#pragma pack(pop)

static_assert(sizeof(AutotrackParamsPacket) == 136, "tracker params packet size");

enum AutotrackParamFlags : uint32_t {
    AUTOTRACK_FLAG_USE_ADAPTER      = 1u << 0,
    AUTOTRACK_FLAG_USE_DT_PID       = 1u << 1,
    AUTOTRACK_FLAG_USE_VELOCITY_FF  = 1u << 2,
    AUTOTRACK_FLAG_USE_TWO_DOF      = 1u << 3,
    AUTOTRACK_FLAG_EVENT_DRIVEN     = 1u << 4,
    AUTOTRACK_FLAG_USE_TRAPEZOID    = 1u << 5,
    AUTOTRACK_FLAG_DIAGONAL_AUTOTUNE = 1u << 6,  // диагональные сценарии в AUTOTUNE_START
    // Бит 7 (1u << 7) намеренно оставляем свободным: период автонастройки НЕ
    // кодируется флагом и НЕ добавляется в этот пакет (иначе сломается
    // static_assert на 136 байт). Он задаётся ключом конфига
    // TrackerControl.Autotune_Period_MS либо отдельной TCP-командой
    // AUTOTUNE_SET_PERIOD (0x41) с 1-байтовой нагрузкой в PAYLOAD[0].
};

static constexpr uint16_t AUTOTRACK_PARAMS_MAGIC   = 0x4154;
static constexpr uint16_t AUTOTRACK_PARAMS_VERSION = 2;

#endif // AUTOTRACK_PARAMS_H
