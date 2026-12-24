#ifndef GST_WRAPPER_H
#define GST_WRAPPER_H

#include <gst/gst.h>
#include <gst/app/gstappsrc.h>
#include <gst/video/video.h>
#include <QObject>
#include <QThread>
#include <QTimer>
#include <atomic>
#include <thread>
#include <mutex>

#include "settingsmanager.h"
#include "track/tracker_thread.h"
#include "ts_ring_buffer.h"

class GST_Wrapper : public QObject
{
    Q_OBJECT
    friend gboolean bus_call(GstBus*, GstMessage*, gpointer);

public:
    explicit GST_Wrapper(SettingsManager *sm = nullptr, QObject *parent = nullptr);
    ~GST_Wrapper() override;

    // Graceful shutdown for process termination (SIGINT/SIGTERM), mirroring the
    // "emit Close → delete" pattern used by the other UART drivers. Stops the
    // capture/encode pipelines and tracker, then deterministically quits and joins
    // the internal worker thread so transport pipeline + pipe fds + GStreamer
    // pipelines are released before the process exits. Idempotent.
    // Returns true if the worker thread was joined; false means some thread is still
    // running — the caller MUST NOT delete this object then (destroying a running
    // QThread aborts the process with qFatal) and should terminate via _exit().
    bool shutdownGracefully(int timeoutMs = 8000);

    // Синтетический режим: ни одной реальной v4l2-камеры нет, обе веткиencode
    // подняты на videotestsrc (см. run_GST_StreamMPEG_TS). Видеотракт при этом
    // полностью рабочий. Вызывается из главного потока (watchdog Main_app),
    // пишется из worker-потока — поэтому флаг атомарный.
    bool isSyntheticVideoMode() const { return m_syntheticVideo.load(std::memory_order_relaxed); }

    // Идёт первичное определение доступных камер (рестарт ISP + v4l2-ctl с таймаутом
    // до 7 с и повторами). Стартовый watchdog Main_app не должен завершать процесс
    // в этот период: сервис всё равно поднимется на доступной камере(ах).
    bool isStartupInProgress() const { return m_startupInProgress.load(std::memory_order_relaxed); }

    // Worker-поток стартует явно, после того как Main_app подключил sig_STREAM_RDY.
    // Иначе первый ready-сигнал из gst_PipelineInit() излучается без получателей и
    // теряется, из-за чего watchdog обрывает запуск во время проверки камер.
    void startWorker();

signals:
    void sig_STREAM_RDY();
    // MPEG-TS пайп поднят с РЕАЛЬНОЙ TV-камерой (ветка не videotestsrc). Main_app
    // по нему разрешает подключение EV9500M (UART-контроллер TV-камеры). В fallback
    // (обе ветки videotestsrc) сигнал НЕ испускается — UART трогать нечего.
    void sig_RealTvCameraUp();
    void sig_RstIRPipeline();
    void sig_RstTVPipeline();
    void sig_rdyOutObject(uint cx_out, uint cy_out, uint w_out, uint h_out);
    void sig_rdyOutRoi(uint cx_out, uint cy_out, uint w_out, uint h_out);
    void sig_rdyActiveLockTracking(bool active_out, bool tracking_out);

private slots:
    void handleFpsUpdateTV(double fps, bool active_stream);
    void handleFpsUpdateIR(double fps, bool active_stream);
    void proc_RestartIRPipeline();
    void proc_RestartTVPipeline();
    void proc_Thread_Finished();
    void onMpegTsWatchdogTimeout();
    void pollBus();

public slots:
    void proc_getOutObject();
    void proc_getOutRoi();
    void proc_setTargetObject(uint cx, uint cy, uint w, uint h);
    void proc_setStopTracking();
    void proc_getActiveLockTracking();
    void proc_setRoiExt(double ext);
    void proc_stopCapture();
    // Вызывается ВНУТРИ worker-потока при завершении процесса: сначала остановка
    // (proc_stopCapture), затем выход из event loop → finished → proc_Thread_Finished.
    void proc_shutdownAndQuit();
    void proc_MPEG_TS_Telemetry(QByteArray datagram);
    void proc_Switch_Channel(quint32 channel, quint8 en);
    // Рестарт MPEG-TS encode-конвейера. Публичный слот: вызывается из Main_app
    // (QMetaObject::invokeMethod, QueuedConnection) для восстановления после сбоя
    // UART EV9500M. Работает в worker-потоке GST_Wrapper.
    void restartMpegTsPipeline();

private:
    SettingsManager *sm = nullptr;
    // Указатель, а не член: если worker-поток завис и не поддаётся join'у, объект
    // QThread намеренно НЕ удаляется (удаление работающего QThread = qFatal → SIGABRT).
    QThread *thread = nullptr;

