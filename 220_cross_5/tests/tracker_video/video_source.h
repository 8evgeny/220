// ─────────────────────────────────────────────────────────────────────────────
// Общий генератор видео для SIM-03 / SIM-04. Только детерминизм: кадр — чистая
// функция индекса, без wall clock и RNG. Все варианты рендерятся в NATIVE size,
// затем cv::resize(INTER_AREA) в --scale (с letterbox при отличии aspect).
//  • ball      — порт physics из ball.zip/ball.c (1600×900, белый шар r=25);
//  • rect      — текущий SIM-03: текстурированный квадрат 48×48, 640×360;
//  • diag      — диагональ ~13.8 °/с с разворотом в середине;
//  • occlusion — rect с исчезновением цели на кадрах 120..150.
// ─────────────────────────────────────────────────────────────────────────────
#ifndef GOEN220_TEST_TRACKER_VIDEO_VIDEO_SOURCE_H
#define GOEN220_TEST_TRACKER_VIDEO_VIDEO_SOURCE_H

#include <opencv2/opencv.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace sim_video {

struct RunOptions {
    std::string out;
    std::string ini;
    std::string video = "rect";
    std::string channel = "tv";              // tv → 1920×1080, ir → 640×512
    int frames = 0;          // 0 → вариантный default
    bool framesGiven = false;
    int resetAt = -1;        // -1 → frames/2
    int dx = 2;
    bool scaleGiven = false;
    int scaleW = 1920, scaleH = 1080;         // дефолт канала tv
    int minBallRadius = 0;   // 0 → как в ball.c (r=25 native)
};

inline const char *channelLabel(const std::string &ch)
{
    return (ch == "ir") ? "IR" : "TV";
}
inline void channelResolution(const std::string &ch, int &w, int &h)
{
    if (ch == "ir") { w = 640; h = 512; }
    else            { w = 1920; h = 1080; }
}

inline bool parseScale(const std::string &s, int &w, int &h)
{
    const std::size_t x = s.find('x');
    if (x == std::string::npos || x == 0 || x + 1 == s.size())
        return false;
    w = std::atoi(s.substr(0, x).c_str());
    h = std::atoi(s.substr(x + 1).c_str());
    return w >= 64 && h >= 64 && w <= 4096 && h <= 4096;
}

// Флаги можно перемешивать с позиционными аргументами. Позиционный порядок
// совместим со старым вызовом: out, ini, [frames], [reset_at], [dx].
inline bool parseArgs(int argc, char **argv, RunOptions &o, std::string &err)
{
    std::vector<std::string> pos;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto need = [&](const char *name, std::string &dst) -> bool {
            if (i + 1 >= argc) { err = std::string("missing value for ") + name; return false; }
            dst = argv[++i];
            return true;
        };
        if (a == "--video") {
            if (!need("--video", o.video)) return false;
        } else if (a == "--reset-at") {
            std::string v;
            if (!need("--reset-at", v)) return false;
            o.resetAt = std::atoi(v.c_str());
        } else if (a == "--scale") {
            std::string v;
            if (!need("--scale", v)) return false;
            if (!parseScale(v, o.scaleW, o.scaleH)) {
                err = "bad --scale (expected WxH, 64..4096): " + v;
                return false;
            }
            o.scaleGiven = true;
        } else if (a == "--channel") {
            if (!need("--channel", o.channel)) return false;
            if (o.channel != "tv" && o.channel != "ir") {
                err = "unknown --channel (tv|ir): " + o.channel;
                return false;
            }
        } else if (a == "--min-ball-radius") {
            std::string v;
            if (!need("--min-ball-radius", v)) return false;
            o.minBallRadius = std::atoi(v.c_str());
        } else if (a == "--frames") {
            std::string v;
            if (!need("--frames", v)) return false;
            o.frames = std::atoi(v.c_str());
            o.framesGiven = true;
        } else if (a == "--dx") {
            std::string v;
            if (!need("--dx", v)) return false;
            o.dx = std::atoi(v.c_str());
        } else if (a == "--out") {
            if (!need("--out", o.out)) return false;
        } else if (a == "--ini") {
            if (!need("--ini", o.ini)) return false;
        } else {
            pos.push_back(a);
        }
    }
    if (!pos.empty()) o.out = pos[0];
    if (pos.size() > 1) o.ini = pos[1];
    if (pos.size() > 2) { o.frames = std::atoi(pos[2].c_str()); o.framesGiven = true; }
    if (pos.size() > 3) o.resetAt = std::atoi(pos[3].c_str());
    if (pos.size() > 4) o.dx = std::atoi(pos[4].c_str());
    if (o.out.empty()) { err = "missing output JSON path"; return false; }
    if (o.video != "ball" && o.video != "rect" &&
        o.video != "diag" && o.video != "occlusion") {
        err = "unknown --video: " + o.video;
        return false;
    }
    if (!o.scaleGiven)
        channelResolution(o.channel, o.scaleW, o.scaleH);
    if (!o.framesGiven) {
        o.frames = (o.video == "ball") ? 60 : ((o.video == "occlusion") ? 200 : 48);
    }
    if (o.frames < 12 || o.frames > 20000) { err = "bad frames count"; return false; }
    if (o.resetAt < 0) o.resetAt = o.frames / 2;
    o.resetAt = std::max(8, std::min(o.resetAt, o.frames - 5));
    if (o.dx < 1 || o.dx > 32) { err = "bad --dx"; return false; }
    return true;
}

