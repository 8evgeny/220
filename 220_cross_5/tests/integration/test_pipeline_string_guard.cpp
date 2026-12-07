// Строка GStreamer-пайплайна собирается локальной QString внутри
// GST_Wrapper::run_GST_StreamMPEG_TS(): отдельной чистой функции для неё нет.
// gst_parse_launch() требует MPP/v4l2 и под qemu-user не работает, поэтому здесь
// только статический guard: три поддерживаемых плагина и точка сборки графа.
// Динамическое покрытие строки пайплайна честно описано в TEST_MATRIX.md как пробел.
#include "test_harness.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#ifndef GOEN220_SRC_APP_DIR
#define GOEN220_SRC_APP_DIR "."
#endif

namespace {

bool readWholeFile(const std::string &path, std::string &out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

static void expectContains(const std::string &text, const char *needle)
{
    ::itest::checkValue(text.find(needle) != std::string::npos,
                        std::string("gst_wrapper.cpp contains '") + needle + "'",
                        text.find(needle) != std::string::npos ? std::string("found")
                                                               : std::string("MISSING"),
                        "found", __FILE__, __LINE__);
}

} // namespace

void test_pipeline_string_guard()
{
    const std::string src = std::string(GOEN220_SRC_APP_DIR) + "/gst_wrapper.cpp";
    std::string text;
    ICHECK(readWholeFile(src, text));
    if (text.empty()) return;

    expectContains(text, "gst_parse_launch");
    expectContains(text, "mpph265enc");
    expectContains(text, "x265enc");
    expectContains(text, "openh264enc");
    expectContains(text, "mpeg_ts_encoder_plugin");
    // x265enc не принимает NV12 — в его ветке должен быть videoconvert в I420.
    expectContains(text, "video/x-raw");
    expectContains(text, "format=I420");
}
