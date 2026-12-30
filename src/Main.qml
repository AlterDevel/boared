import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes

ApplicationWindow {
    id: win
    visible: true
    width: 1080
    height: 720
    minimumWidth: 760
    minimumHeight: 500
    title: (backend.dirty ? "• " : "") + (backend.name || qsTr("Untitled")) + " — Boared"
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property color edge: Qt.alpha(theme.foreground, .16)
    readonly property color panel: theme.colors.lighter_background || Qt.tint(theme.background, Qt.alpha(theme.foreground, .06))
    readonly property color muted: Qt.alpha(theme.foreground, .73)
    readonly property var inks: theme.inks
    Binding {
        target: backend
        property: "paper"
        value: theme.background
    }
    function refocus() {
        if (backend.typing)
            inlineText.forceActiveFocus();
    }
    readonly property bool ready: !backend.typing && !restoreBox.visible && !recents.visible && !paletteBox.visible && !editBox.visible && !exportsBox.visible && !help.visible && !confirm.visible && !backend.busy
    property bool forceClose: false
    property string pending: "open"
    function openBoard(next = "open") {
        pending = next;
        if (backend.dirty)
            confirm.open();
        else
            backend.action(next);
    }
    onClosing: close => {
        if (backend.typing)
            backend.endText(inlineText.text);
        if (backend.busy || editBox.visible) {
            close.accepted = false;
            return;
        }
        if (backend.dirty && !forceClose) {
            close.accepted = false;
            pending = "quit";
            confirm.open();
        }
    }
    Binding {
        target: backend
        property: "accent"
        value: theme.accent
    }
    Binding {
        target: backend
        property: "foreground"
        value: theme.foreground
    }
    Binding {
        target: backend
        property: "colors"
        value: win.inks
    }
    Connections {
        target: backend
        function onMessage(text) {
            notice.text = text;
            timer.restart();
        }
    }
    Shortcut {
        sequence: "?"
        enabled: !backend.typing && !restoreBox.visible && !recents.visible && !paletteBox.visible && !editBox.visible && !exportsBox.visible && !confirm.visible
        onActivated: help.visible ? help.close() : help.open()
    }
    Shortcut {
        sequence: "Ctrl+N"
        enabled: win.ready
        onActivated: win.openBoard("new")
    }
    Shortcut {
        sequence: "Ctrl+P"
        enabled: win.ready
        onActivated: backend.action("arrange")
    }
    Shortcut {
        sequence: "Q"
        enabled: win.ready
        onActivated: win.close()
    }
    Shortcut {
        sequence: "Ctrl+O"
        enabled: win.ready
        onActivated: win.openBoard()
    }
    Shortcut {
        sequence: "Ctrl+I"
        enabled: win.ready
        onActivated: backend.action("add")
    }
    Shortcut {
        sequence: "Ctrl+S"
        enabled: win.ready
        onActivated: backend.action("save")
    }
    Shortcut {
        sequence: "Ctrl+Shift+S"
        enabled: win.ready
        onActivated: backend.action("as")
    }
    Shortcut {
        sequence: "Ctrl+V"
        enabled: win.ready
        onActivated: backend.action("paste")
    }
    Shortcut {
        sequence: "Ctrl+A"
        enabled: win.ready
        onActivated: backend.action("all")
    }
    Shortcut {
        sequence: "Ctrl+Z"
        enabled: win.ready
        onActivated: backend.action("undo")
    }
    Shortcut {
        sequence: "Ctrl+Shift+Z"
        enabled: win.ready
        onActivated: backend.action("redo")
    }
    Shortcut {
        sequence: "Delete"
        enabled: win.ready
        onActivated: backend.action("delete")
    }
    Shortcut {
        sequence: "Escape"
        enabled: win.ready
        onActivated: backend.action("clear")
    }
    Shortcut {
        sequence: "V"
        enabled: win.ready
        onActivated: backend.tool(0)
    }
    Shortcut {
        sequence: "D"
        enabled: win.ready
        onActivated: backend.tool(1)
    }
    Shortcut {
        sequence: "H"
        enabled: win.ready
        onActivated: backend.tool(2)
    }
    Shortcut {
        sequence: "E"
        enabled: win.ready
        onActivated: backend.tool(3)
    }
    Shortcut {
        sequence: "A"
        enabled: win.ready
        onActivated: backend.toggle(-1)
    }
    Shortcut {
        sequence: "1"
        enabled: win.ready
        onActivated: backend.tool(1, 0)
    }
    Shortcut {
        sequence: "2"
        enabled: win.ready
        onActivated: backend.tool(1, 1)
    }
    Shortcut {
        sequence: "3"
        enabled: win.ready
        onActivated: backend.tool(1, 2)
    }
    Shortcut {
        sequence: "4"
        enabled: win.ready
        onActivated: backend.tool(1, 3)
    }
    Shortcut {
        sequence: "L"
        enabled: win.ready
        onActivated: backend.action("arrange")
    }
    Shortcut {
        sequence: "F"
        enabled: win.ready
        onActivated: backend.action("focus")
    }
    Shortcut {
        sequence: "Ctrl+F"
        enabled: win.ready
        onActivated: backend.action("fit")
    }
    Shortcut {
        sequence: "0"
        enabled: win.ready
        onActivated: backend.action("reset")
    }
    Shortcut {
        sequence: "+"
        enabled: win.ready
        onActivated: backend.action("in")
    }
    Shortcut {
        sequence: "="
        enabled: win.ready
        onActivated: backend.action("in")
    }
    Shortcut {
        sequence: "-"
        enabled: win.ready
        onActivated: backend.action("out")
    }
    Shortcut {
        sequence: "5"
        enabled: win.ready
        onActivated: backend.tool(1, 4)
    }
    Shortcut {
        sequence: "6"
        enabled: win.ready
        onActivated: backend.tool(1, 5)
    }
    Shortcut {
        sequence: "7"
        enabled: win.ready
        onActivated: backend.tool(1, 6)
    }
    Shortcut {
        sequence: "8"
        enabled: win.ready
        onActivated: backend.tool(1, 7)
    }

    Shortcut {
        sequence: "T"
        enabled: win.ready
        onActivated: backend.tool(4)
    }
    Shortcut {
        sequence: "C"
        enabled: win.ready && backend.single
        onActivated: backend.edit(true)
    }
    Shortcut {
        sequence: "Return"
        enabled: win.ready && backend.info.text
        onActivated: backend.edit()
    }
    Shortcut {
        sequence: "Ctrl+E"
        enabled: win.ready && !backend.empty
        onActivated: exportsBox.open()
    }
    Shortcut {
        sequence: "Ctrl+D"
        enabled: win.ready
        onActivated: backend.action("duplicate")
    }
    Shortcut {
        sequence: "Ctrl+]"
        enabled: win.ready
        onActivated: backend.action("front")
    }
    Shortcut {
        sequence: "Ctrl+["
        enabled: win.ready
        onActivated: backend.action("back")
    }
    Shortcut {
        sequence: "M"
        enabled: win.ready
        onActivated: backend.action("flip")
    }
    Shortcut {
        sequence: "I"
        enabled: win.ready
        onActivated: backend.tool(5)
    }
    Shortcut {
        sequence: "P"
        enabled: win.ready
        onActivated: backend.extract()
    }
    Shortcut {
        sequence: "Ctrl+R"
        enabled: win.ready
        onActivated: recents.open()
    }
    Shortcut {
        sequence: "S"
        enabled: win.ready
        onActivated: backend.action("snap")
    }
    component Txt: Text {
        color: theme.foreground
        font.pixelSize: 14
        verticalAlignment: Text.AlignVCenter
        textFormat: Text.PlainText
    }
    component Glyph: Shape {
        id: icon
        property string path
        property color tint: theme.foreground
        width: 20
        height: 20
        ShapePath {
            strokeWidth: 1.55
            strokeColor: icon.tint
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg {
                path: icon.path
            }
        }
    }
    component Tool: Rectangle {
        id: btn
        property string label
        property string glyph
        property string hint
        property bool active: false
        property bool primary: false
        signal clicked
        implicitHeight: 36
        implicitWidth: Math.max(36, inside.width + (label ? 22 : 14))
        radius: theme.radius
        opacity: enabled ? 1 : .36
        color: primary ? theme.accent : area.pressed ? win.edge : active ? Qt.alpha(theme.accent, .18) : area.containsMouse ? Qt.alpha(theme.foreground, .09) : "transparent"
        readonly property color ink: primary ? theme.accentForeground : active ? theme.accent : theme.foreground
        Row {
            id: inside
            anchors.centerIn: parent
            spacing: 7
            Glyph {
                visible: !!btn.glyph
                path: btn.glyph || "M0 0"
                tint: btn.ink
            }
            Txt {
                visible: !!btn.label
                text: btn.label
                height: 20
                color: btn.ink
                font.weight: Font.Medium
            }
        }
        MouseArea {
            id: area
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: btn.clicked()
        }
        ToolTip.visible: area.containsMouse && !!hint
        ToolTip.text: hint
        ToolTip.delay: 550
        Accessible.role: Accessible.Button
        Accessible.name: hint || label
        Accessible.onPressAction: clicked()
    }
    component Divider: Rectangle {
        width: 1
        height: 20
        color: win.edge
        anchors.verticalCenter: parent.verticalCenter
    }
    readonly property string eye: "M1 10 Q10 -3 19 10 Q10 23 1 10 Z M13 10 A3 3 0 1 1 7 10 A3 3 0 1 1 13 10"
    readonly property string plus: "M10 3V17 M3 10H17"
    readonly property string layoutIcon: "M2 3H8V17H2Z M11 3H18V9H11Z M11 12H18V17H11Z"
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rtl
        LayoutMirroring.childrenInherit: true
        enabled: win.ready || backend.typing
        Rectangle {
            id: header
            enabled: !backend.typing
            anchors.top: parent.top
            width: parent.width
            height: 60
            color: theme.background
            Rectangle {
                width: parent.width
                height: 1
                anchors.bottom: parent.bottom
                color: win.edge
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 5
                Glyph {
                    path: win.layoutIcon
                    tint: theme.accent
                    Layout.rightMargin: 3
                }
                Txt {
                    text: "Boared"
                    font.pixelSize: 17
                    font.bold: true
                    Layout.rightMargin: 9
                }
                Tool {
                    id: recentButton
                    glyph: "M10 2A8 8 0 1 1 2 10 M2 4V10H8 M10 5V10L14 12"
                    label: win.width > 910 ? qsTr("Open recent") : ""
                    hint: qsTr("Open recent") + "   Ctrl+R"
                    onClicked: recents.open()
                }
                Txt {
                    text: (backend.dirty ? "• " : "") + (backend.name || qsTr("Untitled"))
                    color: win.muted
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                    visible: win.width > 990
                }
                Item {
                    Layout.fillWidth: true
                    visible: win.width <= 990
                }
                Tool {
                    glyph: "M4 2H12L16 6V18H4Z M12 2V6H16 M7 12H13 M10 9V15"
                    hint: qsTr("New board") + "   Ctrl+N"
                    onClicked: win.openBoard("new")
                }
                Tool {
                    glyph: "M2 6V16H18V6H9L7 3H2Z M2 8H18"
                    label: win.width > 1180 ? qsTr("Open") : ""
                    hint: qsTr("Open board") + "   Ctrl+O"
                    onClicked: win.openBoard()
                }
                Tool {
                    glyph: "M3 3H14L17 6V17H3Z M6 3V8H13V3 M6 17V11H14V17"
                    label: win.width > 1180 ? qsTr("Save") : ""
                    hint: qsTr("Save board") + "   Ctrl+S"
                    onClicked: backend.action("save")
                }
                Tool {
                    glyph: "M8 5L3 10L8 15 M3 10H12Q17 10 17 16"
                    enabled: backend.canUndo
                    hint: qsTr("Undo") + "   Ctrl+Z"
                    onClicked: backend.action("undo")
                }
                Tool {
                    glyph: "M12 5L17 10L12 15 M17 10H8Q3 10 3 16"
                    enabled: backend.canRedo
                    hint: qsTr("Redo") + "   Ctrl+Shift+Z"
                    onClicked: backend.action("redo")
                }
                Tool {
                    label: qsTr("Caption")
                    visible: backend.single
                    onClicked: backend.edit(true)
                }
                Tool {
                    label: qsTr("Export")
                    enabled: !backend.empty
                    onClicked: exportsBox.open()
                }
                Tool {
                    active: backend.lookbook
                    glyph: win.layoutIcon
                    label: qsTr("Lookbook")
                    enabled: backend.arrangeable || backend.lookbook
                    hint: qsTr("Arrange images") + "   L"
                    onClicked: backend.action("arrange")
                }
                Tool {
                    glyph: win.plus
                    label: qsTr("Add images")
                    primary: true
                    onClicked: backend.action("add")
                    hint: "Ctrl+I"
                }
            }
        }
        Item {
            id: canvas
            focus: true
            objectName: "canvas"
            anchors {
                top: header.bottom
                bottom: tools.top
                left: parent.left
                right: parent.right
            }
            clip: true
            Component.onCompleted: backend.attach(canvas)
            readonly property var info: backend.info
            readonly property rect box: info.box
            MouseArea {
                anchors.fill: parent
                z: 3
                visible: backend.typing
                acceptedButtons: Qt.AllButtons
                onPressed: backend.endText(inlineText.text)
            }
            Rectangle {
                id: editFrame
                visible: backend.typing
                z: 4
                x: canvas.box.x
                y: canvas.box.y
                width: Math.max(canvas.box.width, inlineText.font.pixelSize * 1.4)
                height: Math.max(canvas.box.height, inlineText.contentHeight + inlineText.topPadding * 2)
                color: Qt.alpha(theme.background, .68)
                border.color: canvas.info.border ? inlineText.color : theme.accent
                border.width: canvas.info.border ? 2 : 1
                clip: true
                TextEdit {
                    id: inlineText
                    enabled: backend.typing
                    onEnabledChanged: if (!enabled)
                        canvas.forceActiveFocus()
                    objectName: "inlineText"
                    anchors.fill: parent
                    color: win.inks[Math.max(0, canvas.info.ink)]
                    selectionColor: theme.accent
                    selectedTextColor: theme.accentForeground
                    font.pixelSize: Math.max(1, Math.round(canvas.info.size * backend.zoom))
                    font.family: canvas.info.font
                    font.bold: canvas.info.bold
                    persistentSelection: true
                    onTextChanged: if (backend.typing)
                        backend.updateText(text)
                    function prefix(prefix) {
                        const start = selectionStart, end = selectionEnd;
                        const first = start === 0 ? 0 : text.lastIndexOf("\n", start - 1) + 1;
                        const selected = text.slice(first, end);
                        const positions = [first];
                        for (let i = 0; i < selected.length - 1; i++)
                            if (selected[i] === "\n")
                                positions.push(first + i + 1);
                        let change = 0;
                        for (let i = positions.length - 1; i >= 0; i--) {
                            const pos = positions[i];
                            const existing = text.slice(pos).match(/^(?:#{1,6}|[-*+]|[0-9]+[.]) +/);
                            const before = existing ? existing[0].length : 0;
                            const next = prefix === "1. " ? String(i + 1) + ". " : prefix;
                            if (before)
                                remove(pos, pos + before);
                            if (next.length)
                                insert(pos, next);
                            change += next.length - before;
                        }
                        forceActiveFocus();
                        cursorPosition = Math.max(first, Math.min(length, end + change));
                    }
                    function wrap(token) {
                        const start = selectionStart, end = selectionEnd;
                        insert(end, token);
                        insert(start, token);
                        forceActiveFocus();
                        select(start + token.length, end + token.length);
                    }
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    textFormat: TextEdit.PlainText
                    leftPadding: font.pixelSize * .2
                    rightPadding: leftPadding
                    topPadding: font.pixelSize * .15
                    Keys.onEscapePressed: backend.endText(text, true)
                    Keys.onPressed: event => {
                        if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && (event.modifiers & Qt.ControlModifier)) {
                            event.accepted = true;
                            backend.endText(text);
                        }
                    }
                }
            }
            Rectangle {
                id: bar
                objectName: "selectionBar"
                z: 6
                visible: canvas.info.active && canvas.box.x + canvas.box.width >= 0 && canvas.box.x <= canvas.width && canvas.box.y + canvas.box.height >= 0 && canvas.box.y <= canvas.height
                property var dataSet: canvas.info
                width: Math.max(actions.visible ? actions.width : 0, styles.visible ? styles.width : 0, types.visible ? types.width : 0) + 12
                height: barColumn.height + 10
                x: Math.max(3, Math.min(canvas.width - width - 3, canvas.box.x + canvas.box.width / 2 - width / 2))
                y: Math.max(3, Math.min(canvas.height - height - 3, canvas.box.y > height + 12 ? canvas.box.y - height - 10 : canvas.box.y + canvas.box.height + 10))
                radius: theme.radius
                color: win.panel
                border.color: Qt.alpha(theme.accent, .55)
                MouseArea {
                    anchors.fill: parent
                }
                Column {
                    id: barColumn
                    anchors.centerIn: parent
                    spacing: 2
                    Row {
                        id: styles
                        visible: bar.dataSet.marks > 0
                        spacing: 2
                        anchors.horizontalCenter: parent.horizontalCenter
                        Repeater {
                            model: 8
                            Tool {
                                id: chip
                                required property int index
                                implicitWidth: 24
                                active: bar.dataSet.ink === index
                                hint: qsTr("Draw with color %1").arg(index + 1)
                                onClicked: {
                                    backend.style("ink", index);
                                    win.refocus();
                                }
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 17
                                    height: 17
                                    radius: 9
                                    color: win.inks[chip.index]
                                    border.color: chip.active ? theme.foreground : "transparent"
                                    border.width: 2
                                }
                            }
                        }
                        Tool {
                            visible: bar.dataSet.stroke
                            glyph: "M3 10H17"
                            hint: qsTr("Stroke width")
                            onClicked: backend.style("width", Math.max(.25, bar.dataSet.width - 1))
                        }
                        Txt {
                            visible: bar.dataSet.stroke
                            text: Number(bar.dataSet.width.toFixed(1)) + " px"
                            height: 36
                        }
                        Tool {
                            visible: bar.dataSet.stroke
                            glyph: win.plus
                            hint: qsTr("Stroke width")
                            onClicked: backend.style("width", bar.dataSet.width + 1)
                        }
                        ComboBox {
                            id: fontList
                            focusPolicy: Qt.NoFocus
                            objectName: "fonts"
                            visible: bar.dataSet.text
                            width: 144
                            height: 36
                            Material.roundedScale: theme.radius
                            model: ["Georgia", "Futura", "Futura BdCn BT", "Kalameh"]
                            currentIndex: model.indexOf(bar.dataSet.font)
                            displayText: bar.dataSet.font || "Georgia"
                            onActivated: index => {
                                if (backend.typing && inlineText.selectionStart !== inlineText.selectionEnd)
                                    backend.rangeFont(inlineText.selectionStart, inlineText.selectionEnd, model[index]);
                                else
                                    backend.style("font", model[index]);
                                win.refocus();
                            }
                        }
                        Tool {
                            visible: bar.dataSet.text
                            label: "−"
                            hint: qsTr("Text size")
                            onClicked: {
                                backend.style("size", Math.max(.5, bar.dataSet.size - 1));
                                win.refocus();
                            }
                        }
                        Txt {
                            visible: bar.dataSet.text
                            text: Number(bar.dataSet.size.toFixed(1))
                            height: 36
                        }
                        Tool {
                            visible: bar.dataSet.text
                            label: "+"
                            hint: qsTr("Text size")
                            onClicked: {
                                backend.style("size", bar.dataSet.size + 1);
                                win.refocus();
                            }
                        }
                        Tool {
                            visible: bar.dataSet.text
                            label: "B"
                            active: bar.dataSet.bold
                            hint: qsTr("Bold")
                            onClicked: {
                                if (backend.typing && inlineText.selectedText.length)
                                    inlineText.wrap("**");
                                else
                                    backend.style("bold", !bar.dataSet.bold);
                                win.refocus();
                            }
                        }
                        Tool {
                            visible: bar.dataSet.text
                            glyph: "M2 3H18V17H2Z"
                            active: bar.dataSet.border
                            hint: qsTr("Border")
                            onClicked: {
                                backend.style("border", !bar.dataSet.border);
                                win.refocus();
                            }
                        }
                        Tool {
                            visible: backend.typing
                            label: "✓"
                            primary: true
                            hint: qsTr("Apply")
                            onClicked: backend.endText(inlineText.text)
                        }
                    }
                    Row {
                        id: types
                        visible: backend.typing
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 2
                        Tool {
                            label: qsTr("Body")
                            onClicked: inlineText.prefix("")
                        }
                        Repeater {
                            model: ["H1", "H2", "H3"]
                            Tool {
                                required property int index
                                required property string modelData
                                label: modelData
                                onClicked: inlineText.prefix("#".repeat(index + 1) + " ")
                            }
                        }
                        Divider {}
                        Tool {
                            label: "•  ≡"
                            hint: qsTr("Bullets")
                            onClicked: inlineText.prefix("- ")
                        }
                        Tool {
                            label: "1.  ≡"
                            hint: qsTr("Numbered list")
                            onClicked: inlineText.prefix("1. ")
                        }
                        Tool {
                            label: "𝑰"
                            hint: qsTr("Italic")
                            onClicked: inlineText.wrap("*")
                        }
                        Txt {
                            text: "Markdown"
                            color: win.muted
                            height: 36
                            font.pixelSize: 12
                            leftPadding: 12
                        }
                    }
                    Row {
                        id: actions
                        visible: !backend.typing
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 2
                        Tool {
                            visible: bar.dataSet.text && bar.dataSet.marks === 1
                            label: qsTr("Edit")
                            onClicked: backend.edit()
                        }
                        Tool {
                            glyph: "M7 7H17V17H7Z M3 13V3H13"
                            hint: qsTr("Duplicate")
                            onClicked: backend.action("duplicate")
                        }
                        Tool {
                            glyph: "M3 3H17 M5 11L10 6L15 11 M10 6V18"
                            hint: qsTr("Bring to front")
                            onClicked: backend.action("front")
                        }
                        Tool {
                            glyph: "M3 17H17 M5 9L10 14L15 9 M10 14V2"
                            hint: qsTr("Send to back")
                            onClicked: backend.action("back")
                        }
                        Tool {
                            visible: bar.dataSet.images > 0
                            glyph: "M10 1V19 M7 5L2 15H7Z M13 5L18 15H13Z"
                            hint: qsTr("Mirror")
                            onClicked: backend.action("flip")
                        }
                        Tool {
                            visible: bar.dataSet.images > 0
                            label: qsTr("Palette")
                            onClicked: backend.extract()
                        }
                        Tool {
                            visible: bar.dataSet.images > 0
                            glyph: "M3 17L4 13L13 4L16 7L7 16Z M10 4L16 10 M13 5L16 2L18 4L15 7"
                            hint: qsTr("Sample color")
                            onClicked: backend.tool(5)
                        }
                        Repeater {
                            model: ["left", "top", "right", "bottom"]
                            Tool {
                                required property int index
                                required property string modelData
                                visible: bar.dataSet.images + bar.dataSet.marks > 1
                                glyph: ["M2 2V18 M6 6H18 M6 14H12", "M2 2H18 M6 6V18 M14 6V12", "M18 2V18 M2 6H14 M8 14H14", "M2 18H18 M6 2V14 M14 8V14"][index]
                                hint: [qsTr("Align left"), qsTr("Align top"), qsTr("Align right"), qsTr("Align bottom")][index]
                                onClicked: backend.action(modelData)
                            }
                        }
                    }
                }
            }
        }
        DropArea {
            anchors.fill: canvas
            onDropped: drop => {
                backend.drop(drop.urls, Qt.point(drop.x, drop.y));
                drop.acceptProposedAction();
            }
            Rectangle {
                anchors.fill: parent
                color: Qt.alpha(theme.accent, .1)
                border.color: theme.accent
                visible: parent.containsDrag
            }
        }
        Column {
            anchors.centerIn: canvas
            spacing: 14
            visible: backend.empty && backend.mode === 0 && !backend.busy
            Item {
                width: 120
                height: 92
                anchors.horizontalCenter: parent.horizontalCenter
                Repeater {
                    model: 3
                    Rectangle {
                        required property int index
                        width: 60
                        height: 72
                        x: 9 + index * 20
                        y: index === 1 ? 4 : 12
                        rotation: (index - 1) * 15
                        z: index === 1 ? 2 : 1
                        radius: theme.radius
                        color: index === 1 ? win.panel : theme.background
                        border.width: 2
                        border.color: index === 1 ? theme.accent : Qt.alpha(theme.accent, .5)
                        Glyph {
                            visible: parent.index === 1
                            anchors.centerIn: parent
                            scale: 1.65
                            tint: theme.accent
                            path: "M2 3H18V17H2Z M2 14L7 9L12 14L15 11L18 14 M14 7 A1 1 0 1 1 12 7 A1 1 0 1 1 14 7"
                        }
                    }
                }
            }
            Txt {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Drop images here")
                font.pixelSize: 26
                font.weight: Font.DemiBold
            }
            Txt {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Paste with Ctrl+V or start drawing with D")
                color: win.muted
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 8
                topPadding: 10
                Tool {
                    label: qsTr("Open board")
                    onClicked: win.openBoard()
                }
                Tool {
                    label: qsTr("Add images")
                    glyph: win.plus
                    primary: true
                    onClicked: backend.action("add")
                }
            }
        }
        Rectangle {
            id: tools
            enabled: !backend.typing
            anchors.bottom: footer.top
            width: parent.width
            height: 54
            color: theme.background
            Rectangle {
                width: parent.width
                height: 1
                color: win.edge
            }
            Row {
                anchors.centerIn: parent
                spacing: 4
                Tool {
                    glyph: "M4 2L17 11L11 12L8 18Z"
                    active: backend.mode === 0
                    hint: qsTr("Select") + "   V"
                    onClicked: backend.tool(0)
                }
                Tool {
                    glyph: "M5 10V5Q6 3 8 5V10V3Q9 1 11 3V10V4Q13 2 14 5V11V7Q17 5 17 9V13Q17 18 11 18H9Q6 18 2 11Q2 8 5 10"
                    active: backend.mode === 2
                    hint: qsTr("Pan") + "   H"
                    onClicked: backend.tool(2)
                }
                Tool {
                    glyph: "M3 17L4 13L15 2L18 5L7 16Z M12 5L15 8"
                    label: win.width > 930 ? qsTr("Draw") : ""
                    active: backend.mode === 1
                    hint: "D"
                    onClicked: backend.tool(1)
                }
                Tool {
                    glyph: "M2 12L12 2L18 8L9 17H7Z M6 8L12 14 M8 17H18"
                    active: backend.mode === 3
                    hint: qsTr("Erase stroke") + "   E"
                    onClicked: backend.tool(3)
                }
                Tool {
                    label: "T"
                    hint: qsTr("Text box")
                    active: backend.mode === 4
                    onClicked: backend.tool(4)
                }
                Divider {}
                Repeater {
                    model: 8
                    Row {
                        id: inkLayer
                        required property int index
                        rightPadding: win.width > 930 ? 5 : 0
                        property bool onLayer: !!(backend.mask & (1 << index))
                        Tool {
                            id: swatch
                            implicitWidth: win.width > 930 ? 33 : 28
                            hint: qsTr("Draw with color %1").arg(parent.index + 1)
                            active: backend.mode === 1 && backend.ink === parent.index
                            onClicked: backend.tool(1, parent.index)
                            Rectangle {
                                anchors.centerIn: parent
                                width: 23
                                height: 23
                                radius: 12
                                color: win.inks[inkLayer.index]
                                border.color: win.edge
                                Txt {
                                    anchors.centerIn: parent
                                    text: inkLayer.index + 1
                                    font.pixelSize: 12
                                    font.bold: true
                                    color: parent.color.hslLightness > .55 ? "black" : "white"
                                }
                            }
                        }
                        Tool {
                            implicitWidth: win.width > 930 ? 26 : 21
                            glyph: win.eye + (parent.onLayer ? "" : " M2 2L18 18")
                            opacity: parent.onLayer && backend.shown ? 1 : .48
                            hint: qsTr("Toggle color %1").arg(parent.index + 1)
                            onClicked: backend.toggle(parent.index)
                        }
                    }
                }
                Divider {}
                Tool {
                    glyph: win.eye + (backend.shown ? "" : " M2 2L18 18")
                    label: win.width > 1030 ? qsTr("Annotations") : ""
                    hint: qsTr("Toggle annotations") + "   A"
                    active: backend.shown
                    onClicked: backend.toggle(-1)
                }
                Tool {
                    glyph: "M4 5H16 M8 5V2H12V5 M5 5L6 17H14L15 5 M9 8V14 M11 8V14"
                    hint: qsTr("Delete selection") + "   Del"
                    enabled: backend.selected
                    onClicked: backend.action("delete")
                }
            }
        }
        Rectangle {
            id: footer
            enabled: !backend.typing
            anchors.bottom: parent.bottom
            width: parent.width
            height: 42
            color: win.panel
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 12
                spacing: 4
                Txt {
                    text: qsTr("%Ln images", "", backend.count)
                    color: win.muted
                    Layout.rightMargin: 12
                }
                Txt {
                    text: qsTr("H  Pan     D  Draw     F  Focus     L  Lookbook")
                    font.pixelSize: 13
                    color: win.muted
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Tool {
                    label: backend.autoStatus === "writing" ? qsTr("Saving…") : backend.autoStatus === "saved" ? qsTr("Autosaved") : backend.autoStatus === "error" ? qsTr("Save failed") : qsTr("Autosave")
                    active: backend.autosave
                    hint: backend.recovery || qsTr("Save the board first to enable recovery copies")
                    onClicked: backend.action("autosave")
                }
                Tool {
                    label: qsTr("Snap")
                    glyph: "M3 2V18 M17 2V18 M7 5H13V15H7Z"
                    hint: qsTr("Snap") + "   S"
                    active: backend.snapping
                    onClicked: backend.action("snap")
                }
                Tool {
                    glyph: "M4 10H16"
                    onClicked: backend.action("out")
                }
                Tool {
                    label: {
                        const language = translator.language;
                        return (backend.zoom * 100).toLocaleString(Qt.locale(language), 'f', backend.zoom < .1 ? 1 : 0) + "%";
                    }
                    onClicked: backend.action("reset")
                }
                Tool {
                    glyph: win.plus
                    onClicked: backend.action("in")
                }
                Tool {
                    label: qsTr("Fit all")
                    onClicked: backend.action("fit")
                }
                Tool {
                    label: "?"
                    hint: qsTr("Shortcuts")
                    onClicked: help.open()
                }
            }
        }
    }
    Rectangle {
        anchors.centerIn: parent
        visible: backend.busy
        color: win.panel
        width: 180
        height: 54
        radius: theme.radius
        Txt {
            anchors.centerIn: parent
            text: qsTr("Working…")
        }
    }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 115
        color: theme.accent
        radius: theme.radius
        visible: timer.running
        width: notice.width + 32
        height: notice.height + 22
        Txt {
            id: notice
            anchors.centerIn: parent
            color: theme.accentForeground
            width: Math.min(implicitWidth, win.width - 100)
            wrapMode: Text.Wrap
        }
        Timer {
            id: timer
            interval: 4200
        }
    }
    component Sheet: Popup {
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        Overlay.modal: Rectangle {
            color: Qt.alpha(theme.background, .68)
        }
        background: Rectangle {
            color: win.panel
            border.color: win.edge
            radius: theme.radius
        }
    }
    Sheet {
        id: confirm
        onVisibleChanged: backend.pauseBackup(visible)
        objectName: "confirm"
        contentItem: Column {
            spacing: 20
            LayoutMirroring.enabled: win.rtl
            LayoutMirroring.childrenInherit: true
            Txt {
                text: qsTr("Discard unsaved changes?")
                font.pixelSize: 20
                font.bold: true
            }
            Row {
                spacing: 8
                Tool {
                    label: qsTr("Discard")
                    onClicked: {
                        confirm.close();
                        if (win.pending === "quit") {
                            win.forceClose = true;
                            win.close();
                        } else
                            backend.action(win.pending);
                    }
                }
                Tool {
                    label: qsTr("Keep editing")
                    primary: true
                    onClicked: confirm.close()
                }
            }
        }
    }
    Sheet {
        id: help
        objectName: "help"
        width: Math.min(780, win.width - 32)
        height: Math.min(530, win.height - 32)
        contentItem: ColumnLayout {
            spacing: 12
            LayoutMirroring.enabled: win.rtl
            LayoutMirroring.childrenInherit: true
            RowLayout {
                Layout.fillWidth: true
                Txt {
                    text: qsTr("Shortcuts")
                    font.pixelSize: 23
                    font.bold: true
                    Layout.fillWidth: true
                }
                Tool {
                    label: "Esc   ×"
                    onClicked: help.close()
                }
            }
            Flickable {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentHeight: tips.y + tips.height + 10
                ScrollBar.vertical: ScrollBar {}
                GridLayout {
                    id: guide
                    width: parent.width - 12
                    columns: 2
                    columnSpacing: 24
                    rowSpacing: 8
                    Repeater {
                        model: [["Ctrl+I / Ctrl+V", qsTr("Add / paste images")], ["V / H", qsTr("Select / pan")], ["Ctrl+O", qsTr("Open board")], ["D / E", qsTr("Draw / erase stroke")], ["Ctrl+S", qsTr("Save board")], ["1 – 8", qsTr("Choose ink")], ["Ctrl+Shift+S", qsTr("Save as")], ["A", qsTr("Toggle annotations")], ["Ctrl+Z", qsTr("Undo")], ["F", qsTr("Focus selection")], ["Ctrl+Shift+Z", qsTr("Redo")], ["Ctrl+F", qsTr("Fit all")], ["Ctrl+A", qsTr("Select all")], ["+ (=) / − / 0", qsTr("Zoom in / out / reset")], ["Del", qsTr("Delete selection")], ["L / Ctrl+P", qsTr("Arrange images")], ["Esc", qsTr("Clear selection / exit tool")], ["? / Q", qsTr("Help / quit")], ["Ctrl+N", qsTr("New board")], ["T", qsTr("Text box")], ["C", qsTr("Caption")], ["Return", qsTr("Edit annotation")], ["Ctrl+E", qsTr("Export")], ["Ctrl+D", qsTr("Duplicate")], ["Ctrl+]", qsTr("Bring to front")], ["Ctrl+[", qsTr("Send to back")], ["M", qsTr("Mirror")], ["I", qsTr("Sample color")], ["P", qsTr("Image palette")], ["Alt + drag", qsTr("Select annotations")], ["Ctrl+Enter", qsTr("Apply")], ["Ctrl+R", qsTr("Open recent")], ["S", qsTr("Snap")]]
                        RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 320
                            spacing: 6
                            Txt {
                                text: modelData[0]
                                color: theme.accent
                                font.weight: Font.DemiBold
                                Layout.preferredWidth: 109
                                font.pixelSize: 13
                            }
                            Txt {
                                text: modelData[1]
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                font.pixelSize: 13
                            }
                        }
                    }
                }
                Rectangle {
                    width: guide.width
                    height: 1
                    y: guide.height + 15
                    color: win.edge
                }
                Txt {
                    id: tips
                    y: guide.height + 32
                    width: guide.width
                    wrapMode: Text.Wrap
                    lineHeight: 1.35
                    color: win.muted
                    text: qsTr("Drag to select images and marks. Alt-drag for marks only. Shift-click to add or remove items. Drag the corner to scale. With T, draw a box and type.") + "\n" + qsTr("Pan with Space-drag, middle or right drag, or two fingers. Zoom with the wheel or pinch.") + "\n" + qsTr("Draw with a pen or mouse. Marks started on an image follow it. Use the eye beside each ink to hide its marks.")
                }
            }
        }
    }

    Sheet {
        id: exportsBox
        objectName: "exports"
        width: 448
        property string format: "pdf"
        property bool look: false
        property bool captions: true
        onAboutToShow: look = backend.lookbook
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: win.rtl
            LayoutMirroring.childrenInherit: true
            spacing: 16
            Txt {
                text: qsTr("Export")
                font.pixelSize: 22
                font.bold: true
            }
            Row {
                spacing: 6
                Repeater {
                    model: ["png", "pdf", "html", "sources"]
                    Tool {
                        required property string modelData
                        label: modelData === "sources" ? qsTr("Source images") : modelData.toUpperCase()
                        active: exportsBox.format === modelData
                        onClicked: exportsBox.format = modelData
                    }
                }
            }
            Txt {
                visible: exportsBox.format === "sources"
                text: qsTr("Copy originals to a folder. Pasted and older images use PNG.")
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Row {
                spacing: 6
                visible: exportsBox.format !== "sources"
                Tool {
                    label: qsTr("Manual layout")
                    active: !exportsBox.look
                    onClicked: exportsBox.look = false
                }
                Tool {
                    label: qsTr("Lookbook")
                    active: exportsBox.look
                    onClicked: exportsBox.look = true
                }
            }
            CheckBox {
                visible: exportsBox.format !== "sources"
                text: qsTr("Include captions")
                checked: exportsBox.captions
                onToggled: exportsBox.captions = checked
            }
            RowLayout {
                Item {
                    Layout.fillWidth: true
                }
                Tool {
                    label: qsTr("Cancel")
                    onClicked: exportsBox.close()
                }
                Tool {
                    label: exportsBox.format === "sources" ? qsTr("Choose folder") : qsTr("Export")
                    primary: true
                    enabled: exportsBox.format !== "sources" || backend.count > 0
                    onClicked: {
                        exportsBox.close();
                        backend.publish(exportsBox.format, exportsBox.look, exportsBox.captions);
                    }
                }
            }
        }
    }
    Connections {
        target: backend
        function onNewerBackup() {
            restoreBox.open();
        }
        function onCaptionRequested(value) {
            captionField.text = value;
            editBox.open();
        }
        function onBeginText(value) {
            inlineText.text = value;
            backend.watchEditor(inlineText.textDocument);
            inlineText.forceActiveFocus();
            inlineText.cursorPosition = value.length;
        }
        function onPaletteReady(colors) {
            paletteBox.samples = colors;
            paletteBox.open();
        }
    }
    Sheet {
        id: restoreBox
        objectName: "restoreBox"
        contentItem: Column {
            spacing: 16
            Txt {
                text: qsTr("A newer autosave is available")
                font.pixelSize: 19
                font.bold: true
            }
            Row {
                spacing: 8
                Tool {
                    label: qsTr("Keep saved version")
                    onClicked: restoreBox.close()
                }
                Tool {
                    primary: true
                    label: qsTr("Recover")
                    onClicked: {
                        restoreBox.close();
                        backend.action("recover");
                    }
                }
            }
        }
    }
    Sheet {
        id: editBox
        width: 420
        onOpened: captionField.forceActiveFocus()
        contentItem: ColumnLayout {
            spacing: 12
            Txt {
                text: qsTr("Caption")
                font.bold: true
            }
            TextField {
                id: captionField
                Layout.fillWidth: true
                Material.roundedScale: theme.radius
                onAccepted: {
                    backend.caption(text);
                    editBox.close();
                }
            }
            RowLayout {
                Item {
                    Layout.fillWidth: true
                }
                Tool {
                    label: qsTr("Cancel")
                    onClicked: editBox.close()
                }
                Tool {
                    label: qsTr("Apply")
                    primary: true
                    onClicked: {
                        backend.caption(captionField.text);
                        editBox.close();
                    }
                }
            }
        }
    }
    Sheet {
        id: paletteBox
        property var samples: []
        objectName: "palette"
        width: Math.max(440, 48 + samples.length * 104)
        contentItem: ColumnLayout {
            spacing: 16
            Txt {
                text: qsTr("Image palette")
                font.pixelSize: 20
                font.bold: true
            }
            Row {
                spacing: 4
                Repeater {
                    model: paletteBox.samples
                    Rectangle {
                        required property var modelData
                        width: 100
                        height: 126
                        color: modelData.hex
                        radius: theme.radius
                        Column {
                            anchors.centerIn: parent
                            spacing: 8
                            Txt {
                                text: modelData.hex
                                color: modelData.darkText ? "black" : "white"
                                font.bold: true
                            }
                            Txt {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.share + "%"
                                color: modelData.darkText ? "black" : "white"
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                backend.copyColors(parent.modelData.hex);
                                paletteBox.close();
                            }
                        }
                    }
                }
            }
            RowLayout {
                Item {
                    Layout.fillWidth: true
                }
                Tool {
                    label: qsTr("Close")
                    onClicked: paletteBox.close()
                }
                Tool {
                    label: qsTr("Copy all")
                    onClicked: {
                        backend.copyColors(paletteBox.samples.map(s => s.hex).join(" "));
                        paletteBox.close();
                    }
                }
                Tool {
                    label: qsTr("Insert palette")
                    primary: true
                    objectName: "insertPalette"
                    onClicked: {
                        paletteBox.close();
                        backend.insertPalette(paletteBox.samples);
                    }
                }
            }
        }
    }

    Popup {
        id: recents
        objectName: "recents"
        modal: true
        focus: true
        padding: 10
        x: win.rtl ? win.width - width - 15 : 15
        y: 54
        width: Math.min(win.width - 30, 440)
        background: Rectangle {
            color: win.panel
            radius: theme.radius
            border.color: win.edge
        }
        contentItem: Column {
            spacing: 4
            LayoutMirroring.enabled: win.rtl
            LayoutMirroring.childrenInherit: true
            RowLayout {
                width: parent.width
                Txt {
                    text: qsTr("Open recent")
                    font.bold: true
                    Layout.fillWidth: true
                    Layout.leftMargin: 10
                }
                Tool {
                    label: qsTr("Clear history")
                    enabled: backend.recent.length > 0
                    onClicked: backend.action("forget")
                }
            }
            Txt {
                visible: backend.recent.length === 0
                text: qsTr("No recent boards")
                color: win.muted
                height: 40
                leftPadding: 10
            }
            Repeater {
                model: backend.recent
                Rectangle {
                    required property string modelData
                    width: parent.width
                    height: Math.min(44, (win.height - 190) / 8)
                    radius: theme.radius
                    color: entry.containsMouse ? Qt.alpha(theme.accent, .15) : "transparent"
                    Txt {
                        anchors.fill: parent
                        anchors.margins: 9
                        text: parent.modelData
                        elide: Text.ElideMiddle
                    }
                    MouseArea {
                        id: entry
                        hoverEnabled: true
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            recents.close();
                            win.openBoard("recent:" + parent.modelData);
                        }
                    }
                }
            }
            Tool {
                label: qsTr("Open board") + "…"
                onClicked: {
                    recents.close();
                    win.openBoard();
                }
            }
        }
    }
}
