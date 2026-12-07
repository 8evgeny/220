// ═══════════════════════════════════════════════════════════════════════════
//  Тесты модуля ts_ring_buffer (SPSC-кольцо MPEG-TS с drop-oldest по 188B).
//
//  Покрываемое:
//   1. init: округление capacity вверх до 188, сброс счётчиков
//   2. write/read: FIFO-порядок, целостность паттерна
//   3. read: округление вниз до 188; 0 если данных < пакета; maxWant<188 → 0
//   4. write: отказ при len > capacity; false при null/0
//   5. Переполнение: drop самых СТАРЫХ пакетов, счётчик, выравнивание
//   6. Wrap-around: корректность через конец буфера
//   7. clear: обнуление данных при живом capacity
//   8. waitData: мгновенный возврат при наличии; timeout при пустоте
//   9. requestStop: пробуждение ждущего; resetStop: возобновление работы
//  10. SPSC-стресс: 2 потока, 20000 пакетов — порядок, выравнивание,
//      received + dropped == sent, никаких corrupt-байт
//
//  Паттерн пакета: для пакета с номером seq байт[i] = (seq*31 + i) & 0xFF —
//  позволяет проверить и порядок, и отсутствие сдвигов относительно границ.
//  Паттерн пакета: байты [0..3] — номер seq (LE), байты [4..187] —
//  (seq*31 + i) & 0xFF: порядок, отсутствие сдвигов и однозначная
//  идентификация пакета после массовых дропов.
// ═══════════════════════════════════════════════════════════════════════════

#include "ts_ring_buffer.h"
#include "../test_framework.h"

#include <thread>
#include <vector>
#include <chrono>
#include <atomic>

static constexpr std::size_t TS = TsRingBuffer::TS_PKT;   // 188

static void fillPacketAt(uint8_t *p, uint32_t seq)
{
    p[0] = static_cast<uint8_t>(seq & 0xFF);
    p[1] = static_cast<uint8_t>((seq >> 8) & 0xFF);
    p[2] = static_cast<uint8_t>((seq >> 16) & 0xFF);
    p[3] = static_cast<uint8_t>((seq >> 24) & 0xFF);
    for (std::size_t i = 4; i < TS; ++i)
        p[i] = static_cast<uint8_t>((seq * 31u + i) & 0xFFu);
}

static bool checkPacket(const uint8_t *p, uint32_t seq)
{
    const uint32_t got = static_cast<uint32_t>(p[0])
                       | (static_cast<uint32_t>(p[1]) << 8)
                       | (static_cast<uint32_t>(p[2]) << 16)
                       | (static_cast<uint32_t>(p[3]) << 24);
    if (got != seq) return false;
    for (std::size_t i = 4; i < TS; ++i)
        if (p[i] != static_cast<uint8_t>((seq * 31u + i) & 0xFFu))
            return false;
    return true;
}

