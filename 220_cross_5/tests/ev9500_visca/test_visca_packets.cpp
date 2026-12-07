// Полный тест VISCA-пакетов по Command List даташита FCB-EV9500M.
// Каждая проверка сравнивает реально отправленные байты с пакетом из даташита.
// Серийный порт заменён stub'ом: ACK/Completion симулируются без железа.
#include "test_framework.h"
#include "../../src/app/ev9500m/visca/libvisca.h"
#include "../../src/app/ev9500m/camera_ev9500m.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

extern "C" void _VISCA_append_byte(VISCAPacket_t *, unsigned char);

static std::vector<uint8_t> g_lastPacket;
static int g_replyToggle = 0;
static uint8_t g_u8v = 0, g_u8v2 = 0;
static uint16_t g_u16v = 0, g_u16v2 = 0;
static uint32_t g_u32v = 0;
static int16_t g_i16v = 0;
static int8_t g_i8v = 0;
static const uint8_t g_chars[10] = {1,2,3,4,5,6,7,8,9,10};

extern "C" {

uint32_t _VISCA_write_packet_data(VISCAInterface_t *, VISCACamera_t *, VISCAPacket_t *packet)
{
    g_lastPacket.assign(packet->bytes, packet->bytes + packet->length);
    return VISCA_SUCCESS;
}

uint32_t _VISCA_send_packet(VISCAInterface_t *iface, VISCACamera_t *camera, VISCAPacket_t *packet)
{
    packet->bytes[0] = 0x80 | ((iface->address & 0x0F) << 4) | (camera->address & 0x0F);
    _VISCA_append_byte(packet, VISCA_TERMINATOR);
    return _VISCA_write_packet_data(iface, camera, packet);
}

uint32_t _VISCA_get_packet(VISCAInterface_t *iface)
{
    // VISCA: ACK (90 41 FF), затем Completion (90 51 FF).
    static const uint8_t ack[3]  = {0x90, 0x41, 0xFF};
    static const uint8_t done[3] = {0x90, 0x51, 0xFF};
    // CAM_FocusModeInq (09 04 38) -> Manual (03), чтобы обёртка могла
    // переключать режим и выполнять ручные команды фокуса.
    static const uint8_t focusManual[4] = {0x90, 0x50, 0x03, 0xFF};
    const bool isFocusModeInq = g_lastPacket.size() >= 4 &&
        g_lastPacket[1] == 0x09 && g_lastPacket[2] == 0x04 && g_lastPacket[3] == 0x38;
    const uint8_t *p = isFocusModeInq ? focusManual
                                      : ((g_replyToggle++ % 2 == 0) ? ack : done);
    const size_t n = isFocusModeInq ? 4 : 3;
    std::memcpy(iface->ibuf, p, n);
    iface->bytes = (uint32_t)n;
    return VISCA_SUCCESS;
}

uint32_t VISCA_open_serial(VISCAInterface_t *, const char *, uint32_t) { return VISCA_SUCCESS; }
uint32_t VISCA_close_serial(VISCAInterface_t *) { return VISCA_SUCCESS; }
uint32_t VISCA_unread_bytes(VISCAInterface_t *, unsigned char *, uint32_t *s) { *s = 0; return VISCA_SUCCESS; }
uint32_t VISCA_usleep(uint32_t) { return 0; }

} // extern "C"

static std::string hexOf(const std::vector<uint8_t> &v)
{
    static const char *d = "0123456789ABCDEF";
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += ' ';
        s += d[v[i] >> 4];
        s += d[v[i] & 0x0F];
    }
    return s;
}

static void expectPacket(const char *call, uint32_t rc, const char *want)
{
    const std::string got = hexOf(g_lastPacket);
    if (rc == VISCA_SUCCESS && got == want) {
        ++tf::g_pass;
    } else {
        ++tf::g_fail;
        std::printf("  FAIL: %s\n    got  rc=%d [%s]\n    want rc=0 [%s]\n",
                    call, (int)rc, got.c_str(), want);
    }
}

#define EXPECT(call, want) do {                                  \
        g_lastPacket.clear();                                    \
        g_replyToggle = 0;                                       \
        uint32_t rc = (call);                                    \
        expectPacket(#call, rc, (want));                         \
    } while (0)

class TestTVCamera : public TVCamera
{
public:
    void arm() { bIsConnected = true; interface.address = 0; camera.address = 1; }
};

