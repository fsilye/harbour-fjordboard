// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// The cards due soon come here in 0.12 (mockup H)
CoverBackground {
    Image {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -Theme.paddingLarge
        source: "/usr/share/icons/hicolor/172x172/apps/harbour-fjordboard.png"
        width: parent.width * 0.5
        height: width
        sourceSize.width: width
        sourceSize.height: height
        opacity: 0.8
    }

    Label {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.paddingLarge * 2
        }
        text: "FjordBoard"
        color: Theme.highlightColor
    }
}