    // ─── Tracker ─────────────────────────────────────────────────
    FrameSlot      m_frameSlot;
    TrackerThread *m_trackerThread = nullptr;
    std::string    m_iniPath = "tracking.ini";

    // Режим завершения процесса: укороченные таймауты остановки конвейеров,
    // запрет любых рестартов и выход из event loop worker'а после очистки.
    std::atomic<bool> m_shutdownMode{false};
    // Защита от повторной остановки (proc_stopCapture приходит и по sig_GST_StopCapture,
    // и из proc_shutdownAndQuit): повторный unref конвейера = abort на выходе.
    std::atomic<bool> m_captureStopped{false};

    // ─── Pipelines ───────────────────────────────────────────────
    GstElement *m_pipelineIR         = nullptr;
    GstElement *m_pipelineTV         = nullptr;
    GstElement *m_mpegTsPipeline     = nullptr;  // encode: cameras→mux→probe(копия в кольцо)→fakesink
    GstElement *m_transportPipeline  = nullptr;  // transport: appsrc←pump→srtsink/udpsink
    GstElement *m_telemSrc           = nullptr;

    bool m_tvEnInPipeline  = false;
    bool m_irEnInPipeline  = false;
    bool m_tvUseTestSrc    = false;
    bool m_irUseTestSrc    = false;
    std::atomic<bool> m_syntheticVideo{false};  // обе ветки на videotestsrc (камеры недоступны)
    std::atomic<bool> m_startupInProgress{true}; // пока идёт рестарт ISP + проверка камер
    // BUG-R2-3: пишутся ИЗ ГЛАВНОГО потока в shutdownGracefully()/деструкторе,
    // а читаются/пишутся в worker-потоке (watchdog, bus_call, telemetry, restart).
    // Обычные bool здесь — data race (UB) и риск «оживить» пайплайн после остановки,
    // когда main уже выставил false, а worker видит старое true. atomic убирает гонку.
    std::atomic<bool> m_IsActive_MPEG_TS{false};
    std::atomic<bool> m_IsActiveTV{false};
    std::atomic<bool> m_IsActiveIR{false};
    std::atomic<int> m_mpegVideoChannel{0}; // 0: TV (PID 256), 1: IR/TPV (PID 257)
    std::atomic_bool m_tvTrackerSegmentSeen{false};
    std::atomic_bool m_irTrackerSegmentSeen{false};

    struct MpegTsParams {
        QString tvDevice;
        QString irDevice;
        QString clientIP;
        qint32  portUDP = 0;
    } m_mpegTsParams;

    // ─── Мост encode→transport: кольцо TS + pump-поток ──────────────
    // Kernel-pipe заменён на приложение-кольцо (TsRingBuffer): producer из
    // encode (pad-probe) пишет без блокировки, отдельный pump-поток переливает
    // в appsrc транспорта. Переполнение → дроп старых целых пакетов, а НЕ
    // backpressure на encode. Это даёт независимость по backpressure.
    TsRingBuffer            m_tsRing;
    std::thread             m_pumpThread;
    std::atomic<bool>       m_pumpRun{false};        // pump активен (encode жив)
    std::atomic<bool>       m_pumpStop{false};
    std::mutex              m_srcMutex;              // защита m_pumpAppsrc от restart
    GstElement             *m_pumpAppsrc = nullptr;  // текущий appsrc транспорта
    std::atomic<long long>   m_tsCapturedBytes{0};   // байт, принятых в кольцо из encode (diag)
    std::atomic<long long>   m_muxOutPkts{0};        // буферов на выходе mpegtsmux (diag)
    std::atomic<long long>   m_muxIn256{0};          // входящие буферы на mux.sink_256 (TV h265)
    std::atomic<long long>   m_muxIn257{0};          // входящие буферы на mux.sink_257 (IR h265)
    std::atomic<long long>   m_muxInKlv{0};          // входящие буферы на mux.sink_512 (telem KLV)

    static constexpr std::size_t TS_RING_CAPACITY_BYTES = 256u << 10;  // ~256 KiB: ограничивает задержку (drop-oldest), покрывает крупный IDR
    static constexpr std::size_t PUMP_CHUNK             = 188 * 7;   // 1316 = payload SRT/RTP
    static constexpr guint64     APPSRC_MAX_BYTES       = 128 * 1024;

