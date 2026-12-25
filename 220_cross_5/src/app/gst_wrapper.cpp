#include "gst_wrapper.h"

#include <gst/gst.h>
#include <gst/video/video.h>
#include <QDebug>
#include <QDateTime>
#include <QProcess>
#include <QTimer>
#include <QCoreApplication>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#include <algorithm>   // std::clamp в proc_setRoiExt()

namespace {

// ── Синхронный запуск внешней команды с сборкой stdout/stderr ─────────
struct IspCmdResult {
    bool       finished = false;
    int        exitCode = -1;
    QByteArray out;
    QByteArray err;
};

static IspCmdResult runIspCommand(const QString &program, const QStringList &args,
                                  int timeoutMs)
{
    IspCmdResult r;
    QProcess p;
    p.start(program, args);
    if (!p.waitForFinished(timeoutMs)) {
        p.kill();
        p.waitForFinished(1000);
        r.err = p.readAllStandardError();
        return r;
    }
    r.finished = true;
    r.exitCode = p.exitCode();
    r.out = p.readAllStandardOutput();
    r.err = p.readAllStandardError();
    return r;
}

// ── честное состояние сервиса: ActiveState / SubState ─────────────────
struct IspUnitState {
    QString active;
    QString sub;
    bool    ok = false;
};

static IspUnitState readIspUnitState()
{
    IspUnitState st;
    const IspCmdResult r = runIspCommand(
        QStringLiteral("systemctl"),
        {QStringLiteral("show"), QStringLiteral("-p"), QStringLiteral("ActiveState"),
         QStringLiteral("-p"), QStringLiteral("SubState"),
         QStringLiteral("isp-goen220.service")},
        3000);
    if (!r.finished || r.exitCode != 0) return st;

    for (const QByteArray &line : r.out.split('\n')) {
        const QByteArray trimmed = line.trimmed();
        const QList<QByteArray> kv = trimmed.split('=');
        if (kv.size() != 2) continue;
        if (kv[0] == "ActiveState") st.active = QString::fromLatin1(kv[1]);
        else if (kv[0] == "SubState") st.sub = QString::fromLatin1(kv[1]);
    }
    st.ok = !st.active.isEmpty() && !st.sub.isEmpty();
    return st;
}

// pgrep: 0 → ISP-процессы ЕСТЬ, 1 → нет, >1 → ошибка (трактуем как «есть»,
// чтобы не дать пайплайну подняться поверх неподтверждённо мёртвого ISP).
static int ispProcessesRunning()
{
    const IspCmdResult r = runIspCommand(
        QStringLiteral("pgrep"),
        {QStringLiteral("-f"), QStringLiteral("vlx_isp_server|run_isp_server|rkaiq_tool_server")},
        2000);
    if (!r.finished) return -1;
    return r.exitCode;
}

// ── FLUSH ВСЕХ падов дерева элементов: выталкиваем накопленные буферы,
//    которые удерживают dmabuf, ДО перевода конвейера в NULL ───────────
static void flushAllElementPads(GstElement *element)
{
    if (!element) return;

    GstIterator *pads = gst_element_iterate_pads(element);
    GValue item = G_VALUE_INIT;
    gboolean done = FALSE;
    while (!done) {
        switch (gst_iterator_next(pads, &item)) {
        case GST_ITERATOR_OK: {
            GstPad *pad = GST_PAD(g_value_get_object(&item));
            gst_pad_send_event(pad, gst_event_new_flush_start());
            gst_pad_send_event(pad, gst_event_new_flush_stop(TRUE));
            g_value_unset(&item);
            break;
        }
        case GST_ITERATOR_DONE: done = TRUE; break;
        case GST_ITERATOR_RESYNC: gst_iterator_resync(pads); break;
        case GST_ITERATOR_ERROR: done = TRUE; break;
        }
    }
    g_value_unset(&item);
    gst_iterator_free(pads);

    if (!GST_IS_BIN(element)) return;

    GstIterator *children = gst_bin_iterate_elements(GST_BIN(element));
    done = FALSE;
    while (!done) {
        switch (gst_iterator_next(children, &item)) {
        case GST_ITERATOR_OK: {
            GstElement *child = GST_ELEMENT(g_value_get_object(&item));
            flushAllElementPads(child);
            g_value_unset(&item);
            break;
        }
        case GST_ITERATOR_DONE: done = TRUE; break;
        case GST_ITERATOR_RESYNC: gst_iterator_resync(children); break;
        case GST_ITERATOR_ERROR: done = TRUE; break;
        }
    }
    g_value_unset(&item);
    gst_iterator_free(children);
}

} // namespace

// ═══════════════════════════════════════════════════════════════════
//  BUS CALL — called from pollBus() (NOT GSource/GMainLoop)
// ═══════════════════════════════════════════════════════════════════
gboolean bus_call(GstBus* bus, GstMessage* msg, gpointer ptr)
{
    Q_UNUSED(bus);
    auto *self = static_cast<GST_Wrapper*>(ptr);

    switch (GST_MESSAGE_TYPE(msg)) {
    case GST_MESSAGE_EOS:
        g_print("End of stream\n");
        break;

    case GST_MESSAGE_ERROR: {
        gchar *debug = nullptr;
        GError *error = nullptr;
        gst_message_parse_error(msg, &error, &debug);

        const gchar *srcName = GST_MESSAGE_SRC(msg)
                                   ? GST_OBJECT_NAME(GST_MESSAGE_SRC(msg)) : "";

        if (g_str_has_prefix(srcName, "mpeg_ts_srt") && self) {
            // SRT error → restart ONLY transport pipeline; encode + cameras keep running
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (now - self->m_lastSrtLogMs.load() > GST_Wrapper::SRT_LOG_INTERVAL_MS) {
                g_printerr("[SRT] ERROR: %s — restart transport\n",
                           error ? error->message : "?");
                self->m_lastSrtLogMs.store(now);
            }
            QMetaObject::invokeMethod(self, [self]() {
                if (self->m_IsActive_MPEG_TS) self->restartTransportPipeline();
            }, Qt::QueuedConnection);
        } else if (self && self->m_ispWatchdogRestartActive.load(std::memory_order_relaxed)) {
            // Watchdog перезапускает только isp-goen220. v4l2src на время пропажи
            // /dev/video* почти всегда выдаёт ERROR — не даём ему снести пайплайн,
            // иначе восстановление-through-ISP превращается в полный рестарт потока.
            g_printerr("[ISP] camera ERROR suppressed during ISP restart: %s (%s)\n",
                       error ? error->message : "?", srcName);
        } else {
            // Critical error (camera/encoder) → restart
            g_printerr("FATAL ERROR: %s (%s)\n",
                       error ? error->message : "?", srcName);
            if (self && self->m_mpegTsPipeline) {
                QMetaObject::invokeMethod(self, [self]() {
                    self->restartMpegTsPipeline();
                }, Qt::QueuedConnection);
            }
        }

        if (debug) g_free(debug);
        g_error_free(error);
        break;
    }

    case GST_MESSAGE_WARNING: {
        GError *warning = nullptr;
        gchar  *debug   = nullptr;
        gst_message_parse_warning(msg, &warning, &debug);

        const gchar *srcName = GST_MESSAGE_SRC(msg)
                                   ? GST_OBJECT_NAME(GST_MESSAGE_SRC(msg)) : "";
        const QString desc = warning ? QString::fromUtf8(warning->message) : QString();

        const bool isSrtIssue = g_str_has_prefix(srcName, "mpeg_ts_srt") ||
                                desc.contains("Connection timeout", Qt::CaseInsensitive);

        if (isSrtIssue && self) {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (now - self->m_lastSrtLogMs.load() > GST_Wrapper::SRT_LOG_INTERVAL_MS) {
                g_printerr("[SRT] WARNING: %s\n", desc.toUtf8().constData());
                self->m_lastSrtLogMs.store(now);
            }
            // В caller-режиме srtsink НЕ эмитит caller-added при auto-reconnect —
            // поэтому вручную сбрасываем кольцо и запрашиваем IDR, иначе клиент
            // получает «протухшие» TS-пакеты и кадр без ключевого (зависание).
            if (desc.contains("reconnect", Qt::CaseInsensitive)) {
                QMetaObject::invokeMethod(self, [self]() {
                    if (!self->m_shutdownMode.load(std::memory_order_relaxed)) {
                        self->m_tsRing.clear();
                        self->requestKeyframes();
                        g_printerr("[SRT] reconnect: ring cleared, IDR requested\n");
                    }
                }, Qt::QueuedConnection);
            }
        } else {
            g_printerr("[GST WARN] %s: %s\n", srcName, warning ? warning->message : "?");
        }

        if (warning) g_error_free(warning);
        g_free(debug);
        break;
    }

    default:
        break;
    }
    return TRUE;
}

// ═══════════════════════════════════════════════════════════════════
//  BUS POLLING — drains bus via QTimer (Qt event loop compatible)
// ═══════════════════════════════════════════════════════════════════
void GST_Wrapper::pollBus()
{
    for (GstElement *p : { m_mpegTsPipeline, m_transportPipeline }) {
        if (!p) continue;
        GstBus *bus = gst_element_get_bus(p);
        if (!bus) continue;

        int count = 0;
        while (count < BUS_POLL_MAX_MSGS) {
            GstMessage *msg = gst_bus_pop_filtered(bus, static_cast<GstMessageType>(
                                                            GST_MESSAGE_ERROR | GST_MESSAGE_WARNING | GST_MESSAGE_EOS));
            if (!msg) break;

            bus_call(bus, msg, this);
            gst_message_unref(msg);
            count++;
        }

        gst_object_unref(bus);
    }
}

// ═══════════════════════════════════════════════════════════════════
//  CONSTRUCTOR / DESTRUCTOR
// ═══════════════════════════════════════════════════════════════════
GST_Wrapper::GST_Wrapper(SettingsManager *sm, QObject *parent)
    : QObject(parent), sm{sm}
{
    qDebug() << Q_FUNC_INFO;

    // Поток без parent: при зависшем (не join'нутом) потоке объект намеренно
    // утекает, вместо qFatal("QThread: Destroyed while thread is still running").
    thread = new QThread();

    connect(thread, &QThread::started, this, [this] {
        gst_PipelineInit();
        qDebug() << "GST Pipe init done";
    }, Qt::DirectConnection);

    QObject::connect(thread, &QThread::finished, this, &GST_Wrapper::proc_Thread_Finished);

    moveToThread(thread);
    // ВАЖНО: поток стартует не здесь, а через startWorker() — после того как Main_app
    // подключил sig_STREAM_RDY. Первый emit в gst_PipelineInit() делается сразу при
    // старте потока; при старом порядке он уходил в никуда (QueuedConnection без
    // получателей), и watchdog видеоинициализации убивал сервис, пока шла проверка
    // отсутствующей камеры (7 с + повторы), хотя вторая камера была исправна.
    gst_wrapper_inst = this;
}

void GST_Wrapper::startWorker()
{
    if (thread && !thread->isRunning())
        thread->start();
}

// Остановка потока трекера — единая точка. quit() не используется: у TrackerThread
// собственный run()-цикл без event loop (quit() был бы no-op → поток никогда не
// останавливался, а delete работающего QThread давал qFatal/SIGABRT на выходе).
void GST_Wrapper::stopTrackerThread()
{
    if (!m_trackerThread) return;

    const int budget = m_shutdownMode.load(std::memory_order_relaxed) ? 1500 : 3000;
    if (m_trackerThread->stop(budget)) {
        delete m_trackerThread;
    } else {
        qWarning() << "[GST] tracker thread did not stop within" << budget
                   << "ms — leaking it instead of destroying a running QThread";
    }
    m_trackerThread = nullptr;
}

GST_Wrapper::~GST_Wrapper()
{
    m_IsActive_MPEG_TS = false;
    m_IsActiveTV = false;
    m_IsActiveIR = false;

    if (thread) {
        // Только ждём: terminate()/удаление работающего потока недопустимы.
        if (!thread->wait(5000)) {
            qWarning() << "[GST] worker thread still running at destruction — leaking it";
        } else {
            delete thread;
            thread = nullptr;
        }
    }

    // Гарантированно освобождаем pump-поток: удаление joinable std::thread без join
    // вызывает std::terminate. В нормальном пути это уже сделал proc_Thread_Finished —
    // здесь идемпотентная страховка для аварийного/преждевременного уничтожения.
    setPumpAppsrc(nullptr);
    stopPumpThread();

    if (gst_wrapper_inst == this) gst_wrapper_inst = nullptr;
}

// ════════════════════════════════════════════════════════════════════
//  Graceful shutdown at process termination.
//  The wrapper lives on its own thread (moveToThread), so we cannot simply
//  delete it from the main thread like a plain worker: we must stop the
//  pipelines and quit/join the worker loop first. proc_Thread_Finished
//  (connected to QThread::finished) performs the heavy release — transport
//  pipeline, anchor pipe fds, IR/TV/MPEG-TS pipelines, tracker and watchdog —
//  so quitting the event loop deterministically frees everything.
// ════════════════════════════════════════════════════════════════════
bool GST_Wrapper::shutdownGracefully(int timeoutMs)
{
    m_shutdownMode.store(true, std::memory_order_release);

    if (!thread || !thread->isRunning())
        return true; // уже остановлен (идемпотентно) — объект можно удалять

    m_IsActive_MPEG_TS = false;
    m_IsActiveTV       = false;
    m_IsActiveIR       = false;

    // Остановка выполняется ВНУТРИ worker-потока: proc_shutdownAndQuit сначала гасит
    // конвейеры/трекер, и только в самом конце выходит из event loop (thread->quit()),
    // что запускает proc_Thread_Finished (транспорт + pipe fds). Порядок FIFO в очереди
    // событий гарантирует: очистка завершена ДО выхода из цикла.
    // Ранее quit() дёргался отсюда сразу: queued-слот не успевал выполниться, а wait()
    // истекал, пока worker стоял в долгих set_state(NULL) → terminate() → SIGABRT.
    QMetaObject::invokeMethod(this, "proc_shutdownAndQuit", Qt::QueuedConnection);

    if (thread->wait(timeoutMs)) {
        g_printerr("[GST] worker thread joined cleanly\n");
        return true;
    }

    // Второй шанс: возможно слот не был доставлен — попросим цикл выйти напрямую.
    qWarning() << "[GST] worker thread not finished within" << timeoutMs
               << "ms — requesting quit";
    thread->quit();
    if (thread->wait(1000)) {
        g_printerr("[GST] worker thread joined after quit request\n");
        return true;
    }

    // terminate() НЕ вызывается: поток, зависший внутри GStreamer/v4l2 close(), убить
    // нельзя, а удаление работающего QThread даёт qFatal("... still running") → SIGABRT.
    // Возвращаем false: вызывающий обязан завершить процесс через _exit(), все UART-порты
    // к этому моменту уже закрыты (GSP/линзы/MINI640 закрываются раньше).
    g_printerr("[GST] worker thread is stuck — caller must _exit(), do NOT delete this object\n");
    return false;
}

// ═══════════════════════════════════════════════════════════════════
//  PAD PROBES
// ═══════════════════════════════════════════════════════════════════
GstPadProbeReturn GST_Wrapper::trackerFrameProbe(
    GstPad *pad, GstPadProbeInfo *info, gpointer userData)
{
    auto *self = static_cast<GST_Wrapper*>(userData);

    if (!(GST_PAD_PROBE_INFO_TYPE(info) & GST_PAD_PROBE_TYPE_BUFFER))
        return GST_PAD_PROBE_OK;

    GstBuffer *buf = GST_PAD_PROBE_INFO_BUFFER(info);
    if (!buf) return GST_PAD_PROBE_OK;

    GstElement *parent = gst_pad_get_parent_element(pad);
    int ch = -1;
    if (parent) {
        const gchar *name = GST_OBJECT_NAME(parent);
        if (g_str_has_prefix(name, "tv_"))      ch = 0;
        else if (g_str_has_prefix(name, "ir_")) ch = 1;
        gst_object_unref(parent);
    }

    if (ch != self->m_activeTrackerChannel)
        return GST_PAD_PROBE_OK;

    GstCaps *caps = gst_pad_get_current_caps(pad);
    if (!caps) return GST_PAD_PROBE_OK;

    GstVideoInfo vinfo;
    if (!gst_video_info_from_caps(&vinfo, caps)) {
        gst_caps_unref(caps);
        return GST_PAD_PROBE_OK;
    }
    gst_caps_unref(caps);

    GstMapInfo map;
    if (!gst_buffer_map(buf, &map, GST_MAP_READ))
        return GST_PAD_PROBE_OK;

    cv::Mat frame(static_cast<int>(vinfo.height),
                  static_cast<int>(vinfo.width), CV_8UC3, map.data);
    self->m_frameSlot.write(frame, ch);

    gst_buffer_unmap(buf, &map);
    return GST_PAD_PROBE_OK;
}