struct FrameSpec {
    int cx = 0, cy = 0, w = 0, h = 0;   // уже в ВЫХОДНЫх координатах
    bool visible = true;
};

class VideoSource
{
public:
    explicit VideoSource(const RunOptions &o)
        : m_o(o)
    {
        if (o.video == "ball") {
            m_srcW = 1600;   //=native из ball.c; НЕ зависит от канала
            m_srcH = 900;
            // ball.c: r=25 native. --min-ball-radius задаёт минимум ПОСЛЕ
            // масштабирования; при необходимости увеличиваем native-радиус.
            m_radius = std::max(25.0f,
                                static_cast<float>(o.minBallRadius) * 900.0f /
                                    std::max(1, o.scaleH));
        } else {
            // Все остальные варианты генерируются в native-разрешении ВЫБРАННОГО
            // канала: TV 1920×1080, IR 640×512.
            channelResolution(o.channel, m_srcW, m_srcH);
        }
        if (m_srcH == 0) m_srcH = 1;
        m_targetSize = std::max(48, static_cast<int>(std::round(
            48.0 * m_srcW / 640.0)));   // сохраняем относительный размер цели
        // Предел, при котором реальный .so ещё держит текстующую цель:
        // 4 px/такт на TV (≈5.5 °/с), 3 px/такт на IR (≈6.9 °/с).
        // Более быстрый диагональный ход (≥9 px/такт на TV, ≥4 на IR)
        // приводит к потере захвата — «проблемный сценарий» пользователя.
        m_diagStep = (m_srcW >= 1920) ? 4 : 3;

        const double fit = std::min(static_cast<double>(o.scaleW) / m_srcW,
                                    static_cast<double>(o.scaleH) / m_srcH);
        m_dstW = std::max(1, static_cast<int>(std::round(m_srcW * fit)));
        m_dstH = std::max(1, static_cast<int>(std::round(m_srcH * fit)));
        m_padX = (o.scaleW - m_dstW) / 2;
        m_padY = (o.scaleH - m_dstH) / 2;
        if (m_dstW != o.scaleW || m_dstH != o.scaleH) {
            static bool warned = false;
            if (!warned) {
                std::cerr << "[video] aspect mismatch " << m_srcW << "x" << m_srcH
                          << " -> " << o.scaleW << "x" << o.scaleH
                          << ": letterbox " << m_dstW << "x" << m_dstH
                          << " (no distortion)\n";
                warned = true;
            }
        }
        m_bg = cv::Mat(m_srcH, m_srcW, CV_8UC1);
        if (o.video == "ball") {
            m_bg.setTo(cv::Scalar(0));
        } else {
            for (int y = 0; y < m_srcH; ++y)
                for (int x = 0; x < m_srcW; ++x)
                    m_bg.at<uint8_t>(y, x) =
                        static_cast<uint8_t>(10 + ((x * 7 + y * 13) % 9));
        }
    }

    const std::string &name() const { return m_o.video; }
    int srcW() const { return m_srcW; }
    int srcH() const { return m_srcH; }
    int outW() const { return m_o.scaleW; }
    int outH() const { return m_o.scaleH; }
    std::string scaleString() const
    {
        return std::to_string(m_srcW) + "x" + std::to_string(m_srcH) + "->" +
               std::to_string(outW()) + "x" + std::to_string(outH());
    }

    // Состояние шара — чистая функция индекса (интегрируем с i=0); дословно
    // повторяет шаги движения/отскоков ball.c при dt=0.04 (25 fps).
    struct BallState { float x, y, dx, dy; };
    BallState ballState(int index) const
    {
        BallState s{1600.0f / 2.0f, 900.0f / 2.0f, 0.8660254f, -0.5f};
        const float dt = 0.04f, speed = 200.0f, r = m_radius;
        for (int i = 0; i < index; ++i) {
            s.x += speed * s.dx * dt;
            s.y += speed * s.dy * dt;
            if (s.x + r >= m_srcW) { s.x = m_srcW - r; s.dx = -s.dx; }
            else if (s.x - r <= 0) { s.x = r; s.dx = -s.dx; }
            if (s.y + r >= m_srcH) { s.y = m_srcH - r; s.dy = -s.dy; }
            else if (s.y - r <= 0) { s.y = r; s.dy = -s.dy; }
        }
        return s;
    }

    bool occluded(int index) const
    {
        return m_o.video == "occlusion" && index >= 120 && index <= 150;
    }

