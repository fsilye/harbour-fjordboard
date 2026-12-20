// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

.pragma library

// A small Markdown reader for card descriptions. Qt 5.6 cannot show
// Markdown, so the text is turned into blocks:
//   {type: "html", html}                       rich text for a Label
//   {type: "check", checked, html, level, line} one checklist item
//   {type: "rule"}                             a horizontal line
// Checklist items are their own blocks so the page can draw real boxes,
// and "line" (the item's line in the description) lets a later version
// tick them. Written in ES5 for Qt 5.6's JavaScript engine.

function escapeHtml(text) {
    return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
               .replace(/"/g, "&quot;")
}

// Inline formatting: code, links, bold, italic, strike-through, bare URLs
function inline(text, linkColor) {
    var codes = []
    // Code spans first, so nothing inside them is formatted
    text = text.replace(/`([^`]+)`/g, function(match, code) {
        codes.push(code)
        return "\u0000" + (codes.length - 1) + "\u0000"
    })
    var links = []
    function keepLink(html) {
        links.push(html)
        return "\u0001" + (links.length - 1) + "\u0001"
    }
    // ![alt](url): images are shown as links
    text = text.replace(/!\[([^\]]*)\]\(([^)\s]+)(?:\s+"[^"]*")?\)/g, function(match, label, url) {
        return keepLink('<a href="' + escapeHtml(url) + '">' + escapeHtml(label || url) + '</a>')
    })
    text = text.replace(/\[([^\]]+)\]\(([^)\s]+)(?:\s+"[^"]*")?\)/g, function(match, label, url) {
        return keepLink('<a href="' + escapeHtml(url) + '">' + inline(label, linkColor) + '</a>')
    })
    text = text.replace(/<(https?:\/\/[^>\s]+)>/g, function(match, url) {
        return keepLink('<a href="' + escapeHtml(url) + '">' + escapeHtml(url) + '</a>')
    })
    text = text.replace(/(^|[\s(])(https?:\/\/[^\s<)]+[^\s<).,;:!?'"])/g, function(match, before, url) {
        return before + keepLink('<a href="' + escapeHtml(url) + '">' + escapeHtml(url) + '</a>')
    })

    text = escapeHtml(text)
    text = text.replace(/\*\*([^*]+)\*\*/g, "<b>$1</b>")
    text = text.replace(/__([^_]+)__/g, "<b>$1</b>")
    text = text.replace(/(^|[^*\w])\*([^*\s][^*]*?)\*(?!\w)/g, "$1<i>$2</i>")
    text = text.replace(/(^|[^_\w])_([^_\s][^_]*?)_(?!\w)/g, "$1<i>$2</i>")
    text = text.replace(/~~([^~]+)~~/g, "<s>$1</s>")

    text = text.replace(/\u0001(\d+)\u0001/g, function(match, i) { return links[Number(i)] })
    text = text.replace(/\u0000(\d+)\u0000/g, function(match, i) {
        return "<code>" + escapeHtml(codes[Number(i)]) + "</code>"
    })
    return text
}

var listPattern = /^(\s*)([-*+]|\d+[.)])\s+(.*)$/
var checkPattern = /^\[([ xX])\]\s*(.*)$/

function blocks(markdown, linkColor) {
    var lines = (markdown || "").replace(/\r\n?/g, "\n").split("\n")
    var result = []
    var html = ""          // rich text being collected
    var paragraph = []     // lines of the current paragraph
    var listStack = []     // open <ul>/<ol> tags

    function closeParagraph() {
        if (paragraph.length > 0) {
            html += "<p>" + paragraph.map(function(l) { return inline(l, linkColor) }).join("<br>") + "</p>"
            paragraph = []
        }
    }
    function closeLists() {
        while (listStack.length > 0)
            html += "</" + listStack.pop() + ">"
    }
    function flush() {
        closeParagraph()
        closeLists()
        if (html !== "") {
            result.push({ type: "html", html: html })
            html = ""
        }
    }

    for (var i = 0; i < lines.length; ++i) {
        var line = lines[i]

        // ``` code block ```
        if (/^\s*(```|~~~)/.test(line)) {
            closeParagraph()
            closeLists()
            var fence = line.trim().substring(0, 3)
            var code = []
            for (++i; i < lines.length && lines[i].trim().indexOf(fence) !== 0; ++i)
                code.push(lines[i])
            html += "<pre>" + escapeHtml(code.join("\n")) + "</pre>"
            continue
        }

        if (line.trim() === "") {
            closeParagraph()
            closeLists()
            continue
        }

        var heading = /^(#{1,6})\s+(.*?)\s*#*\s*$/.exec(line)
        if (heading) {
            closeParagraph()
            closeLists()
            var level = Math.min(heading[1].length + 2, 6)   // h3..h6: card text is small
            html += "<h" + level + ">" + inline(heading[2], linkColor) + "</h" + level + ">"
            continue
        }

        if (/^\s*([-*_])(\s*\1){2,}\s*$/.test(line)) {
            flush()
            result.push({ type: "rule" })
            continue
        }

        var quote = /^\s*>\s?(.*)$/.exec(line)
        if (quote) {
            closeParagraph()
            closeLists()
            html += "<blockquote><i>" + inline(quote[1], linkColor) + "</i></blockquote>"
            continue
        }

        var item = listPattern.exec(line)
        if (item) {
            var check = checkPattern.exec(item[3])
            var indent = item[1].replace(/\t/g, "    ").length
            if (check) {
                flush()
                result.push({
                    type: "check",
                    checked: check[1] !== " ",
                    html: inline(check[2], linkColor),
                    level: Math.floor(indent / 2),
                    line: i
                })
                continue
            }
            closeParagraph()
            var tag = /\d/.test(item[2]) ? "ol" : "ul"
            var depth = Math.floor(indent / 2) + 1
            while (listStack.length > depth)
                html += "</" + listStack.pop() + ">"
            while (listStack.length < depth) {
                html += "<" + tag + ">"
                listStack.push(tag)
            }
            html += "<li>" + inline(item[3], linkColor) + "</li>"
            continue
        }

        // A line that continues a list item or a paragraph
        if (listStack.length > 0 && /^\s+/.test(line)) {
            html = html.replace(/<\/li>$/, "<br>" + inline(line.trim(), linkColor) + "</li>")
            continue
        }
        closeLists()
        paragraph.push(line.trim())
    }
    flush()
    return result
}

// "3/5": how many checklist items are ticked, or "" when there are none
function checklistSummary(markdown) {
    var lines = (markdown || "").split(/\r?\n/)
    var total = 0
    var done = 0
    for (var i = 0; i < lines.length; ++i) {
        var item = listPattern.exec(lines[i])
        var check = item ? checkPattern.exec(item[3]) : null
        if (check) {
            ++total
            if (check[1] !== " ")
                ++done
        }
    }
    return total > 0 ? done + "/" + total : ""
}