GstPadProbeReturn GST_Wrapper::tvFrameProbe(GstPad*, GstPadProbeInfo*, gpointer userData)
{
    auto *self = static_cast<GST_Wrapper*>(userData);
    self->m_tvLastFrameMs.store(QDateTime::currentMSecsSinceEpoch());
    return GST_PAD_PROBE_OK;
}

GstPadProbeReturn GST_Wrapper::irFrameProbe(GstPad*, GstPadProbeInfo*, gpointer userData)
{
    auto *self = static_cast<GST_Wrapper*>(userData);
    self->m_irLastFrameMs.store(QDateTime::currentMSecsSinceEpoch());
    return GST_PAD_PROBE_OK;
}
// ═══════════════════════════════════════════════════════════════════
//  Мост encode→transport: кольцо TS + pump-поток
// ═══════════════════════════════════════════════════════════════════
void GST_Wrapper::initTsBridge()
{
    if (m_tsRing.availableBytes() != 0 || m_pumpRun.load()) return; // уже инициализирован/идёт
    m_tsRing.init(TS_RING_CAPACITY_BYTES);
}

// pump-поток: читает целые пакеты из кольца и пушит в текущий appsrc.
// Если appsrc нет (транспорт остановлен/не готов) — данные НЕ читаем, кольцо
// заполняется и producer дропает старые пакеты; encode при этом свободен.
void GST_Wrapper::pumpLoop()
{
    // Один «кусок» перелива — несколько TS-пакетов, чтобы не дёргать сигнал на каждый байт.
    std::vector<uint8_t> tmp(PUMP_CHUNK);
    auto lastLogMs     = QDateTime::currentMSecsSinceEpoch();
    long long pushedPkts   = 0;          // всего пакетов отправлено в транспорт
    long long lastCaptured = 0, lastPushedPkts = 0, lastMuxOut = 0;
    int diagTick = 0;
    // Флаг периодической диагностики [Bridge]/[Diag] из конфига (MPEG-TS.Diag_Logs).
    const bool diagLogs = sm->settings_store.mpeg_ts_diag_logs;

    while (m_pumpRun.load(std::memory_order_acquire)) {
        m_tsRing.waitData(50);
        if (!m_pumpRun.load(std::memory_order_acquire)) break;

        // Временная ссылка на appsrc на время пуша
        GstElement *src = nullptr;
        {
            std::lock_guard<std::mutex> lk(m_srcMutex);
            if (m_pumpAppsrc) src = GST_ELEMENT(gst_object_ref(m_pumpAppsrc));
        }
        if (!src) {                         // транспорта нет: кольцо само дропает старое
            QThread::msleep(20);
            continue;
        }

        bool backedUp = false;
        while (m_pumpRun.load(std::memory_order_relaxed)) {
            // Транспорт не успевает: не копим в appsrc. Данные остаются в кольце,
            // где старое выкидывается по границе 188-байтного пакета.
            if (gst_app_src_get_current_level_bytes(GST_APP_SRC(src)) > APPSRC_MAX_BYTES) {
                backedUp = true;
                break;
            }
            const std::size_t n = m_tsRing.read(tmp.data(), tmp.size());
            if (n == 0) break;

            GstBuffer *buf = gst_buffer_new_allocate(nullptr, n, nullptr);
            gst_buffer_fill(buf, 0, tmp.data(), n);
            // push_buffer забирает ссылку на buf
            GstFlowReturn fret = gst_app_src_push_buffer(GST_APP_SRC(src), buf);
            if (fret != GST_FLOW_OK) {
                backedUp = true;            // flushing/eos при рестарте транспорта
                if (fret != GST_FLOW_FLUSHING && fret != GST_FLOW_EOS) {
                    g_printerr("[Pump] push-buffer flow=%d (transport not ready?)\n",
                               static_cast<int>(fret));
                    QMetaObject::invokeMethod(this, [this]() {
                        if (!m_shutdownMode.load(std::memory_order_relaxed) && m_pumpRun.load())
                            restartTransportPipeline();
                    }, Qt::QueuedConnection);
                }
                break;
            }
            pushedPkts += static_cast<long long>(n / TsRingBuffer::TS_PKT);
        }
        gst_object_unref(src);
        if (backedUp) QThread::msleep(3);

        // ── периодическая диагностика моста encode→transport (раз в ~2 с) ──
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (diagLogs && now - lastLogMs >= 2000) {
            const long long captured = m_tsCapturedBytes.load(std::memory_order_relaxed);
            const long long muxOut   = m_muxOutPkts.load(std::memory_order_relaxed);
            g_printerr("[Bridge] mux=%lldpkt/s cap=%lldB/s push=%lldpkt/s avail=%llu drop=%lld src=%s\n",
                       (muxOut - lastMuxOut) / 2,
                       (captured - lastCaptured) / 2,
                       (pushedPkts - lastPushedPkts) / 2,
                       static_cast<unsigned long long>(m_tsRing.availableBytes()),
                       m_tsRing.droppedPackets(),
                       (m_pumpAppsrc ? "Y" : "N"));
            lastLogMs = now;
            lastCaptured = captured;
            lastPushedPkts = pushedPkts;
            lastMuxOut = muxOut;

            // Раз в ~6 с — подробный дамп encode-пайплайна (main-поток, non-blocking).
            // Покажет: дошёл ли pipeline до PLAYING и какие pads mpegtsmux пусты.
            if (++diagTick % 3 == 0) {
                QMetaObject::invokeMethod(this, [this]() { mpegtsDiagDump(); },
                                          Qt::QueuedConnection);
            }
        }
    }

}

void GST_Wrapper::startPumpThread()
{
    if (m_pumpRun.exchange(true)) return;   // уже запущен
    m_tsRing.resetStop();                   // сброс флага stop после предыдущего stopPumpThread
    m_pumpThread = std::thread([this]() { pumpLoop(); });
}

void GST_Wrapper::stopPumpThread()
{
    if (!m_pumpRun.exchange(false)) {
        // Флаг уже сброшен, но поток мог быть создан — гарантированно join.
        if (m_pumpThread.joinable()) m_pumpThread.join();
        return;
    }
    m_tsRing.requestStop();
    if (m_pumpThread.joinable()) m_pumpThread.join();
}

void GST_Wrapper::setPumpAppsrc(GstElement *src)
{
    std::lock_guard<std::mutex> lk(m_srcMutex);
    m_pumpAppsrc = src;   // владение остаётся у transport-пайплайна
}

// Producer-side: вызывается из streaming-потока encode на sink-pad fakesink.
// Копирует TS-буфер в кольцо и ВСЕГДА возвращает OK → encode никогда не ждёт.
// в классе: static GstPadProbeReturn mpegtsBridgeProbe(GstPad*, GstPadProbeInfo*, gpointer);
GstPadProbeReturn GST_Wrapper::mpegtsBridgeProbe(GstPad*, GstPadProbeInfo *info, gpointer ud)
{
    auto *self = static_cast<GST_Wrapper*>(ud);

    auto feed = [self](GstBuffer *buf) {
        GstMapInfo mi;
        if (gst_buffer_map(buf, &mi, GST_MAP_READ)) {
            self->m_tsRing.write(mi.data, mi.size);   // доступ к private есть
            self->m_tsCapturedBytes.fetch_add(static_cast<long long>(mi.size),
                                              std::memory_order_relaxed);
            gst_buffer_unmap(buf, &mi);
        }
    };

    if (info->type & GST_PAD_PROBE_TYPE_BUFFER_LIST) {
        GstBufferList *list = GST_PAD_PROBE_INFO_BUFFER_LIST(info);
        const guint n = gst_buffer_list_length(list);
        for (guint i = 0; i < n; ++i)
            feed(gst_buffer_list_get(list, i));
    } else if (info->type & GST_PAD_PROBE_TYPE_BUFFER) {
        feed(GST_PAD_PROBE_INFO_BUFFER(info));
    }
    return GST_PAD_PROBE_OK;
}

// Диагностика: считает выходящие TS-пакеты на src-pad mpegtsmux. Ничего не меняет,
// всегда OK. Позволяет по логу [Bridge] отличить «mux молчит» от «probe не срабатывает».
// mpegtsmux выдаёт данные GstBuffer'ами со множеством 188-байтных пакетов либо
// GstBufferList'ом — считаем фактическое число пакетов (gst_buffer_get_size дешёвый,
// без map → безопасно в streaming-потоке), чтобы mux≈push (pkt/s) было сопоставимо.
GstPadProbeReturn GST_Wrapper::muxOutProbe(GstPad *, GstPadProbeInfo *info, gpointer userData)
{
    auto *self = static_cast<GST_Wrapper *>(userData);
    const GstPadProbeType type = GST_PAD_PROBE_INFO_TYPE(info);
    long long pkts = 0;

    if (type & GST_PAD_PROBE_TYPE_BUFFER) {
        GstBuffer *buf = GST_PAD_PROBE_INFO_BUFFER(info);
        if (buf) pkts = static_cast<long long>(gst_buffer_get_size(buf) / TsRingBuffer::TS_PKT);
    } else if (type & GST_PAD_PROBE_TYPE_BUFFER_LIST) {
        GstBufferList *list = GST_PAD_PROBE_INFO_BUFFER_LIST(info);
        const guint n = gst_buffer_list_length(list);
        for (guint i = 0; i < n; ++i) {
            GstBuffer *b = gst_buffer_list_get(list, i);
            if (b) pkts += static_cast<long long>(gst_buffer_get_size(b) / TsRingBuffer::TS_PKT);
        }
    }

    if (pkts > 0)
        self->m_muxOutPkts.fetch_add(pkts, std::memory_order_relaxed);
    return GST_PAD_PROBE_OK;
}

// Считает входящие буферы на sink-pad'ах mpegtsmux. user_data — atomic<long long>*.
GstPadProbeReturn GST_Wrapper::muxSinkCountProbe(GstPad *, GstPadProbeInfo *info, gpointer userData)
{
    if (GST_PAD_PROBE_INFO_TYPE(info) &  (GstPadProbeType)(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST)) {
        auto *ctr = static_cast<std::atomic<long long> *>(userData);
        if (ctr) ctr->fetch_add(1, std::memory_order_relaxed);
    }
    return GST_PAD_PROBE_OK;
}

// Диагностика encode-пайплайна. Вызывается из main-потока (через invokeMethod).
// get_state с timeout=0 — неблокирующий: вернёт текущий фактический state без ожидания.
void GST_Wrapper::mpegtsDiagDump()
{
    if (!sm->settings_store.mpeg_ts_diag_logs) return;   // периодическая диагностика выключена в конфиге
    if (!m_mpegTsPipeline) { g_printerr("[Diag] no encode pipeline\n"); return; }

    GstState cur = GST_STATE_VOID_PENDING, pend = GST_STATE_VOID_PENDING;
    const GstStateChangeReturn scr =
        gst_element_get_state(m_mpegTsPipeline, &cur, &pend, 0);
    g_printerr("[Diag] encode state=%s pending=%s change=%d\n",
               gst_element_state_get_name(cur),
               (pend != GST_STATE_VOID_PENDING) ? gst_element_state_get_name(pend) : "-",
               static_cast<int>(scr));

    GstElement *mux = gst_bin_get_by_name(GST_BIN(m_mpegTsPipeline), "mux");
    if (!mux) { g_printerr("[Diag] mux not found\n"); return; }

    // Перечисляем sink-pad'ы mpegtsmux: имена (sink_256/257/512...), active, caps.
    QString pads;
    GstIterator *it = gst_element_iterate_sink_pads(mux);
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        GstPad *p = GST_PAD(g_value_get_object(&v));
        const gboolean active = gst_pad_is_active(p);
        GstCaps *c = gst_pad_get_current_caps(p);
        gchar *cs = c ? gst_caps_to_string(c) : g_strdup("(no caps — ждёт данные)");
        pads += QString("\n    %1 active=%2 caps=%3")
                    .arg(GST_OBJECT_NAME(p)).arg(active ? "Y" : "N").arg(cs);
        if (c) gst_caps_unref(c);
        g_free(cs);
        g_value_unset(&v);
    }
    gst_iterator_free(it);

    GstPad *msrc = gst_element_get_static_pad(mux, "src");
    const gboolean linked = msrc && gst_pad_is_linked(msrc);
    if (msrc) gst_object_unref(msrc);
    g_printerr("[Diag] mux sink-pads:%s\n[Diag] mux.src linked=%s in(256/257/klv)=%lld/%lld/%lld captured_total=%lldB mux_out_total=%lldpkt klv_push_fail=%lld\n",
               pads.toUtf8().constData(), linked ? "Y" : "N",
               m_muxIn256.load(std::memory_order_relaxed),
               m_muxIn257.load(std::memory_order_relaxed),
               m_muxInKlv.load(std::memory_order_relaxed),
               m_tsCapturedBytes.load(std::memory_order_relaxed),
               m_muxOutPkts.load(std::memory_order_relaxed),
               m_telemetryPushFail.load(std::memory_order_relaxed));

    gst_object_unref(mux);
}

