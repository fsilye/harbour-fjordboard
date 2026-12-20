// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import "../js/dates.js" as Dates

// One card in a list (mockup B): labels, title, due date (red when it has
// passed), attachments, comments and the people on it. Tap to open it.
ListItem {
    id: item

    property bool compact: false   // landscape: three lists side by side
    property int boardId
    property int listId
    property string boardTitle
    property string listTitle

    contentHeight: box.height + Theme.paddingMedium

    onClicked: pageStack.push(Qt.resolvedUrl("CardPage.qml"), {
        boardId: boardId, stackId: listId, cardId: cardId,
        boardTitle: boardTitle, stackTitle: listTitle,
        initialTitle: title, initialLabels: labels, initialHasDue: hasDue,
        initialDue: due, initialDone: done, initialPeople: people,
        initialDescription: description
    })

    readonly property real margin: compact ? Theme.paddingMedium : Theme.horizontalPageMargin
    readonly property var dueInfo: hasDue ? describeDue(due, done) : null

    // {text, color} for the due date
    function describeDue(date, isDone) {
        var info = Dates.due(date, isDone, false)
        return { text: info.text, color: dueColor(info.kind) }
    }

    function dueColor(kind) {
        switch (kind) {
        case "overdue": return Theme.errorColor
        case "soon": return Theme.highlightColor
        case "done": return Theme.secondaryColor
        default: return Theme.secondaryHighlightColor
        }
    }

    Rectangle {
        id: box
        x: item.margin
        width: parent.width - 2 * x
        height: content.height + 2 * Theme.paddingMedium
        radius: Theme.paddingSmall
        color: Theme.rgba(Theme.highlightBackgroundColor, item.highlighted ? 0.3 : 0.1)

        Column {
            id: content
            x: Theme.paddingMedium
            y: Theme.paddingMedium
            width: parent.width - 2 * x
            spacing: Theme.paddingSmall

            Flow {
                width: parent.width
                spacing: Theme.paddingSmall
                visible: labels.length > 0

                Repeater {
                    model: labels
                    Rectangle {
                        width: labelText.width + 2 * Theme.paddingMedium
                        height: labelText.height + Theme.paddingSmall
                        radius: Theme.paddingSmall
                        color: modelData.color !== "" ? modelData.color : Theme.secondaryHighlightColor
                        Label {
                            id: labelText
                            anchors.centerIn: parent
                            text: modelData.title
                            color: modelData.textColor
                            font.pixelSize: Theme.fontSizeTiny
                            font.bold: true
                        }
                    }
                }
            }

            Label {
                width: parent.width
                text: title
                wrapMode: Text.Wrap
                maximumLineCount: item.compact ? 3 : 5
                elide: Text.ElideRight
                font.pixelSize: item.compact ? Theme.fontSizeSmall : Theme.fontSizeMedium
                font.strikeout: done
                color: done ? Theme.secondaryColor
                            : (item.highlighted ? Theme.highlightColor : Theme.primaryColor)
            }

            Item {
                width: parent.width
                height: Math.max(meta.height, faces.height)
                visible: hasDue || attachments > 0 || comments > 0 || people.length > 0

                Row {
                    id: meta
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.paddingMedium

                    Rectangle {
                        visible: hasDue
                        anchors.verticalCenter: parent.verticalCenter
                        width: dueRow.width + 2 * Theme.paddingSmall
                        height: dueText.height + Theme.paddingSmall
                        radius: Theme.paddingSmall / 2
                        color: "transparent"
                        border.width: Math.max(1, Math.round(Theme.pixelRatio))
                        border.color: item.dueInfo ? item.dueInfo.color : "transparent"
                        Row {
                            id: dueRow
                            anchors.centerIn: parent
                            spacing: Theme.paddingSmall / 2
                            Icon {
                                visible: done
                                anchors.verticalCenter: parent.verticalCenter
                                source: "image://theme/icon-s-checkmark"
                                width: dueText.height
                                height: width
                            }
                            Label {
                                id: dueText
                                text: item.dueInfo ? item.dueInfo.text : ""
                                color: item.dueInfo ? item.dueInfo.color : Theme.secondaryColor
                                font.pixelSize: Theme.fontSizeTiny
                            }
                        }
                    }

                    Row {
                        visible: attachments > 0
                        anchors.verticalCenter: parent.verticalCenter
                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            source: "image://theme/icon-s-attach"
                        }
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: attachments
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                        }
                    }

                    Row {
                        visible: comments > 0
                        anchors.verticalCenter: parent.verticalCenter
                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            source: "image://theme/icon-s-chat"
                        }
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: comments
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                        }
                    }
                }

                Row {
                    id: faces
                    anchors {
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: -Theme.iconSizeExtraSmall / 3
                    layoutDirection: Qt.RightToLeft

                    Repeater {
                        model: people
                        RoundAvatar {
                            z: -index
                            size: Theme.iconSizeExtraSmall
                            uid: modelData.uid
                            name: modelData.name
                        }
                    }
                }
            }
        }
    }
}
