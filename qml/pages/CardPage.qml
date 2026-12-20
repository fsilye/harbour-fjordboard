// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordBoard 1.0
import "../js/dates.js" as Dates
import "../js/markdown.js" as Markdown

// One card (mockup E): title, labels, due date, the people on it, the
// description in Markdown with checklists, attachments and comments.
// What the list already knew is shown at once; the rest is fetched.
// Changing a card comes in 0.7.
Page {
    id: page

    property int boardId
    property int stackId
    property int cardId
    property string boardTitle
    property string stackTitle

    // From the list, until the card has been fetched
    property string initialTitle
    property var initialLabels: []
    property bool initialHasDue
    property var initialDue
    property bool initialDone
    property var initialPeople: []
    property string initialDescription

    allowedOrientations: Orientation.All

    readonly property string cardTitle: card.loaded ? card.title : initialTitle
    readonly property var cardLabels: card.loaded ? card.labels : initialLabels
    readonly property bool cardHasDue: card.loaded ? card.hasDue : initialHasDue
    readonly property var cardDue: card.loaded ? card.due : initialDue
    readonly property bool cardDone: card.loaded ? card.done : initialDone
    readonly property var cardPeople: card.loaded ? card.people : initialPeople
    readonly property var dueInfo: cardHasDue ? Dates.due(cardDue, cardDone, true) : null
    readonly property string cardDescription: card.loaded ? card.description : initialDescription
    readonly property var descriptionBlocks: Markdown.blocks(cardDescription)
    readonly property string richStyle: "<style>a:link { color: " + Theme.highlightColor + "; }"
                                        + " pre, code { font-family: monospace; }</style>"

    function dueColor(kind) {
        switch (kind) {
        case "overdue": return Theme.errorColor
        case "soon": return Theme.highlightColor
        case "done": return Theme.secondaryColor
        default: return Theme.primaryColor
        }
    }

    function fileIcon(mimetype) {
        var tone = Theme.colorScheme === Theme.DarkOnLight ? "-dark" : "-light"
        var m = mimetype || ""
        if (m.indexOf("image/") === 0) return "image://theme/icon-m-file-image"
        if (m.indexOf("audio/") === 0) return "image://theme/icon-m-file-audio"
        if (m.indexOf("video/") === 0) return "image://theme/icon-m-file-video"
        if (m === "application/pdf") return "image://theme/icon-m-file-pdf" + tone
        if (/spreadsheet|excel|csv/.test(m)) return "image://theme/icon-m-file-spreadsheet" + tone
        if (/presentation|powerpoint/.test(m)) return "image://theme/icon-m-file-presentation" + tone
        if (/zip|compressed|tar|7z|rar/.test(m)) return "image://theme/icon-m-file-compressed"
        if (/^text\/|document|word|rtf/.test(m)) return "image://theme/icon-m-file-document" + tone
        return "image://theme/icon-m-file-other" + tone
    }

    function fileSize(bytes) {
        if (!bytes || bytes <= 0)
            return ""
        if (bytes < 1024)
            return bytes + " B"
        if (bytes < 1024 * 1024)
            return Math.round(bytes / 1024) + " kB"
        return (bytes / (1024 * 1024)).toFixed(1) + " MB"
    }

    CardDetails {
        id: card
        boardId: page.boardId
        stackId: page.stackId
        cardId: page.cardId
        onDownloaded: Qt.openUrlExternally(fileUrl)
        onDownloadFailed: downloadError.text = error
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            busy: card.loading
            MenuItem {
                //: Pulley menu of a card: open the card in the server's web interface
                text: qsTr("Open in the browser")
                onClicked: Qt.openUrlExternally(card.webUrl)
            }
            MenuItem {
                //: Pulley menu of a card: copy the web address of the card
                text: qsTr("Copy link")
                onClicked: Clipboard.text = card.webUrl
            }
            MenuItem {
                //: Pulley menu of a card: fetch the card again
                text: qsTr("Update")
                enabled: !card.loading
                onClicked: card.refresh()
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                //: Header of the card page
                title: qsTr("Card")
                description: page.boardTitle + " › " + page.stackTitle
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: page.cardTitle
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeLarge
                font.bold: true
                font.strikeout: page.cardDone
                color: Theme.highlightColor
            }

            Flow {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                spacing: Theme.paddingSmall
                visible: page.cardLabels.length > 0

                Repeater {
                    model: page.cardLabels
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
                            font.pixelSize: Theme.fontSizeExtraSmall
                            font.bold: true
                        }
                    }
                }
            }

            Item { width: 1; height: Theme.paddingSmall }

            // Due date
            Item {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                height: dueValue.height
                visible: page.cardHasDue
                Label {
                    //: Card page: the card's due date
                    text: qsTr("Due")
                    color: Theme.secondaryHighlightColor
                }
                Label {
                    id: dueValue
                    anchors.right: parent.right
                    text: page.dueInfo ? page.dueInfo.text : ""
                    color: page.dueInfo ? page.dueColor(page.dueInfo.kind) : Theme.primaryColor
                    font.bold: page.dueInfo !== null && page.dueInfo.kind !== "later"
                               && page.dueInfo.kind !== "done"
                }
            }

            // The people on the card
            Item {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                height: Math.max(assignedLabel.height, peopleFlow.height)
                visible: page.cardPeople.length > 0
                Label {
                    id: assignedLabel
                    //: Card page: the people the card is assigned to
                    text: qsTr("Assigned")
                    color: Theme.secondaryHighlightColor
                }
                Flow {
                    id: peopleFlow
                    anchors {
                        left: assignedLabel.right
                        leftMargin: Theme.paddingLarge
                        right: parent.right
                    }
                    layoutDirection: Qt.RightToLeft
                    spacing: Theme.paddingLarge
                    Repeater {
                        model: page.cardPeople
                        Row {
                            spacing: Theme.paddingSmall
                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.name
                            }
                            RoundAvatar {
                                anchors.verticalCenter: parent.verticalCenter
                                size: Theme.iconSizeSmall
                                uid: modelData.uid
                                name: modelData.name
                            }
                        }
                    }
                }
            }

            // Done
            Item {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                height: doneValue.height
                visible: page.cardDone
                Label {
                    //: Card page: the card is marked as done
                    text: qsTr("Done")
                    color: Theme.secondaryHighlightColor
                }
                Row {
                    id: doneValue
                    anchors.right: parent.right
                    spacing: Theme.paddingSmall
                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        source: "image://theme/icon-s-checkmark"
                    }
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: card.loaded && card.done ? Qt.formatDateTime(card.doneAt, Qt.DefaultLocaleShortDate) : ""
                    }
                }
            }

            ErrorText {}

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: card.error !== CardDetails.NoError
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                text: card.error === CardDetails.NetworkError
                      //: %1 is the network's own error text
                      ? qsTr("No connection to the server: %1").arg(card.errorDetail)
                      //: %1 is the HTTP status
                      : qsTr("The server answered with an error (%1). Pull down to try again.").arg(card.errorDetail)
            }

            // ---- Description ----
            SectionHeader {
                visible: page.cardDescription.trim() !== ""
                //: Card page: section with the card's description
                text: qsTr("Description")
            }

            Repeater {
                model: page.descriptionBlocks
                Loader {
                    x: Theme.horizontalPageMargin
                    width: column.width - 2 * x
                    property var block: modelData
                    sourceComponent: modelData.type === "check" ? checkComponent
                                   : modelData.type === "rule" ? ruleComponent
                                   : htmlComponent
                }
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Medium
                running: visible
                visible: card.loading && !card.loaded && page.cardDescription === ""
            }

            // ---- Attachments ----
            SectionHeader {
                visible: card.attachments.length > 0
                //: Card page: section with the attachments. %1 is how many
                text: qsTr("Attachments (%1)").arg(card.attachments.length)
            }

            Label {
                id: downloadError
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: text !== ""
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
            }

            Repeater {
                model: card.attachments
                BackgroundItem {
                    width: column.width
                    height: Theme.itemSizeLarge
                    enabled: card.downloadingId < 0
                    onClicked: {
                        downloadError.text = ""
                        card.openAttachment(modelData.id)
                    }

                    Item {
                        id: thumb
                        x: Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.itemSizeMedium
                        height: width

                        Image {
                            id: preview
                            anchors.fill: parent
                            source: modelData.preview
                            asynchronous: true
                            fillMode: Image.PreserveAspectCrop
                            sourceSize.width: width
                            sourceSize.height: height
                            clip: true
                        }
                        Icon {
                            anchors.centerIn: parent
                            visible: preview.status !== Image.Ready
                            source: page.fileIcon(modelData.mimetype)
                        }
                    }

                    Column {
                        anchors {
                            left: thumb.right
                            leftMargin: Theme.paddingLarge
                            right: parent.right
                            rightMargin: Theme.horizontalPageMargin
                            verticalCenter: parent.verticalCenter
                        }
                        Label {
                            width: parent.width
                            text: modelData.name
                            truncationMode: TruncationMode.Fade
                        }
                        Label {
                            width: parent.width
                            visible: card.downloadingId !== modelData.id
                            text: page.fileSize(modelData.size)
                            color: Theme.secondaryColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                        }
                        ProgressBar {
                            width: parent.width
                            leftMargin: 0
                            rightMargin: 0
                            visible: card.downloadingId === modelData.id
                            value: card.downloadProgress
                            //: Downloading an attachment to open it
                            label: qsTr("Downloading")
                        }
                    }
                }
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: card.attachments.length > 0
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                //: Under the attachments
                text: qsTr("Tap to save in Downloads and open.")
            }

            // ---- Comments ----
            SectionHeader {
                visible: card.comments.length > 0
                //: Card page: section with the comments. %1 is how many
                text: qsTr("Comments (%1)").arg(card.comments.length)
            }

            Repeater {
                model: card.comments
                Item {
                    x: Theme.horizontalPageMargin
                    width: column.width - 2 * x
                    height: Math.max(commentAvatar.height, commentText.height) + Theme.paddingMedium

                    RoundAvatar {
                        id: commentAvatar
                        size: Theme.iconSizeSmall
                        uid: modelData.uid
                        name: modelData.name
                    }

                    Column {
                        id: commentText
                        anchors {
                            left: commentAvatar.right
                            leftMargin: Theme.paddingMedium
                            right: parent.right
                        }

                        Item {
                            width: parent.width
                            height: commentName.height
                            Label {
                                id: commentName
                                text: modelData.name
                                font.bold: true
                                font.pixelSize: Theme.fontSizeSmall
                                truncationMode: TruncationMode.Fade
                                width: Math.min(implicitWidth, parent.width - commentDate.width - Theme.paddingMedium)
                            }
                            Label {
                                id: commentDate
                                anchors {
                                    right: parent.right
                                    baseline: commentName.baseline
                                }
                                text: Format.formatDate(modelData.date, Formatter.DurationElapsed)
                                color: Theme.secondaryColor
                                font.pixelSize: Theme.fontSizeTiny
                            }
                        }

                        Label {
                            width: parent.width
                            text: page.richStyle + modelData.html
                            textFormat: Text.RichText
                            wrapMode: Text.Wrap
                            font.pixelSize: Theme.fontSizeSmall
                            color: Theme.secondaryHighlightColor
                            onLinkActivated: Qt.openUrlExternally(link)
                        }
                    }
                }
            }
        }

        VerticalScrollDecorator {}
    }

    Component {
        id: htmlComponent
        Label {
            // Components see the page, not the Loader: take the block from it
            readonly property var block: parent && parent.block ? parent.block
                                                                : ({ html: "", checked: false, level: 0 })
            text: page.richStyle + block.html
            textFormat: Text.RichText
            wrapMode: Text.Wrap
            font.pixelSize: Theme.fontSizeSmall
            onLinkActivated: Qt.openUrlExternally(link)
        }
    }

    // A checklist item: a box, ticked or not
    Component {
        id: checkComponent
        Item {
            // Components see the page, not the Loader: take the block from it
            readonly property var block: parent && parent.block ? parent.block
                                                                : ({ html: "", checked: false, level: 0 })
            height: Math.max(box.height, checkText.height) + Theme.paddingSmall

            Rectangle {
                id: box
                x: block.level * Theme.paddingLarge
                // Centred on the first line of text
                y: Math.max(0, (Theme.fontSizeSmall * 1.35 - height) / 2)
                width: Theme.iconSizeExtraSmall
                height: width
                radius: Theme.paddingSmall / 2
                color: block.checked ? Theme.rgba(Theme.highlightBackgroundColor, 0.6) : "transparent"
                border.width: Math.max(1, Math.round(2 * Theme.pixelRatio))
                border.color: block.checked ? Theme.highlightColor : Theme.secondaryColor
                Icon {
                    anchors.centerIn: parent
                    visible: block.checked
                    source: "image://theme/icon-s-checkmark"
                    width: parent.width
                    height: width
                }
            }

            Label {
                id: checkText
                anchors {
                    left: box.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                }
                text: page.richStyle + block.html
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                font.strikeout: block.checked
                color: block.checked ? Theme.secondaryColor : Theme.primaryColor
                onLinkActivated: Qt.openUrlExternally(link)
            }
        }
    }

    Component {
        id: ruleComponent
        Item {
            height: Theme.paddingLarge
            Separator {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                color: Theme.secondaryColor
                horizontalAlignment: Qt.AlignHCenter
            }
        }
    }
}