bool GST_Wrapper::startTransportPipeline()
{
    if (m_transportPipeline) return true; // already running

    const auto &cfg = sm->settings_store;

    // Build transport pipeline: appsrc(pump←кольцо) -> video/mpegts caps -> srtsink | rtpmp2tpay ! udpsink
    const bool useSrt = cfg.mpeg_ts_use_srt;
    QString pipeStr;

    // Транспорт тянет данные из pump-потока через appsrc (push-buffer), а не из
    // kernel-pipe. Это снимает backpressure с encode: если SRT стоит, блокируется
    // только pump, кольцо заполняется и producer дропает старые целые пакеты.
    // max-bytes задаёт небольшую подушку внутри appsrc, чтобы не накапливать
    // сотни миллисекунд устаревшего видео при просадке транспорта.
    pipeStr = QString("appsrc name=transport_src is-live=true format=time do-timestamp=true "
                      "block=false max-bytes=%1")
                  .arg(APPSRC_MAX_BYTES)   // короткая подушка — pump не копит старое видео
              + " ! video/mpegts, ts-packet-size=188";

    // Очередь перед сетевым элементом — только для thread decoupling (queue
    // порождает отдельный streaming-поток, отделяющий appsrc от srtsink).
    // НЕ leaky: backpressure на appsrc создаётся штатно — pump останавливается
    // по проверке gst_app_src_get_current_level_bytes(), а кольцо дропает старые.
    // leaky=downstream здесь ДРОПАЛ НОВЫЕ (свежие) буферы при burst'ах pump,
    // что вызывало периодические потери на приёмнике даже при хорошем линке.
    const QString leakyQ =
        " ! queue max-size-buffers=1 max-size-bytes=65536 max-size-time=0";

    if (useSrt) {
        const int srtLatencyMs  = qBound(20, cfg.mpeg_ts_srt_latency_ms, 5000);
        const bool srtTlpktdrop = cfg.mpeg_ts_srt_tlpktdrop;
        const int srtPayload    = cfg.mpeg_ts_srt_ts_packet_count * 188;

        QString srtUri = QString("srt://%1:%2?mode=caller&latency=%3&payloadsize=%4&tlpktdrop=%5")
                             .arg(cfg.ip_host).arg(cfg.mpeg_ts_port)
                             .arg(srtLatencyMs).arg(srtPayload)
                             .arg(srtTlpktdrop ? "true" : "false");
        if (cfg.mpeg_ts_srt_fec_enabled) {
            srtUri += QString("&packetfilter=fec,cols:%1,rows:%2,layout:%3,arq:%4")
                          .arg(qBound(2, cfg.mpeg_ts_srt_fec_cols, 255))
                          .arg(qBound(1, cfg.mpeg_ts_srt_fec_rows, 255))
                          .arg(cfg.mpeg_ts_srt_fec_layout.trimmed().toLower())
                          .arg(cfg.mpeg_ts_srt_fec_arq.trimmed().toLower());
        }

        // wait-for-connection=false: пока клиента нет, данные выбрасываются, а не копятся
        pipeStr += leakyQ;
        pipeStr += QString(" ! srtsink name=mpeg_ts_srt_sink uri=\"%1\" latency=%2"
                           " auto-reconnect=true wait-for-connection=false sync=false async=false")
                       .arg(srtUri).arg(srtLatencyMs);
    } else {
        pipeStr += leakyQ;
        pipeStr += QString(" ! rtpmp2tpay pt=33 mtu=1328"
                           " ! udpsink host=%1 port=%2 sync=false async=false")
                       .arg(cfg.ip_host).arg(cfg.mpeg_ts_port);
    }

    GError *err = nullptr;
    m_transportPipeline = gst_parse_launch(pipeStr.toUtf8().constData(), &err);
    if (err || !m_transportPipeline) {
        g_printerr("[Transport] parse error: %s\n", err ? err->message : "?");
        if (err) g_error_free(err);
        if (m_transportPipeline) { gst_object_unref(m_transportPipeline); m_transportPipeline = nullptr; }
        return false;
    }

    // Явные caps на appsrc исключают неопределённость negotiation с srtsink/rtpmp2tpay:
    // выставляем ДО перевода в PLAYING, чтобы первый push шёл уже с согласованными
    // video/mpegts(systemstream=true, packetsize=188).
    GstElement *transport_src = gst_bin_get_by_name(GST_BIN(m_transportPipeline), "transport_src");
    if (transport_src) {
        GstCaps *tcaps = gst_caps_new_simple("video/mpegts",
                                             "systemstream", G_TYPE_BOOLEAN, TRUE,
                                             "packetsize",   G_TYPE_INT, 188, nullptr);
        g_object_set(transport_src, "caps", tcaps, nullptr);
        gst_caps_unref(tcaps);
    }

    // НЕ включаем leaky-type на appsrc. По проверке на реальном GStreamer
    // leaky-type=downstream выбрасывает СТАРЫЕ буферы (PAT/PMT/IDR), а уровень
    // current_level_bytes при этом залипает на max-bytes и проверка в pumpLoop
    // (> APPSRC_MAX_BYTES) никогда не срабатывает — кольцо дропает неконтролируемо.
    // Без leaky уровень растёт, pump корректно останавливается, а кольцо дропает
    // старые ЦЕЛЫЕ TS-пакеты по своей проверке.

    // Сигнал caller-added есть только в listener-режиме srtsink (GStreamer >= 1.18).
    // В caller-режиме он не срабатывает, но проверка g_signal_lookup безопасна.
    if (useSrt) {
        GstElement *sink = gst_bin_get_by_name(GST_BIN(m_transportPipeline), "mpeg_ts_srt_sink");
        if (sink) {
            if (g_signal_lookup("caller-added", G_OBJECT_TYPE(sink)))
                g_signal_connect(sink, "caller-added",
                                 G_CALLBACK(&GST_Wrapper::onSrtCallerAdded), this);
            gst_object_unref(sink);
        }
    }

    gst_element_set_state(m_transportPipeline, GST_STATE_PLAYING);

    // Подключаем pump к новому appsrc и сбрасываем устаревший бэклолог кольца:
    // после простоя (SRT был недоступен) в кольце лежат «протухшие» кадры —
    // начинаем вещание со свежих, чтобы не затапливать SRT старым burst'ом.
    if (transport_src) {
        m_tsRing.clear();
        // Caller-режим: сигнала caller-added нет (он только в listener). Сбрасываем
        // устаревшее кольцо и сразу просим IDR у энкодеров, чтобы после (ре)коннекта
        // клиент получил картинку с ключевого кадра, не дожидаясь конца gop.
        requestKeyframes();
        setPumpAppsrc(transport_src);
        gst_object_unref(transport_src);   // владение — у пайплайна; pump держит свой ref
    } else {
        g_printerr("[Transport] appsrc 'transport_src' not found — pump will idle\n");
    }

    m_transportRestartCount = 0;  // reset backoff on successful start
    g_printerr("[Transport] Pipeline started (%s): host=%s port=%d latency_ms=%d tlpktdrop=%d "
               "ts_pkt_cnt=%d payload=%dB fec=%d(cols=%d,rows=%d,layout=%s,arq=%s)\n",
               useSrt ? "SRT" : "RTP/UDP",
               cfg.ip_host.toLocal8Bit().constData(), cfg.mpeg_ts_port,
               qBound(20, cfg.mpeg_ts_srt_latency_ms, 5000),
               cfg.mpeg_ts_srt_tlpktdrop ? 1 : 0,
               cfg.mpeg_ts_srt_ts_packet_count, cfg.mpeg_ts_srt_ts_packet_count * 188,
               cfg.mpeg_ts_srt_fec_enabled ? 1 : 0,
               qBound(2, cfg.mpeg_ts_srt_fec_cols, 255),
               qBound(1, cfg.mpeg_ts_srt_fec_rows, 255),
               cfg.mpeg_ts_srt_fec_layout.trimmed().toLower().toLocal8Bit().constData(),
               cfg.mpeg_ts_srt_fec_arq.trimmed().toLower().toLocal8Bit().constData());
    return true;
}

void GST_Wrapper::stopTransportPipeline()
{
    if (!m_transportPipeline) return;

    // Сначала отвязываем pump, чтобы он перестал пушить в уходящий appsrc, и даём
    // завершиться уже начатому push (pump держит свою временную ссылку на элемент).
    setPumpAppsrc(nullptr);
    usleep(20 * 1000);

    gst_element_set_state(m_transportPipeline, GST_STATE_NULL);
    gst_object_unref(m_transportPipeline);
    m_transportPipeline = nullptr;
    g_printerr("[Transport] Pipeline stopped\n");
}

// ───────────────────────────────────────────────────────────────────
// 3. Подключение клиента: сброс кольца + запрос ключевого кадра
// ───────────────────────────────────────────────────────────────────
// Вызывается из потока libsrt: только потокобезопасные действия.
void GST_Wrapper::onSrtCallerAdded(GstElement*, gint, gpointer, gpointer ud)
{
    auto *self = static_cast<GST_Wrapper*>(ud);
    self->m_tsRing.clear();                 // выкинуть всё, что накопилось до подключения
    QMetaObject::invokeMethod(self, [self]{ self->requestKeyframes(); },
                              Qt::QueuedConnection);
}

// Если mpph265enc не поддерживает событие, ничего страшного:
// клиент дождётся ближайшего IDR.
void GST_Wrapper::requestKeyframes()
{
    if (!m_mpegTsPipeline) return;
    for (const char *name : {"tv_enc", "ir_enc"}) {
        GstElement *enc = gst_bin_get_by_name(GST_BIN(m_mpegTsPipeline), name);
        if (!enc) continue;
        gst_element_send_event(enc,
            gst_video_event_new_upstream_force_key_unit(GST_CLOCK_TIME_NONE, TRUE, 0));
        gst_object_unref(enc);
    }
}

void GST_Wrapper::restartTransportPipeline()
{
    if (m_shutdownMode.load(std::memory_order_relaxed)) return;   // не рестартуем на выходе
    // В RTP-режиме отдельного транспорта нет — сеть идёт прямо из encode.
    if (!sm->settings_store.mpeg_ts_use_srt) return;
    stopTransportPipeline();

    // Exponential backoff: 1s, 2s, 4s, 8s ... capped at 30s
    const int delay = qMin(1000 * (1 << qMin(m_transportRestartCount, 5)),
                           TRANSPORT_RESTART_MAX_DELAY_MS);
    ++m_transportRestartCount;
    g_printerr("[Transport] Scheduling restart in %d ms (attempt %d)\n",
               delay, m_transportRestartCount);

    QTimer::singleShot(delay, this, [this]() {
        if (m_IsActive_MPEG_TS) startTransportPipeline();
    });
}

// ═══════════════════════════════════════════════════════════════════
//  Tracker / Channel management
// ═══════════════════════════════════════════════════════════════════
void GST_Wrapper::enableChan(int ch)
{
    if (ch < 0 || ch > 1 || !m_trackerThread) return;

    const bool wasActive = m_activeTrackerChannel >= 0 && m_activeTrackerChannel != ch;

    // ═══ ШАГ 1: Немедленно обнулить результаты ═══════════════════
    // Теперь proc_getActiveLockTracking() → active=false, locked=false
    // GyroPlatformHandler прекратит управление платформой СРАЗУ.
    m_trackerThread->forceResetResults();

    // ═══ ШАГ 2: Переключить канал приёма кадров ══════════════════
    m_chanEnabled[1 - ch] = false;
    m_chanEnabled[ch]     = true;
    m_activeTrackerChannel = ch;
    m_trackerThread->setActiveChannel(ch);

    // ═══ ШАГ 3: Остановить и пересоздать трекер в потоке ═════════
    TrackerCmd cmd;
    if (wasActive) {
        cmd.type    = TrackerCmd::SWITCH;   // stopTracking + reset + ini
        cmd.iniPath = m_iniPath;
    } else {
        cmd.type    = TrackerCmd::REINIT;
        cmd.iniPath = m_iniPath;
    }
    m_trackerThread->submitCmd(cmd);

    qInfo() << "[Tracker]" << (ch == TV_CH ? "TV" : "IR")
            << "enabled" << (wasActive ? "(switched)" : "(initial)");
}


void GST_Wrapper::disableChan(int ch)
{
    if (ch < 0 || ch > 1) return;
    m_chanEnabled[ch] = false;

    if (m_activeTrackerChannel == ch && m_trackerThread) {
        // Немедленно — результаты невалидны
        m_trackerThread->forceResetResults();

        // Потом — остановить трекер в его потоке
        TrackerCmd cmd;
        cmd.type = TrackerCmd::STOP;
        m_trackerThread->submitCmd(cmd);
        m_trackerThread->setActiveChannel(-1);
        m_activeTrackerChannel = -1;
    }
}


void GST_Wrapper::proc_Switch_Channel(quint32 channel, quint8 en)
{
    // Legacy controllers use 0/3, while the external protocol uses the
    // canonical 0x80/0x81 identifiers. Accept the documented 1/2 aliases
    // as well; all forms must select the same encoder branch.
    const bool isTv = channel == 0x00 || channel == 0x01
                   || channel == CH_TRACKER_TV;
    const bool isIr = channel == 0x02 || channel == 0x03
                   || channel == 0x20 || channel == CH_TRACKER_IR;
    const int ch = isTv ? TV_CH : isIr ? IR_CH : -1;
    if (ch < 0) {
        qWarning() << "[MPEG-TS] Ignoring unknown channel command:"
                   << channel << "enable:" << en;
        return;
    }

    qInfo() << "[MPEG-TS] Channel command: id=" << channel
            << "enable=" << en << "selected=" << (ch == TV_CH ? "TV" : "TPV");

    if (en) {
#ifdef NEW_PROTOCOL_ENABLED
        m_mpegVideoChannel.store(ch, std::memory_order_relaxed);
        if (m_mpegTsPipeline) {
            GstElement *selector =
                gst_bin_get_by_name(GST_BIN(m_mpegTsPipeline), "video_selector");
            if (selector) {
                GstPad *pad = gst_element_get_static_pad(
                    selector, ch == TV_CH ? "sink_0" : "sink_1");
                if (pad) {
                    g_object_set(selector, "active-pad", pad, nullptr);
                    gst_object_unref(pad);
                }
                gst_object_unref(selector);
            }
            requestKeyframes();
            g_printerr("[MPEG-TS] switched output to %s without pipeline restart\n",
                       ch == TV_CH ? "TV" : "TPV");
        }
#else
        // Legacy MPEG-TS carries both elementary streams continuously. The
        // CH_ENABLE command controls tracking only; rebuilding the encoder
        // pipeline here interrupts the stream and was not part of the
        // working legacy implementation.
#endif
#ifndef NEW_PROTOCOL_ENABLED
        if (en)
            enableChan(ch);
#endif
    } else {
#ifndef NEW_PROTOCOL_ENABLED
        disableChan(ch);
#endif
    }
}

GstPadProbeReturn GST_Wrapper::trackerSegmentGuardProbe(GstPad *,
                                                         GstPadProbeInfo *info,
                                                         gpointer userData)
{
    auto *segmentSeen = static_cast<std::atomic_bool *>(userData);
    const GstPadProbeType type = GST_PAD_PROBE_INFO_TYPE(info);

    if (type & GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM) {
        GstEvent *event = GST_PAD_PROBE_INFO_EVENT(info);
        if (event && GST_EVENT_TYPE(event) == GST_EVENT_SEGMENT) {
            const GstSegment *segment = nullptr;
            gst_event_parse_segment(event, &segment);
            if (segment && segment->format == GST_FORMAT_TIME)
                segmentSeen->store(true, std::memory_order_relaxed);
        }
        return GST_PAD_PROBE_OK;
    }

    if ((type & GST_PAD_PROBE_TYPE_BUFFER)
        && !segmentSeen->load(std::memory_order_relaxed)) {
        return GST_PAD_PROBE_DROP;
    }
    return GST_PAD_PROBE_OK;
}

void GST_Wrapper::proc_getOutObject()
{
    if (!m_trackerThread) return;
    // Нет захвата — отдаём (0,0), чтобы GyroPlatformHandler держал компенсацию
    // дрейфа, а в телеметрию не уходила старая рамка.
    if (!m_trackerThread->isLockedOn()) {
        emit sig_rdyOutObject(0, 0, 0, 0);
        return;
    }
    auto r = m_trackerThread->objectRect();
    emit sig_rdyOutObject(r.cx, r.cy, r.w, r.h);
}

void GST_Wrapper::proc_getOutRoi()
{
    if (!m_trackerThread) return;
    auto r = m_trackerThread->roiRect();
    emit sig_rdyOutRoi(r.cx, r.cy, r.w, r.h);
}

void GST_Wrapper::proc_getActiveLockTracking()
{
    if (!m_trackerThread) return;
    emit sig_rdyActiveLockTracking(m_trackerThread->isActive(), m_trackerThread->isLockedOn());
}

void GST_Wrapper::proc_setTargetObject(uint cx, uint cy, uint w, uint h)
{
    if (!m_trackerThread) return;
    if (w < 2 || h < 2) return;

    // По протоколу ГОЭН-220 cx/cy — ЦЕНТР рамки; передаём его как есть.
    // Границы проверяются в TrackerThread::clampTarget() с учётом roiExt.
    TrShWrapper::Rect rect;
    rect.cx = static_cast<unsigned short>(cx);
    rect.cy = static_cast<unsigned short>(cy);
    rect.w  = static_cast<unsigned short>(w);
    rect.h  = static_cast<unsigned short>(h);

    // Сразу убираем старую цель, пока трекер обрабатывает новую.
    m_trackerThread->forceResetResults();

    TrackerCmd cmd;
    cmd.type   = TrackerCmd::SET_TARGET;
    cmd.target = rect;
    m_trackerThread->submitCmd(cmd);
}

void GST_Wrapper::proc_setStopTracking()
{
    if (!m_trackerThread) return;
    TrackerCmd cmd;
    cmd.type = TrackerCmd::STOP;
    m_trackerThread->submitCmd(cmd);
}

void GST_Wrapper::proc_setRoiExt(double ext)
{
    if (!m_trackerThread) return;
    const float roiExt = std::clamp(static_cast<float>(ext), 1.0f, 8.0f);
    TrackerCmd cmd;
    cmd.type   = TrackerCmd::SET_ROI_EXT;
    cmd.roiExt = roiExt;
    m_trackerThread->submitCmd(cmd);
}

