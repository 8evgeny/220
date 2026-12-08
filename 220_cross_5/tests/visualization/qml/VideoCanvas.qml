import QtQuick
import "TrackingData.js" as TD

/* Синтетический видеокадр: реалистичный фон, цель, рамка захвата,
   перекрестия ожидаемой/реальной точки и линия ошибки наведения. */
Canvas {
    id: videoCanvas

    property var sample: null
    property var data: null
    property real curMs: 0
    // Визуальные координаты рамки (NaN/Inf) — кадр помечается жёлтым пунктиром.
    property bool visualInvalid: false
    // Масштаб: 1/2/3 — кадр на всю ширину панели; fit — вписать целиком.
    property real zoom: 1
    property bool fit: false
    // Вертикальная прокрутка (0..1) при увеличении.
    property real pan: 0.5

    contextType: "2d"

    onPaint: {
        var ctx = getContext("2d");
        if (!ctx)
            return;
        TD.drawVideo(ctx, width, height, sample, data, curMs, visualInvalid,
                     zoom, fit, pan);
    }

    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onSampleChanged: requestPaint()
    onDataChanged: requestPaint()
    onCurMsChanged: requestPaint()
    onVisualInvalidChanged: requestPaint()
    onZoomChanged: requestPaint()
    onFitChanged: requestPaint()
    onPanChanged: requestPaint()
}