    // ─── Bus polling (замена gst_bus_add_watch) ──────────────────
    QTimer *m_busPollTimer = nullptr;
    static constexpr int BUS_POLL_INTERVAL_MS = 50;   // 20 Hz
    static constexpr int BUS_POLL_MAX_MSGS    = 32;

    // ─── Watchdog (MPEG-TS) ──────────────────────────────────────
    QTimer *m_mpegTsWatchdog = nullptr;
    static constexpr qint64 WATCHDOG_TIMEOUT_MS   = 5000;
    static constexpr int    WATCHDOG_INTERVAL_MS  = 10000;

    // Восстановление «Camera stale» рестартом ISP вместо пересоздания пайплайна.
    // ISP обслуживает ТОЛЬКО ИК-камеру: эта ветка выбирается, когда stale ИК.
    // Cooldown не даёт watchdog'у дёргать сервис каждые 10 с, пока ISP поднимается.
    qint64            m_lastIspWatchdogRestartMs = 0;
    std::atomic<bool> m_ispWatchdogRestartActive{false};
    static constexpr qint64 ISP_WATCHDOG_COOLDOWN_MS = 30000;
    static constexpr int    ISP_ERROR_GRACE_MS       = 5000;

    // TV-only (ИК-ветви в пайплайне нет): рестарт ISP бесполезен, поэтому stale TV
    // восстанавливается пересозданием MPEG-TS encode-пайплайна. Свой cooldown 30 с
    // не даёт watchdog'у пересоздавать пайплайн каждые 10 с.
    qint64 m_lastEncodeWatchdogRestartMs = 0;
    static constexpr qint64 ENCODE_WATCHDOG_COOLDOWN_MS = 30000;
    // BUG-R2-2: единая точка проверки cooldown для ЛЮБОГО рестарта encode от
    // watchdog'а (stale-TV и «pipeline not PLAYING»). Раньше cooldown проверялся
    // только в stale-TV ветви, поэтому при застрявшем не-PLAYING пайплайне он
    // пересоздавался каждый тик 10 с (с блокирующими serviceIspCtrl("stop")
    // до ~16 с в worker-потоке). Возвращает false, если перезапуск в cooldown;
    // при true обновляет m_lastEncodeWatchdogRestartMs. Вызывается только из
    // onMpegTsWatchdogTimeout() (worker-поток, гонок за счёт одного потока нет).
    bool beginEncodeWatchdogRestart(qint64 nowMs);

    // Перекрёстная проверка «stale» по реальному потоку с mpegtsmux:
    // кадровые pad-probes могут не срабатывать, хотя mux продолжает выдавать TS.
    long long m_lastWatchdogMuxPkts = 0;

    // KLV-телеметрия: неудачные push-buffer и троттлинг лога.
    std::atomic<long long> m_telemetryPushFail{0};
    qint64 m_lastTelemetryErrLogMs = 0;

    // ─── SRT log throttle (transport restart, no latch) ──────────
    std::atomic<qint64>   m_lastSrtLogMs{0};
    static constexpr qint64 SRT_LOG_INTERVAL_MS = 60000;

    // ─── Transport restart backoff ────────────────────────────────
    int      m_transportRestartCount = 0;
    static constexpr int TRANSPORT_RESTART_MAX_DELAY_MS = 30000;

    // ─── Encode start retry ───────────────────────────────────────
    // Если camera-устройство после перезагрузки ещё не готово и create pipeline
    // не удался, watchdog «немой» без pipeline → конвейер остался бы мёртвым.
    // Планируем авто-повтор запуска encode; труба/транспорт при этом остаются целыми.
    bool     m_encodeStartRetryPending = false;
    static constexpr int ENCODE_START_RETRY_MS = 3000;

    // ─── Camera watchdog timestamps ──────────────────────────────
    std::atomic<qint64> m_tvLastFrameMs{0};
    std::atomic<qint64> m_irLastFrameMs{0};

    // ─── Channels ────────────────────────────────────────────────
    static constexpr quint32 CH_TRACKER_TV = 128;
    static constexpr quint32 CH_TRACKER_IR = 129;

    enum TrackerChan { TV_CH = 0, IR_CH = 1 };
    bool m_chanEnabled[2] = {false, false};
    int  m_activeTrackerChannel = -1;

    // ─── Watchdog counters (non-MPEGTS) ──────────────────────────
    int m_tv_wd = 0;
    int m_ir_wd = 0;