// ═══════════════════════════════════════════════════════════════════
//  FPS handlers (non-MPEGTS mode)
// ═══════════════════════════════════════════════════════════════════
void GST_Wrapper::handleFpsUpdateTV(double fps, bool active_stream)
{
    if (fps < 0.1) {
        if (m_tv_wd < 10) {
            m_tv_wd++;
            qDebug() << "TV stream stalled. WD=" << m_tv_wd;
        } else {
            qDebug() << "TV stream cannot resume. Restart...";
            emit sig_RstTVPipeline();
            m_tv_wd = 0;
        }
    } else {
        qDebug() << "TV FPS:" << fps << "active:" << active_stream;
        m_tv_wd = 0;
    }
}

void GST_Wrapper::handleFpsUpdateIR(double fps, bool active_stream)
{
    if (fps < 0.1) {
        if (m_ir_wd < 10) {
            m_ir_wd++;
            qDebug() << "IR stream stalled. WD=" << m_ir_wd;
        } else {
            qDebug() << "IR stream cannot resume. Restart...";
            emit sig_RstIRPipeline();
            m_ir_wd = 0;
        }
    } else {
        qDebug() << "IR FPS:" << fps << "active:" << active_stream;
        m_ir_wd = 0;
    }
}
// ═══════════════════════════════════════════════════════════════════
//  CAMERA CHECK HELPERS
// ═══════════════════════════════════════════════════════════════════
static bool v4l2CtlHasFrame(const QString& device, int width, int height,
                            const QString& pixelformat, int timeoutMs)
{
    QProcess process;
    QStringList args;
    args << "-d" << device;
    if (width > 0 && height > 0)
        args << "--set-fmt-video=" + QString("width=%1,height=%2,pixelformat=%3")
                                         .arg(width).arg(height).arg(pixelformat);
    args << "--stream-mmap=3" << "--stream-count=1" << "--stream-to=/dev/null";

    process.start("v4l2-ctl", args);
    if (!process.waitForStarted(1000)) return false;
    if (!process.waitForFinished(timeoutMs)) { process.kill(); process.waitForFinished(); return false; }
    return (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0);
}

static bool v4l2CtlCheckWithRetries(const QString& name, const QString& device,
                                    int w, int h, const QString& fmt,
                                    int firstTo, int retryTo, int retries)
{
    for (int i = 0; i <= retries; ++i) {
        g_printerr("[CAM CHECK] %s attempt %d/%d\n", name.toUtf8().constData(), i+1, retries+1);
        if (v4l2CtlHasFrame(device, w, h, fmt, i == 0 ? firstTo : retryTo)) return true;
    }
    g_printerr("[CAM CHECK] %s FAILED\n", name.toUtf8().constData());
    return false;
}

// ═══════════════════════════════════════════════════════════════════
//  WATCHDOG (MPEG-TS)
//
//  Watchdog checks ENCODE pipeline health (state + camera staleness).
//  Transport is independent — its failure never triggers encode restart.
// ═══════════════════════════════════════════════════════════════════
// BUG-R2-2: общий cooldown для пересоздания encode-пайплайна по инициативе
// watchdog'а. Раньше проверка «30 с момента последнего рестарта» была зашита только в
// stale-TV ветви; ветвь «pipeline not PLAYING» вызывала restartMpegTsPipeline()
// без всякого cooldown — пока камера/энкодер не восстановятся, пайплайн
// пересоздавался каждый 10-секундный тик, каждый раз с блокировкой
// worker-потока на serviceIspCtrl("stop") (до ~16 с) и повторным
// gst_parse_launch.
// Теперь оба пути проходят через эту функцию. Рестарты по внешним причинам
// (bus ERROR, sig_GST_RestartMpegTs от UART) намеренно остаются немедленными:
// это редкие события, и маскировать их 30-секундным cooldown опасно.
bool GST_Wrapper::beginEncodeWatchdogRestart(qint64 nowMs)
{
    const qint64 last = m_lastEncodeWatchdogRestartMs;
    if (last > 0 && (nowMs - last) < ENCODE_WATCHDOG_COOLDOWN_MS) {
        qWarning() << "[Watchdog] Encode restart skipped: cooldown"
                   << (ENCODE_WATCHDOG_COOLDOWN_MS - (nowMs - last)) << "ms"
                   << "(last=" << last << " now=" << nowMs << ")";
        return false;
    }
    m_lastEncodeWatchdogRestartMs = nowMs;
    qInfo() << "[Watchdog] Encode restart cooldown armed at" << nowMs;
    return true;
}

void GST_Wrapper::onMpegTsWatchdogTimeout()
{
    if (m_shutdownMode.load(std::memory_order_relaxed)) return;   // на выходе ничего не рестартим
    if (!m_mpegTsPipeline) return;
    // ISP ещё останавливается/поднимается: не дёргаем пайплайн, даже если он
    // временно ушёл из PLAYING из-за пропажи /dev/video*.
    if (m_ispWatchdogRestartActive.load(std::memory_order_relaxed)) return;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    GstState current = GST_STATE_VOID_PENDING;
    gst_element_get_state(m_mpegTsPipeline, &current, nullptr, 0);

    if (current != GST_STATE_PLAYING) {
        // Пайплайн мёртв — ISP его не воскресит, поэтому здесь полный рестарт
        // остаётся единственным рабочим вариантом. BUG-R2-2: cooldown обязателен
        // и здесь — иначе при недоступной камере get_state() остаётся не-PLAYING
        // после каждого рестарта, и watchdog запускает новый цикл каждые 10 с.
        qWarning() << "[Watchdog] Encode pipeline not PLAYING"
                   << gst_element_state_get_name(current) << "— restart";
        if (!beginEncodeWatchdogRestart(now)) return;
        restartMpegTsPipeline();
        return;
    }

    const bool tvStale = m_tvEnInPipeline && !m_tvUseTestSrc &&
                         (now - m_tvLastFrameMs.load() > WATCHDOG_TIMEOUT_MS);
    const bool irStale = m_irEnInPipeline && !m_irUseTestSrc &&
                         (now - m_irLastFrameMs.load() > WATCHDOG_TIMEOUT_MS);

    if (tvStale || irStale) {
        // Достоверный признак живого видео — TS-пакеты с выхода mpegtsmux.
        // Pad-probes на очередях могут не срабатывать (буфер-листы, смена пада),
        // тогда watchdog «видит» stale при полностью исправном потоке и напрасно
        // рестартит ISP/encode. Сверяем счётчик за период между тиками watchdog.
        const long long muxNow = m_muxOutPkts.load(std::memory_order_relaxed);
        const bool muxAlive = (muxNow != m_lastWatchdogMuxPkts);
        m_lastWatchdogMuxPkts = muxNow;

        if (muxAlive) {
            qWarning() << "[Watchdog] Camera stale ignored: mux still producing TS (pkts="
                       << muxNow << ") — refresh frame probes";
            m_tvLastFrameMs.store(now);
            m_irLastFrameMs.store(now);
            return;
        }

        // ─── Выбор ветви восстановления при РЕАЛЬНОМ mux-stall ────────────────
        // Таблица принятия решения (irStale / tvStale → действие):
        //   false / false → сюда не попадаем (нет флага stale);
        //   true  / *     → рестарт isp-goen220 с cooldown 30 с + grace 5 с.
        //                   ISP обслуживает ИК-камеру: это единственный случай,
        //                   когда его перезапуск может что-то исправить. При
        //                   одновременном tvStale сохраняем прежнее поведение
        //                   (приоритет ИК), encode/transport остаются живыми.
        //   false / true  → пересоздать MPEG-TS encode-пайплайн с cooldown 30 с.
        //                   Это и есть TV-only: ИК в пайплайне отсутствует
        //                   (m_irEnInPipeline == false или videotestsrc), либо ИК
        //                   присутствует и здоров. ISP здесь не поможет TV, а
        //                   v4l2src пропавшей камеры остаётся в PLAYING — поэтому
        //                   ветка «pipeline not PLAYING» выше срабатывает не всегда.
        //                   Пересоздание encode поднимает TV-ветвь заново и
        //                   переоткрывает /dev/video*, не трогая транспорт/кольцо.
        // Cooldown есть в ОБЕИХ ветвях, чтобы watchdog (тик 10 с) не дёргал
        // восстановление, пока предыдущая попытка ещё продолжается.
        if (irStale) {
            qWarning() << "[Watchdog] Camera stale tv=" << tvStale << "ir=" << irStale
                       << "mux stopped (pkts=" << muxNow
                       << ") — restart isp-goen220 only (encode/transport kept alive)";
            restartIspForStaleCameras();
            return;
        }

        // irStale == false && tvStale == true: рестарт ISP бесполезен/вреден.
        qWarning() << "[Watchdog] Camera stale tv=" << tvStale << "ir=" << irStale
                   << "mux stopped (pkts=" << muxNow
                   << ", irInPipeline=" << m_irEnInPipeline
                   << ") — TV-only/stale TV: recreate MPEG-TS encode pipeline";
        if (!beginEncodeWatchdogRestart(now)) return;
        // restartMpegTsPipeline() сам остановит watchdog до появления нового
        // пайплайна; run_GST_StreamMPEG_TS() перезапустит таймер и сбросит метки
        // кадров, так что m_startupInProgress и sig_STREAM_RDY не затрагиваются.
        restartMpegTsPipeline();
    }
}

// ═══════════════════════════════════════════════════════════════════
//  FORCE STOP PIPELINE HELPER
// ═══════════════════════════════════════════════════════════════════
static bool forceStopPipeline(GstElement *pipeline, gint timeout_ms = 3000)
{
    if (!pipeline) return true;

    gst_element_send_event(pipeline, gst_event_new_eos());
    GstStateChangeReturn ret = gst_element_set_state(pipeline, GST_STATE_NULL);
    if (ret == GST_STATE_CHANGE_SUCCESS || ret == GST_STATE_CHANGE_NO_PREROLL)
        return true;

    GstState current = GST_STATE_VOID_PENDING;
    ret = gst_element_get_state(pipeline, &current, nullptr, timeout_ms * GST_MSECOND);
    if (ret == GST_STATE_CHANGE_SUCCESS || ret == GST_STATE_CHANGE_NO_PREROLL)
        return true;

    qWarning() << "Pipeline stuck in" << gst_element_state_get_name(current)
               << ", sending FLUSH";

    GstIterator *pads = gst_element_iterate_pads(pipeline);
    GValue item = G_VALUE_INIT;
    gboolean done = FALSE;
    while (!done) {
        switch (gst_iterator_next(pads, &item)) {
        case GST_ITERATOR_OK: {
            GstPad *pad = GST_PAD(g_value_get_object(&item));
            gst_pad_send_event(pad, gst_event_new_flush_start());
            gst_pad_send_event(pad, gst_event_new_flush_stop(TRUE));
            g_value_unset(&item);
            break;
        }
        case GST_ITERATOR_DONE: done = TRUE; break;
        case GST_ITERATOR_RESYNC: gst_iterator_resync(pads); break;
        case GST_ITERATOR_ERROR: done = TRUE; break;
        }
    }
    g_value_unset(&item);
    gst_iterator_free(pads);

    ret = gst_element_get_state(pipeline, &current, nullptr, timeout_ms * GST_MSECOND);
    return (ret == GST_STATE_CHANGE_SUCCESS || ret == GST_STATE_CHANGE_NO_PREROLL);

}

// ═══════════════════════════════════════════════════════════════════
//  PIPELINE INIT / START / STOP / RESTART
// ═══════════════════════════════════════════════════════════════════
void GST_Wrapper::gst_PipelineInit()
{
    emit sig_STREAM_RDY();

    if (sm->settings_store.mpeg_ts_en) {
        gst_Start_MPEG_TS_Pipeline();
    } else {
        connect(this, &GST_Wrapper::sig_RstIRPipeline, this, &GST_Wrapper::proc_RestartIRPipeline);
        connect(this, &GST_Wrapper::sig_RstTVPipeline, this, &GST_Wrapper::proc_RestartTVPipeline);
        gst_StartTVPipeline();
        gst_StartIRPipeline();
    }
    emit sig_STREAM_RDY();

    // Проверка камер завершена: дальше сервис работает на доступной(ых) камере(ах).
    // Снимаем «стартовый» режим, чтобы настоящий зависший пайп всё ещё отслеживался
    // watchdog'ом Main_app.
    m_startupInProgress.store(false, std::memory_order_relaxed);
}

