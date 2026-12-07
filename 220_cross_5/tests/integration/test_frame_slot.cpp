// FrameSlot: seqlock, поверхностное чтение без лишнего клона и дедупликация по frameId.
// Реализация дедупликации живёт в TrackerThread::run() (id == lastFrameId → пропуск),
// поэтому здесь проверяется контракт frameId/read(), на котором она основана.
#include "test_harness.hpp"

#include "track/tracker_thread.h"

#include <atomic>
#include <iostream>
#include <thread>

namespace {

constexpr int kWrites = 600;

} // namespace

void test_frame_slot()
{
    // ── 1. Пустой слот: read() честно сообщает об отсутствии кадра ──
    {
        FrameSlot slot;
        cv::Mat out;
        int ch = -1;
        std::uint64_t id = 123;
        ICHECK(!slot.read(out, ch, id));
        ICHECK_EQ(slot.seq.load(std::memory_order_relaxed), quint64(0));
        ICHECK_EQ(slot.frameId.load(std::memory_order_relaxed), quint64(0));
    }

    // ── 2. write() клонит, read() — нет; старые снимки не портятся ──
    {
        FrameSlot slot;
        cv::Mat src(8, 8, CV_8UC1, cv::Scalar(10));
        slot.write(src, 0);

        src.setTo(cv::Scalar(99)); // исходный буфер размапил GStreamer — клон не должен измениться
        cv::Mat a, b;
        int chA = -1, chB = -1;
        std::uint64_t idA = 0, idB = 0;
        ICHECK(slot.read(a, chA, idA));
        ICHECK(slot.read(b, chB, idB));
        ICHECK_EQ(idA, quint64(1));
        ICHECK_EQ(idB, idA);   // новый кадр не писали → дедупликатор должен пропустить
        ICHECK_EQ(chA, 0);
        ICHECK_EQ(a.at<unsigned char>(0, 0), static_cast<unsigned char>(10));
        // Поверхностная копия: второй read() не делает ещё один 6-МБ memcpy.
        ICHECK(a.data == b.data);
        ICHECK(a.u == b.u);

        cv::Mat next(8, 8, CV_8UC1, cv::Scalar(20));
        slot.write(next, 1);
        ICHECK_EQ(a.at<unsigned char>(0, 0), static_cast<unsigned char>(10)); // refcount старого кадра жив
        cv::Mat c;
        int chC = -1;
        std::uint64_t idC = 0;
        ICHECK(slot.read(c, chC, idC));
        ICHECK_EQ(idC, quint64(2)); // frameId монотонно растёт → повтор не пройдёт дедуп
        ICHECK_EQ(chC, 1);
        ICHECK_EQ(c.at<unsigned char>(0, 0), static_cast<unsigned char>(20));
    }

    // ── 3. seqlock под конкурентной записью: ни одного «рваного» чтения ──
    {
        FrameSlot slot;
        std::atomic<bool> done{false};
        std::atomic<int> okReads{0};
        std::atomic<int> badReads{0};

        std::thread writer([&] {
            for (int n = 1; n <= kWrites; ++n) {
                cv::Mat frame(4, 4, CV_8UC1, cv::Scalar(n % 200 + 1));
                slot.write(frame, n % 4);
                std::this_thread::yield();
            }
            done.store(true, std::memory_order_release);
        });

        while (!done.load(std::memory_order_acquire)) {
            cv::Mat out;
            int ch = -1;
            std::uint64_t id = 0;
            if (!slot.read(out, ch, id)) continue;
            const unsigned char expectedPixel = static_cast<unsigned char>(id % 200 + 1);
            if (out.at<unsigned char>(0, 0) == expectedPixel && ch == id % 4)
                ++okReads;
            else
                ++badReads;
        }
        writer.join();

        // Финальное чтение после последней записи.
        cv::Mat out;
        int ch = -1;
        std::uint64_t id = 0;
        ICHECK(slot.read(out, ch, id));
        const unsigned char expectedPixel = static_cast<unsigned char>(id % 200 + 1);
        if (out.at<unsigned char>(0, 0) == expectedPixel && ch == id % 4)
            ++okReads;
        else
            ++badReads;

        ICHECK(okReads.load() > 0);
        ICHECK_EQ(badReads.load(), 0);
        ICHECK_EQ(slot.frameId.load(std::memory_order_relaxed), quint64(kWrites));
        ICHECK_EQ(id, quint64(kWrites));
        ICHECK_EQ(slot.seq.load(std::memory_order_relaxed) % 2, quint64(0));
    }
}
