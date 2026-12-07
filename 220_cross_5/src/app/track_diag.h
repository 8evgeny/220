#ifndef TRACK_DIAG_H
#define TRACK_DIAG_H

#include <cstdint>

// Диагностика контура сопровождения, передаётся в резервном хвосте RESERV3
// телеметрии (смещение 420 в telematic_status).
// Должен оставаться POD-структурой фиксированного размера — протокольный контракт.
struct TrackDiag
{
    uint16_t magic;      // 0x4744 = "DG"
    uint16_t version;    // 2
    float cmdYaw;        // °/с — реально выданная команда (с компенсацией)
    float cmdPitch;
    float errYaw;        // ° — ошибка рамки (из GyroPlatformHandler)
    float errPitch;
    uint32_t seq;

    // Внутреннее состояние адаптера
    float aErrYaw;       // отфильтрованная ошибка адаптера
    float aErrPitch;
    float aRawYaw;       // сырая dist*FOV
    float aRawPitch;
    float pidYaw;        // выход ПИД до slew-лимитера
    float pidPitch;
    float slewYaw;       // после slew-лимитера
    float slewPitch;
    float velYaw;        // оценка скорости α–β
    float velPitch;
    uint32_t steps;      // всего вызовов sendControl
    uint32_t fresh;      // шагов со свежей рамкой
    uint32_t extrapolate;// шагов экстраполяции между рамками
};

static_assert(sizeof(TrackDiag) <= 92, "TrackDiag does not fit RESERV3");

// Сигнал trackerDiag идёт QueuedConnection из m_gspThread в Network.
Q_DECLARE_METATYPE(TrackDiag)

#endif // TRACK_DIAG_H