bool GST_Wrapper::serviceIspCtrl(const char* s_action)
{
    const QString action = QString::fromLatin1(s_action ? s_action : "restart");
    const bool isStop = (action == QLatin1String("stop"));
    const QByteArray dev = sm->settings_store.ir_cam_isp_video_device.toLocal8Bit();
    constexpr int POLL_MS = 200;

    // Быстрый путь STOP: если сервис уже dead и ISP-процессов нет, не дёргаем
    // sudo/service и не задерживаем worker-поток на завершении процесса.
    if (isStop) {
        const IspUnitState pre = readIspUnitState();
        const bool stoppedState = pre.sub == QLatin1String("dead")
                                  || pre.sub == QLatin1String("failed");
        if (pre.ok && stoppedState && ispProcessesRunning() == 1) {
            g_printerr("[ISP] stop: already %s, no ISP processes — nothing to wait\n",
                       pre.sub.toLatin1().constData());
            return true;
        }
    }

    // ── 1. Команда сервису (прежний вызов сохранён) ─────────────────────
    const IspCmdResult cmd = runIspCommand(
        QStringLiteral("sudo"),
        {QStringLiteral("-n"), QStringLiteral("/usr/sbin/service"),
         QStringLiteral("isp-goen220"), action},
        10000);
    const bool commandOk = cmd.finished && cmd.exitCode == 0;
    if (!cmd.finished) {
        g_printerr("[ISP] %s: service command timeout (killed)\n", action.toLatin1().constData());
    } else if (!commandOk) {
        g_printerr("[ISP] %s: service command failed (%d): %s\n",
                   action.toLatin1().constData(), cmd.exitCode,
                   cmd.err.trimmed().constData());
    }

    if (isStop) {
        // ── 2a. STOP: ждём РЕАЛЬНОЙ остановки, а не исчезновения узла ────
        // access(dev) здесь только информативен: V4L2-ноды часто остаются
        // в /dev даже после dead. Критерий готовности: SubState=dead И
        // ISP-процессов нет (pgrep -f ... == 1).
        constexpr int STOP_TIMEOUT_MS = 15000;
        g_printerr("[ISP] stop: waiting for SubState=dead + no ISP processes (<= %d ms)\n",
                   STOP_TIMEOUT_MS);

        for (int waited = 0; waited <= STOP_TIMEOUT_MS; waited += POLL_MS) {
            const IspUnitState st = readIspUnitState();
            const bool stopped = st.ok
                                 && (st.sub == QLatin1String("dead")
                                     || st.sub == QLatin1String("failed"));
            const int procs = stopped ? ispProcessesRunning() : -1;
            if (stopped && procs == 1) {
                g_printerr("[ISP] stop OK: SubState=%s, no ISP processes "
                           "(node %s %s — informational only)\n",
                           st.sub.toLatin1().constData(),
                           dev.constData(),
                           access(dev.constData(), R_OK | W_OK) == 0 ? "present" : "absent");
                return true;
            }
            if (waited < STOP_TIMEOUT_MS) QThread::msleep(POLL_MS);
        }

        const IspUnitState st = readIspUnitState();
        const int procs = ispProcessesRunning();
        g_printerr("[ISP] stop FAILED: ActiveState=%s SubState=%s, ISP processes=%d "
                   "(pgrep: 1=none/0=found/-1=error); pipeline will NOT be built\n",
                   st.active.isEmpty() ? "?" : st.active.toLatin1().constData(),
                   st.sub.isEmpty() ? "?" : st.sub.toLatin1().constData(),
                   procs);
        return false;
    }

    // ── 2b. START/RESTART: active + running + камеры + маркер ISP ───────
    // Маркер ищем только в записях, созданных ПОСЛЕ команды, иначе старый
    // «connect AIQ success» из прошлого запуска даст ложную готовность.
    const qint64 sinceSec = QDateTime::currentSecsSinceEpoch() - 1;

    constexpr int UNIT_TIMEOUT_MS = 15000;
    IspUnitState unit;
    for (int waited = 0; waited <= UNIT_TIMEOUT_MS; waited += POLL_MS) {
        unit = readIspUnitState();
        if (unit.ok && unit.active == QLatin1String("active") &&
            unit.sub == QLatin1String("running"))
            break;
        if (waited < UNIT_TIMEOUT_MS) QThread::msleep(POLL_MS);
    }
    if (!(unit.ok && unit.active == QLatin1String("active") &&
          unit.sub == QLatin1String("running"))) {
        g_printerr("[ISP] %s FAILED: unit not active/running after %d ms "
                   "(ActiveState=%s SubState=%s)\n",
                   action.toLatin1().constData(), UNIT_TIMEOUT_MS,
                   unit.active.isEmpty() ? "?" : unit.active.toLatin1().constData(),
                   unit.sub.isEmpty() ? "?" : unit.sub.toLatin1().constData());
        return false;
    }

    // Обе камеры ISP должны быть открытыми и доступными до создания v4l2src.
    constexpr int NODE_TIMEOUT_MS = 10000;
    const char *nodes[] = {"/dev/video11", "/dev/video31", dev.constData()};
    bool nodesReady = false;
    for (int waited = 0; waited <= NODE_TIMEOUT_MS; waited += POLL_MS) {
        nodesReady = true;
        for (const char *node : nodes) {
            if (access(node, R_OK | W_OK) != 0) { nodesReady = false; break; }
        }
        if (nodesReady) break;
        if (waited < NODE_TIMEOUT_MS) QThread::msleep(POLL_MS);
    }
    if (!nodesReady) {
        g_printerr("[ISP] %s FAILED: camera nodes not ready after %d ms "
                   "(/dev/video11, /dev/video31, %s)\n",
                   action.toLatin1().constData(), NODE_TIMEOUT_MS, dev.constData());
        return false;
    }

    // Маркер готовности ISP в journald (или аналог) — только новые записи.
    const QString markerCmd = QStringLiteral(
        "journalctl -u isp-goen220.service --since @%1 --no-pager -n 200 2>/dev/null "
        "| grep -E 'connect AIQ success|socket accept' >/dev/null")
        .arg(sinceSec);
    constexpr int MARKER_TIMEOUT_MS = 10000;
    bool markerSeen = false;
    for (int waited = 0; waited <= MARKER_TIMEOUT_MS; waited += 500) {
        const IspCmdResult r = runIspCommand(QStringLiteral("/bin/sh"),
                                              {QStringLiteral("-c"), markerCmd}, 3000);
        if (r.finished && r.exitCode == 0) { markerSeen = true; break; }
        if (waited < MARKER_TIMEOUT_MS) QThread::msleep(500);
    }
    if (!markerSeen) {
        const IspCmdResult tail = runIspCommand(
            QStringLiteral("/bin/sh"),
            {QStringLiteral("-c"),
             QStringLiteral("journalctl -u isp-goen220.service -n 8 --no-pager 2>/dev/null")},
            3000);
        g_printerr("[ISP] %s FAILED: readiness marker ('connect AIQ success' / "
                   "'socket accept') not seen within %d ms; journal tail: %s\n",
                   action.toLatin1().constData(), MARKER_TIMEOUT_MS,
                   tail.out.trimmed().constData());
        return false;
    }

    if (!commandOk) {
        g_printerr("[ISP] %s FAILED: service command reported an error "
                   "(unit is ready, but cycle is not confirmed)\n",
                   action.toLatin1().constData());
        return false;
    }

    g_printerr("[ISP] %s OK: ActiveState=active SubState=running, "
               "/dev/video11 + /dev/video31 ready, AIQ marker seen (since @%lld)\n",
               action.toLatin1().constData(), static_cast<long long>(sinceSec));
    return true;
}

void GST_Wrapper::restartIspForStaleCameras()
{
    if (m_shutdownMode.load(std::memory_order_relaxed)) return;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_lastIspWatchdogRestartMs > 0 &&
        (now - m_lastIspWatchdogRestartMs) < ISP_WATCHDOG_COOLDOWN_MS) {
        qWarning() << "[Watchdog] ISP restart skipped: cooldown"
                   << (ISP_WATCHDOG_COOLDOWN_MS - (now - m_lastIspWatchdogRestartMs)) << "ms";
        return;
    }
    m_lastIspWatchdogRestartMs = now;

    // Запрещаем bus_call'у сносить пайплайн на ошибках v4l2src, пока ISP
    // останавливается/поднимается (узел /dev/video* на это время пропадает).
    m_ispWatchdogRestartActive.store(true, std::memory_order_relaxed);

    qWarning() << "[Watchdog] Restarting isp-goen220 only (encode/transport kept alive)";
    const bool ispReady = serviceIspCtrl("restart");
    // serviceIspCtrl теперь блокирует до реальной готовности: dead-фаза,
    // active/running, обе камеры и маркер ISP. grace-окно поверх этого —
    // защита от первых кадров с ошибкой, а не замена проверки готовности.
    if (ispReady)
        qWarning() << "[Watchdog] isp-goen220 restart finished: active/running + cameras ready";
    else
        qWarning() << "[Watchdog] isp-goen220 restart FAILED: not ready (see [ISP] log above)";

    // Даём камере несколько секунд после появления устройства: первые кадры
    // часто приходят с ошибкой, которая не должна вызывать полный рестарт.
    QTimer::singleShot(ISP_ERROR_GRACE_MS, this, [this]() {
        m_ispWatchdogRestartActive.store(false, std::memory_order_relaxed);
        qDebug() << "[Watchdog] ISP error suppression window closed";
    });
}

void GST_Wrapper::gst_Start_MPEG_TS_Pipeline()
{
    // На завершении процесса конвейеры не поднимаем: иначе watchdog/отложенные
    // singleShot'ы возродят захват уже после proc_stopCapture и удержание /dev/video*.
    if (m_shutdownMode.load(std::memory_order_relaxed)) return;

    // Захват снова активен: сбрасываем флаг остановки, чтобы последующий
    // proc_stopCapture в runtime-сценариях не превратился в no-op.
    m_captureStopped = false;

    // Не плодим второй encode pipeline/fdsink при гонке retry/restart/watchdog.
    // Легитимный restart обнуляет m_mpegTsPipeline заранее, поэтому сюда не попадёт.
    if (m_mpegTsPipeline) return;

    // Повтор запуска остаётся прежним: труба/транспорт не сносятся.
    auto scheduleEncodeStartRetry = [this]() {
        if (!m_shutdownMode.load(std::memory_order_relaxed) && !m_encodeStartRetryPending) {
            m_encodeStartRetryPending = true;
            QTimer::singleShot(ENCODE_START_RETRY_MS, this, [this]() {
                m_encodeStartRetryPending = false;
                if (m_shutdownMode.load(std::memory_order_relaxed)) return;
                if (m_IsActive_MPEG_TS && !m_mpegTsPipeline) gst_Start_MPEG_TS_Pipeline();
            });
        }
    };

    // ── ИНВАРИАНТ КОДА GST_Wrapper ──────────────────────────────────────
    // ISP-цикл выполняется ДО сборки пайплайна:
    //   stop → SubState=dead + ISP-процессов нет → start → active/running →
    //   /dev/video11 + /dev/video31 → маркер готовности ISP (AIQ).
    // Поздний restart внутри run_GST_StreamMPEG_TS убран: v4l2src больше не
    // создаётся поверх занятых/перезапускаемых V4L2-нод.
    if (sm->settings_store.ir_cam_en) {
        if (!serviceIspCtrl("stop")) {
            g_printerr("[Encode] ISP stop incomplete — MPEG-TS pipeline NOT built\n");
            scheduleEncodeStartRetry();
            return;
        }
        if (!serviceIspCtrl("start")) {
            g_printerr("[Encode] ISP not ready (active/running + cameras + AIQ) — "
                       "MPEG-TS pipeline NOT built\n");
            scheduleEncodeStartRetry();
            return;
        }
    } else {
        g_printerr("[Encode] IR disabled — ISP cycle skipped (TV-only pipeline)\n");
    }

    m_mpegTsPipeline = run_GST_StreamMPEG_TS(
        sm->settings_store.tv_cam_video_device,
        sm->settings_store.ir_cam_isp_video_device,
        sm->settings_store.ip_host,
        sm->settings_store.mpeg_ts_port);

    if (!m_mpegTsPipeline) {
        g_printerr("[Encode] Failed to create MPEG-TS pipeline (camera not ready?)\n");
        // Устройство камеры могло быть перезагружено/ещё не готово. Не бросаем конвейер
        // мёртвым: watchdog «немой» без pipeline, поэтому планируем повторный запуск.
        // Труба и транспорт остаются целыми — данные польются, как только ISP вернётся.
        scheduleEncodeStartRetry();
        return;
    }

    // Успешный запуск — сбрасываем флаг повтора, чтобы не блокировать будущие попытки.
    m_encodeStartRetryPending = false;

    // Bus polling (NO gst_bus_add_watch — requires GLib loop which is absent)
    if (!m_busPollTimer) {
        m_busPollTimer = new QTimer(this);
        m_busPollTimer->setInterval(BUS_POLL_INTERVAL_MS);
        connect(m_busPollTimer, &QTimer::timeout, this, &GST_Wrapper::pollBus);
    }
    m_busPollTimer->start();

    gst_element_set_state(m_mpegTsPipeline, GST_STATE_PLAYING);
    m_IsActive_MPEG_TS = true;

    // SRT-only: pump переливает кольцо←encode в appsrc транспорта.
    // В RTP-режиме mux идёт сразу в udpsink внутри encode-пайплайна —
    // ни кольца, ни pump, ни отдельного транспорта нет.
    if (sm->settings_store.mpeg_ts_use_srt) {
        startPumpThread();
        startTransportPipeline();
    } else {
        qInfo() << "[MPEG-TS] RTP/UDP direct (no ring/pump, minimal latency)";
    }

    // Пайп поднят с РЕАЛЬНОЙ TV-камерой → разрешаем Main_app подключить EV9500M.
    // В videotestsrc-fallback (m_tvUseTestSrc) сигнал не идёт: реальной камеры нет.
    if (m_tvEnInPipeline && !m_tvUseTestSrc)
        emit sig_RealTvCameraUp();
}

void GST_Wrapper::gst_StartTVPipeline()
{
    if (m_shutdownMode.load(std::memory_order_relaxed)) return;   // на выходе конвейеры не поднимаем
    m_pipelineTV = run_GST_TVStream(sm->settings_store.tv_cam_video_device,
                                    sm->settings_store.ip_host, 5000);
    if (!m_pipelineTV) { g_printerr("Failed to create TV pipeline\n"); return; }
    gst_element_set_state(m_pipelineTV, GST_STATE_PLAYING);
    m_IsActiveTV = true;
}

void GST_Wrapper::gst_StartIRPipeline()
{
    if (m_shutdownMode.load(std::memory_order_relaxed)) return;   // на выходе конвейеры не поднимаем
    m_pipelineIR = run_GST_IRStreamISP(sm->settings_store.ir_cam_isp_video_device,
                                       sm->settings_store.ip_host, 5008);
    if (!m_pipelineIR) { g_printerr("Failed to create IR pipeline\n"); return; }
    gst_element_set_state(m_pipelineIR, GST_STATE_PLAYING);
    m_IsActiveIR = true;
}

void GST_Wrapper::stopPipeline(GstElement* pipeline, gint timeout_ms)
{
    if (!pipeline) return;

    gst_element_set_state(pipeline, GST_STATE_NULL);
    // Ждём переход конечным таймаутом: без него get/set_state на зависшем v4l2-источнике
    // может стоять вечно и сорвать всё завершение процесса.
    const GstStateChangeReturn ret =
            gst_element_get_state(pipeline, nullptr, nullptr, timeout_ms * GST_MSECOND);

    if (ret == GST_STATE_CHANGE_ASYNC || ret == GST_STATE_CHANGE_FAILURE) {
        qWarning() << "[GST] pipeline still busy after" << timeout_ms << "ms";
        // В режиме завершения объект НЕ освобождаем: unref «под» незавершённым
        // streaming-переходом даёт зависание/крах на выходе (утечка на уходящий процесс безопаснее).
        if (!m_shutdownMode.load(std::memory_order_relaxed))
            gst_object_unref(pipeline);
        return;
    }

    gst_object_unref(pipeline);

}

void GST_Wrapper::restartIRPipeline()
{
    if (m_shutdownMode.load(std::memory_order_relaxed)) return;
    if (m_pipelineIR) { stopPipeline(m_pipelineIR); m_pipelineIR = nullptr; m_IsActiveIR = false; }
    QTimer::singleShot(100, this, &GST_Wrapper::gst_StartIRPipeline);
}

void GST_Wrapper::restartTVPipeline()
{
    if (m_shutdownMode.load(std::memory_order_relaxed)) return;
    if (m_pipelineTV) { stopPipeline(m_pipelineTV); m_pipelineTV = nullptr; }
    QTimer::singleShot(100, this, &GST_Wrapper::gst_StartTVPipeline);
}

void GST_Wrapper::proc_RestartIRPipeline() { restartIRPipeline(); }
void GST_Wrapper::proc_RestartTVPipeline() { restartTVPipeline(); }

void GST_Wrapper::stopMpegTsPipeline()
{
    m_IsActive_MPEG_TS = false;
    if (m_busPollTimer) m_busPollTimer->stop();
    if (m_mpegTsWatchdog) m_mpegTsWatchdog->stop();

    if (m_trackerThread) {
        TrackerCmd cmd; cmd.type = TrackerCmd::STOP;
        m_trackerThread->submitCmd(cmd);
        m_trackerThread->setActiveChannel(-1);
    }

    m_telemSrc = nullptr;
    m_tvEnInPipeline = false;  m_irEnInPipeline = false;
    m_tvUseTestSrc   = false;  m_irUseTestSrc   = false;
    m_activeTrackerChannel = -1;
    m_chanEnabled[TV_CH] = false; m_chanEnabled[IR_CH] = false;

    stopTransportPipeline();   // гасит appsrc → освобождает возможный блокированный push
    stopPumpThread();          // join pump только после нейтрализации downstream
    m_tsRing.clear();

    releaseMpegTsBuffers();   // FLUSH падов + EOS + NULL + unref + сброс кольца/appsrc
    serviceIspCtrl("stop");


}

void GST_Wrapper::releaseMpegTsBuffers()
{
    // 1) Отвязываем pump и выбрасываем накопленный TS до сноса encode:
    //    буферы в кольце и в appsrc удерживают dmabuf-память энкодера.
    setPumpAppsrc(nullptr);
    m_tsRing.clear();

    // 2) Транспорт оставляем живым (SRT caller → 169.254.0.3:52516 не рвём),
    //    но сбрасываем очеред/appsrc flush — это освобождает уже запушенные
    //    GstBuffer, которые иначе копятся при каждом [Encode] restart.
    if (m_transportPipeline) {
        GstElement *src = gst_bin_get_by_name(GST_BIN(m_transportPipeline), "transport_src");
        if (src) {
            GstPad *pad = gst_element_get_static_pad(src, "src");
            if (pad) {
                gst_pad_send_event(pad, gst_event_new_flush_start());
                gst_pad_send_event(pad, gst_event_new_flush_stop(TRUE));
                gst_object_unref(pad);
            }
            gst_object_unref(src);
        }
    }

    // 3) Полный останов encode: EOS → NULL → wait → unref.
    //    Не посылаем FLUSH на каждый pad дерева: для v4l2src/аппаратного
    //    энкодера это оставляет источник в сброшенном состоянии, после чего
    //    пересозданный pipeline перестаёт выдавать TS.
    if (m_mpegTsPipeline) {
        forceStopPipeline(m_mpegTsPipeline, 3000);
        gst_object_unref(m_mpegTsPipeline);
        m_mpegTsPipeline = nullptr;
    }

    m_telemSrc = nullptr;
    m_tvEnInPipeline = false;  m_irEnInPipeline = false;
    m_tvUseTestSrc   = false;  m_irUseTestSrc   = false;

    g_printerr("[Encode] buffers released (ring/appsrc flushed, encode pads flushed)\n");
}

