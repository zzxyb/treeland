// Copyright (C) 2024-2026 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: Apache-2.0 OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import Waylib.Server
import Treeland

Item {
    id: root

    required property SurfaceWrapper surface

    readonly property real edgeSize: 10
    readonly property rect resizeRect: Qt.rect(shadow.x - edgeSize, shadow.y - edgeSize,
                                               shadow.width + 2 * edgeSize, shadow.height + 2 * edgeSize)

    visible: surface && surface.visibleDecoration && surface.visible
    x: shadow.boundingRect.x
    y: shadow.boundingRect.y
    width: shadow.boundingRect.width
    height: shadow.boundingRect.height

    Repeater {
        model: [Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge, Qt.RightEdge]

        MouseArea {
            required property int modelData
            readonly property bool horizontal: modelData === Qt.TopEdge || modelData === Qt.BottomEdge
            readonly property int edges: edgesAt(mouseX, mouseY)

            enabled: root.surface.type !== SurfaceWrapper.Type.XdgPopup
                        && root.surface.type !== SurfaceWrapper.Type.Layer
                        && root.surface.type !== SurfaceWrapper.Type.SplashScreen

            x: modelData === Qt.RightEdge ? shadow.x + shadow.width : root.resizeRect.x
            y: horizontal ? (modelData === Qt.TopEdge ? root.resizeRect.y : shadow.y + shadow.height) : shadow.y
            width: horizontal ? root.resizeRect.width : root.edgeSize
            height: horizontal ? root.edgeSize : shadow.height

            hoverEnabled: true
            Cursor.shape: {
                switch (edges) {
                case Qt.TopEdge:
                    return CursorShape.TopSide
                case Qt.RightEdge:
                    return CursorShape.RightSide
                case Qt.BottomEdge:
                    return CursorShape.BottomSide
                case Qt.LeftEdge:
                    return CursorShape.LeftSide
                case Qt.TopEdge | Qt.LeftEdge:
                    return CursorShape.TopLeftCorner
                case Qt.TopEdge | Qt.RightEdge:
                    return CursorShape.TopRightCorner
                case Qt.BottomEdge | Qt.LeftEdge:
                    return CursorShape.BottomLeftCorner
                case Qt.BottomEdge | Qt.RightEdge:
                    return CursorShape.BottomRightCorner
                }

                return Qt.ArrowCursor
            }

            function edgesAt(localX: real, localY: real): int {
                const position = Qt.point(x + localX, y + localY)
                return WaylibHelper.getEdges(root.resizeRect, position, root.edgeSize) || modelData
            }

            onPressed: function (event) {
                root.surface.resizeRequested(edgesAt(event.x, event.y))
            }
        }
    }

    XdgShadow {
        id: shadow
        width: surface.presentationFrameGeometry.rect.width
        height: surface.presentationFrameGeometry.rect.height
        cornerRadius: surface.presentationFrameGeometry.radius
        anchors.centerIn: parent
        visible: surface.shadowVisible
        shadowBlur: surface.shadowBlurRadius
        shadowOffsetX: surface.shadowOffsetX
        shadowOffsetY: surface.shadowOffsetY
        shadowColor: surface.shadowColor
    }

    Border {
        visible: surface.visibleDecoration && surface.borderVisible
        parent: surface.prelaunchSplash ? surface.prelaunchSplash : surface.surfaceItem
        z: SurfaceItem.ZOrder.ContentItem + 1
        anchors.fill: parent
        radius: surface.presentationFrameGeometry.radius
        outsideColor: surface.borderColor
        borderWidth: surface.borderWidth
    }
}
