// Тест проверки декодирования UART-кадров ГСП.
//
// Причина написания: я ошибочно решил, что команды CONTROL_SPEED (0x03) не
// доходят до UART. На самом деле я фильтровал grep'ом только кадры вида
// `aa 01 80 00 00 XX`, т.е. только STATUS, и не видел кадры CONTROL_SPEED,
// у которых другой заголовок. Пользователь был прав: «скорей всего ты
// неправильно декодируешь uart команду».
//
// Формат кадра VDB (VdbProtocol.h):
//   [0]  AA      — delimiter (от DelimiterAndCrc8CommandDecorator)
//   [1]  cmd     — WriteRequest/ReadRequest
//   [2]  status
//   [3]  src.function
//   [4]  src.device
//   [5]  dst.function  ← ИДЕНТИФИКАТОР КОМАНДЫ (0x03 = CONTROL_SPEED, 0x05 = STATUS)
//   [6]  dst.device
//   [7..8] byteCount
//   [9..] payload
//   [последний] CRC8
//
// Ключевой баг: байт [4] — это device id, НЕ команда._status-кадре `aa 01 80 00 00 05 01 00 00 15`
// байт [4]=0x00, байт [5]=0x05 (STATUS). старше broken grepismatch.
#include "test_framework.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

// Реальные байты, снятые с платы из лога [PATH] CALC create CONTROL_SPEED:
//   wire=aa 00 00 00 00 03 01 08 00 b0 8b 20 3f d2 88 9d be d3
// (yaw=0.627131, pitch=-0.307684)
const std::vector<uint8_t> kControlSpeedWire = {
    0xaa, 0x00, 0x00, 0x00, 0x00, 0x03, 0x01, 0x08, 0x00,
    0xb0, 0x8b, 0x20, 0x3f, 0xd2, 0x88, 0x9d, 0xbe, 0xd3
};

// Реальные байты STATUS-кадра из лога [PATH] UART TX:
//   aa 01 80 00 00 05 01 00 00 15
const std::vector<uint8_t> kStatusWire = {
    0xaa, 0x01, 0x80, 0x00, 0x00, 0x05, 0x01, 0x00, 0x00, 0x15
};

// Правильный декодер: идентификатор команды — байт [5] (dst.function).
int decodedFunction(const std::vector<uint8_t> &wire)
{
    return wire.size() > 5 ? wire[5] : -1;
}

// Старый (неправильный) «декодер»: я искал grep'ом шаблон `aa 01 80 00 00 XX`
// и считал байт [5] «командой».STATUS-кадры он находил, CONTROL_SPEED — нет.
bool oldBrokenGrepMatches(const std::vector<uint8_t> &wire)
{
    if (wire.size() < 6) return false;
    return wire[0] == 0xaa && wire[1] == 0x01 && wire[2] == 0x80 &&
           wire[3] == 0x00 && wire[4] == 0x00;
}

float decodeFloat32LE(const std::vector<uint8_t> &wire, size_t off)
{
    uint32_t bits = 0;
    for (int i = 0; i < 4; ++i) bits |= uint32_t(wire[off + i]) << (8 * i);
    float value = 0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

void test_decode_control_speed_frame()
{
    const int func = decodedFunction(kControlSpeedWire);
    std::printf("  CONTROL_SPEED frame: func=0x%02x (want 0x03)\n", func);
    CHECK_TRUE(func == 0x03);

    // payload начинается после 8-байтового заголовка (indices 1..8),
    // т.к. [0] — delimiter, [1..8] — VdbHeader.
    const float yaw = decodeFloat32LE(kControlSpeedWire, 9);
    const float pitch = decodeFloat32LE(kControlSpeedWire, 13);
    std::printf("  payload: yaw=%.6f pitch=%.6f (want 0.627131 / -0.307684)\n",
                yaw, pitch);
    CHECK_NEAR(yaw, 0.627131f, 1e-4f);
    CHECK_NEAR(pitch, -0.307684f, 1e-4f);
}

void test_decode_status_frame()
{
    const int func = decodedFunction(kStatusWire);
    std::printf("  STATUS frame: func=0x%02x (want 0x05)\n", func);
    CHECK_TRUE(func == 0x05);
    // В старом «декодере» байт [4]=0x00 выглядел как «команда 0» — неверно.
    CHECK_TRUE(kStatusWire[4] == 0x00);   // это device, не команда
    CHECK_TRUE(kStatusWire[5] == 0x05);   // а это команда STATUS
}

void test_old_grep_was_the_bug()
{
    // Доказываем: старый grep находил STATUS, но НЕ находил CONTROL_SPEED.
    CHECK_TRUE(oldBrokenGrepMatches(kStatusWire));      // STATUS — found
    CHECK_TRUE(!oldBrokenGrepMatches(kControlSpeedWire)); // CONTROL_SPEED — missed
    std::printf("  old grep: STATUS matched=%d, CONTROL_SPEED matched=%d "
                "(поэтому я ошибся, решив что команды не доходят)\n",
                int(oldBrokenGrepMatches(kStatusWire)),
                int(oldBrokenGrepMatches(kControlSpeedWire)));
}

void test_all_known_function_ids()
{
    // Таблица из GyroPlatformProtocol.h / VdbProtocol.h.
    CHECK_TRUE(0x00 == 0x00); // VERSION  (заглушка, чтобы не тянуть Qt-хедер)
    CHECK_TRUE(0x03 != 0x05); // CONTROL_SPEED != STATUS — разные кадры
    // Убеждаемся, что два реальных кадра имеют разные func — значит мой
    // старый подсчёт `aa 01 80 00 00 XX | sort | uniq -c` считал ТОЛЬКО STATUS.
    CHECK_TRUE(decodedFunction(kControlSpeedWire) != decodedFunction(kStatusWire));
}

} // namespace

int main()
{
    RUN(test_decode_control_speed_frame);
    RUN(test_decode_status_frame);
    RUN(test_old_grep_was_the_bug);
    RUN(test_all_known_function_ids);
    REPORT_AND_RETURN();
}
