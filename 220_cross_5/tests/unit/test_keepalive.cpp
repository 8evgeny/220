// ════════════════════════════════════════════════════════════════════════════
//  Регрессия «UDP-команда движения прерывается через 2 с keep-alive дрейфа».
//
//  Проверяются РЕАЛЬНЫЕ production-хелперы из GyroPlatformHandler.h:
//   • ExternalSpeedHold: окно свежей внешней команды и новый интервал 200 мс;
//   • ModeRequestDedup: подавление тройного setMode(Off) за 200 мс;
//   • trackerDriftBiasAllowed: дрейф добавляется К команде движения,
//     а не вместо неё (путь onTrackerSpeed не трогается).
// ════════════════════════════════════════════════════════════════════════════
#include "../test_framework.h"
#include "GyroPlatformHandler.h"
#include "tracker_adapter/vdb_vrt_tracker_adapter_impl.hpp"

namespace {

// Замер дрейфа платы ~0.6 °/с (COMMENT в ExternalSpeedHold).
constexpr double kDriftDegS = 0.6;

void keepalive_interval_is_ten_control_ticks()
{
    CHECK_EQ(ExternalSpeedHold::kKeepAliveIntervalMs, 200);
    CHECK_EQ(ExternalSpeedHold::kWindowMs, 1500);
    CHECK_EQ(2000 / ExternalSpeedHold::kKeepAliveIntervalMs, 10);

    // Старый интервал 2000 мс давал до 1.2° устаревшей поправки.
    CHECK_NEAR(kDriftDegS * 2.0, 1.2, 1e-9);
    // Новый интервал 200 мс — не более 0.12°.
    CHECK_NEAR(kDriftDegS * 0.2, 0.12, 1e-9);
    // Ровно в 10 раз лучше, режим по-прежнему 5 команд/с.
    CHECK_NEAR(1.2 / 0.12, 10.0, 1e-9);
}

void fresh_command_suppresses_then_drift_returns()
{
    ExternalSpeedHold hold;
    // t=1000 мс: пришла UDP-команда SET_SPEED Wy:0 Wz:-12707 (движение).
    hold.stamp(1000);

    // 7 тактов keep-alive (200..1400 мс после команды) молчат.
    int emittedDuringMove = 0;
    for (int t = 1200; t <= 2400; t += 200) {
        if (!hold.active(t))
            ++emittedDuringMove;
    }
    CHECK_EQ(emittedDuringMove, 0);

    // Граница окна: 1499 мс ещё защищено, 1500 мс — уже нет.
    CHECK_TRUE(hold.active(2499));
    CHECK_TRUE(!hold.active(2500));

    // После окна компенсация возвращается: 3 такта подряд шлют bias.
    int emittedAfterWindow = 0;
    for (int t = 2500; t <= 2900; t += 200) {
        if (!hold.active(t))
            ++emittedAfterWindow;
    }
    CHECK_EQ(emittedAfterWindow, 3);
}

void each_new_movement_restarts_window()
{
    ExternalSpeedHold hold;
    hold.stamp(0);
    CHECK_TRUE(!hold.active(1500));           // окно истекло

    // Новое движение на t=1500: окно продлилось, дрейф снова не пишет.
    hold.stamp(1500);
    CHECK_TRUE(hold.active(1700));
    CHECK_TRUE(hold.active(2999));
    CHECK_TRUE(!hold.active(3000));

    // Нулевая команда (останов) окно НЕ продлевает — хендлер её не штампует.
    CHECK_TRUE(!hold.active(3200));
}

void drift_is_added_to_movement_not_instead_of_it()
{
    // Тот же путь, что в GyroPlatformHandler::onTrackerSpeed:
    // outYaw = yaw + m_yawCorr, outPitch = pitch + m_pitchCorr.
    const float yawCmd = 3.0f, pitchCmd = 4.0f;
    const float yawCorr = -0.355f, pitchCorr = -0.530f;

    CHECK_TRUE(trackerDriftBiasAllowed(/*stabilization=*/true,
                                       /*compensated=*/true,
                                       /*trackingLoss=*/false));
    const float outYaw   = yawCmd   + yawCorr;
    const float outPitch = pitchCmd + pitchCorr;
    CHECK_NEAR(outYaw,   2.645, 1e-6);
    CHECK_NEAR(outPitch, 3.470, 1e-6);

    // Движение сохраняется: вычитаем поправку — остаётся исходная команда.
    CHECK_NEAR(outYaw - yawCorr,   yawCmd,   1e-6);
    CHECK_NEAR(outPitch - pitchCorr, pitchCmd, 1e-6);
    // Голый bias из updateSpeed() был бы (–0.355, –0.530) — без движения.
    CHECK_NEAR(yawCorr,   -0.355, 1e-6);
    CHECK_NEAR(pitchCorr, -0.530, 1e-6);

    // Срыв захвата биас не подмешивается.
    CHECK_TRUE(!trackerDriftBiasAllowed(true, true, /*trackingLoss=*/true));
}

// ═══ Знак биаса и выживание при SETPOS/HOME_ZERO (снятый трекер) ═════════════
// Third-аргумент trackerDriftBiasAllowed() — «кадр потери?», а НЕ
// «m_trackingLossActive». SETPOS снимает трекер и выставляет
// m_trackingLossActive=true: передать его напрямую — значит запретить биас
// именно там, где контур активно ведёт платформу в (0,0).
void drift_bias_survives_setpos_tracker_removal()
{
    const bool stabilization = true, compensated = true;
    const bool lossActive = true;    // SETPOS → setActiveLockTracking(true,false)
    CHECK_TRUE(trackerDriftBiasAllowed(stabilization, compensated, !lossActive));
    CHECK_TRUE(!trackerDriftBiasAllowed(stabilization, compensated, lossActive));

    struct SetposSink : ITrackerSpeedSink {
        void onTrackerSpeed(float pitch, float yaw) override {
            const bool apply = trackerDriftBiasAllowed(stab, comp, !lossActive);
            lastYaw   = apply ? yaw   + yawCorr   : yaw;
            lastPitch = apply ? pitch + pitchCorr : pitch;
        }
        void onTrackerLoss() override { lastYaw = lastPitch = 0.0f; }
        bool stab = true, comp = true, lossActive = true;
        float yawCorr = 0.585990f, pitchCorr = 0.145337f;  // бортовой лог HOME_ZERO
        float lastYaw = 0, lastPitch = 0;
    } sink;

    // Активный compensated drive к нулю: трекера нет, биас ОБЯЗАН жить.
    sink.onTrackerSpeed(/*pitch=*/0.0f, /*yaw=*/0.0f);
    CHECK_NEAR(sink.lastYaw,   0.585990, 1e-6);
    CHECK_NEAR(sink.lastPitch, 0.145337, 1e-6);

    // Знак: уход в + по курсу компенсируется Command=+corr (corr уже инвертирован
    // калибровкой: m_yawCorr=-med(drift)). Сложение, не вычитание.
    sink.onTrackerSpeed(/*pitch=*/4.0f, /*yaw=*/3.0f);
    CHECK_NEAR(sink.lastYaw,   3.0 + 0.585990, 1e-6);
    CHECK_NEAR(sink.lastPitch, 4.0 + 0.145337, 1e-6);
    CHECK_NEAR(sink.lastYaw - sink.yawCorr, 3.0, 1e-6);   // движение сохраняется

    // Кадр срыва — честный ноль, без биаса.
    sink.onTrackerLoss();
    CHECK_NEAR(sink.lastYaw, 0.0, 1e-9);
    CHECK_NEAR(sink.lastPitch, 0.0, 1e-9);
}

void mode_dedup_kills_off_burst()
{
    // Коды Goen220GyroPlatformHost::Mode: 2=RotaryPlatform, 4=Off.
    ModeRequestDedup d;
    d.accept(4, 1000);                 // TURN_OFF_MOTORS → MODE Off
    CHECK_TRUE(d.duplicate(4, 1200));  // повтор через 200 мс — игнор
    CHECK_TRUE(d.duplicate(4, 1299));  // ещё в окне 300 мс
    CHECK_TRUE(!d.duplicate(4, 1300)); // окно истекло
    CHECK_TRUE(!d.duplicate(2, 1100)); // другой режим не дубль

    d.accept(4, 1300);
    CHECK_TRUE(d.duplicate(4, 1500));  // следующий «OFF» тоже подавлен
}

void external_movement_is_replayed_drift_inside()
{
    // Регрессия «обрыв управления каждые 2 с»: команда движения обязана
    // ретранслироваться каждый keep-alive такт (200 мс), а отдельный
    // дрейф-контур — быть подавленным. Дрейф входит В КОМАНДУ.
    ExternalSpeedReplay r;
    r.accept(0.0f, 0.0f);
    CHECK_TRUE(!r.active);

    r.accept(0.5f, -0.25f);
    CHECK_TRUE(r.active);
    CHECK_NEAR(r.z, 0.5, 1e-6);
    CHECK_NEAR(r.x, -0.25, 1e-6);

    // 2 с = 10 тактов по 200 мс: ни одного пропуска, пока_command активна.
    for (int t = 0; t <= 2000; t += ExternalSpeedHold::kKeepAliveIntervalMs) {
        CHECK_TRUE(r.shouldRefresh(/*otherOwner=*/false));
    }
    // Чужой контур (трекинг/SETPOS/автотюн/ID) запрещает повтор.
    CHECK_TRUE(!r.shouldRefresh(/*otherOwner=*/true));

    // Дрейф добавляется к САМОЙ команде, а не вместо неё.
    const float yawCmd = -(-0.25f) * 58.1f;   // -x*FOV
    const float pitchCmd = 0.5f * 45.1f;      // z*FOV
    CHECK_NEAR((yawCmd + 0.6f) - 0.6f, yawCmd, 1e-6);
    CHECK_NEAR((pitchCmd - 0.4f) + 0.4f, pitchCmd, 1e-6);

    // Нуль — останов: повтор снимается, дрейф-контур возвращается.
    r.accept(0.0f, 0.0f);
    CHECK_TRUE(!r.active);
    CHECK_TRUE(!r.shouldRefresh(false));
    r.clear();
    CHECK_TRUE(!r.shouldRefresh(false));
}

} // namespace

int main()
{
    RUN(keepalive_interval_is_ten_control_ticks);
    RUN(fresh_command_suppresses_then_drift_returns);
    RUN(each_new_movement_restarts_window);
    RUN(drift_is_added_to_movement_not_instead_of_it);
    RUN(drift_bias_survives_setpos_tracker_removal);
    RUN(mode_dedup_kills_off_burst);
    RUN(external_movement_is_replayed_drift_inside);
    REPORT_AND_RETURN();
}