static void test_ev9500_wrapper()
{
    TestTVCamera cam;
    cam.arm();

    EXPECT(cam.executeCommand(TVCamera::FocusAutoOn, 0), "81 01 04 38 02 FF");
    EXPECT(cam.executeCommand(TVCamera::FocusAutoOff, 0), "81 01 04 38 03 FF");
    EXPECT(cam.executeCommand(TVCamera::FocusMode, 0), "81 01 04 38 02 FF");
    EXPECT(cam.executeCommand(TVCamera::FocusOnePush, 0), "81 01 04 18 01 FF");
    EXPECT(cam.executeCommand(TVCamera::FocusFar, 1), "81 01 04 08 21 FF");
    EXPECT(cam.executeCommand(TVCamera::FocusStop, 0), "81 01 04 08 00 FF");
    EXPECT(cam.executeCommand(TVCamera::FocusNear, 1), "81 01 04 08 31 FF");
    EXPECT(cam.executeCommand(TVCamera::FocusStop, 0), "81 01 04 08 00 FF");
    EXPECT(cam.executeCommand(TVCamera::FocusPos, 0x1234), "81 01 04 48 01 02 03 04 FF");
    EXPECT(cam.executeCommand(TVCamera::FocusStop, 0), "81 01 04 08 00 FF");
    EXPECT(cam.executeCommand(TVCamera::ZoomPos, 0x1234), "81 01 04 47 01 02 03 04 FF");
    EXPECT(cam.executeCommand(TVCamera::ZoomTele, 7), "81 01 04 07 27 FF");
    EXPECT(cam.executeCommand(TVCamera::ZoomStop, 0), "81 01 04 07 00 FF");
    EXPECT(cam.executeCommand(TVCamera::ZoomWide, 7), "81 01 04 07 37 FF");
    EXPECT(cam.executeCommand(TVCamera::ZoomStop, 0), "81 01 04 07 00 FF");
    EXPECT(cam.executeCommand(TVCamera::DZoomOn, 0), "81 01 04 06 02 FF");
    EXPECT(cam.executeCommand(TVCamera::DZoomOff, 0), "81 01 04 06 03 FF");
    EXPECT(cam.executeCommand(TVCamera::DefogOn, 3), "81 01 04 37 02 03 FF");
    EXPECT(cam.executeCommand(TVCamera::DefogOff, 0), "81 01 04 37 03 00 FF");
    EXPECT(cam.executeCommand(TVCamera::SetNR, 3), "81 01 04 53 03 FF");
    EXPECT(cam.executeCommand(TVCamera::WideDMode, EVCAM_MODE_ON), "81 01 04 3D 02 FF");
    EXPECT(cam.executeCommand(TVCamera::FlickerReduction, EVCAM_MODE_ON), "81 01 04 32 02 FF");
    EXPECT(cam.executeCommand(TVCamera::GammaValue, EVCAM_MODE_OFF), "81 01 04 5B 00 FF");
    EXPECT(cam.executeCommand(TVCamera::GammaValue, EVCAM_MODE_ON), "81 01 04 5B 01 FF");
    EXPECT(cam.executeCommand(TVCamera::IcrMode, EVCAM_MODE_ON), "81 01 04 01 02 FF");
    EXPECT(cam.executeCommand(TVCamera::IcrMode, EVCAM_MODE_OFF), "81 01 04 01 03 FF");
    EXPECT(cam.executeCommand(TVCamera::AutoIcrMode, 2), "81 01 04 51 02 FF");
    EXPECT(cam.executeCommand(TVCamera::MinShutterMode, EVCAM_MODE_ON), "81 01 04 12 02 FF");
    EXPECT(cam.executeCommand(TVCamera::PictureFlip, EVCAM_MODE_ON), "81 01 04 66 02 FF");
    EXPECT(cam.executeCommand(TVCamera::HighSensitivity, EVCAM_MODE_ON), "81 01 04 5E 02 FF");
    EXPECT(cam.executeCommand(TVCamera::HlcParams, 0x0302), "81 01 04 14 02 03 FF");
    EXPECT(cam.executeCommand(TVCamera::SpotFocusOn, 0), "81 01 05 08 02 FF");
    EXPECT(cam.executeCommand(TVCamera::WBMode, 2), "81 01 04 35 02 FF");
    EXPECT(cam.executeCommand(TVCamera::SlowShutterAuto, 0), "81 01 04 5A 02 FF");
    EXPECT(cam.executeCommand(TVCamera::BackLight, EVCAM_MODE_ON), "81 01 04 33 02 FF");
}
static void test_visca_packets()
{
    VISCAInterface_t iface{};
    VISCACamera_t cam{};
    iface.address = 0;
    iface.broadcast = 0;
    cam.address = 1;

    EXPECT(VISCA_set_zoom_stop(&iface, &cam), "81 01 04 07 00 FF");
    EXPECT(VISCA_set_zoom_tele(&iface, &cam), "81 01 04 07 02 FF");
    EXPECT(VISCA_set_zoom_wide(&iface, &cam), "81 01 04 07 03 FF");
    EXPECT(VISCA_set_zoom_tele_speed(&iface, &cam, 7), "81 01 04 07 27 FF");
    EXPECT(VISCA_set_zoom_wide_speed(&iface, &cam, 7), "81 01 04 07 37 FF");
    EXPECT(VISCA_set_zoom_value(&iface, &cam, 0x1234), "81 01 04 47 01 02 03 04 FF");
    EXPECT(VISCA_set_dzoom(&iface, &cam, VISCA_DZOOM_ON), "81 01 04 06 02 FF");
    EXPECT(VISCA_set_dzoom(&iface, &cam, VISCA_DZOOM_OFF), "81 01 04 06 03 FF");
    EXPECT(VISCA_set_dzoom_mode(&iface, &cam, VISCA_DZOOM_COMBINE), "81 01 04 36 00 FF");
    EXPECT(VISCA_set_dzoom_mode(&iface, &cam, VISCA_DZOOM_SEPARATE), "81 01 04 36 01 FF");
    EXPECT(VISCA_set_dzoom(&iface, &cam, 0x00), "81 01 04 06 00 FF");
    EXPECT(VISCA_set_dzoom(&iface, &cam, 0x25), "81 01 04 06 25 FF");
    EXPECT(VISCA_set_dzoom_direct(&iface, &cam, 0x12), "81 01 04 46 00 00 01 02 FF");
    EXPECT(VISCA_set_zoom_and_focus_value(&iface, &cam, 0x1234, 0x5678), "81 01 04 47 01 02 03 04 05 06 07 08 FF");
    EXPECT(VISCA_set_focus_stop(&iface, &cam), "81 01 04 08 00 FF");
    EXPECT(VISCA_set_focus_far(&iface, &cam), "81 01 04 08 02 FF");
    EXPECT(VISCA_set_focus_near(&iface, &cam), "81 01 04 08 03 FF");
    EXPECT(VISCA_set_focus_far_speed(&iface, &cam, 7), "81 01 04 08 27 FF");
    EXPECT(VISCA_set_focus_near_speed(&iface, &cam, 7), "81 01 04 08 37 FF");
    EXPECT(VISCA_set_focus_value(&iface, &cam, 0x1234), "81 01 04 48 01 02 03 04 FF");
    EXPECT(VISCA_set_focus_mode_auto(&iface, &cam), "81 01 04 38 02 FF");
    EXPECT(VISCA_set_focus_mode_manual(&iface, &cam), "81 01 04 38 03 FF");
    EXPECT(VISCA_set_focus_mode_toggle(&iface, &cam), "81 01 04 38 10 FF");
    EXPECT(VISCA_set_focus_one_push(&iface, &cam), "81 01 04 18 01 FF");
    EXPECT(VISCA_set_focus_full_scan_one_push(&iface, &cam), "81 01 04 18 03 FF");
    EXPECT(VISCA_set_focus_near_limit(&iface, &cam, 0x1234), "81 01 04 28 01 02 03 04 FF");
    EXPECT(VISCA_set_focus_autosense_high(&iface, &cam), "81 01 04 58 02 FF");
    EXPECT(VISCA_set_focus_autosense_low(&iface, &cam), "81 01 04 58 03 FF");
    EXPECT(VISCA_set_normal_af_mode(&iface, &cam), "81 01 04 57 00 FF");
    EXPECT(VISCA_set_interval_af_mode(&iface, &cam), "81 01 04 57 01 FF");
    EXPECT(VISCA_set_zoom_trig_af_mode(&iface, &cam), "81 01 04 57 02 FF");
    EXPECT(VISCA_set_active_interval_af_mode(&iface, &cam, 5, 6), "81 01 04 27 00 00 00 05 00 00 00 06 FF");
    EXPECT(VISCA_set_on_spot_focus(&iface, &cam), "81 01 05 08 02 FF");
    EXPECT(VISCA_set_off_spot_focus(&iface, &cam), "81 01 05 08 03 FF");
    EXPECT(VISCA_set_spot_focus_param(&iface, &cam, 1, 2, 3, 4), "81 01 05 69 00 01 02 03 04 FF");
    EXPECT(VISCA_set_on_spot_focus_display(&iface, &cam), "81 01 05 15 02 FF");
    EXPECT(VISCA_set_off_spot_focus_display(&iface, &cam), "81 01 05 15 03 FF");
    EXPECT(VISCA_set_standard_ir_correction(&iface, &cam), "81 01 04 11 00 FF");
    EXPECT(VISCA_set_light_ir_correction(&iface, &cam), "81 01 04 11 01 FF");
    EXPECT(VISCA_set_lens_initialize(&iface, &cam), "81 01 04 19 01 FF");
    EXPECT(VISCA_set_camera_reset(&iface, &cam), "81 01 04 19 03 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 0), "81 01 04 35 00 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 1), "81 01 04 35 01 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 2), "81 01 04 35 02 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 3), "81 01 04 35 03 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 4), "81 01 04 35 04 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 5), "81 01 04 35 05 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 6), "81 01 04 35 06 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 7), "81 01 04 35 07 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 8), "81 01 04 35 08 FF");
    EXPECT(VISCA_set_whitebal_mode(&iface, &cam, 9), "81 01 04 35 09 FF");
    EXPECT(VISCA_set_whitebal_one_push(&iface, &cam), "81 01 04 10 05 FF");
    EXPECT(VISCA_set_wb_outdoor_auto(&iface, &cam), "81 01 04 35 06 FF");
    EXPECT(VISCA_set_wb_sodium_auto(&iface, &cam), "81 01 04 35 07 FF");
    EXPECT(VISCA_set_wb_sodium_fixed(&iface, &cam), "81 01 04 35 08 FF");
    EXPECT(VISCA_set_wb_sodium_outdoor_auto(&iface, &cam), "81 01 04 35 09 FF");
    EXPECT(VISCA_set_spot_awb_on(&iface, &cam), "81 01 05 09 02 FF");
    EXPECT(VISCA_set_spot_awb_off(&iface, &cam), "81 01 05 09 03 FF");
    EXPECT(VISCA_set_spot_awb_position(&iface, &cam, 1, 2, 3, 4), "81 01 05 6B 00 01 02 03 04 FF");
    EXPECT(VISCA_set_spot_awb_display(&iface, &cam, VISCA_ON_OFF_ON), "81 01 05 17 02 FF");
    EXPECT(VISCA_set_spot_awb_display(&iface, &cam, VISCA_ON_OFF_OFF), "81 01 05 17 03 FF");
    EXPECT(VISCA_set_rgain_reset(&iface, &cam), "81 01 04 03 00 FF");
    EXPECT(VISCA_set_rgain_up(&iface, &cam), "81 01 04 03 02 FF");
    EXPECT(VISCA_set_rgain_down(&iface, &cam), "81 01 04 03 03 FF");
    EXPECT(VISCA_set_rgain_value(&iface, &cam, 0x12), "81 01 04 43 00 00 01 02 FF");
    EXPECT(VISCA_set_bgain_reset(&iface, &cam), "81 01 04 04 00 FF");
    EXPECT(VISCA_set_bgain_up(&iface, &cam), "81 01 04 04 02 FF");
    EXPECT(VISCA_set_bgain_down(&iface, &cam), "81 01 04 04 03 FF");
    EXPECT(VISCA_set_bgain_value(&iface, &cam, 0x12), "81 01 04 44 00 00 01 02 FF");
    EXPECT(VISCA_set_auto_exp_mode(&iface, &cam, VISCA_AUTO_EXP_FULL_AUTO), "81 01 04 39 00 FF");
    EXPECT(VISCA_set_auto_exp_mode(&iface, &cam, VISCA_AUTO_EXP_MANUAL), "81 01 04 39 03 FF");
    EXPECT(VISCA_set_auto_exp_mode(&iface, &cam, VISCA_AUTO_EXP_SHUTTER_PRIORITY), "81 01 04 39 0A FF");
    EXPECT(VISCA_set_auto_exp_mode(&iface, &cam, VISCA_AUTO_EXP_IRIS_PRIORITY), "81 01 04 39 0B FF");
    EXPECT(VISCA_set_slow_shutter_auto(&iface, &cam, VISCA_ON_OFF_ON), "81 01 04 5A 02 FF");
    EXPECT(VISCA_set_slow_shutter_auto(&iface, &cam, VISCA_ON_OFF_OFF), "81 01 04 5A 03 FF");
    EXPECT(VISCA_set_shutter_reset(&iface, &cam), "81 01 04 0A 00 FF");
    EXPECT(VISCA_set_shutter_up(&iface, &cam), "81 01 04 0A 02 FF");
    EXPECT(VISCA_set_shutter_down(&iface, &cam), "81 01 04 0A 03 FF");
    EXPECT(VISCA_set_shutter_value(&iface, &cam, 0x12), "81 01 04 4A 00 00 01 02 FF");
    EXPECT(VISCA_set_iris_reset(&iface, &cam), "81 01 04 0B 00 FF");
    EXPECT(VISCA_set_iris_up(&iface, &cam), "81 01 04 0B 02 FF");
    EXPECT(VISCA_set_iris_down(&iface, &cam), "81 01 04 0B 03 FF");
    EXPECT(VISCA_set_iris_value(&iface, &cam, 0x12), "81 01 04 4B 00 00 01 02 FF");
    EXPECT(VISCA_set_gain_reset(&iface, &cam), "81 01 04 0C 00 FF");
    EXPECT(VISCA_set_gain_up(&iface, &cam), "81 01 04 0C 02 FF");
    EXPECT(VISCA_set_gain_down(&iface, &cam), "81 01 04 0C 03 FF");
    EXPECT(VISCA_set_gain_value(&iface, &cam, 0x12), "81 01 04 4C 00 00 01 02 FF");
    EXPECT(VISCA_set_gain_limit(&iface, &cam, 5), "81 01 04 2C 05 FF");
    EXPECT(VISCA_set_exp_comp_power(&iface, &cam, VISCA_ON_OFF_ON), "81 01 04 3E 02 FF");
    EXPECT(VISCA_set_exp_comp_power(&iface, &cam, VISCA_ON_OFF_OFF), "81 01 04 3E 03 FF");
    EXPECT(VISCA_set_exp_comp_reset(&iface, &cam), "81 01 04 0E 00 FF");
    EXPECT(VISCA_set_exp_comp_up(&iface, &cam), "81 01 04 0E 02 FF");
    EXPECT(VISCA_set_exp_comp_down(&iface, &cam), "81 01 04 0E 03 FF");
    EXPECT(VISCA_set_exp_comp_value(&iface, &cam, 0x12), "81 01 04 4E 00 00 01 02 FF");
    EXPECT(VISCA_set_backlight_on(&iface, &cam), "81 01 04 33 02 FF");
    EXPECT(VISCA_set_backlight_off(&iface, &cam), "81 01 04 33 03 FF");
    EXPECT(VISCA_set_spot_ae_on(&iface, &cam), "81 01 04 59 02 FF");
    EXPECT(VISCA_set_spot_ae_off(&iface, &cam), "81 01 04 59 03 FF");
    EXPECT(VISCA_set_spot_ae_param(&iface, &cam, 1, 2, 3, 4), "81 01 05 6A 00 01 02 03 04 FF");
    EXPECT(VISCA_set_spot_ae_display(&iface, &cam, VISCA_ON_OFF_ON), "81 01 05 16 02 FF");
    EXPECT(VISCA_set_spot_ae_display(&iface, &cam, VISCA_ON_OFF_OFF), "81 01 05 16 03 FF");
    EXPECT(VISCA_set_ae_response_value(&iface, &cam, 0x12), "81 01 04 5D 12 FF");
    EXPECT(VISCA_set_ex_exp_comp_reset(&iface, &cam), "81 01 04 1F 0E 00 00 FF");
    EXPECT(VISCA_set_ex_exp_comp_up(&iface, &cam, 0x7F), "81 01 04 1F 0E 02 7F FF");
    EXPECT(VISCA_set_ex_exp_comp_down(&iface, &cam, 0x7F), "81 01 04 1F 0E 03 7F FF");
    EXPECT(VISCA_set_ex_exp_comp_value(&iface, &cam, 0x12), "81 01 04 1F 4E 00 00 01 02 FF");
    EXPECT(VISCA_set_ve_on(&iface, &cam), "81 01 04 3D 06 FF");
    EXPECT(VISCA_set_ve_off(&iface, &cam), "81 01 04 3D 03 FF");
    EXPECT(VISCA_set_wd_on_cam1(&iface, &cam), "81 01 04 3D 02 FF");
    EXPECT(VISCA_set_wd_off(&iface, &cam), "81 01 04 3D 03 FF");
    EXPECT(VISCA_set_ve_params(&iface, &cam, 1, 2, 3), "81 01 04 2D 00 01 02 03 00 00 00 00 FF");
    EXPECT(VISCA_set_wd_parameters(&iface, &cam, 1, 2, 3), "81 01 04 2D 00 01 02 03 00 00 00 00 FF");
    EXPECT(VISCA_set_on_defog_level(&iface, &cam, 3), "81 01 04 37 02 03 FF");
    EXPECT(VISCA_set_off_defog(&iface, &cam), "81 01 04 37 03 00 FF");
    EXPECT(VISCA_set_aperture_reset(&iface, &cam), "81 01 04 02 00 FF");
    EXPECT(VISCA_set_aperture_up(&iface, &cam), "81 01 04 02 02 FF");
    EXPECT(VISCA_set_aperture_down(&iface, &cam), "81 01 04 02 03 FF");
    EXPECT(VISCA_set_aperture_value(&iface, &cam, 0x12), "81 01 04 42 00 00 00 02 FF");
    EXPECT(VISCA_set_nr(&iface, &cam, 3), "81 01 04 53 03 FF");
    EXPECT(VISCA_set_23dnr(&iface, &cam, 0x12), "81 01 05 53 02 01 FF");
    EXPECT(VISCA_set_gamma(&iface, &cam, VISCA_GAMMA_MODE_STANDARD), "81 01 04 5B 00 FF");
    EXPECT(VISCA_set_gamma(&iface, &cam, VISCA_GAMMA_MODE_STRAIGHT), "81 01 04 5B 01 FF");
    EXPECT(VISCA_set_gamma_offset_value(&iface, &cam, 5), "81 01 04 1E 00 00 00 00 00 05 FF");
    EXPECT(VISCA_set_gamma_offset_value(&iface, &cam, -5), "81 01 04 1E 00 00 00 01 00 05 FF");
    EXPECT(VISCA_set_on_highsens(&iface, &cam), "81 01 04 5E 02 FF");
    EXPECT(VISCA_set_off_highsens(&iface, &cam), "81 01 04 5E 03 FF");
    EXPECT(VISCA_set_mirror(&iface, &cam, VISCA_ON_OFF_ON), "81 01 04 61 02 FF");
    EXPECT(VISCA_set_mirror(&iface, &cam, VISCA_ON_OFF_OFF), "81 01 04 61 03 FF");
    EXPECT(VISCA_set_freeze_on(&iface, &cam), "81 01 04 62 02 FF");
    EXPECT(VISCA_set_freeze_off(&iface, &cam), "81 01 04 62 03 FF");
    EXPECT(VISCA_set_picture_effect(&iface, &cam, VISCA_PICTURE_EFFECT_OFF), "81 01 04 63 00 FF");
    EXPECT(VISCA_set_picture_effect(&iface, &cam, VISCA_PICTURE_EFFECT_BW), "81 01 04 63 04 FF");
    EXPECT(VISCA_set_on_min_shutter(&iface, &cam), "81 01 04 12 02 FF");
    EXPECT(VISCA_set_off_min_shutter(&iface, &cam), "81 01 04 12 03 FF");
    EXPECT(VISCA_set_shutter_limit(&iface, &cam, 0x14), "81 01 04 13 00 00 01 04 FF");
    EXPECT(VISCA_set_picture_flip(&iface, &cam, VISCA_ON_OFF_ON), "81 01 04 66 02 FF");
    EXPECT(VISCA_set_picture_flip(&iface, &cam, VISCA_ON_OFF_OFF), "81 01 04 66 03 FF");
    EXPECT(VISCA_set_zero_lux_shot(&iface, &cam, VISCA_ON_OFF_ON), "81 01 04 01 02 FF");
    EXPECT(VISCA_set_zero_lux_shot(&iface, &cam, VISCA_ON_OFF_OFF), "81 01 04 01 03 FF");
    EXPECT(VISCA_set_auto_icr(&iface, &cam, VISCA_AUTO_ICR_MODE_ON), "81 01 04 51 02 FF");
    EXPECT(VISCA_set_auto_icr(&iface, &cam, VISCA_AUTO_ICR_MODE_ON_COLOR), "81 01 04 51 04 FF");
    EXPECT(VISCA_set_auto_icr(&iface, &cam, VISCA_AUTO_ICR_MODE_OFF), "81 01 04 51 03 FF");
    EXPECT(VISCA_set_auto_icr_threshold(&iface, &cam, 0x12), "81 01 04 21 00 00 01 02 FF");
    EXPECT(VISCA_set_on_auto_zero_lux_alarm_reply(&iface, &cam), "81 01 04 31 02 FF");
    EXPECT(VISCA_set_off_auto_zero_lux_alarm_reply(&iface, &cam), "81 01 04 31 03 FF");
    EXPECT(VISCA_set_ex_auto_zero_lux_threshold_off_value(&iface, &cam, 0x12), "81 01 04 1F 21 00 00 01 02 FF");
    EXPECT(VISCA_set_ex_auto_zero_lux_threshold_on_value(&iface, &cam, 0x12), "81 01 04 1F 21 01 00 01 02 FF");
    EXPECT(VISCA_set_stabilizer(&iface, &cam, VISCA_STABILIZER_MODE_ON), "81 01 04 34 02 FF");
    EXPECT(VISCA_set_stabilizer(&iface, &cam, VISCA_STABILIZER_MODE_OFF), "81 01 04 34 03 FF");
    EXPECT(VISCA_set_stabilizer(&iface, &cam, VISCA_STABILIZER_MODE_HOLD), "81 01 04 34 00 FF");
    EXPECT(VISCA_set_stabilizer_level(&iface, &cam, 3), "81 01 7E 04 34 03 FF");
    EXPECT(VISCA_memory_reset(&iface, &cam, 1), "81 01 04 3F 00 01 FF");
    EXPECT(VISCA_memory_set(&iface, &cam, 1), "81 01 04 3F 01 01 FF");
    EXPECT(VISCA_memory_recall(&iface, &cam, 1), "81 01 04 3F 02 01 FF");
    EXPECT(VISCA_set_mem_save(&iface, &cam, 1, 0x1234), "81 01 04 23 01 01 02 03 04 FF");
    EXPECT(VISCA_set_display(&iface, &cam, VISCA_ON_OFF_ON), "81 01 04 15 02 FF");
    EXPECT(VISCA_set_display(&iface, &cam, VISCA_ON_OFF_OFF), "81 01 04 15 03 FF");
    EXPECT(VISCA_set_display_switch(&iface, &cam), "81 01 04 15 10 FF");
    EXPECT(VISCA_set_multiline_title_set1(&iface, &cam, 1, 2, 3, 4), "81 01 04 73 11 00 02 03 04 00 00 00 00 00 00 FF");
    EXPECT(VISCA_set_multiline_title_set2_3(&iface, &cam, 2, 3, g_chars), "81 01 04 73 23 01 02 03 04 05 06 07 08 09 0A FF");
    EXPECT(VISCA_set_mute_on(&iface, &cam), "81 01 04 75 02 FF");
    EXPECT(VISCA_set_mute_off(&iface, &cam), "81 01 04 75 03 FF");
    EXPECT(VISCA_set_mute_toggle(&iface, &cam), "81 01 04 75 10 FF");
    EXPECT(VISCA_set_center_line_on(&iface, &cam), "81 01 04 7C 04 FF");
    EXPECT(VISCA_set_center_line_off(&iface, &cam), "81 01 04 7C 03 FF");
    EXPECT(VISCA_set_camera_id(&iface, &cam, 0x1234), "81 01 04 22 01 02 03 04 FF");
    EXPECT(VISCA_set_privacy_zone_pan_tilt_angle(&iface, &cam, 0x123, 0x456), "81 01 04 79 01 02 03 04 05 06 FF");
    EXPECT(VISCA_set_privacy_zone_ptz_mask(&iface, &cam, 1, 0x123, 0x456, 0x789A), "81 01 04 7B 01 01 02 03 04 05 06 07 08 09 0A FF");
    EXPECT(VISCA_set_non_interlock_mask(&iface, &cam, 1, 0x12, 0x34, 0x56, 0x78), "81 01 04 6F 01 01 02 03 04 05 06 07 08 FF");
    EXPECT(VISCA_set_privacy_zone_display(&iface, &cam, 0x01020000), "81 01 04 77 01 02 00 00 FF");
    EXPECT(VISCA_set_privacy_zone_mask(&iface, &cam, 1, 1, 2, 3), "81 01 04 76 01 01 02 02 03 03 FF");
    EXPECT(VISCA_set_privacy_zone_color(&iface, &cam, 0x112233, 4, 5), "81 01 04 78 00 11 22 33 04 05 FF");
    EXPECT(VISCA_set_md_on(&iface, &cam), "81 01 04 1B 02 FF");
    EXPECT(VISCA_set_md_off(&iface, &cam), "81 01 04 1B 03 FF");
    EXPECT(VISCA_set_md_function(&iface, &cam, 1, 2, 3, 4, 5, 6), "81 01 04 1C 01 02 03 04 05 06 FF");
    EXPECT(VISCA_set_md_window(&iface, &cam, 1, 2, 3, 0x10, 4), "81 01 04 1D 01 02 03 01 00 04 FF");
    EXPECT(VISCA_set_continous_zoompos_reply_on(&iface, &cam), "81 01 04 69 02 FF");
    EXPECT(VISCA_set_continous_zoompos_reply_off(&iface, &cam), "81 01 04 69 03 FF");
    EXPECT(VISCA_set_continous_zoompos_reply_interval(&iface, &cam, 5), "81 01 04 6A 00 00 00 05 FF");
    EXPECT(VISCA_set_cont_focus_pos_reply_on(&iface, &cam), "81 01 04 16 02 FF");
    EXPECT(VISCA_set_cont_focus_pos_reply_off(&iface, &cam), "81 01 04 16 03 FF");
    EXPECT(VISCA_set_cont_focus_pos_interval(&iface, &cam, 5), "81 01 04 1A 00 00 00 05 FF");
    EXPECT(VISCA_set_register(&iface, &cam, 0x12, 0x34), "81 01 04 24 12 03 04 FF");
    EXPECT(VISCA_set_chroma_suppress(&iface, &cam, 2), "81 01 04 5F 02 FF");
    EXPECT(VISCA_set_color_gain_value(&iface, &cam, 0x12), "81 01 04 49 00 00 00 02 FF");
    EXPECT(VISCA_set_color_hue_value(&iface, &cam, 0x12), "81 01 04 4F 00 00 00 02 FF");
    EXPECT(VISCA_set_ex_color_gain_value(&iface, &cam, 0x12), "81 01 04 1F 49 00 00 01 02 FF");
    EXPECT(VISCA_set_ex_color_hue_value(&iface, &cam, 0x12), "81 01 04 1F 4F 00 00 01 02 FF");
    EXPECT(VISCA_set_contr_adj_value(&iface, &cam, 5), "81 01 05 5D 01 00 05 FF");
    EXPECT(VISCA_set_hlc(&iface, &cam, 2, 3), "81 01 04 14 02 03 FF");
    EXPECT(VISCA_set_hlc_value(&iface, &cam, 2, 3), "81 01 04 14 02 03 FF");
    EXPECT(VISCA_set_flicker_reduction_on(&iface, &cam), "81 01 04 32 02 FF");
    EXPECT(VISCA_set_flicker_reduction_off(&iface, &cam), "81 01 04 32 03 FF");
    EXPECT(VISCA_set_flicker_reduction_on_simple(&iface, &cam), "81 01 04 32 02 FF");
    EXPECT(VISCA_set_flicker_reduction_off_simple(&iface, &cam), "81 01 04 32 03 FF");
    EXPECT(VISCA_set_ex_aperture_reset(&iface, &cam), "81 01 04 1F 02 00 00 FF");
    EXPECT(VISCA_set_ex_aperture_up(&iface, &cam, 5), "81 01 04 1F 02 02 05 FF");
    EXPECT(VISCA_set_ex_aperture_down(&iface, &cam, 5), "81 01 04 1F 02 03 05 FF");
    EXPECT(VISCA_set_ex_aperture_value(&iface, &cam, 0x12), "81 01 04 1F 42 00 00 01 02 FF");
    EXPECT(VISCA_get_zoom_value(&iface, &cam, &g_u16v), "81 09 04 47 FF");
    EXPECT(VISCA_get_focus_mode(&iface, &cam, &g_u8v), "81 09 04 38 FF");
    EXPECT(VISCA_get_focus_value(&iface, &cam, &g_u16v), "81 09 04 48 FF");
    EXPECT(VISCA_get_focus_auto_sense(&iface, &cam, &g_u8v), "81 09 04 58 FF");
    EXPECT(VISCA_get_focus_near_limit(&iface, &cam, &g_u16v), "81 09 04 28 FF");
    EXPECT(VISCA_get_af_mode(&iface, &cam, &g_u8v), "81 09 04 57 FF");
    EXPECT(VISCA_get_af_time_setting(&iface, &cam, &g_u16v, &g_u16v2), "81 09 04 27 FF");
    EXPECT(VISCA_get_dzoom(&iface, &cam, &g_u8v), "81 09 04 06 FF");
    EXPECT(VISCA_get_dzoom_mode(&iface, &cam, &g_u8v), "81 09 04 36 FF");
    EXPECT(VISCA_get_dzoom_pos(&iface, &cam, &g_u8v), "81 09 04 46 FF");
    EXPECT(VISCA_get_spot_focus(&iface, &cam, &g_u8v), "81 09 05 08 FF");
    EXPECT(VISCA_get_spot_focus_display(&iface, &cam, &g_u8v), "81 09 05 15 FF");
    EXPECT(VISCA_get_ir_correction(&iface, &cam, &g_u8v), "81 09 04 11 FF");
    EXPECT(VISCA_get_freeze(&iface, &cam, &g_u8v), "81 09 04 62 FF");
    EXPECT(VISCA_get_memory(&iface, &cam, &g_u8v), "81 09 04 3F FF");
    EXPECT(VISCA_get_whitebal_mode(&iface, &cam, &g_u8v), "81 09 04 35 FF");
    EXPECT(VISCA_get_auto_exp_mode(&iface, &cam, &g_u8v), "81 09 04 39 FF");
    EXPECT(VISCA_get_iris_value(&iface, &cam, &g_u16v), "81 09 04 4B FF");
    EXPECT(VISCA_get_shutter_value(&iface, &cam, &g_u16v), "81 09 04 4A FF");
    EXPECT(VISCA_get_gain_value(&iface, &cam, &g_u16v), "81 09 04 4C FF");
    EXPECT(VISCA_get_exp_comp_value(&iface, &cam, &g_u16v), "81 09 04 4E FF");
    EXPECT(VISCA_get_exp_comp_power(&iface, &cam, &g_u8v), "81 09 04 3E FF");
    EXPECT(VISCA_get_backlight_comp(&iface, &cam, &g_u8v), "81 09 04 33 FF");
    EXPECT(VISCA_get_spot_ae_mode(&iface, &cam, &g_u8v), "81 09 04 59 FF");
    EXPECT(VISCA_get_ae_response_value(&iface, &cam, &g_u8v), "81 09 04 5D FF");
    EXPECT(VISCA_get_flip_mode(&iface, &cam, &g_u8v), "81 09 04 66 FF");
    EXPECT(VISCA_get_mirror(&iface, &cam, &g_u8v), "81 09 04 61 FF");
    EXPECT(VISCA_get_zero_lux_shot(&iface, &cam, &g_u8v), "81 09 04 01 FF");
    EXPECT(VISCA_get_auto_icr_mode(&iface, &cam, &g_u8v), "81 09 04 51 FF");
    EXPECT(VISCA_get_auto_icr_threshold(&iface, &cam, &g_u16v), "81 09 04 21 FF");
    EXPECT(VISCA_get_auto_icr_alarm(&iface, &cam, &g_u8v), "81 09 04 31 FF");
    EXPECT(VISCA_get_chroma_suppress(&iface, &cam, &g_u8v), "81 09 04 5F FF");
    EXPECT(VISCA_get_color_gain_value(&iface, &cam, &g_u8v), "81 09 04 49 FF");
    EXPECT(VISCA_get_color_hue_value(&iface, &cam, &g_u8v), "81 09 04 4F FF");
    EXPECT(VISCA_get_gamma_offset_value(&iface, &cam, &g_i16v), "81 09 04 1E FF");
    EXPECT(VISCA_get_md_mode_cam(&iface, &cam, &g_u8v), "81 09 04 1B FF");
    EXPECT(VISCA_get_mute_mode(&iface, &cam, &g_u8v), "81 09 04 75 FF");
    EXPECT(VISCA_get_wd_mode(&iface, &cam, &g_u8v), "81 09 04 3D FF");
    EXPECT(VISCA_get_spot_awb_mode(&iface, &cam, &g_u8v), "81 09 05 09 FF");
    EXPECT(VISCA_get_spot_awb_display_mode(&iface, &cam, &g_u8v), "81 09 05 17 FF");
    EXPECT(VISCA_get_cont_focus_pos_reply_mode(&iface, &cam, &g_u8v), "81 09 04 16 FF");
    EXPECT(VISCA_get_cont_focus_pos_interval(&iface, &cam, &g_u16v), "81 09 04 1A FF");
    EXPECT(VISCA_get_cont_zoom_pos_reply_mode(&iface, &cam, &g_u8v), "81 09 04 69 FF");
    EXPECT(VISCA_get_cont_zoom_pos_interval(&iface, &cam, &g_u16v), "81 09 04 6A FF");
    EXPECT(VISCA_get_continous_zoompos_reply_mode(&iface, &cam, &g_u8v), "81 09 04 69 FF");
    EXPECT(VISCA_get_continous_zoompos_reply_interval(&iface, &cam, &g_u16v), "81 09 04 6A FF");
    EXPECT(VISCA_inquiry_block_lens_ctrl(&iface, &cam), "81 09 7E 7E 00 FF");
    EXPECT(VISCA_get_slow_shutter_auto(&iface, &cam, &g_u8v), "81 09 04 5A FF");
    EXPECT(VISCA_get_spot_ae_param(&iface, &cam, &g_u8v, &g_u8v2, &g_u8v, &g_u8v2), "81 09 05 6A 00 FF");
    EXPECT(VISCA_get_aperture_value(&iface, &cam, &g_u16v), "81 09 04 42 FF");
    EXPECT(VISCA_get_nr_value(&iface, &cam, &g_u16v), "81 09 04 53 FF");
    EXPECT(VISCA_get_temperature(&iface, &cam, &g_i8v), "81 09 04 68 FF");
    EXPECT(VISCA_get_display(&iface, &cam, &g_u8v), "81 09 04 15 FF");
    EXPECT(VISCA_get_picture_effect(&iface, &cam, &g_u8v), "81 09 04 63 FF");
    EXPECT(VISCA_get_id(&iface, &cam, &g_u16v), "81 09 04 22 FF");
    EXPECT(VISCA_get_register(&iface, &cam, 0x12, &g_u8v), "81 09 04 24 12 FF");
    EXPECT(VISCA_get_contrast(&iface, &cam, &g_u8v), "81 09 05 5D FF");
    EXPECT(VISCA_inquiry_block_cam_ctrl(&iface, &cam), "81 09 7E 7E 01 FF");

}

int main()
{
    RUN(test_visca_packets);
    RUN(test_ev9500_wrapper);
    REPORT_AND_RETURN();
}