void GST_Wrapper::restartMpegTsPipeline()
{
    if (!m_IsActive_MPEG_TS && !m_mpegTsPipeline) return;

    // BUG-R2-2 diag: видно, кто инициировал пересоздание encode и в каком
    // состоянии был watchdog до остановки (должен снова стартовать в run_GST_StreamMPEG_TS).
    g_printerr("[Encode] restart requested (watchdog=%s active, pipeline=%s, "
               "encode-cooldown-last=%lld ms)\n",
               (m_mpegTsWatchdog && m_mpegTsWatchdog->isActive()) ? "Y" : "N",
               m_mpegTsPipeline ? "Y" : "N",
               static_cast<long long>(m_lastEncodeWatchdogRestartMs));

    // Stop encode ONLY — pipe + transport pipeline stay alive
    if (m_mpegTsWatchdog) m_mpegTsWatchdog->stop();

    if (m_trackerThread) {
        TrackerCmd cmd; cmd.type = TrackerCmd::STOP;
        m_trackerThread->submitCmd(cmd);
        m_trackerThread->setActiveChannel(-1);
    }

    m_telemSrc = nullptr;
    m_tvEnInPipeline = false;  m_irEnInPipeline = false;
    m_tvUseTestSrc   = false;  m_irUseTestSrc   = false;
    m_activeTrackerChannel = -1;
    m_chanEnabled[TV_CH] = false; m_chanEnabled[IR_CH] = false;

    // Перед повторной сборкой пайплайна сбрасываем все удерживаемые буферы
    // (кольцо, appsrc, pad-очереди encode). gst_Start_MPEG_TS_Pipeline()
    // сам выполнит необходимый ISP stop/start перед захватом камер.
    releaseMpegTsBuffers();
    g_printerr("[Encode] restarting MPEG-TS pipeline now\n");
    gst_Start_MPEG_TS_Pipeline();
}

void GST_Wrapper::proc_stopCapture()
{
    // Идемпотентно: сигнал sig_GST_StopCapture и proc_shutdownAndQuit могут прийти оба;
    // повторный проход дал бы двойной gst_object_unref() → abort на завершении.
    bool expected = false;
    if (!m_captureStopped.compare_exchange_strong(expected, true)) return;

    const gint budget = m_shutdownMode.load(std::memory_order_relaxed) ? 1500 : 3000;
    g_printerr("[GST] stopCapture begin (budget %d ms/pipeline)\n", budget);

    // Таймеры гасим первыми, чтобы watchdog/bus не дёргали уже остановленный конвейер
    // и не поставили в очередь новый рестарт.
    if (m_mpegTsWatchdog) m_mpegTsWatchdog->stop();
    if (m_busPollTimer)   m_busPollTimer->stop();

    // Порядок важен: сначала источники (камеры), затем encode-конвейер (пишет в кольцо),
    // затем pump/транспорт. fakesink-drain гарантирует, что encode не зависает даже при
    // остановленном транспорте — блокировки на полном pipe больше нет.
    if (m_pipelineIR) { stopPipeline(m_pipelineIR, budget); m_pipelineIR = nullptr; m_IsActiveIR = false; }
    if (m_pipelineTV) { stopPipeline(m_pipelineTV, budget); m_pipelineTV = nullptr; m_IsActiveTV = false; }

    // Внутри: транспорт → pump(join) → кольцо → encode-конвейер (unref + обнуление).
    if (m_mpegTsPipeline || m_transportPipeline || m_pumpRun.load()) {
        m_IsActive_MPEG_TS = false;
        stopMpegTsPipeline();
    }

    stopTrackerThread();
    g_printerr("[GST] stopCapture done\n");
}

void GST_Wrapper::proc_shutdownAndQuit()
{
    // Выполняется в worker-потоке: очистка уже поставлена в очередь раньше
    // (proc_stopCapture), ждём её фактического выполнения, затем выходим из event loop.
    m_shutdownMode.store(true, std::memory_order_release);

    // Останавливаемся здесь, если вызов по сигналу не дошёл (идемпотентно).
    proc_stopCapture();

    if (thread) thread->quit();   // → finished → proc_Thread_Finished
}

void GST_Wrapper::proc_Thread_Finished()
{
    if (m_busPollTimer) { m_busPollTimer->stop(); delete m_busPollTimer; m_busPollTimer = nullptr; }
    if (m_mpegTsWatchdog) { m_mpegTsWatchdog->stop(); delete m_mpegTsWatchdog; m_mpegTsWatchdog = nullptr; }

    // Транспорт → pump(join) → кольцо. Сначала гасим appsrc (освобождает возможный
    // блокированный push), затем join pump-потока, затем очищаем кольцо.
    stopTransportPipeline();
    stopPumpThread();
    m_tsRing.clear();

    stopTrackerThread();

    const gint budget = 1500;
    if (m_pipelineIR)    { stopPipeline(m_pipelineIR, budget);       m_pipelineIR = nullptr; }
    if (m_pipelineTV)    { stopPipeline(m_pipelineTV, budget);       m_pipelineTV = nullptr; }
    if (m_mpegTsPipeline){ stopPipeline(m_mpegTsPipeline, budget);   m_mpegTsPipeline = nullptr; }

    g_printerr("[GST] worker thread finished, all pipelines released\n");
}

// ═══════════════════════════════════════════════════════════════════
//  run_GST_StreamMPEG_TS — MAIN PIPELINE BUILDER
//
//  KEY DESIGN FOR AUTONOMOUS OPERATION (days without SRT):
//
//  tv_enc_queue: leaky=2, max-buffers=4   ← drops frames when mux blocked
//  ir_enc_queue: leaky=2, max-buffers=4   ← drops frames when mux blocked
//  mux_output_queue: NOT leaky, max-buffers=4  ← small buffer before srtsink
//
//  When SRT is not connected (wait-for-connection=true):
//    srtsink does NOT accept data → mux blocks on src pad
//    tv_enc_queue / ir_enc_queue are LEAKY → drop frames, encoder NOT blocked
//    tee NOT blocked → tracker branch WORKS
//
//  When SRT connects:
//    srtsink starts accepting → mux unblocks → TS flows normally
// ═══════════════════════════════════════════════════════════════════
GstElement* GST_Wrapper::run_GST_StreamMPEG_TS(
    QString tvDevice, QString irDevice, QString clientIP, qint32 portUDP)
{
    m_mpegTsParams = { tvDevice, irDevice, clientIP, portUDP };

    const QByteArray tvBA = tvDevice.toLocal8Bit();
    const QByteArray irBA = irDevice.toLocal8Bit();
    const auto& cfg = sm->settings_store;

    // ─── Подмена энкодера (MPEG-TS.Encoder_Plugin) ────────────────
    // Прод: mpph265enc (Rockchip MPP, аппаратный H.265).
    // QEMU: x265enc / openh264enc — программные fallback'ы, т.к. в sysroot
    // нет mpph265enc, а /dev/mpp_service в qemu-user отсутствует.
    // Имена элементов tv_enc / ir_enc НЕ меняются: по ним ищутся энкодеры
    // для force-key-unit, watchdog и диагностики.
    const QString encPlugin = cfg.mpeg_ts_encoder_plugin;
    const bool encIsH264 = (encPlugin == "openh264enc");
    // Повторяем параметры потока, чтобы приемник мог восстановиться после
    // потери RTP-пакетов или MPEG-TS буфера с IDR-кадром.
    const QString encParse = encIsH264 ? QStringLiteral("h264parse config-interval=1")
                                       : QStringLiteral("h265parse config-interval=1");
    const QString encEsCaps = encIsH264
        ? QStringLiteral("video/x-h264,stream-format=byte-stream,alignment=au")
        : QStringLiteral("video/x-h265,stream-format=byte-stream,alignment=au");
    // Rockchip MPP принимает NV12; x265enc/openh264enc — только I420
    // (проверено gst-inspect-1.0: NV12 в их sink-caps отсутствует).
    const QString encRawFmt = (encPlugin == "mpph265enc")
        ? QStringLiteral("NV12") : QStringLiteral("I420");

#ifdef NEW_PROTOCOL_ENABLED
    const int selectedVideoChannel =
        m_mpegVideoChannel.load(std::memory_order_relaxed);
    // Keep both camera encoders alive. Channel switching only changes the
    // selector before mpegtsmux, so the RTP/MPEG transport is never torn down.
    bool tvEn  = cfg.tv_cam_en;
    bool irEn  = cfg.ir_cam_en;
#else
    // Legacy transport exposes both MPEG-TS PIDs (256=TV, 257=TPV).
    // Channel commands must not tear down or rebuild either encoder branch.
    bool tvEn  = cfg.tv_cam_en;
    bool irEn  = cfg.ir_cam_en;
#endif
    const bool telEn = cfg.mpeg_ts_telemetry_en;

    m_tvUseTestSrc = false;
    m_irUseTestSrc = false;

    if (tvEn) {
        tvEn = v4l2CtlCheckWithRetries("TV", cfg.tv_cam_video_device,
                                       cfg.tv_cam_width, cfg.tv_cam_height, "RGB3",
                                       cfg.tv_cam_first_frame_timeout_ms,
                                       cfg.cam_frame_retry_timeout_ms,
                                       cfg.cam_frame_restart_count);
    }
    if (irEn) {
        irEn = v4l2CtlCheckWithRetries("IR", cfg.ir_cam_video_device,
                                       cfg.ir_cam_width*2, cfg.ir_cam_height, "GREY",
                                       cfg.ir_cam_first_frame_timeout_ms,
                                       cfg.cam_frame_retry_timeout_ms,
                                       cfg.cam_frame_restart_count);
    }
#ifdef NEW_PROTOCOL_ENABLED
    // Keep both MPEG branches available even if one physical camera is
    // temporarily unavailable. The unavailable branch uses the existing
    // synthetic source and can be selected without rebuilding the pipeline.
    if (cfg.tv_cam_en && !tvEn) {
        tvEn = true;
        m_tvUseTestSrc = true;
    }
    if (cfg.ir_cam_en && !irEn) {
        irEn = true;
        m_irUseTestSrc = true;
    }
#endif
    if (!tvEn && !irEn) {
        g_printerr("[MPEG-TS] No cameras → videotestsrc fallback\n");
#ifdef NEW_PROTOCOL_ENABLED
        if (selectedVideoChannel == TV_CH) {
            tvEn = true;
            m_tvUseTestSrc = true;
        } else {
            irEn = true;
            m_irUseTestSrc = true;
        }
#else
        tvEn = true;
        irEn = true;
        m_tvUseTestSrc = true;
        m_irUseTestSrc = true;
#endif
        // Синтетика: watchdog Main_app не должен завершать процесс по таймауту.
        m_syntheticVideo.store(true, std::memory_order_relaxed);
    } else {
        m_syntheticVideo.store(false, std::memory_order_relaxed);
    }

    // ISP-цикл (stop → dead → start → running → камеры) уже выполнен в
    // gst_Start_MPEG_TS_Pipeline() ДО вызова этой функции. Повторный restart
    // здесь создавал гонку: v4l2src открывал ноды до готовности ISP →
    // "Failed to allocate required memory". Оставляем проверки камер ниже
    // как есть, но больше не дёргаем сервис из середины сборки пайплайна.

    m_tvEnInPipeline = tvEn;
    m_irEnInPipeline = irEn;
    m_tvTrackerSegmentSeen.store(false, std::memory_order_relaxed);
    m_irTrackerSegmentSeen.store(false, std::memory_order_relaxed);

    if (!tvEn && !irEn && !telEn) { g_printerr("[MPEG-TS] Nothing enabled\n"); return nullptr; }

    const bool tvFlip = cfg.tv_cam_flip_180;
    const bool irFlip = cfg.ir_cam_flip_180;
    const bool useSrt = cfg.mpeg_ts_use_srt;
    const int srtTsAlignment = cfg.mpeg_ts_srt_ts_packet_count;

    const int muxAlignment = useSrt ? srtTsAlignment : 7;

    // ─── Build pipeline string ─────────────────────────────────────
    QString pipe;
    auto appendPipe = [&](const QString &s) { if (!pipe.isEmpty()) pipe += " "; pipe += s; };

    // Ветка трекера может идти на СВОЕЙ частоте, независимо от кодировщика:
    //   0  — нет videorate, кадры идут с нативной частоты камеры (TV до 60 к/с,
    //        ИК до 60 Гц по даташитам);
    //   >0 — отдельный videorate с заданной частотой.
    const int trackerFps = cfg.trackerCtl.trackerFps;
    const QString trackerRate = (trackerFps > 0)
        ? QString(" videorate ! video/x-raw,framerate=%1/1 !").arg(trackerFps)
        : QString();
#ifdef NEW_PROTOCOL_ENABLED
    // RAW 1280x1024 over UDP currently supports up to about 25 frames/s:
    // higher rates exceed the tested sender/receiver pacing budget.
    const int tvEncoderFps = qBound(1, cfg.tv_cam_target_fps, 25);
    constexpr int tvOutputWidth = 1280;
    constexpr int tvOutputHeight = 1024;
#else
    const int tvEncoderFps = cfg.tv_cam_target_fps;
#endif

    // TV branch
    if (tvEn) {
        QString tvSource = m_tvUseTestSrc
                               ? QString("videotestsrc name=tv_testsrc is-live=true do-timestamp=true pattern=0 ! "
                                         "video/x-raw,format=BGR,width=%1,height=%2,framerate=%3/1")
                                     .arg(cfg.tv_cam_width).arg(cfg.tv_cam_height).arg(cfg.tv_cam_target_fps)
                               : QString("v4l2src device=%1 do-timestamp=true ! "
                                         "video/x-raw,format=BGR,width=%2,height=%3")
                                     .arg(tvBA.data()).arg(cfg.tv_cam_width).arg(cfg.tv_cam_height);

        QString tvEncoderInput = QStringLiteral(
                                  " tv_tee. ! queue leaky=2 max-size-buffers=4 max-size-bytes=0 max-size-time=0 !");
#ifdef NEW_PROTOCOL_ENABLED
        const int sourceWidth = qMax(1, cfg.tv_cam_width);
        const int sourceHeight = qMax(1, cfg.tv_cam_height);
        const double sourceAspect = static_cast<double>(sourceWidth) / sourceHeight;
        const double outputAspect = static_cast<double>(tvOutputWidth) / tvOutputHeight;
        int cropLeft = 0;
        int cropRight = 0;
        int cropTop = 0;
        int cropBottom = 0;
        if (sourceAspect > outputAspect) {
            const int croppedWidth = qMax(1, qRound(sourceHeight * outputAspect));
            const int horizontalCrop = qMax(0, sourceWidth - croppedWidth);
            cropLeft = horizontalCrop / 2;
            cropRight = horizontalCrop - cropLeft;
        } else if (sourceAspect < outputAspect) {
            const int croppedHeight = qMax(1, qRound(sourceWidth / outputAspect));
            const int verticalCrop = qMax(0, sourceHeight - croppedHeight);
            cropTop = verticalCrop / 2;
            cropBottom = verticalCrop - cropTop;
        }

        tvEncoderInput += QStringLiteral(
                                  " videocrop top=%1 bottom=%2 left=%3 right=%4 !"
                                  " videoscale ! video/x-raw,width=%5,height=%6 !"
                                  // Протокол_.odt: ТВ-поток — 1280x1024, GRAYSCALE, 8 бит.
                                  " videoconvert ! video/x-raw,format=GRAY8 !")
                              .arg(cropTop)
                              .arg(cropBottom)
                              .arg(cropLeft)
                              .arg(cropRight)
                              .arg(tvOutputWidth)
                              .arg(tvOutputHeight);
#endif
        tvEncoderInput += QStringLiteral(
                                  " videoconvert ! video/x-raw,format=%1 !"
                                  " videoflip name=tv_flip method=%2 !"
                                  " videorate ! video/x-raw,framerate=%3/1 !"
                                  " %4 name=tv_enc ! %5 !"
                                  " %6 !"
                                  " queue name=tv_enc_queue leaky=2 max-size-buffers=4 max-size-bytes=0 max-size-time=0 !"
#ifdef NEW_PROTOCOL_ENABLED
                                  " video_selector.sink_0");
#else
                                  " mux.sink_256");
#endif
        tvEncoderInput = tvEncoderInput
                             .arg(encRawFmt)
                             .arg(tvFlip ? "rotate-180" : "none")
                             .arg(tvEncoderFps)
                             .arg(encPlugin)
                             .arg(encParse)
                             .arg(encEsCaps);

        const QString tvHead = QString(
                                  " ! queue leaky=2 max-size-buffers=2 max-size-bytes=0 max-size-time=0 ! tee name=tv_tee"
                                  // Encoder branch → mux.sink_256
                                  ) + tvEncoderInput +
                                  QString(
                                  // Tracker branch → fakesink (частота — trackerRate)
                                  " tv_tee. ! queue name=tv_trk_queue leaky=2 max-size-buffers=1 max-size-bytes=0 max-size-time=0 !");
        appendPipe(tvSource + tvHead + trackerRate + QString(
                                  " videoconvert ! video/x-raw,format=RGB,width=%1,height=%2 !"
                                  " videoflip name=tv_flip_track method=%3 !"
                                  " fakesink name=tv_trk_sink sync=false")
                                  .arg(cfg.tv_cam_width).arg(cfg.tv_cam_height)
                                  .arg(tvFlip ? "rotate-180" : "none"));
    }

    // IR branch
    if (irEn) {
        QString irSource = m_irUseTestSrc
                               ? QString("videotestsrc name=ir_testsrc is-live=true do-timestamp=true pattern=0 ! "
                                         "video/x-raw,format=I420,width=%1,height=%2,framerate=%3/1")
                                     .arg(cfg.ir_cam_width).arg(cfg.ir_cam_height).arg(cfg.ir_cam_target_fps)
                               : QString("v4l2src device=%1 do-timestamp=true ! "
                                         // v4l2 не управляет частотой камеры — она фиксирована
                                         // железом (до 60 Гц). framerate в caps был лишним
                                         // фильтром; videorate перенесён в ветку кодировщика,
                                         // трекер видит все нативные кадры камеры.
                                         "video/x-raw,width=%2,height=%3")
                                     .arg(irBA.data()).arg(cfg.ir_cam_width).arg(cfg.ir_cam_height);

        const QString irHead = QString(
                                  " ! queue leaky=2 max-size-buffers=2 max-size-bytes=0 max-size-time=0 ! tee name=ir_tee"
                                  // Encoder branch → mux.sink_257 (частота кодировщика)
                                  " ir_tee. ! queue leaky=2 max-size-buffers=4 max-size-bytes=0 max-size-time=0 !"  // ← LEAKY! protects tee
                                  " videorate ! video/x-raw,framerate=%1/1 !"
                                  // BUG-R2-1: ИК-ветка ТОЖЕ нуждается в привязке формата под энкодер.
                                  // Раньше videoconvert/format=... был только в TV-ветке; с
                                  // x265enc/openh264enc (только I420) реальная ИК-камера
                                  // (ISP отдаёт NV12/GREY) не стыковалась с enc:
                                  //   gst-launch: «не удалось соединить ir_flip и ir_enc».
                                  // В QEMU-синтетике IR-videotestsrc сразу I420 — дефект
                                  // не проявлялся. mpph265enc получает NV12 (identity
                                  // convert), программные кодеки — I420.
                                  " videoconvert ! video/x-raw,format=%6 !"
                                  " videoflip name=ir_flip method=%2 !"
                                  " %3 name=ir_enc ! %4 !"
                                  " %5 !"
                                  " queue name=ir_enc_queue leaky=2 max-size-buffers=4 max-size-bytes=0 max-size-time=0 !"  // ← LEAKY! protects tee
#ifdef NEW_PROTOCOL_ENABLED
                                  " video_selector.sink_1"
#else
                                  " mux.sink_257"
#endif
                                  // Tracker branch → fakesink (частота — trackerRate)
                                  " ir_tee. ! queue name=ir_trk_queue leaky=2 max-size-buffers=1 max-size-bytes=0 max-size-time=0 !")
                                  .arg(cfg.ir_cam_target_fps)
                                  .arg(irFlip ? "rotate-180" : "none")
                                  .arg(encPlugin)
                                  .arg(encParse)
                                  .arg(encEsCaps)
                                  .arg(encRawFmt);    // %6 — формат входа энкодера (I420/NV12)
        appendPipe(irSource + irHead + trackerRate + QString(
                                  " videoconvert ! video/x-raw,format=RGB,width=%1,height=%2 !"
                                  " videoflip name=ir_flip_track method=%3 !"
                                  " fakesink name=ir_trk_sink sync=false")
                                  .arg(cfg.ir_cam_width).arg(cfg.ir_cam_height)
                                  .arg(irFlip ? "rotate-180" : "none"));
    }

    // Telemetry
    if (telEn) {
        appendPipe(
            "appsrc name=telem_src is-live=true format=time do-timestamp=true "
            "caps=\"meta/x-klv,parsed=true\" !"
            " queue leaky=2 max-size-buffers=4 max-size-bytes=0 max-size-time=0 !"  // ← LEAKY! protects appsrc
            " mux.sink_512");
    }

    // Mux → сеть:
    //  • SRT: mux → fakesink → pad-probe → TsRingBuffer → pump → appsrc → srtsink
    //         (надёжно, но с короткими буферами для минимальной задержки)
    //  • RTP: mux → rtpmp2tpay → udpsink — прямая схема без кольца, минимальная задержка.
