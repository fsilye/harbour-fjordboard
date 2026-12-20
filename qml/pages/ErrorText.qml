// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordBoard 1.0

// The account's last error in words, or nothing
Label {
    x: Theme.horizontalPageMargin
    width: parent.width - 2 * x
    visible: text !== ""
    wrapMode: Text.Wrap
    color: Theme.highlightColor
    text: {
        var detail = account.errorDetail
        switch (account.error) {
        case Account.BadAddress:
            //: Login error: what the user typed cannot be a server
            return qsTr("That is not a server address. Write it like cloud.example.org")
        case Account.NotAServer:
            //: Login error: %1 is the HTTP status
            return qsTr("No Nextcloud server answered at this address (%1).").arg(detail)
        case Account.NetworkError:
            //: Login error: %1 is the network's own error text
            return qsTr("Could not reach the server: %1").arg(detail)
        case Account.TimedOut:
            //: Login error: the server keeps a login open for 20 minutes
            return qsTr("The login took more than 20 minutes. Try again.")
        case Account.NoDeck:
            //: The server has no Deck app installed or enabled
            return qsTr("This server does not have the Deck app. Ask the server's administrator to install it.")
        case Account.AccessRevoked:
            //: The app password was deleted on the server, e.g. under Settings > Security
            return qsTr("FjordBoard's access was removed on the server. Log in again.")
        case Account.SecretsError:
            //: Sailfish Secrets could not store or read the app password. %1 is its error text
            return qsTr("Could not keep the app password safe on the phone: %1").arg(detail)
        case Account.ServerError:
            //: Login error: %1 is the HTTP status
            return qsTr("The server answered with an error (%1).").arg(detail)
        default:
            return ""
        }
    }
}
