// Интеграционный тест: реальный trsh_wrapper.cpp + синтетическая заглушка трекера.
// Qt не используется -- тест собирается host g++ с OpenCV4.

#include "trsh_wrapper.h"
#include "tracshats/trac_struct.hpp"
#include "trac_stub.hpp"
#include "vdb_vrt_tracker_adapter_impl.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace stub = goen220::tracker_stub;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        ++g_checks;                                                                      \
        if (!(cond)) {                                                                    \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond << '\n';    \
            ++g_failures;                                                                 \
        }                                                                                \
    } while (0)

static bool near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

#define CHECK_NEAR(a, b, tol)                                                             \
    do {                                                                                  \
        ++g_checks;                                                                       \
        if (!near((a), (b), (tol))) {                                                     \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #a " ~= " #b      \
                      << " (" << (a) << " vs " << (b) << ", tol " << (tol) << ")\n";       \
            ++g_failures;                                                                 \
        }                                                                                 \
    } while (0)

namespace {

const int kFrameW = 640;
const int kFrameH = 480;
const double kFps = 25.0;

std::string writeIni()
{
    const auto path = std::filesystem::temp_directory_path() / "goen220_tracker_stub.ini";
    std::ofstream out(path);
    out << "; тестовый конфиг для синтетической модели\n"
        << "[webcamera]\n"
        << "frame_w = " << kFrameW << " ; ширина\n"
        << "frame_h = " << kFrameH << "\n"
        << "fps = " << kFps << "\n"
        << "[video]\n"
        << "frame_w = 9999 ; не должен победить [webcamera]\n"
        << "[tracking]\n"
        << "max_fps = 1000\n";
    out.close();
    return path.string();
}

cv::Mat makeFrame()
{
    return cv::Mat::zeros(kFrameH, kFrameW, CV_8UC3);
}

void prepare(const stub::Trajectory& traj)
{
    stub::clearLoss();
    stub::setTrajectory(traj);
    stub::resetModel();
}

bool isEmpty(const TrShWrapper::Rect& r)
{
    return r.cx == 0 && r.cy == 0 && r.w == 0 && r.h == 0;
}

// setTargetObject() вызывает stopTracking() и planned реинициализацию на
// m_f_cnt + 1, поэтому один кадр после команды уходит на остановку трекера,
// и только следующий кадр выполняет захват (step == 0).
void armTarget(TrShWrapper& t, cv::Mat& frame, const TrShWrapper::Rect& rect)
{
    t.setTargetObject(rect);
    CHECK(t.trackFrame(frame) == false); // кадр останова (key == 27)
}

// Эмуляция потребителя из TrackerThread.cpp: результат публикуется только
// при lockedOn(), иначе обнуляется. Сам TrShWrapper теперь тоже обнуляет
// m_obj/m_roi/m_objF на каждом кадре без совпадения, поэтому consumer и
// обёртка должны показывать одно и то же состояние.
struct ConsumerState {
    TrShWrapper::Rect obj{};
    TrShWrapper::Rect roi{};