    // ─── Pipeline builders ───────────────────────────────────────
    GstElement* run_GST_StreamMPEG_TS(QString tvDevice, QString irDevice,
                                      QString clientIP, qint32 portUDP);
    GstElement* run_GST_TVStream(QString videoDevice, QString clientIP, qint32 portUDP);
    GstElement* run_GST_IRStreamISP(QString videoDevice, QString clientIP, qint32 portUDP);

    void gst_PipelineInit();
    void stopPipeline(GstElement *pipeline, gint timeout_ms = 3000);
    // Остановка/освобождение потока трекера в одной точке. quit() здесь не работает:
    // у TrackerThread собственный run()-цикл без event loop — нужен флаг + interruption.
    void stopTrackerThread();
    void restartIRPipeline();
    void restartTVPipeline();
    void gst_StartIRPipeline();
    void gst_StartTVPipeline();
    void gst_Start_MPEG_TS_Pipeline();
    void stopMpegTsPipeline();
    // Полная очистка encode-конвейера и удерживаемых им буферов перед
    // повторной сборкой: FLUSH всех падов → EOS → NULL → unref + сброс
    // кольца и appsrc. Вызывается при каждом [Encode] restart requested.
    void releaseMpegTsBuffers();
    // Честный блокирующий ISP-цикл. Возвращает true, ТОЛЬКО если сервис
    // действительно достиг требуемого состояния: dead + нет процессов (stop)
    // либо active/running + камеры + маркер готовности (start/restart).
    bool serviceIspCtrl(const char *s_action);
    // Watchdog «Camera stale», ветка ИК: перезапуск ТОЛЬКО isp-goen220.
    // encode-конвейер и транспорт остаются живыми — это убирает разрыв видеопотока.
    // Вызывается ТОЛЬКО при irStale (рестарт ISP помогает ИК-камере). Если stale
    // только TV, ISP не поможет — там вызывается restartMpegTsPipeline().
    void restartIspForStaleCameras();

    // ─── Мост encode→transport + transport pipeline (SRT/RTP) ──────
    void  initTsBridge();            // выделение кольца (идемпотентно)
    void  deinitTsBridge();          // остановить pump + очистить кольцо
    void  startPumpThread();         // запустить перелив кольцо→appsrc
    void  stopPumpThread();          // join pump-потока
    void  setPumpAppsrc(GstElement *src);   // потокобезопасная смена appsrc
    void  pumpLoop();                // тело pump-потока
    bool  startTransportPipeline();
    void  stopTransportPipeline();
    void  restartTransportPipeline();
    void  requestKeyframes();
    static void onSrtCallerAdded(GstElement*, gint, gpointer, gpointer ud);
    bool pushTelemetry(const void *data, gsize len, GstClockTime);
    void enableChan(int ch);
    void disableChan(int ch);

    // ─── Pad probes ──────────────────────────────────────────────
    static GstPadProbeReturn trackerFrameProbe(GstPad*, GstPadProbeInfo*, gpointer);
    static GstPadProbeReturn tvFrameProbe(GstPad*, GstPadProbeInfo*, gpointer);
    static GstPadProbeReturn irFrameProbe(GstPad*, GstPadProbeInfo*, gpointer);
    // Encode→bridge: копирует каждый TS-буфер mpegtsmux в кольцо без блокировки.
    static GstPadProbeReturn mpegtsBridgeProbe(GstPad*, GstPadProbeInfo*, gpointer);
    // Диагностика: считает буферы на выходе mpegtsmux (src-pad), чтобы различать
    // «mux молчит» vs «probe на fakesink не срабатывает».
    static GstPadProbeReturn muxOutProbe(GstPad*, GstPadProbeInfo*, gpointer);
    static GstPadProbeReturn mpegVideoSelectProbe(GstPad*, GstPadProbeInfo*, gpointer);
    static GstPadProbeReturn trackerSegmentGuardProbe(GstPad*, GstPadProbeInfo*, gpointer);
    // Считает входящие буферы на sink-pad'ах mpegtsmux (user_data = std::atomic<long long>*).
    static GstPadProbeReturn muxSinkCountProbe(GstPad*, GstPadProbeInfo*, gpointer);
    // Диагностика encode-пайплайна: состояние + caps/active каждого sink-pad mpegtsmux.
    void mpegtsDiagDump();



};

static GST_Wrapper *gst_wrapper_inst = nullptr;

#endif // GST_WRAPPER_H