#ifdef NEW_PROTOCOL_ENABLED
    // Both encoders stay alive; input-selector chooses one elementary stream
    // before the single mux. This keeps the pipeline valid for RTP and SRT.
    appendPipe(QString(
                   "input-selector name=video_selector !"
                   " mpegtsmux name=mux alignment=%1 pcr-interval=40000"
                   " pat-interval=40000 pmt-interval=40000")
                   .arg(muxAlignment));
    appendPipe(" ! queue name=mux_output_queue leaky=downstream max-size-buffers=1"
               " max-size-bytes=0 max-size-time=0");
    if (useSrt) {
        appendPipe(" ! fakesink name=mpeg_ts_bridge_sink sync=false async=false");
    } else {
        appendPipe(QString(" ! rtpmp2tpay pt=33 mtu=1328 !"
                           " udpsink host=%1 port=%2 sync=false async=false")
                       .arg(clientIP).arg(portUDP));
    }
#else
    appendPipe(QString(
                   "mpegtsmux name=mux alignment=%1 pcr-interval=40000"
                   " pat-interval=40000 pmt-interval=40000")
                   .arg(muxAlignment));
    if (useSrt) {
        appendPipe(" ! fakesink name=mpeg_ts_bridge_sink sync=false async=false");
    } else {
        appendPipe(QString(
                       " ! queue name=mux_output_queue leaky=downstream"
                       " max-size-buffers=1 max-size-bytes=0 max-size-time=0 !"
                       " rtpmp2tpay pt=33 mtu=1328 !"
                       " udpsink host=%1 port=%2 sync=false async=false")
                       .arg(clientIP).arg(portUDP));
    }
#endif

    g_printerr("\n============================================================\n");
    g_printerr("MPEG-TS: %s | TV:%s%s IR:%s%s Tel:%s\n",
               useSrt ? "SRT" : "RTP/UDP",
               tvEn ? "Y" : "N", m_tvUseTestSrc ? "(test)" : "",
               irEn ? "Y" : "N", m_irUseTestSrc ? "(test)" : "",
               telEn ? "Y" : "N");
    if (!useSrt)
        g_printerr("MPEG-TS destination: %s:%d (RTP payload type 33)\n",
                   clientIP.toLocal8Bit().constData(), portUDP);
    g_printerr("============================================================\n\n");

    // ─── Create pipeline ───────────────────────────────────────────
    GError *err = nullptr;
    GstElement *pipeline = gst_parse_launch(pipe.toUtf8().constData(), &err);
    if (err || !pipeline) {
        g_printerr("Pipeline parse error: %s\n", err ? err->message : "nullptr");
        g_printerr("Pipeline description: %s\n", pipe.toLocal8Bit().constData());
        if (err) g_error_free(err);
        if (pipeline) gst_object_unref(pipeline);
        return nullptr;
    }

 #ifdef NEW_PROTOCOL_ENABLED
    {
        GstElement *selector = gst_bin_get_by_name(GST_BIN(pipeline), "video_selector");
        if (selector) {
            GstPad *pad = gst_element_get_static_pad(
                selector, selectedVideoChannel == TV_CH ? "sink_0" : "sink_1");
            if (pad) {
                g_object_set(selector, "active-pad", pad, nullptr);
                gst_object_unref(pad);
            }
            gst_object_unref(selector);
        }
    }
 #endif

    const struct {
        const char *element;
        std::atomic_bool *segmentSeen;
    } trackerQueues[] = {
        { "tv_trk_queue", &m_tvTrackerSegmentSeen },
        { "ir_trk_queue", &m_irTrackerSegmentSeen },
    };
    for (const auto &trackerQueue : trackerQueues) {
        if (GstElement *queue = gst_bin_get_by_name(GST_BIN(pipeline), trackerQueue.element)) {
            if (GstPad *pad = gst_element_get_static_pad(queue, "src")) {
                gst_pad_add_probe(
                    pad,
                    static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_BUFFER
                                                 | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),
                    &GST_Wrapper::trackerSegmentGuardProbe,
                    trackerQueue.segmentSeen,
                    nullptr);
                gst_object_unref(pad);
            }
            gst_object_unref(queue);
        }
    }

    // Encoder settings. Набор свойств зависит от выбранного плагина:
    //   mpph265enc  — bps / bps-max / bps-min (байт/с), gop (кадры);
    //   x265enc     — bitrate (кбит/с), key-int-max (кадры);
    //   openh264enc — bitrate (бит/с), gop-size (кадры).
    // tv_enc / ir_enc ищутся по тем же именам, что и в строке пайплайна.
    auto configureEncoder = [&encPlugin](GstElement *enc, qint32 targetBps, qint32 fps) {
        if (!enc) return;
        if (encPlugin == "x265enc") {
            const guint kbps = static_cast<guint>(qMax<qint32>(1, (targetBps + 500) / 1000));
            g_object_set(enc, "bitrate", kbps,
                         "key-int-max", static_cast<gint>(fps), nullptr);
        } else if (encPlugin == "openh264enc") {
            g_object_set(enc, "bitrate", static_cast<guint>(targetBps),
                         "gop-size", static_cast<gint>(fps), nullptr);
        } else {
            const guint64 bps = static_cast<guint64>(targetBps);
            g_object_set(enc, "bps", bps, "gop", static_cast<guint>(fps),
                         "bps-max", static_cast<guint64>(bps * 1.2),
                         "bps-min", static_cast<guint64>(bps * 0.8), nullptr);
        }
    };
    if (tvEn) {
        GstElement *enc = gst_bin_get_by_name(GST_BIN(pipeline), "tv_enc");
        configureEncoder(enc, cfg.tv_cam_enc_target_bps, tvEncoderFps);
        if (enc) gst_object_unref(enc);
    }
    if (irEn) {
        GstElement *enc = gst_bin_get_by_name(GST_BIN(pipeline), "ir_enc");
        configureEncoder(enc, cfg.ir_cam_enc_target_bps, cfg.ir_cam_target_fps);
        if (enc) gst_object_unref(enc);
    }

    // Telemetry appsrc
    if (telEn) {
        m_telemSrc = gst_bin_get_by_name(GST_BIN(pipeline), "telem_src");
        if (!m_telemSrc) g_printerr("WARNING: telem_src not found\n");
    }

    // Tracker + probes
#ifndef NEW_PROTOCOL_ENABLED
    if (!m_trackerThread) {
        m_trackerThread = new TrackerThread(&m_frameSlot, this);
        m_trackerThread->start();
    }
    m_iniPath = (QCoreApplication::applicationDirPath() + "/tracking.ini").toStdString();

    if (tvEn) {
        GstElement *sink = gst_bin_get_by_name(GST_BIN(pipeline), "tv_trk_sink");
        if (sink) {
            GstPad *p = gst_element_get_static_pad(sink, "sink");
            if (p) { gst_pad_add_probe(p,  (GstPadProbeType)(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST), &trackerFrameProbe, this, nullptr); gst_object_unref(p); }
            gst_object_unref(sink);
        }
    }
    if (irEn) {
        GstElement *sink = gst_bin_get_by_name(GST_BIN(pipeline), "ir_trk_sink");
        if (sink) {
            GstPad *p = gst_element_get_static_pad(sink, "sink");
            if (p) { gst_pad_add_probe(p,  (GstPadProbeType)(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST), &trackerFrameProbe, this, nullptr); gst_object_unref(p); }
            gst_object_unref(sink);
        }
    }

    TrackerCmd tcmd; tcmd.type = TrackerCmd::REINIT; tcmd.iniPath = m_iniPath;
    m_trackerThread->submitCmd(tcmd);
    enableChan(tvEn ? TV_CH : IR_CH);
#endif

    // Camera watchdog probes (on encoder queues BEFORE mux — always see frames)
    m_tvLastFrameMs.store(QDateTime::currentMSecsSinceEpoch());
    m_irLastFrameMs.store(QDateTime::currentMSecsSinceEpoch());

    if (tvEn) {
        GstElement *q = gst_bin_get_by_name(GST_BIN(pipeline), "tv_enc_queue");
        if (q) { GstPad *p = gst_element_get_static_pad(q, "src");
            if (p) { gst_pad_add_probe(p, GST_PAD_PROBE_TYPE_BUFFER, &tvFrameProbe, this, nullptr); gst_object_unref(p); }
            gst_object_unref(q); }
    }
    if (irEn) {
        GstElement *q = gst_bin_get_by_name(GST_BIN(pipeline), "ir_enc_queue");
        if (q) { GstPad *p = gst_element_get_static_pad(q, "src");
            if (p) { gst_pad_add_probe(p, GST_PAD_PROBE_TYPE_BUFFER, &irFrameProbe, this, nullptr); gst_object_unref(p); }
            gst_object_unref(q); }
    }

    // ─── SRT-only: кольцо TS + pad-probe на sink-pad fakesink ────────
    // В RTP-режиме mux идёт сразу в udpsink — кольцо и probe не нужны.
    if (useSrt) {
        initTsBridge();
        GstElement *bridge_sink = gst_bin_get_by_name(GST_BIN(pipeline), "mpeg_ts_bridge_sink");
        if (bridge_sink) {
            GstPad *snk = gst_element_get_static_pad(bridge_sink, "sink");
            if (snk) {
                gst_pad_add_probe(snk,
                                  (GstPadProbeType)(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST),
                                  &GST_Wrapper::mpegtsBridgeProbe, this, nullptr);
                gst_object_unref(snk);
            } else {
                g_printerr("[Encode] bridge_sink has no sink pad\n");
            }
            gst_object_unref(bridge_sink);
        } else {
            g_printerr("[Encode] mpeg_ts_bridge_sink not found\n");
        }
    }

    // Диагностика mux: считаем буферы на его src-pad, чтобы по [Bridge]-логу видеть,
    // выдаёт ли mpegtsmux пакеты вообще.
    // ВАЖНО: mpegtsmux с alignment= выдаёт данные сгруппированным GstBufferList, а не
    // одиночными GstBuffer. Зонд обязан слушать ОБА типа (BUFFER | BUFFER_LIST) — иначе
    // на выходе mux он не сработает и покажет ложный mux_out_total=0 (при живом потоке).
    {
        GstElement *muxe = gst_bin_get_by_name(GST_BIN(pipeline), "mux");
        if (muxe) {
            GstPad *msrc = gst_element_get_static_pad(muxe, "src");
            if (msrc) {
                gst_pad_add_probe(msrc,
                                  (GstPadProbeType)(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST),
                                  &GST_Wrapper::muxOutProbe, this, nullptr);
                gst_object_unref(msrc);
            }
            // Входные счётчики по pad'ам: различают «кадры не доходят до mux» (in=0)
            // от «mux ждёт пустой live-pad телеметрии» (in256/257>0, klv=0).
            const struct { const char *pad; std::atomic<long long> *ctr; } inProbes[] = {
                { "sink_256", &m_muxIn256 },
                { "sink_257", &m_muxIn257 },
                { "sink_512", &m_muxInKlv },
            };
            for (const auto &ip : inProbes) {
                GstPad *sp = gst_element_get_static_pad(muxe, ip.pad);
                if (sp) {
                    gst_pad_add_probe(sp, GST_PAD_PROBE_TYPE_BUFFER,
                                      &GST_Wrapper::muxSinkCountProbe, ip.ctr, nullptr);
                    gst_object_unref(sp);
                } else {
                    g_printerr("[Encode] mux pad %s not found for in-probe\n", ip.pad);
                }
            }
            gst_object_unref(muxe);
        } else {
            g_printerr("[Encode] mux element not found for diag probe\n");
        }
    }

    // Watchdog timer
    m_mpegTsPipeline = pipeline;
    if (tvEn || irEn) {
        if (!m_mpegTsWatchdog) {
            m_mpegTsWatchdog = new QTimer(this);
            m_mpegTsWatchdog->setInterval(WATCHDOG_INTERVAL_MS);
            connect(m_mpegTsWatchdog, &QTimer::timeout, this, &GST_Wrapper::onMpegTsWatchdogTimeout);
        }
        m_mpegTsWatchdog->start();
    }

    return pipeline;
}

