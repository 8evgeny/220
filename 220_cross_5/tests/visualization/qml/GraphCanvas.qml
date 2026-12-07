import QtQuick
import "TrackingData.js" as TD

/* График |Δyaw| и |Δpitch| во времени с порогом и зоной превышения. */
Canvas {
    id: graphCanvas

    property var data: null
    property var metrics: null
    property real threshold: 2
    property real curMs: 0

    contextType: "2d"

    onPaint: {
        var ctx = getContext("2d");
        if (!ctx)
            return;
        TD.drawGraph(ctx, width, height, data, metrics, threshold, curMs);
    }

    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onDataChanged: requestPaint()
    onMetricsChanged: requestPaint()
    onThresholdChanged: requestPaint()
    onCurMsChanged: requestPaint()
}
