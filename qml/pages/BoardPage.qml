// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordBoard 1.0

// One board (mockups B and C). Upright: one list at a time, swipe sideways
// to the next. On its side: three lists next to each other.
Page {
    id: page

    property int boardId
    property string boardTitle
    property string boardColor

    allowedOrientations: Orientation.All

    readonly property int columns: isLandscape ? 3 : 1

    BoardModel {
        id: board
        boardId: page.boardId
    }

    // Landscape: the board's name above the lists
    Label {
        id: wideTitle
        visible: page.isLandscape
        anchors {
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
        }
        height: visible ? Theme.itemSizeSmall : 0
        verticalAlignment: Text.AlignVCenter
        text: page.boardTitle
        color: Theme.highlightColor
        font.pixelSize: Theme.fontSizeLarge
        truncationMode: TruncationMode.Fade
    }

    SilicaListView {
        id: lists
        anchors {
            top: wideTitle.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        visible: count > 0
        orientation: ListView.Horizontal
        // Upright: one list per swipe. On its side: snap to the nearest list
        snapMode: page.columns > 1 ? ListView.SnapToItem : ListView.SnapOneItem
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        model: board

        delegate: SilicaListView {
            id: cardList

            readonly property int stackIndex: index
            readonly property int listId: stackId
            readonly property string stackTitle: title
            readonly property int stackCards: cardCount

            width: lists.width / page.columns
            height: lists.height
            clip: page.columns > 1
            model: cards

            PullDownMenu {
                busy: board.loading
                MenuItem {
                    //: Pulley menu of a board: fetch the board again
                    text: qsTr("Update")
                    enabled: !board.loading
                    onClicked: board.refresh()
                }
            }

            header: Column {
                width: cardList.width

                PageHeader {
                    visible: !page.isLandscape
                    title: page.boardTitle
                    description: cardList.stackTitle
                }

                Label {
                    visible: page.isLandscape
                    x: Theme.paddingMedium
                    width: parent.width - 2 * x
                    height: implicitHeight + Theme.paddingMedium
                    text: cardList.stackTitle
                    color: Theme.highlightColor
                    font.bold: true
                    truncationMode: TruncationMode.Fade
                }

                // Upright: where this list is among the board's lists
                Item {
                    visible: !page.isLandscape
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    height: position.height + Theme.paddingMedium

                    Row {
                        anchors.verticalCenter: position.verticalCenter
                        spacing: Theme.paddingSmall
                        visible: board.count <= 12
                        Repeater {
                            model: board.count
                            Rectangle {
                                width: Theme.paddingMedium
                                height: width
                                radius: width / 2
                                color: index === cardList.stackIndex ? Theme.highlightColor
                                                                     : Theme.secondaryColor
                                opacity: index === cardList.stackIndex ? 1.0 : 0.4
                            }
                        }
                    }

                    Label {
                        id: position
                        anchors.right: parent.right
                        //: Under the list's name: "2 of 4 lists · 5 cards"
                        text: qsTr("%1 of %2 lists").arg(cardList.stackIndex + 1).arg(board.count)
                              //: Number of cards in a list
                              + " · " + qsTr("%n card(s)", "", cardList.stackCards)
                        color: Theme.secondaryHighlightColor
                        font.pixelSize: Theme.fontSizeExtraSmall
                    }
                }

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    visible: board.error !== BoardModel.NoError
                    height: visible ? implicitHeight + Theme.paddingMedium : 0
                    wrapMode: Text.Wrap
                    color: Theme.secondaryHighlightColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                    //: Shown above the cards from last time when updating failed
                    text: qsTr("Could not update, showing the board from last time.")
                }
            }

            delegate: CardItem {
                compact: page.columns > 1
                boardId: page.boardId
                listId: cardList.listId
                boardTitle: page.boardTitle
                listTitle: cardList.stackTitle
            }

            footer: Item {
                width: 1
                height: Theme.paddingLarge
            }

            ViewPlaceholder {
                enabled: cardList.count === 0
                //: A list without cards
                text: qsTr("No cards")
            }

            VerticalScrollDecorator {}
        }

        HorizontalScrollDecorator {}
    }

    // Nothing to show yet: loading, an error, or a board without lists
    SilicaFlickable {
        anchors.fill: parent
        visible: board.count === 0

        PullDownMenu {
            busy: board.loading
            MenuItem {
                //: Pulley menu of a board: fetch the board again
                text: qsTr("Update")
                enabled: !board.loading
                onClicked: board.refresh()
            }
        }

        PageHeader {
            id: emptyHeader
            title: page.boardTitle
        }

        ViewPlaceholder {
            enabled: board.count === 0 && !board.loading
            text: board.error !== BoardModel.NoError
                  //: Fetching a board failed and there is no copy from last time
                  ? qsTr("Could not fetch the board")
                  //: A board without lists
                  : qsTr("No lists on this board")
            hintText: board.error === BoardModel.NetworkError
                      //: %1 is the network's own error text
                      ? qsTr("No connection to the server: %1").arg(board.errorDetail)
                      : board.error === BoardModel.ServerError
                        //: %1 is the HTTP status
                        ? qsTr("The server answered with an error (%1). Pull down to try again.").arg(board.errorDetail)
                        : ""
        }
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: board.count === 0 && board.loading
    }
}