// ═══════════════════════════════════════════════════════════════════
//  TELEMETRY
// ═══════════════════════════════════════════════════════════════════
bool GST_Wrapper::pushTelemetry(const void *data, gsize len, GstClockTime)
{
    if (!m_telemSrc || !m_mpegTsPipeline || !m_IsActive_MPEG_TS) return false;

    // ЗДЕСЬ НЕЛЬЗЯ вызывать gst_element_get_state(): даже с конечным таймаутом
    // он блокирует event loop GST-потока на каждом тике (25 Гц), а при
    // переходном состоянии конвейера — до таймаута за раз: watchdog/pollBus
    // голодают, а KLV-пуш начинает конкурировать с видео за потоки mux.
    // Готовность конвейера косвенно проверяется через clock/base_time ниже:
    // пока конвейер не PLAYING, gst_element_get_clock() вернёт NULL.
    GstClock     *clock     = gst_element_get_clock(m_mpegTsPipeline);
    GstClockTime  base_time = gst_element_get_base_time(m_mpegTsPipeline);
    if (!clock || base_time == GST_CLOCK_TIME_NONE) {
        if (clock) gst_object_unref(clock);
        return true;
    }

    GstClockTime pts = gst_clock_get_time(clock) - base_time;
    gst_object_unref(clock);
    if (pts > (G_MAXUINT64 >> 1)) return true;

    GstBuffer *buf = gst_buffer_new_allocate(nullptr, len, nullptr);
    if (!buf) return false;
    gst_buffer_fill(buf, 0, data, len);
    GST_BUFFER_PTS(buf)      = pts;
    GST_BUFFER_DTS(buf)      = pts;
    // Период отправки телеметрии — 40 мс (25 Гц). Длительность 100 мс заставляла
    // mpegtsmux ждать «будущие» KLV-данные и задерживать TS-вывод.
    GST_BUFFER_DURATION(buf) = GST_SECOND / 25;

    GstFlowReturn ret = GST_FLOW_ERROR;
    g_signal_emit_by_name(m_telemSrc, "push-buffer", buf, &ret);
    gst_buffer_unref(buf);
    if (ret != GST_FLOW_OK) {
        const long long fails = m_telemetryPushFail.fetch_add(1, std::memory_order_relaxed) + 1;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastTelemetryErrLogMs > 5000) {
            m_lastTelemetryErrLogMs = now;
            g_printerr("[KLV] push-buffer flow=%d (fails=%lld)\n",
                       static_cast<int>(ret), fails);
        }
    }
    return (ret == GST_FLOW_OK);
}

void GST_Wrapper::proc_MPEG_TS_Telemetry(QByteArray datagram)
{
    if (datagram.isEmpty() || !m_IsActive_MPEG_TS) return;
    pushTelemetry(datagram.constData(), static_cast<gsize>(datagram.size()), GST_CLOCK_TIME_NONE);
}

// ═══════════════════════════════════════════════════════════════════
//  run_GST_TVStream (non-MPEGTS standalone mode)
// ═══════════════════════════════════════════════════════════════════
GstElement *GST_Wrapper::run_GST_TVStream(QString videoDevice, QString clientIP, qint32 portUDP)
{
    // ... same as before (unchanged) ...
    GstElement* pipeline   = gst_pipeline_new("video-pipeline");
    GstElement* src        = gst_element_factory_make("v4l2src", "source");
    GstElement* capsfilter = gst_element_factory_make("capsfilter", "caps");
    GstElement* queue      = gst_element_factory_make("queue", "queue");
    GstElement* tee        = gst_element_factory_make("tee", "tv_tee");
    GstElement* videorate  = gst_element_factory_make("videorate", "rate");
    GstElement* capsfilter1= gst_element_factory_make("capsfilter", "caps1");
    GstElement* encoder    = gst_element_factory_make("mpph265enc", "encoder");
    GstElement* rtppay     = gst_element_factory_make("rtph265pay", "rtppay");
    GstElement* sink       = gst_element_factory_make("udpsink", "sink");
    GstElement* queue2     = gst_element_factory_make("queue", "tv_trk_queue");
    GstElement* trk_sink   = gst_element_factory_make("fakesink", "tv_trk_sink");

    if (!pipeline||!src||!capsfilter||!queue||!tee||!videorate||!capsfilter1||!encoder||!rtppay||!sink||!queue2||!trk_sink) {
        g_printerr("Failed to create TV elements\n"); return nullptr;
    }

    GstCaps* caps = gst_caps_new_simple("video/x-raw", "width", G_TYPE_INT, sm->settings_store.tv_cam_width,
                                        "height", G_TYPE_INT, sm->settings_store.tv_cam_height,
                                        "format", G_TYPE_STRING, "BGR", nullptr);
    g_object_set(capsfilter, "caps", caps, nullptr); gst_caps_unref(caps);

    auto devBA = QByteArray(videoDevice.toLocal8Bit());
    g_object_set(src, "device", devBA.constData(), "min-buffers", 16, nullptr);
    g_object_set(queue, "leaky", 2, nullptr);
    g_object_set(queue2, "leaky", 2, nullptr);

    GstCaps* caps1 = gst_caps_new_simple("video/x-raw", "framerate", GST_TYPE_FRACTION, sm->settings_store.tv_cam_target_fps, 1, nullptr);
    g_object_set(capsfilter1, "caps", caps1, nullptr); gst_caps_unref(caps1);

    g_object_set(encoder, "bps", sm->settings_store.tv_cam_enc_target_bps, "gop", sm->settings_store.tv_cam_target_fps,
                 "bps-max", (guint64)(sm->settings_store.tv_cam_enc_target_bps*1.2),
                 "bps-min", (guint64)(sm->settings_store.tv_cam_enc_target_bps*0.8), nullptr);
    g_object_set(rtppay, "config-interval", 1, "pt", 96, "aggregate-mode", 0, nullptr);

    auto ipBA = QByteArray(clientIP.toLocal8Bit());
    g_object_set(sink, "host", ipBA.constData(), "port", portUDP, "sync", true, "async", false, nullptr);

    gst_bin_add_many(GST_BIN(pipeline), src,capsfilter,queue,tee,videorate,capsfilter1,encoder,rtppay,sink,queue2,trk_sink,nullptr);
    if (!gst_element_link_many(src,capsfilter,queue,tee,videorate,capsfilter1,encoder,rtppay,sink,nullptr)) {
        g_printerr("TV encoder link failed\n"); gst_object_unref(pipeline); return nullptr;
    }

    GstPad *ts = gst_element_request_pad_simple(tee, "src_%u");
    GstPad *qs = gst_element_get_static_pad(queue2, "sink");
    if (gst_pad_link(ts, qs) != GST_PAD_LINK_OK) { gst_object_unref(ts); gst_object_unref(qs); gst_object_unref(pipeline); return nullptr; }
    gst_object_unref(qs);
    if (!gst_element_link(queue2, trk_sink)) { gst_object_unref(ts); gst_object_unref(pipeline); return nullptr; }
    gst_object_unref(ts);

#ifndef NEW_PROTOCOL_ENABLED
    GstPad *sp = gst_element_get_static_pad(trk_sink, "sink");
    if (sp) { gst_pad_add_probe(sp, GST_PAD_PROBE_TYPE_BUFFER, &trackerFrameProbe, this, nullptr); gst_object_unref(sp); }
#endif

    GstPad *qp = gst_element_get_static_pad(queue, "src");
    if (qp) { gst_pad_add_probe(qp, GST_PAD_PROBE_TYPE_BUFFER, &tvFrameProbe, this, nullptr); gst_object_unref(qp); }

#ifndef NEW_PROTOCOL_ENABLED
    if (!m_trackerThread) { m_trackerThread = new TrackerThread(&m_frameSlot, this); m_trackerThread->start(); }
    m_iniPath = (QCoreApplication::applicationDirPath() + "/tracking.ini").toStdString();
    TrackerCmd tc; tc.type = TrackerCmd::REINIT; tc.iniPath = m_iniPath; m_trackerThread->submitCmd(tc);
    m_activeTrackerChannel = TV_CH; m_trackerThread->setActiveChannel(TV_CH);
#endif

    return pipeline;
}

// ═══════════════════════════════════════════════════════════════════
//  run_GST_IRStreamISP (non-MPEGTS standalone mode)
// ═══════════════════════════════════════════════════════════════════
GstElement *GST_Wrapper::run_GST_IRStreamISP(QString videoDevice, QString clientIP, qint32 portUDP)
{
    GstElement* pipeline   = gst_pipeline_new("ir-pipeline");
    GstElement* src        = gst_element_factory_make("v4l2src", "source");
    GstElement* queue      = gst_element_factory_make("queue", "queue");
    GstElement* capsfilter = gst_element_factory_make("capsfilter", "caps");
    GstElement* videorate  = gst_element_factory_make("videorate", "rate");
    GstElement* capsfilter1= gst_element_factory_make("capsfilter", "caps1");
    GstElement* g16        = gst_element_factory_make("gray16togray8", "scaler");
    GstElement* capsfilter2= gst_element_factory_make("capsfilter", "caps2");
    GstElement* convert2   = gst_element_factory_make("videoconvert", "convert2");
    GstElement* encoder    = gst_element_factory_make("mpph265enc", "encoder");
    GstElement* rtppay     = gst_element_factory_make("rtph265pay", "payloader");
    GstElement* sink       = gst_element_factory_make("udpsink", "sink");

    GstElement* tee         = gst_element_factory_make("tee", "ir_tee");
    GstElement* queue2      = gst_element_factory_make("queue", "ir_trk_queue");
    GstElement* trk_convert = gst_element_factory_make("videoconvert", "ir_trk_convert");
    GstElement* trk_caps    = gst_element_factory_make("capsfilter", "ir_trk_caps");
    GstElement* trk_sink    = gst_element_factory_make("fakesink", "ir_trk_sink");

    if (!pipeline||!src||!queue||!capsfilter||!videorate||!capsfilter1||!g16||!capsfilter2||!convert2||!encoder||!rtppay||!sink||!tee||!queue2||!trk_convert||!trk_caps||!trk_sink) {
        g_printerr("Failed to create IR elements\n"); return nullptr;
    }

    GstCaps* caps = gst_caps_new_simple("video/x-raw", "width", G_TYPE_INT, sm->settings_store.ir_cam_width,
                                        "height", G_TYPE_INT, sm->settings_store.ir_cam_height, nullptr);
    g_object_set(capsfilter, "caps", caps, nullptr); gst_caps_unref(caps);

    auto devBA = QByteArray(videoDevice.toLocal8Bit());
    g_object_set(src, "device", devBA.constData(), "do-timestamp", TRUE, "min-buffers", 7, nullptr);
    g_object_set(queue, "leaky", 2, nullptr);

    GstCaps* caps1 = gst_caps_new_simple("video/x-raw","framerate",GST_TYPE_FRACTION,sm->settings_store.ir_cam_target_fps,1,nullptr);
    g_object_set(capsfilter1,"caps",caps1,nullptr); gst_caps_unref(caps1);

    GstCaps* caps2 = gst_caps_new_simple("video/x-raw","format",G_TYPE_STRING,"GRAY8","width",G_TYPE_INT,sm->settings_store.ir_cam_width,
                                         "height",G_TYPE_INT,sm->settings_store.ir_cam_height,"framerate",GST_TYPE_FRACTION,sm->settings_store.ir_cam_target_fps,1,nullptr);
    g_object_set(capsfilter2,"caps",caps2,nullptr); gst_caps_unref(caps2);

    GstCaps* trkOutCaps = gst_caps_new_simple("video/x-raw","format",G_TYPE_STRING,"RGB","width",G_TYPE_INT,sm->settings_store.ir_cam_width,
                                              "height",G_TYPE_INT,sm->settings_store.ir_cam_height,nullptr);
    g_object_set(trk_caps,"caps",trkOutCaps,nullptr); gst_caps_unref(trkOutCaps);

    g_object_set(encoder,"bps",sm->settings_store.ir_cam_enc_target_bps,"gop",sm->settings_store.ir_cam_target_fps,
                 "bps-max",(guint64)(sm->settings_store.ir_cam_enc_target_bps*1.2),"bps-min",(guint64)(sm->settings_store.ir_cam_enc_target_bps*0.8),nullptr);
    g_object_set(rtppay,"config-interval",1,"pt",96,"aggregate-mode",0,nullptr);

    auto ipBA = QByteArray(clientIP.toLocal8Bit());
    g_object_set(sink,"host",ipBA.constData(),"port",portUDP,"sync",true,"async",false,nullptr);

    gst_bin_add_many(GST_BIN(pipeline),src,capsfilter,queue,tee,videorate,capsfilter1,g16,capsfilter2,convert2,encoder,rtppay,sink,queue2,trk_convert,trk_caps,trk_sink,nullptr);
    if (!gst_element_link_many(src,capsfilter,queue,tee,videorate,capsfilter1,g16,capsfilter2,convert2,encoder,rtppay,sink,nullptr)) {
        g_printerr("IR encoder link failed\n"); gst_object_unref(pipeline); return nullptr;
    }

    GstPad *ts = gst_element_request_pad_simple(tee, "src_%u");
    GstPad *qs = gst_element_get_static_pad(queue2,"sink");
    if (gst_pad_link(ts,qs)!=GST_PAD_LINK_OK) { gst_object_unref(ts); gst_object_unref(qs); gst_object_unref(pipeline); return nullptr; }
    gst_object_unref(qs);
    if (!gst_element_link_many(queue2,trk_convert,trk_caps,trk_sink,nullptr)) { gst_object_unref(ts); gst_object_unref(pipeline); return nullptr; }
    gst_object_unref(ts);

#ifndef NEW_PROTOCOL_ENABLED
    GstPad *sp = gst_element_get_static_pad(trk_sink,"sink");
    if (sp) { gst_pad_add_probe(sp, (GstPadProbeType)(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST),&trackerFrameProbe,this,nullptr); gst_object_unref(sp); }
#endif

    GstPad *qp = gst_element_get_static_pad(queue,"src");
    if (qp) { gst_pad_add_probe(qp, (GstPadProbeType)(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST),&irFrameProbe,this,nullptr); gst_object_unref(qp); }

    return pipeline;
}

