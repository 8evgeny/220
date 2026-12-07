#pragma once

// Синтетическая модель трекера Шатского (заглушка lib_trac_tmml_8_CL.so).
//
// Реализует тот же C++ API, что и реальная библиотека (tracshats/trac_api.hpp):
//   create_track() / get_trac(),
// но вместо изображения использует параметрическую модель движения цели.
//
// Модель хранит указатель на тот же trac_struct, который передал вызывающий
// (реальный трекер делает так же), поэтому все поля obj_xy_*/obj_wh_2_*/ok_match
// обновляются "на месте" в структуре обёртки.
//
// Управление сценарием теста -- через функции namespace goen220::tracker_stub.

#include "tracshats/trac_api.hpp"

#include <string>

namespace goen220 {
namespace tracker_stub {

/// Параметры, прочитанные из tracking.ini (значения по умолчанию, если файл
/// отсутствует или секций нет).
struct Config {
    int frame_w = 1920;
    int frame_h = 1080;
    double fps = 25.0;
    bool ini_found = false;
    std::string ini_path;
};

/// Траектория синтетической цели.
///
/// Положение центра на шаге n ( шаг == номер обработанного get_trac()
/// после захвата, t = n / fps ):
///
///   cx(n) = cx0 + vx*t + ax*sin(2*pi*fx*t + phase_x)
///   cy(n) = cy0 + vy*t + ay*sin(2*pi*fy*t + phase_y)
///
/// cx0/cy0 -- либо те значения, которые записала обёртка в obj_xy_x/y
/// (use_init_center = true, режим по умолчанию), либо абсолютные x0/y0.
/// Размер рамки -- либо записанный обёрткой obj_wh_2_* (use_init_size = true),
/// либо абсолютные w/h (полный размер, не полуразмер!).
///
/// Режим по умолчанию (все скорости и амплитуды == 0) -- неподвижная цель
/// в том месте и с тем размером, которые задала обёртка через setTargetObject.
struct Trajectory {
    bool use_init_center = true;   ///< брать cx0/cy0 из trac_struct
    bool use_init_size = true;     ///< брать w/h из trac_struct
    double x0 = 0.5;               ///< абсолютный cx (если use_init_center == false)
    double y0 = 0.5;               ///< абсолютный cy (если use_init_center == false)
    double w = 0.04;               ///< абсолютная ширина (если use_init_size == false)
    double h = 0.04;               ///< абсолютная высота (если use_init_size == false)
    double vx = 0.0;               ///< скорость по X, нормированных единиц/с
    double vy = 0.0;               ///< скорость по Y, нормированных единиц/с
    double ax = 0.0;               ///< амплитуда синусоиды по X
    double ay = 0.0;               ///< амплитуда синусоиды по Y
    double fx = 0.0;               ///< частота синусоиды по X, Гц
    double fy = 0.0;               ///< частота синусоиды по Y, Гц
    double phase_x = 0.0;          ///< фаза по X, рад
    double phase_y = 0.0;          ///< фаза по Y, рад
};

/// Задать траекторию для последующих сеансов захвата.
/// Вызов не сбрасывает уже захваченную модель; для чистого сценария вызовите
/// resetModel() ДО создания/перезахвата трекера.
void setTrajectory(const Trajectory& traj);
Trajectory trajectory();

/// Задать окно потери захвата: ok_match == 0 на шагах
/// [start_step, start_step + duration_steps). duration_steps <= 0 -- навсегда.
void setLoss(int start_step, int duration_steps = 0);
void clearLoss();

/// Полностью сбросить состояние модели (шаг, точку захвата, флаг захвата).
/// Следующий кадр с rect_ok == 2 снова выполнит захват.
void resetModel();

int currentStep();        ///< номер текущего шага модели после последнего get_trac
bool captured();          ///< выполнена ли привязка к trac_struct
Config lastConfig();      ///< конфигурация последнего create_track()

} // namespace tracker_stub
} // namespace goen220
