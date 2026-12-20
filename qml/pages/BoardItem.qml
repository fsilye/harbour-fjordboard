// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// One board in the list (mockup A): colour, title, number of cards, who it
// is shared with, and the faces of the people on it.
ListItem {
    id: item

    contentHeight: Theme.itemSizeMedium

    onClicked: pageStack.push(Qt.resolvedUrl("BoardPage.qml"),
                              { boardId: boardId, boardTitle: title, boardColor: boardColor })

    // Archived boards are dimmed
    readonly property color mainColor: archived ? Theme.secondaryColor
                                                : (highlighted ? Theme.highlightColor : Theme.primaryColor)

    function details() {
        var parts = []
        if (cardCount >= 0) {
            //: Number of cards on a board
            parts.push(qsTr("%n card(s)", "", cardCount))
        }
        if (shareCount === 1 && shareName !== "") {
            //: The board is shared with one user, group or team. %1 is its name
            parts.push(qsTr("shared with %1").arg(shareName))
        } else if (shareCount > 1) {
            //: The board is shared with several users, groups or teams
            parts.push(qsTr("shared with %n", "", shareCount))
        }
        return parts.join(" · ")
    }

    Rectangle {
        id: dot
        x: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.iconSizeExtraSmall
        height: width
        radius: width / 2
        color: boardColor !== "" ? boardColor : Theme.secondaryHighlightColor
        opacity: archived ? 0.4 : 1.0
    }

    Column {
        anchors {
            left: dot.right
            leftMargin: Theme.paddingLarge
            right: faces.left
            rightMargin: Theme.paddingMedium
            verticalCenter: parent.verticalCenter
        }

        Label {
            width: parent.width
            text: title
            color: item.mainColor
            truncationMode: TruncationMode.Fade
        }

        Label {
            width: parent.width
            visible: text !== ""
            text: item.details()
            color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
            font.pixelSize: Theme.fontSizeExtraSmall
            truncationMode: TruncationMode.Fade
        }
    }

    // The faces overlap, the first on top
    Row {
        id: faces
        anchors {
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        spacing: -Theme.iconSizeSmallPlus / 3
        layoutDirection: Qt.RightToLeft
        visible: !archived

        Repeater {
            model: people
            RoundAvatar {
                z: -index
                uid: modelData.uid
                name: modelData.name
            }
        }
    }
}