static uint32_t packetSeq(const uint8_t *p)
{
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

// ─── 1. init ────────────────────────────────────────────────────────────────
static void test_init()
{
    TsRingBuffer rb;
    rb.init(1000);                                  // → 5·188 = 940
    CHECK_EQ(rb.availableBytes(), 0);
    CHECK_TRUE(!rb.hasData());
    CHECK_EQ(rb.droppedPackets(), 0);

    // повторный init очищает данные
    std::vector<uint8_t> pkt(TS);
    fillPacketAt(pkt.data(), 7);
    rb.write(pkt.data(), TS);
    CHECK_EQ(rb.availableBytes(), static_cast<long long>(TS));
    rb.init(1000);
    CHECK_EQ(rb.availableBytes(), 0);
}

// ─── 2. write/read FIFO ─────────────────────────────────────────────────────
static void test_fifo_order()
{
    TsRingBuffer rb;
    rb.init(TS * 10);

    std::vector<uint8_t> pkt(TS);
    for (uint32_t s = 0; s < 5; ++s) { fillPacketAt(pkt.data(), s); rb.write(pkt.data(), TS); }
    CHECK_EQ(rb.availableBytes(), static_cast<long long>(TS * 5));
    CHECK_TRUE(rb.hasData());

    std::vector<uint8_t> out(TS * 5);
    const std::size_t n = rb.read(out.data(), out.size());
    CHECK_EQ(n, TS * 5);
    for (uint32_t s = 0; s < 5; ++s)
        CHECK_TRUE(checkPacket(out.data() + s * TS, s));
    CHECK_EQ(rb.availableBytes(), 0);
}

// ─── 3. read: округления и отказы ───────────────────────────────────────────
static void test_read_rounding()
{
    TsRingBuffer rb;
    rb.init(TS * 10);

    std::vector<uint8_t> out(TS * 4);
    CHECK_EQ(rb.read(out.data(), out.size()), 0);        // пусто
    CHECK_EQ(rb.read(out.data(), TS - 1), 0);            // maxWant < 188

    std::vector<uint8_t> pkt(TS);
    for (uint32_t s = 0; s < 3; ++s) { fillPacketAt(pkt.data(), s); rb.write(pkt.data(), TS); }

    // maxWant не кратно 188 → отдаёт вниз до границы пакета
    CHECK_EQ(rb.read(out.data(), TS * 2 + 100), static_cast<long long>(TS * 2));
    CHECK_EQ(rb.availableBytes(), static_cast<long long>(TS));
    CHECK_TRUE(checkPacket(out.data(), 0));
    CHECK_TRUE(checkPacket(out.data() + TS, 1));

    CHECK_EQ(rb.read(out.data(), 500), static_cast<long long>(TS));   // min(500,188)→188
    CHECK_EQ(rb.availableBytes(), 0);
}

// ─── 4. write: отказы ───────────────────────────────────────────────────────
static void test_write_reject()
{
    TsRingBuffer rb;
    rb.init(TS * 2);

    CHECK_TRUE(!rb.write(nullptr, TS));
    std::vector<uint8_t> pkt(TS);
    CHECK_TRUE(!rb.write(pkt.data(), 0));

    std::vector<uint8_t> big(TS * 3, 0xAA);
    CHECK_TRUE(!rb.write(big.data(), big.size()));   // больше всего кольца
    CHECK_EQ(rb.availableBytes(), 0);                // и не испортил кольцо

    // буфер ровно capacity — проходит
    std::vector<uint8_t> full(TS * 2, 0x55);
    CHECK_TRUE(rb.write(full.data(), full.size()));
    CHECK_EQ(rb.availableBytes(), static_cast<long long>(TS * 2));
}

// ─── 5. Переполнение: drop-oldest, выравнивание ─────────────────────────────
static void test_overflow_drop_oldest()
{
    TsRingBuffer rb;
    rb.init(TS * 4);

    std::vector<uint8_t> pkt(TS);
    for (uint32_t s = 0; s < 4; ++s) { fillPacketAt(pkt.data(), s); rb.write(pkt.data(), TS); }

    // 5-й пакет: должен выпасть самый старый (seq 0)
    fillPacketAt(pkt.data(), 4);
    CHECK_TRUE(rb.write(pkt.data(), TS));
    CHECK_EQ(rb.availableBytes(), static_cast<long long>(TS * 4));
    CHECK_EQ(rb.droppedPackets(), 1);

    std::vector<uint8_t> out(TS * 4);
    CHECK_EQ(rb.read(out.data(), out.size()), static_cast<long long>(TS * 4));
    for (uint32_t s = 1; s < 5; ++s)                 // seq 1..4, выровнено
        CHECK_TRUE(checkPacket(out.data() + (s - 1) * TS, s));

    // серия дропов: 10 записей в кольцо на 4 пакета
    rb.init(TS * 4);
    for (uint32_t s = 10; s < 20; ++s) { fillPacketAt(pkt.data(), s); rb.write(pkt.data(), TS); }
    CHECK_EQ(rb.droppedPackets(), 6);                // 10 − 4 в кольце
    CHECK_EQ(rb.availableBytes(), static_cast<long long>(TS * 4));
    CHECK_EQ(rb.read(out.data(), out.size()), static_cast<long long>(TS * 4));
    for (uint32_t s = 16; s < 20; ++s)               // остались последние 4
        CHECK_TRUE(checkPacket(out.data() + (s - 16) * TS, s));
}

// ─── 6. Wrap-around ─────────────────────────────────────────────────────────
static void test_wraparound()
{
    TsRingBuffer rb;
    rb.init(TS * 2);

    std::vector<uint8_t> pkt(TS), out(TS * 2);
    fillPacketAt(pkt.data(), 0); rb.write(pkt.data(), TS);
    CHECK_EQ(rb.read(out.data(), TS), static_cast<long long>(TS));   // head=188

    // следующие две записи переезжают через конец буфера
    fillPacketAt(pkt.data(), 1); rb.write(pkt.data(), TS);   // в хвост
    fillPacketAt(pkt.data(), 2); rb.write(pkt.data(), TS);   // wrap в начало
    CHECK_EQ(rb.read(out.data(), out.size()), static_cast<long long>(TS * 2));
    CHECK_TRUE(checkPacket(out.data(), 1));
    CHECK_TRUE(checkPacket(out.data() + TS, 2));

    // мультипакетная запись через границу
    rb.init(TS * 4);
    std::vector<uint8_t> out3(TS * 3);
    std::vector<uint8_t> two(TS * 2);
    fillPacketAt(two.data(), 3); fillPacketAt(two.data() + TS, 4);
    rb.write(two.data(), two.size());               // tail=0 → без wrap
    // сдвигаем head в конец и пишем через границу
    CHECK_EQ(rb.read(out3.data(), TS * 3), static_cast<long long>(TS * 2));
    fillPacketAt(pkt.data(), 5); rb.write(pkt.data(), TS);   // head=376: 1 пакет в хвост
    std::vector<uint8_t> big(TS * 2);
    fillPacketAt(big.data(), 6); fillPacketAt(big.data() + TS, 7);
    rb.write(big.data(), big.size());               // wrap
    CHECK_EQ(rb.read(out3.data(), TS * 3), static_cast<long long>(TS * 3));
    CHECK_TRUE(checkPacket(out3.data(), 5));
    CHECK_TRUE(checkPacket(out3.data() + TS, 6));
    CHECK_TRUE(checkPacket(out3.data() + TS * 2, 7));
}

// ─── 7. clear ───────────────────────────────────────────────────────────────
static void test_clear()
{
    TsRingBuffer rb;
    rb.init(TS * 4);
    std::vector<uint8_t> pkt(TS), out(TS * 4);
    for (uint32_t s = 0; s < 3; ++s) { fillPacketAt(pkt.data(), s); rb.write(pkt.data(), TS); }

    rb.clear();
    CHECK_EQ(rb.availableBytes(), 0);
    CHECK_TRUE(!rb.hasData());
    CHECK_EQ(rb.read(out.data(), out.size()), 0);

    // кольцо живо: новые данные читаются с нуля
    fillPacketAt(pkt.data(), 9); rb.write(pkt.data(), TS);
    CHECK_EQ(rb.read(out.data(), TS), static_cast<long long>(TS));
    CHECK_TRUE(checkPacket(out.data(), 9));
}

// ─── 8/9. waitData / requestStop / resetStop ────────────────────────────────
static void test_wait_stop()
{
    using clock = std::chrono::steady_clock;

    TsRingBuffer rb;
    rb.init(TS * 4);

    // timeout на пустом кольце: возврат по таймауту, данных нет
    auto t0 = clock::now();
    rb.waitData(60);
    auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
    CHECK_TRUE(dt >= 40);
    CHECK_TRUE(dt < 500);
    CHECK_TRUE(!rb.hasData());

    // данные есть → мгновенно
    std::vector<uint8_t> pkt(TS);
    fillPacketAt(pkt.data(), 1); rb.write(pkt.data(), TS);
    t0 = clock::now();
    rb.waitData(1000);
    dt = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
    CHECK_TRUE(dt < 50);
    CHECK_TRUE(rb.hasData());

    // writer из другого потока будит ожидающего
    rb.clear();
    std::thread writer([&rb] {
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
        std::vector<uint8_t> p(TS);
        fillPacketAt(p.data(), 2);
        rb.write(p.data(), TS);
    });
    t0 = clock::now();
    rb.waitData(2000);
    dt = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
    writer.join();
    CHECK_TRUE(rb.hasData());
    CHECK_TRUE(dt >= 30 && dt < 1500);

    // requestStop будит бессрочно ждущего
    rb.clear();
    std::thread stopper([&rb] {
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
        rb.requestStop();
    });
    rb.waitData(-1);                                 // без stop — вечно
    stopper.join();
    CHECK_TRUE(true);                                // дожились: пробудился

    // resetStop + данные → waitData снова работает штатно
    rb.resetStop();
    fillPacketAt(pkt.data(), 3); rb.write(pkt.data(), TS);
    rb.waitData(1000);
    CHECK_TRUE(rb.hasData());
}

// ─── 10. SPSC-стресс ────────────────────────────────────────────────────────
static void test_spsc_stress()
{
    constexpr uint32_t N        = 20000;
    constexpr std::size_t CAP   = TS * 4;           // маленький + медленный consumer ⇒ дропы гарантированы

    TsRingBuffer rb;
    rb.init(CAP);

    std::atomic<bool> producerDone{false};

    std::thread producer([&] {
        std::vector<uint8_t> pkt(TS);
        for (uint32_t s = 0; s < N; ++s) {
            fillPacketAt(pkt.data(), s);
            rb.write(pkt.data(), TS);               // никогда не блокируется
        }
        producerDone.store(true);
    });

    // consumer: декодируем seq из пакета, проверяем монотонность (дыры от drop
    // допустимы, порядок — нет) и целостность паттерна
    std::vector<uint8_t> chunk(TS * 8);
    uint32_t prevSeq   = 0;
    uint64_t received  = 0;
    bool     orderOk   = true;
    bool     patternOk = true;

    while (true) {
        const std::size_t n = rb.read(chunk.data(), chunk.size());
        if (n == 0) {
            if (producerDone.load() && !rb.hasData())
                break;
            rb.waitData(20);
            continue;
        }
        CHECK_EQ(n % TS, 0);                        // всегда целые пакеты
        for (std::size_t off = 0; off < n; off += TS) {
            const uint8_t *p = chunk.data() + off;
            const uint32_t seq = packetSeq(p);
            if (!checkPacket(p, seq)) patternOk = false;
            if (received != 0 && seq <= prevSeq) orderOk = false;
            prevSeq = seq;
            ++received;
        }
    }
    producer.join();

    const long long dropped = rb.droppedPackets();
    CHECK_TRUE(orderOk);
    CHECK_TRUE(patternOk);
    CHECK_EQ(static_cast<long long>(received) + dropped, N);   // ни байта потеряно/дублировано мимо учёта
    CHECK_TRUE(dropped > 0);                                    // кольцо было маленьким — дропы были
}

int main()
{
    std::puts("═══ TsRingBuffer: unit + stress tests ═══");
    RUN(test_init);
    RUN(test_fifo_order);
    RUN(test_read_rounding);
    RUN(test_write_reject);
    RUN(test_overflow_drop_oldest);
    RUN(test_wraparound);
    RUN(test_clear);
    RUN(test_wait_stop);
    RUN(test_spsc_stress);
    REPORT_AND_RETURN();
}
