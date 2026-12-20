// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Due dates in words. Returns {text, kind}; kind is "done", "overdue",
// "soon" (today or tomorrow) or "later", and the page picks the colour.
// withTime adds the time of day unless it is midnight.

function due(date, isDone, withTime) {
    var now = new Date()
    var today = new Date(now.getFullYear(), now.getMonth(), now.getDate())
    var day = new Date(date.getFullYear(), date.getMonth(), date.getDate())
    var days = Math.round((day.getTime() - today.getTime()) / 86400000)
    var time = (withTime && (date.getHours() !== 0 || date.getMinutes() !== 0))
            ? " " + Qt.formatTime(date, "hh:mm") : ""
    //: Short date of a due date, Qt format: 20 Jan
    var dateText = Qt.formatDate(date, qsTr("d MMM"))
    if (date.getFullYear() !== now.getFullYear()) {
        //: Short date of a due date in another year, Qt format: 20 Jan 2027
        dateText = Qt.formatDate(date, qsTr("d MMM yyyy"))
    }
    if (isDone)
        return { text: dateText + time, kind: "done" }
    if (date.getTime() < now.getTime()) {
        if (days >= 0) {
            //: Due date earlier today that has passed
            return { text: qsTr("overdue") + time, kind: "overdue" }
        }
        //: Due date passed %n days ago; "d" is short for days
        return { text: qsTr("overdue %n d", "", -days), kind: "overdue" }
    }
    if (days === 0) {
        //: Due later today
        return { text: qsTr("today") + time, kind: "soon" }
    }
    if (days === 1) {
        //: Due tomorrow
        return { text: qsTr("tomorrow") + time, kind: "soon" }
    }
    if (days < 7)
        return { text: Qt.formatDate(date, "dddd") + time, kind: "later" }
    return { text: dateText + time, kind: "later" }
}
