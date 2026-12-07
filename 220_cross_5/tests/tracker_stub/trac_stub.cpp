#include "trac_stub.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>

// Реальный трекер держит внутри себя trac_tmml и ссылку на trac_struct.
class trac_tmml {
public:
    explicit trac_tmml(trac_struct& s) : ctl(&s) {}

    trac_struct* ctl = nullptr;
    long long last_work_number = -1;  // детектор "нового кадра" (frameId)
    int step = 0;                     // шаг синтетической модели
    bool is_captured = false;         // выполнена привязка к цели
    double cx0 = 0.5, cy0 = 0.5;      // точка захвата (нормированные координаты)
    double w0 = 0.04, h0 = 0.04;      // размер захваченной рамки
    goen220::tracker_stub::Config cfg;
};

class nnet {};

namespace goen220 {
namespace tracker_stub {
namespace {

struct Control {
    Trajectory traj;
    int loss_start = -1;
    int loss_duration = 0;
    Config cfg;
    // Слабая ссылка на активную модель: после reset() обёртки объект умирает.
    std::weak_ptr<trac_tmml> active;
};

Control& control()
{
    static Control c;
    return c;
}

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string trim(const std::string& s)
{
    const std::string ws = " \t\r\n";
    const auto b = s.find_first_not_of(ws);
    if (b == std::string::npos)
        return {};
    const auto e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

double toDouble(const std::string& s, double def)
{
    try {
        return std::stod(s);
    } catch (...) {
        return def;
    }
}

Config parseConfig(const char* path)
{
    Config cfg;
    if (path == nullptr || *path == '\0')
        return cfg;

    std::ifstream in(path);
    if (!in.is_open())
        return cfg;

    cfg.ini_found = true;
    cfg.ini_path = path;

    // key -> value для приоритетных секций. Приоритет:
    // [tracking_stub] > [webcamera] > [video] > [folder] > любая секция.
    std::map<std::string, std::string> values;
    std::string section;
    std::string line;
    while (std::getline(in, line)) {
        // В tracking.ini комментарий начинается с ';'.
        const auto comment = line.find(';');
        if (comment != std::string::npos)
            line.erase(comment);
        line = trim(line);
        if (line.empty())
            continue;
        if (line.front() == '[' && line.back() == ']') {
            section = lower(trim(line.substr(1, line.size() - 2)));
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = lower(trim(line.substr(0, eq)));
        const std::string val = trim(line.substr(eq + 1));
        if (val.empty())
            continue;
        // Не перезаписываем уже найденное значение из более приоритетной секции.
        values.emplace(section + "::" + key, val);
        values.emplace("any::" + key, val);
    }

    const auto get = [&values](const char* key, double def) -> double {
        for (const char* sec : {"tracking_stub", "webcamera", "video", "folder", "rtsp_server"}) {
            const auto it = values.find(std::string(sec) + "::" + key);
            if (it != values.end())
                return toDouble(it->second, def);
        }
        const auto it = values.find(std::string("any::") + key);
        return it == values.end() ? def : toDouble(it->second, def);
    };

    cfg.frame_w = static_cast<int>(get("frame_w", cfg.frame_w));
    cfg.frame_h = static_cast<int>(get("frame_h", cfg.frame_h));
    cfg.fps = get("fps", cfg.fps);
    if (cfg.frame_w <= 0)
        cfg.frame_w = 1920;
    if (cfg.frame_h <= 0)
        cfg.frame_h = 1080;
    if (cfg.fps <= 0.0)
        cfg.fps = 25.0;
    return cfg;
}

} // namespace

void setTrajectory(const Trajectory& traj) { control().traj = traj; }
Trajectory trajectory() { return control().traj; }

void setLoss(int start_step, int duration_steps)
{
    control().loss_start = start_step;
    control().loss_duration = duration_steps;
}

void clearLoss()
{
    control().loss_start = -1;
    control().loss_duration = 0;
}

void resetModel()
{
    control().loss_start = -1;
    control().loss_duration = 0;
    // Состояние конкретного экземпляра сбрасывается в create_track().
    control().active.reset();
}

int currentStep()
{
    if (auto p = control().active.lock())
        return p->step;
    return 0;
}

bool captured()
{
    if (auto p = control().active.lock())
        return p->is_captured;
    return false;
}

Config lastConfig()
{
    return control().cfg;
}

} // namespace tracker_stub
} // namespace goen220

// ---------------------------------------------------------------------------
// API реальной библиотеки

std::shared_ptr<trac_tmml> create_track(const char* config_path, bool& ok,
                                        trac_struct& trac_st)
{
    auto model = std::make_shared<trac_tmml>(trac_st);
    model->cfg = goen220::tracker_stub::parseConfig(config_path);
    model->last_work_number = -1;
    model->step = 0;
    model->is_captured = false;

    auto& ctl = goen220::tracker_stub::control();
    ctl.cfg = model->cfg;
    ctl.active = model;

    trac_st.ok_match = 0;
    ok = (config_path != nullptr && *config_path != '\0');
    return model;
}

int get_trac(std::shared_ptr<trac_tmml>& trac)
{
    if (!trac)
        return -1;

    trac_tmml* model = trac.get();
    if (model == nullptr || model->ctl == nullptr)
        return -1;

    trac_struct& s = *model->ctl;
    auto& ctl = goen220::tracker_stub::control();

    // ESC / stopTracking(): снимаем захват.
    if (s.key == 27) {
        s.zahvat = 0;
        s.ok_match = 0;
        s.new_frame = 0;
        return 0;
    }

    if (!s.zahvat) {
        s.ok_match = 0;
        return 0;
    }

    // "Новый кадр" -- изменился work_number (frameId) либо выставлен new_frame.
    // Повтор тот же кадра не двигает модель и не выдаёт ok_match.
    const bool new_frame =
        (static_cast<long long>(s.work_number) != model->last_work_number) ||
        (s.new_frame != 0);
    if (!new_frame) {
        s.ok_match = 0;
        return 0;
    }
    model->last_work_number = s.work_number;
    s.new_frame = 0;

    if (s.rect_ok == 2) {
        // Инициализация/перезахват: обёртка уже записала сюда ЦЕНТР рамки
        // (obj_xy_x/y) и полуразмеры (obj_wh_2_w/h).
        model->cx0 = s.obj_xy_x;
        model->cy0 = s.obj_xy_y;
        model->w0 = s.obj_wh_2_w * 2.0;
        model->h0 = s.obj_wh_2_h * 2.0;
        model->step = 0;
        model->is_captured = true;
        s.rect_ok = 0; // команда захвата "съедена" моделью
    } else if (!model->is_captured) {
        // Нет инициализации -- нечего сопровождать.
        s.ok_match = 0;
        return 0;
    } else {
        ++model->step;
    }

    const auto& traj = ctl.traj;
    const double fps = std::max(1.0, model->cfg.fps);
    const double t = static_cast<double>(model->step) / fps;

    const double base_cx = traj.use_init_center ? model->cx0 : traj.x0;
    const double base_cy = traj.use_init_center ? model->cy0 : traj.y0;
    const double box_w = traj.use_init_size ? model->w0 : traj.w;
    const double box_h = traj.use_init_size ? model->h0 : traj.h;

    const double cx = base_cx + traj.vx * t +
                      traj.ax * std::sin(2.0 * M_PI * traj.fx * t + traj.phase_x);
    const double cy = base_cy + traj.vy * t +
                      traj.ay * std::sin(2.0 * M_PI * traj.fy * t + traj.phase_y);

    // Держим рамку внутри кадра, чтобы логика ROI обёртки не вырождалась.
    const double half_w = std::min(0.49, std::max(1e-6, box_w * 0.5));
    const double half_h = std::min(0.49, std::max(1e-6, box_h * 0.5));

    s.obj_xy_x = static_cast<float>(std::clamp(cx, half_w, 1.0 - half_w));
    s.obj_xy_y = static_cast<float>(std::clamp(cy, half_h, 1.0 - half_h));
    s.obj_wh_2_w = static_cast<float>(half_w);
    s.obj_wh_2_h = static_cast<float>(half_h);

    const bool lost = (ctl.loss_start >= 0 && model->step >= ctl.loss_start &&
                       (ctl.loss_duration <= 0 ||
                        model->step < ctl.loss_start + ctl.loss_duration));
    s.ok_match = lost ? 0 : 1;
    s.validate = lost ? 0 : 100;
    s.zahvat = 1;
    s.work_in_round = 0;

    return 0;
}

// Заглушки для нейросетевого API из trac_api.hpp (в тесте не используются).
std::shared_ptr<nnet> create_nnet(const char*, bool& ok, trac_struct&)
{
    ok = false;
    return nullptr;
}

int get_trac(std::shared_ptr<nnet>&)
{
    return -1;
}