    void update(const TrShWrapper& t)
    {
        if (t.lockedOn()) {
            obj = t.objectRect();
            roi = t.roiRect();
        } else {
            obj = {};
            roi = {};
        }
    }
};

// ---------------------------------------------------------------------------

void testCenterSemanticsAndConfig(const std::string& ini)
{
    std::cout << "[1] центр рамки, размеры, ROI и разбор ini\n";
    prepare(stub::Trajectory{}); // неподвижная цель в точке захвата

    TrShWrapper t;
    t.setIniFileNamePath(ini);
    t.setRoiExt(2.0f);
    cv::Mat frame = makeFrame();

    // до setTargetObject трекер создаётся, но захвата нет
    CHECK(t.trackFrame(frame) == false);
    CHECK(t.isValid());
    CHECK(!t.active());
    CHECK(!t.lockedOn());
    CHECK(t.frameCounter() == 1);
    CHECK(isEmpty(t.objectRect()));
    CHECK(isEmpty(t.roiRect()));

    const auto cfg = stub::lastConfig();
    CHECK(cfg.ini_found);
    CHECK(cfg.frame_w == kFrameW);
    CHECK(cfg.frame_h == kFrameH);
    CHECK_NEAR(cfg.fps, kFps, 1e-9);

    // cx/cy -- ЦЕНТР рамки по протоколу ГОЭН-220
    armTarget(t, frame, {320, 240, 40, 30});
    CHECK(t.trackFrame(frame) == true);
    CHECK(t.lockedOn());
    CHECK(t.active());
    CHECK(stub::currentStep() == 0);
    CHECK(stub::captured());

    const auto obj = t.objectRect();
    CHECK(obj.cx == 320);
    CHECK(obj.cy == 240);
    CHECK(obj.w == 40);
    CHECK(obj.h == 30);
    CHECK(obj.left() == 300); // левый край != центр
    CHECK(obj.top() == 225);

    const auto objf = t.objectRectF();
    CHECK_NEAR(objf.cx, 0.5, 1e-6);
    CHECK_NEAR(objf.cy, 0.5, 1e-6);
    CHECK_NEAR(objf.w, 40.0 / kFrameW, 1e-6);
    CHECK_NEAR(objf.h, 30.0 / kFrameH, 1e-6);

    // ROI: (0.5 - 0.03125*2)*640 = 280, (0.5 - 0.03125*2)*480 = 210
    const auto roi = t.roiRect();
    CHECK(roi.cx == 320);
    CHECK(roi.cy == 240);
    CHECK(roi.w == 80);
    CHECK(roi.h == 60);

    const auto* s = static_cast<const trac_struct*>(t.tctl());
    CHECK(s->ok_match == 1);
    CHECK(s->zahvat == 1);
    CHECK_NEAR(s->obj_xy_x, 0.5f, 1e-6);
    CHECK_NEAR(s->obj_xy_y, 0.5f, 1e-6);
    CHECK_NEAR(s->obj_wh_2_w, 20.0f / kFrameW, 1e-6);
    CHECK_NEAR(s->obj_wh_2_h, 15.0f / kFrameH, 1e-6);
}

void testMotionAndNewFrames(const std::string& ini)
{
    std::cout << "[2] движение по траектории и обработка только новых кадров\n";
    stub::Trajectory traj;
    traj.vx = 0.08;   // 0.08 ширины кадра / с -> 51.2 пикс/с
    traj.ax = 0.005;  // синусоида 2 Гц (производная меньше vx -> x растёт монотонно)
    traj.fx = 2.0;
    prepare(traj);

    TrShWrapper t;
    t.setIniFileNamePath(ini);
    t.setRoiExt(2.0f);
    cv::Mat frame = makeFrame();

    t.trackFrame(frame); // создание трекера
    armTarget(t, frame, {320, 240, 40, 30});
    CHECK(t.trackFrame(frame)); // шаг 0

    double prev_cx = t.objectRectF().cx;
    for (int n = 1; n <= 25; ++n) {
        CHECK(t.trackFrame(frame));
        CHECK(stub::currentStep() == n);
        const double cur = t.objectRectF().cx;
        // Каждый новый кадр обновляет результат (в нормированном виде;
        // в пикселях соседние значения могут округляться в одно и то же).
        CHECK(std::fabs(cur - prev_cx) > 1e-6);
        prev_cx = cur;
    }

    // t = 25/25 = 1 с, синусоида 2 Гц возвращается в фазу 0
    const double expected_x = (0.5 + 0.08) * kFrameW;
    const auto obj = t.objectRect();
    CHECK_NEAR(obj.cx, expected_x, 1.5);
    CHECK(obj.cy == 240);
    CHECK(obj.w == 40);
    CHECK(obj.h == 30);
    const auto* s = static_cast<const trac_struct*>(t.tctl());
    CHECK_NEAR(s->obj_xy_x, 0.58, 1e-5);
}

void testStaleFrameDirect(const std::string& ini)
{
    std::cout << "[3] повтор кадра не двигает синтетическую модель\n";
    stub::Trajectory traj;
    traj.vx = 0.1;
    prepare(traj);

    trac_struct s;
    s.fr_w0 = kFrameW;
    s.fr_h0 = kFrameH;
    s.zahvat = 1;
    s.rect_ok = 2;
    s.new_frame = 1;
    s.work_number = 100;
    s.obj_xy_x = 0.25f;
    s.obj_xy_y = 0.25f;
    s.obj_wh_2_w = 0.025f;
    s.obj_wh_2_h = 0.025f;

    bool ok = false;
    auto tracker = create_track(ini.c_str(), ok, s);
    CHECK(ok);
    CHECK(tracker != nullptr);

    CHECK(get_trac(tracker) == 0);
    CHECK(stub::currentStep() == 0);
    CHECK(s.ok_match == 1);
    const double x0 = s.obj_xy_x;
    CHECK_NEAR(x0, 0.25, 1e-6);

    // Тот же work_number и сброшенный new_frame -- кадр не новый.
    CHECK(get_trac(tracker) == 0);
    CHECK(stub::currentStep() == 0);
    CHECK(s.ok_match == 0);
    CHECK_NEAR(s.obj_xy_x, x0, 1e-9);

    // Новый work_number -- модель сдвинулась на 1 шаг (0.1/25 = 0.004).
    s.work_number = 101;
    CHECK(get_trac(tracker) == 0);
    CHECK(stub::currentStep() == 1);
    CHECK(s.ok_match == 1);
    CHECK_NEAR(s.obj_xy_x, x0 + 0.004, 1e-5);
}

void testLossAndConsumerClearing(const std::string& ini)
{
    std::cout << "[4] потеря захвата и очистка результата потребителем\n";
    prepare(stub::Trajectory{});
    stub::setLoss(3, 2); // ok_match == 0 на шагах 3 и 4

    TrShWrapper t;
    t.setIniFileNamePath(ini);
    cv::Mat frame = makeFrame();
    ConsumerState consumer;

    t.trackFrame(frame);
    armTarget(t, frame, {320, 240, 40, 30});

    for (int n = 0; n <= 7; ++n) {
        const bool tracked = t.trackFrame(frame);
        const int step = stub::currentStep();
        CHECK(step == n);
        const bool expect_lock = !(step >= 3 && step < 5);
        CHECK(tracked == expect_lock);
        CHECK(t.lockedOn() == expect_lock);

        const auto* s = static_cast<const trac_struct*>(t.tctl());
        CHECK((s->ok_match != 0) == expect_lock);
        CHECK(t.active()); // zahvat остаётся -- трекер жив, просто нет совпадения

        consumer.update(t);
        if (expect_lock) {
            CHECK(consumer.obj.cx == 320);
            CHECK(!isEmpty(consumer.roi));
        } else {
            // TrackerThread при ok_match==0 обнуляет m_obj/m_roi...
            CHECK(isEmpty(consumer.obj));
            CHECK(isEmpty(consumer.roi));
            // ...и сама обёртка тоже: старая рамка не остаётся,
            // любой потребитель получает валидное (пустое) состояние.
            CHECK(isEmpty(t.objectRect()));
            CHECK(isEmpty(t.roiRect()));
            CHECK(t.objectRectF().cx == 0.0f);
            CHECK(t.objectRectF().cy == 0.0f);
            CHECK(t.objectRectF().w == 0.0f);
            CHECK(t.objectRectF().h == 0.0f);
        }
    }

    // После окна потери захват восстанавливается без переинициализации.
    CHECK(t.lockedOn());
    CHECK(stub::currentStep() == 7);
}

void testResetAndRetarget(const std::string& ini)
{
    std::cout << "[5] reset(), setTargetObject(), stopTracking()\n";
    stub::Trajectory traj;
    traj.vx = 0.1;
    prepare(traj);

    TrShWrapper t;
    t.setIniFileNamePath(ini);
    t.setRoiExt(2.0f);
    cv::Mat frame = makeFrame();

    t.trackFrame(frame);
    armTarget(t, frame, {320, 240, 40, 30});
    CHECK(t.trackFrame(frame));
    CHECK(t.lockedOn());
    CHECK(stub::currentStep() == 0);

    // reset() уничтожает трекер и полностью чистит состояние обёртки.
    t.reset();
    CHECK(!t.isValid());
    CHECK(!t.active());
    CHECK(!t.lockedOn());
    CHECK(t.frameCounter() == 0);
    CHECK(isEmpty(t.objectRect()));
    CHECK(isEmpty(t.roiRect()));
    CHECK(t.objectRectF().cx == 0.0f);
    CHECK(t.objectRectF().w == 0.0f);
    CHECK(stub::captured() == false);
    const auto* afterReset = static_cast<const trac_struct*>(t.tctl());
    CHECK(afterReset->zahvat == 0); // иначе active() "оживет" без цели
    CHECK(afterReset->key == 0);
    CHECK(afterReset->rect_ok == 0);
    CHECK(afterReset->ok_match == 0);

    // Новый трекер создаётся, но без заданной цели захвата нет.
    CHECK(t.trackFrame(frame) == false);
    CHECK(t.isValid());
    CHECK(!t.active());
    CHECK(!t.lockedOn());
    CHECK(static_cast<const trac_struct*>(t.tctl())->zahvat == 0);

    // Некорректная рамка (cx < w/2) отклоняется и тоже не даёт результата.
    t.setTargetObject({5, 100, 40, 30});
    CHECK(t.trackFrame(frame) == false);
    CHECK(!t.active());
    CHECK(!t.lockedOn());
    CHECK(isEmpty(t.objectRect()));

    // Перезахват в новую точку: модель должна стартовать именно от неё.
    armTarget(t, frame, {100, 100, 20, 20});
    CHECK(t.trackFrame(frame));
    CHECK(stub::currentStep() == 0);
    CHECK(t.lockedOn());
    const auto obj = t.objectRect();
    CHECK(obj.cx == 100);
    CHECK(obj.cy == 100);
    CHECK(obj.w == 20);
    CHECK(obj.h == 20);
    const auto roi = t.roiRect();
    CHECK(roi.cx == 100);
    CHECK(roi.cy == 100);
    CHECK(roi.w == 40);
    CHECK(roi.h == 40);

    // Движение от новой точки захвата.
    CHECK(t.trackFrame(frame));
    CHECK(stub::currentStep() == 1);
    CHECK(t.objectRect().cx > 100);

    // stopTracking() снимает захват (key=27), результат не публикуется.
    t.stopTracking();
    CHECK(t.trackFrame(frame) == false);
    CHECK(!t.active());
    CHECK(!t.lockedOn());
    ConsumerState consumer;
    consumer.update(t);
    CHECK(isEmpty(consumer.obj));
    CHECK(isEmpty(consumer.roi));

    // И снова захват после setTargetObject.
    armTarget(t, frame, {400, 300, 30, 30});
    CHECK(t.trackFrame(frame));
    CHECK(stub::currentStep() == 0);
    const auto obj2 = t.objectRect();
    CHECK(obj2.cx == 400);
    CHECK(obj2.cy == 300);
    CHECK(obj2.w == 30);
    CHECK(obj2.h == 30);
}

void testSetTargetBeforeFirstFrame(const std::string& ini)
{
    std::cout << "[6] setTargetObject до первого кадра (размер кадра неизвестен)\n";
    prepare(stub::Trajectory{});

    TrShWrapper t;
    t.setIniFileNamePath(ini);
    t.setRoiExt(2.0f);
    cv::Mat frame = makeFrame();

    // Размер кадра ещё не известен, но цель не должна теряться: она
    // применяется на первом же кадре, сразу после создания трекера.
    t.setTargetObject({320, 240, 40, 30});
    CHECK(!t.isValid());
    CHECK(t.frameCounter() == 0);
    CHECK(t.trackFrame(frame) == true);
    CHECK(t.isValid());
    CHECK(t.active());
    CHECK(t.lockedOn());
    CHECK(t.frameCounter() == 1);
    CHECK(stub::captured());
    CHECK(stub::currentStep() == 0);

    // Центр и геометрия сохраняются (cx/cy -- центр, не левый верхний угол).
    const auto obj = t.objectRect();
    CHECK(obj.cx == 320);
    CHECK(obj.cy == 240);
    CHECK(obj.w == 40);
    CHECK(obj.h == 30);
    CHECK(obj.left() == 300);
    CHECK(obj.top() == 225);
    CHECK_NEAR(t.objectRectF().cx, 0.5, 1e-6);
    CHECK_NEAR(t.objectRectF().cy, 0.5, 1e-6);

    const auto roi = t.roiRect(); // roiExt == 2: 40*2 = 80, 30*2 = 60
    CHECK(roi.cx == 320);
    CHECK(roi.cy == 240);
    CHECK(roi.w == 80);
    CHECK(roi.h == 60);

    const auto* s = static_cast<const trac_struct*>(t.tctl());
    CHECK(s->fr_w0 == kFrameW);
    CHECK(s->fr_h0 == kFrameH);
    CHECK(s->zahvat == 1);
    CHECK(s->key == 0); // команда останова перезаписана инициализацией
    CHECK(s->ok_match == 1);

    // Некорректная рамка (cx < w/2) отклоняется и до первого кадра:
    // ложного захвата не возникает.
    t.reset();
    CHECK(!t.active());
    t.setTargetObject({5, 100, 40, 30});
    CHECK(t.trackFrame(frame) == false);
    CHECK(t.isValid());
    CHECK(!t.active());
    CHECK(!t.lockedOn());
    CHECK(isEmpty(t.objectRect()));
    CHECK(isEmpty(t.roiRect()));
    CHECK(static_cast<const trac_struct*>(t.tctl())->zahvat == 0);
    CHECK(stub::captured() == false);
}

// ── сценарий с включёнными флагами контура (A1) ──────────────────────────────
struct AdapterSpeedSink : ITrackerSpeedSink
{
    void onTrackerSpeed(float pitch, float yaw) override
    {
        ++calls;
        lastPitch = pitch;
        lastYaw = yaw;
        history.emplace_back(pitch, yaw);
    }
    int calls{0};
    float lastPitch{0.0f};
    float lastYaw{0.0f};
    std::vector<std::pair<float, float>> history;
};

TrackerAdapter::ChannelsPidMultiplexors makeAdapterMux()
{
    TrackerAdapter::ChannelsPidMultiplexors mux{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch)
    {
        auto &cam = mux.oneChannelK[ch];
        cam.multiAxisK[int(FOVType::tele)].fovVal = 10.0f;
        cam.multiAxisK[int(FOVType::wide)].fovVal = 60.0f;
        for (int f = 0; f < int(FOVType::fovCounter); ++f)
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            {
                auto &m = cam.multiAxisK[f].oneAxisPIDFov[ax];
                m.kKp = m.kKi = m.kKd = m.kKiLim = 1.0f;
            }
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
        {
            auto &b = cam.basePidK[ax];
            b.Kp = 2.5f;
            b.Ki = 0.18f;
            b.Kd = 0.32f;
            b.iLim = 20.0f;
            b.outLim = 20.0f;
        }
    }
    return mux;
}

// Реальный трекер (заглушка) → реальный адаптер. Один адаптер работает со
// старыми формулами, второй — со всеми experimental-флагами. Цель движется
// по синусоиде (cx в trac_struct обновляется заглушкой каждый кадр). Команды
// скорости интегрируются в углы платформы и сравниваются с ИСТИННЫМ углом
// цели: требуется, чтобы enhanced ошибался минимум на 15% меньше legacy.
void testTrackerControlFlags(const std::string& ini)
{
    std::cout << "[7] движущаяся цель: legacy vs enhanced, avg|error| к истинному углу\n";
    stub::Trajectory traj;
    traj.ax = 0.05;      // ±5% ширины кадра → ±1° при FOV=20°
    traj.fx = 0.5;       // 0.5 Гц, полный период за 2 с (50 кадров при 25 fps)
    traj.phase_x = 0.37; // фаза сбита: соседние кадры не дают одинаковый cx
    prepare(traj);

    TrShWrapper t;
    t.setIniFileNamePath(ini);
    t.setRoiExt(2.0f);
    cv::Mat frame = makeFrame();
    t.trackFrame(frame);
    armTarget(t, frame, {320, 240, 40, 30});
    CHECK(t.trackFrame(frame));

    const auto mux = makeAdapterMux();
    TrackerAdapter legacy(mux), enhanced(mux);
    AdapterSpeedSink sinkLegacy, sinkEnhanced;
    legacy.setSpeedSink(&sinkLegacy);
    enhanced.setSpeedSink(&sinkEnhanced);
    CHECK(!enhanced.useDtPid());
    CHECK(!enhanced.useVelocityFF());
    CHECK(!enhanced.useTwoDof());

    enhanced.setUseDtPid(true);
    enhanced.setUseVelocityFF(true);
    enhanced.setUseTwoDof(true);
    enhanced.setDt(0.04f);
    enhanced.setKff(1.0f);
    enhanced.setTLead(0.08f);
    CHECK(enhanced.useDtPid());
    CHECK(enhanced.useVelocityFF());
    CHECK(enhanced.useTwoDof());
    legacy.startTracking();
    enhanced.startTracking();

    const int kSteps = 50;         // 25–50 шагов по заданию; здесь полный период
    const double kCmdDtS = 0.04;   // интервал вызова контура (25 кадр/с)
    double platformLegacyDeg = 0.0;
    double platformEnhancedDeg = 0.0;
    double sumErrLegacy = 0.0;
    double sumErrEnhanced = 0.0;

    for (int n = 0; n < kSteps; ++n)
    {
        CHECK(t.trackFrame(frame));
        const auto o = t.objectRectF();
        TrackerAdapter::PldTrackerStatus st{};
        st.fov = 20.0f;
        st.fovY = 20.0f;
        // objectRectF — центр+размер; адаптер ждёт левый верхний угол.
        st.distX = static_cast<float>(o.cx - o.w / 2.0);
        st.distY = static_cast<float>(o.cy - o.h / 2.0);
        st.sizeX = static_cast<float>(o.w);
        st.sizeY = static_cast<float>(o.h);

        legacy.setTrackerStatusUpdate(st);
        enhanced.setTrackerStatusUpdate(st);
        legacy.step();
        enhanced.stepWithPrediction(40.0f);

        CHECK(std::isfinite(sinkLegacy.lastYaw));
        CHECK(std::isfinite(sinkLegacy.lastPitch));
        CHECK(std::isfinite(sinkEnhanced.lastYaw));
        CHECK(std::isfinite(sinkEnhanced.lastPitch));
        CHECK(std::isfinite(enhanced.estimatedVelocityX()));

        // Истинный угол цели — из центра рамки в trac_struct, а не из
        // измерения/экстраполяции адаптера.
        const double targetDeg = (static_cast<double>(o.cx) - 0.5) * st.fov;
        // send_speed_to_gsp(-speed_beta, -speed_alpha): yaw — инвертированная
        // команда по альфе. Интегрируем -yaw × dt в угол платформы.
        platformLegacyDeg   -= static_cast<double>(sinkLegacy.lastYaw)   * kCmdDtS;
        platformEnhancedDeg -= static_cast<double>(sinkEnhanced.lastYaw) * kCmdDtS;
        sumErrLegacy   += std::fabs(targetDeg - platformLegacyDeg);
        sumErrEnhanced += std::fabs(targetDeg - platformEnhancedDeg);
    }

    const double avgErrLegacy = sumErrLegacy / kSteps;
    const double avgErrEnhanced = sumErrEnhanced / kSteps;
    CHECK(avgErrLegacy > 0.1);
    CHECK(avgErrEnhanced < avgErrLegacy * 0.85); // −15% минимум (реально ≈ −63%)

    CHECK(sinkLegacy.calls == kSteps);
    CHECK(sinkEnhanced.calls == kSteps);
    CHECK(std::fabs(sinkLegacy.lastYaw) > 1e-4f);
    CHECK(std::fabs(sinkEnhanced.lastYaw) > 1e-4f);
    CHECK(enhanced.estimatedVelocityX() > 0.0f); // в конце окна цель движется вправо

    int differing = 0;
    for (std::size_t i = 0; i < sinkLegacy.history.size() && i < sinkEnhanced.history.size(); ++i)
        if (std::fabs(sinkLegacy.history[i].second - sinkEnhanced.history[i].second) > 1e-3f)
            ++differing;
    CHECK(differing > 0);

    // Потеря захвата: оба контура публикуют (0,0) и не галлюцинируют скорость.
    legacy.stopTracking();
    enhanced.stopTracking();
    CHECK(sinkLegacy.calls == kSteps + 1);
    CHECK(sinkEnhanced.calls == kSteps + 1);
    CHECK_NEAR(sinkEnhanced.lastYaw, 0.0, 1e-9);
    CHECK_NEAR(enhanced.estimatedVelocityX(), 0.0, 1e-9);
    legacy.step();
    enhanced.stepWithPrediction(40.0f);
    CHECK(sinkLegacy.calls == kSteps + 1);
    CHECK(sinkEnhanced.calls == kSteps + 1);
}

} // namespace

int main()
{
    const std::string ini = writeIni();
    std::cout << "INI: " << ini << '\n';

    testCenterSemanticsAndConfig(ini);
    testMotionAndNewFrames(ini);
    testStaleFrameDirect(ini);
    testLossAndConsumerClearing(ini);
    testResetAndRetarget(ini);
    testSetTargetBeforeFirstFrame(ini);
    testTrackerControlFlags(ini);

    std::cout << "\nПроверок: " << g_checks << ", ошибок: " << g_failures << '\n';
    if (g_failures != 0)
        return 1;
    std::cout << "ALL TESTS PASSED\n";
    return 0;
}
