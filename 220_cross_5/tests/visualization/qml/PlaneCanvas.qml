import QtQuick
import "TrackingData.js" as TD

/* Плоскость наведения: вид сверху (yaw) или сбоку (pitch). */
Canvas {
    id: planeCanvas

    property string plane: "yaw"
    property var sample: null
    property real range: 12

    contextType: "2d"

    onPaint: {
        var ctx = getContext("2d");
        if (!ctx)
            return;
        TD.drawPlane(ctx, width, height, plane, sample, range);
    }

    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onSampleChanged: requestPaint()
    onRangeChanged: requestPaint()
    onPlaneChanged: requestPaint()
}