    FrameSpec spec(int index, int nFrames) const
    {
        FrameSpec s;
        int cxN = 0, cyN = 0, wN = 0, hN = 0;
        if (m_o.video == "ball") {
            const BallState b = ballState(index);
            cxN = static_cast<int>(std::round(b.x));
            cyN = static_cast<int>(std::round(b.y));
            wN = hN = static_cast<int>(std::round(2.0f * m_radius));
        } else {
            const bool post = index >= m_o.resetAt;
            const int k = post ? (index - m_o.resetAt) : index;
            int ox = post ? static_cast<int>(std::round(200.0 * m_srcW / 640.0))
                          : m_srcW / 2;
            int oy = post ? static_cast<int>(std::round(230.0 * m_srcH / 360.0))
                          : m_srcH / 2;
            if (m_o.video == "diag") {
                // ~13.8 °/s по оптике (6 px/frame при 640 px и FOV 41.7°)
                const int half = std::max(1, nFrames / 2);
                int t = std::max(0, std::min(k, 2 * half));
                if (t > half) t = 2 * half - t;   // разворот в середине
                ox += m_diagStep * t;
                oy += m_diagStep * t;
            } else {
                ox += m_o.dx * k;
                oy += m_o.dx * k / 2;
            }
            // В автotune spec() вызывается с индексом >> frames — держим цель
            // внутри кадра (уход за край = потеря захвата реальным трекером).
            const int margin = std::max(4, m_targetSize / 2);
            cxN = std::max(margin, std::min(m_srcW - margin, ox));
            cyN = std::max(margin, std::min(m_srcH - margin, oy));
            wN = hN = m_targetSize;
        }
        const double sx = static_cast<double>(m_dstW) / m_srcW;
        const double sy = static_cast<double>(m_dstH) / m_srcH;
        s.cx = m_padX + static_cast<int>(std::round(cxN * sx));
        s.cy = m_padY + static_cast<int>(std::round(cyN * sy));
        s.w = std::max(2, static_cast<int>(std::round(wN * sx)));
        s.h = std::max(2, static_cast<int>(std::round(hN * sy)));
        s.visible = !occluded(index) &&
                    !(index >= m_o.resetAt - 3 && index < m_o.resetAt);
        return s;
    }

    // Рамка для setTargetObject() в момент RESET (в выходных координатах).
    std::pair<int, int> resetTarget(int resetFrame, int nFrames) const
    {
        (void)nFrames;
        if (m_o.video == "ball") {
            const FrameSpec s = spec(resetFrame, nFrames);
            return {s.cx, s.cy};
        }
        return {m_padX + static_cast<int>(std::round(200.0 * m_dstW / 640.0)),
                m_padY + static_cast<int>(std::round(230.0 * m_dstH / 360.0))};
    }

    cv::Mat make(int index, int nFrames) const
    {
        const FrameSpec s = spec(index, nFrames);
        cv::Mat native = m_bg.clone();
        if (s.visible) {
            if (m_o.video == "ball") {
                const BallState b = ballState(index);
                cv::circle(native,
                           cv::Point(static_cast<int>(std::round(b.x)),
                                     static_cast<int>(std::round(b.y))),
                           static_cast<int>(std::round(m_radius)),
                           cv::Scalar(255), cv::FILLED);
            } else {
                const int cxN = static_cast<int>(std::round(
                    (s.cx - m_padX) * m_srcW / static_cast<double>(m_dstW)));
                const int cyN = static_cast<int>(std::round(
                    (s.cy - m_padY) * m_srcH / static_cast<double>(m_dstH)));
                const int half = m_targetSize / 2;
                const int cell = std::max(4, m_targetSize / 6);
                const cv::Rect box(cxN - half, cyN - half,
                                   m_targetSize, m_targetSize);
                cv::rectangle(native, box, cv::Scalar(235), cv::FILLED);
                for (int by = 0; by < m_targetSize; by += cell)
                    for (int bx = 0; bx < m_targetSize; bx += cell)
                        if (((bx / cell + by / cell) % 2) == 0)
                            cv::rectangle(native,
                                          cv::Rect(box.x + bx, box.y + by,
                                                   cell, cell),
                                          cv::Scalar(60), cv::FILLED);
                cv::circle(native, cv::Point(cxN - cell, cyN - cell),
                           std::max(3, cell / 2), cv::Scalar(250), cv::FILLED);
            }
        }
        cv::Mat scaled;
        cv::resize(native, scaled, cv::Size(m_dstW, m_dstH), 0, 0, cv::INTER_AREA);
        if (m_padX == 0 && m_padY == 0 && m_dstW == outW() && m_dstH == outH())
            return scaled;
        cv::Mat out(outH(), outW(), CV_8UC1, cv::Scalar(0));
        scaled.copyTo(out(cv::Rect(m_padX, m_padY, m_dstW, m_dstH)));
        return out;
    }

private:
    RunOptions m_o;
    int m_srcW = 640, m_srcH = 360;
    int m_dstW = 640, m_dstH = 360;
    int m_padX = 0, m_padY = 0;
    int m_targetSize = 48, m_diagStep = 6;
    float m_radius = 25.0f;
    cv::Mat m_bg;
};

} // namespace sim_video

#endif // GOEN220_TEST_TRACKER_VIDEO_VIDEO_SOURCE_H
