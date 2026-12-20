// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordBoard 1.0

// The account: server, user, what the server's Deck can do, and logging out
Page {
    id: page

    allowedOrientations: Orientation.All

    readonly property bool loggedOut: account.state === Account.LoggedOut
    onLoggedOutChanged: if (loggedOut) pageStack.pop()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                //: Header of the account page
                title: qsTr("Account")
                description: account.displayName
            }

            DetailItem {
                //: The address of the user's server
                label: qsTr("Server")
                value: account.server.replace(/^https:\/\//, "")
            }
            DetailItem {
                //: The user's id on the server
                label: qsTr("User")
                value: account.userId
            }
            DetailItem {
                visible: account.serverVersion !== ""
                //: Version of the Nextcloud server
                label: qsTr("Server version")
                value: account.serverVersion
            }
            DetailItem {
                //: Version of the Deck app on the server
                label: qsTr("Deck version")
                value: account.deckVersion !== "" ? account.deckVersion : "–"
            }
            DetailItem {
                //: Whether this user may create new boards on the server
                label: qsTr("Can create boards")
                //: Answer to "Can create boards"
                value: account.canCreateBoards ? qsTr("Yes")
                                               //: Answer to "Can create boards"
                                               : qsTr("No")
            }

            ErrorText {}

            Item { width: 1; height: Theme.paddingLarge }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                enabled: account.loggedIn
                //: Button on the account page
                text: qsTr("Log out")
                //: Remorse timer text before logging out
                onClicked: remorse.execute(qsTr("Logging out"), function() { account.logout() })
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeSmall
                //: Below the log out button
                text: qsTr("Logging out also deletes FjordBoard's app password on the server.")
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: visible
                visible: account.state === Account.LoggingOut
            }
        }

        VerticalScrollDecorator {}
    }

    RemorsePopup { id: remorse }
}
