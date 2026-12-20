// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordBoard 1.0

// The boards of the user's Deck (mockup A): shown at once from the cache,
// then updated from the server. Archived boards last. Opening a board
// comes in 0.4.
Page {
    id: page

    allowedOrientations: Orientation.All

    readonly property bool restoring: account.state === Account.Restoring
    readonly property bool loggedOut: account.state === Account.LoggedOut

    SilicaListView {
        id: list
        anchors.fill: parent
        model: boards

        PullDownMenu {
            busy: boards.loading || account.busy

            MenuItem {
                //: Pulley menu of the boards page
                text: qsTr("About FjordBoard")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
            MenuItem {
                visible: account.loggedIn
                //: Pulley menu of the boards page: server, user, log out
                text: qsTr("Account")
                onClicked: pageStack.push(Qt.resolvedUrl("AccountPage.qml"))
            }
            MenuItem {
                visible: page.loggedOut
                //: Pulley menu of the boards page
                text: qsTr("Log in")
                onClicked: pageStack.push(Qt.resolvedUrl("LoginPage.qml"))
            }
            MenuItem {
                visible: account.loggedIn
                enabled: !boards.loading
                //: Pulley menu of the boards page: fetch the boards again
                text: qsTr("Update")
                onClicked: boards.refresh()
            }
        }

        header: Column {
            width: list.width

            PageHeader {
                //: The page with the user's Deck boards
                title: qsTr("Boards")
                description: account.server.replace(/^https?:\/\//, "")
            }

            ErrorText {}

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: boards.error !== BoardsModel.NoError && boards.count > 0
                wrapMode: Text.Wrap
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeExtraSmall
                //: Shown above the boards from the cache when updating failed
                text: qsTr("Could not update, showing the boards from last time.")
                // Qt 5.6 has no padding on Text
                height: visible ? implicitHeight + Theme.paddingMedium : 0
            }
        }

        delegate: BoardItem {}

        section {
            property: "archived"
            criteria: ViewSection.FullString
            delegate: Item {
                width: list.width
                height: section === "true" ? sectionHeader.height + Theme.paddingLarge : 0
                SectionHeader {
                    id: sectionHeader
                    y: Theme.paddingLarge
                    visible: section === "true"
                    //: Section of the boards page with the archived boards
                    text: qsTr("Archived")
                }
            }
        }

        ViewPlaceholder {
            enabled: !page.restoring && list.count === 0
                     && !(account.loggedIn && boards.loading)
            text: {
                if (page.loggedOut) {
                    //: The app has no account yet
                    return qsTr("Not connected")
                }
                if (account.state === Account.LoggingOut) {
                    //: While logging out
                    return qsTr("Logging out…")
                }
                if (!account.loggedIn) {
                    //: While logging in
                    return qsTr("Logging in…")
                }
                if (boards.error !== BoardsModel.NoError) {
                    //: Fetching the boards failed and there are none from last time
                    return qsTr("Could not fetch the boards")
                }
                //: The user has no boards
                return qsTr("No boards yet")
            }
            hintText: {
                if (page.loggedOut) {
                    //: Hint when not logged in
                    return qsTr("Pull down to log in to your Nextcloud server")
                }
                if (!account.loggedIn)
                    return ""
                if (boards.error === BoardsModel.NetworkError) {
                    //: %1 is the network's own error text
                    return qsTr("No connection to the server: %1").arg(boards.errorDetail)
                }
                if (boards.error === BoardsModel.ServerError) {
                    //: %1 is the HTTP status
                    return qsTr("The server answered with an error (%1). Pull down to try again.").arg(boards.errorDetail)
                }
                //: No boards: creating boards in the app comes later (0.9)
                return qsTr("Create a board in Deck on the web. Creating boards here comes in a later version.")
            }
        }

        VerticalScrollDecorator {}
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: list.count === 0 && (page.restoring || (account.loggedIn && boards.loading))
    }
}
