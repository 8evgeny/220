// CRC7 протокола дальномера (полином 0x89).
#include "crc7.h"

namespace {
struct Crc7Table {
    uint8_t entry[256];

    Crc7Table()

    {
        const uint8_t poly = 0x89;

        for (int i = 0; i < 256; ++i) {
            uint8_t v = (i & 0x80) ? static_cast<uint8_t>(i ^ poly) : static_cast<uint8_t>(i);

            for (int j = 1; j < 8; ++j) {
                v = static_cast<uint8_t>(v << 1);

                if (v & 0x80)
                    v ^= poly;
            }
            entry[i] = v;
        }
    }
};
}

uint8_t crc7(const QByteArray &data)
{
    static const Crc7Table table;
    uint8_t crc = 0;

    for (char ch : data) {
        const uint8_t byte = static_cast<uint8_t>(ch);
        crc = table.entry[((crc << 1) ^ byte) & 0xFF];
    }
    return crc;
}
