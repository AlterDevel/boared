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
    readonly property var inks: [theme.colors.red, theme.colors.yellow, theme.colors.cyan, theme.foreground]
    readonly property bool ready: !help.visible && !confirm.visible && !backend.busy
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
        if (backend.busy) {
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
        enabled: !confirm.visible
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
        enabled: win.ready
        Rectangle {
            id: header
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
                Txt {
                    text: (backend.dirty ? "• " : "") + (backend.name || qsTr("Untitled"))
                    color: win.muted
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                    visible: win.width > 850
                }
                Item {
                    Layout.fillWidth: true
                    visible: win.width <= 850
                }
                Tool {
                    glyph: "M4 2H12L16 6V18H4Z M12 2V6H16 M7 12H13 M10 9V15"
                    hint: qsTr("New board") + "   Ctrl+N"
                    onClicked: win.openBoard("new")
                }
                Tool {
                    glyph: "M2 6V16H18V6H9L7 3H2Z M2 8H18"
                    label: win.width > 920 ? qsTr("Open") : ""
                    hint: qsTr("Open board") + "   Ctrl+O"
                    onClicked: win.openBoard()
                }
                Tool {
                    glyph: "M3 3H14L17 6V17H3Z M6 3V8H13V3 M6 17V11H14V17"
                    label: win.width > 920 ? qsTr("Save") : ""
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
                    glyph: win.layoutIcon
                    label: qsTr("Lookbook")
                    enabled: backend.count > 0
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
            objectName: "canvas"
            anchors {
                top: header.bottom
                bottom: tools.top
                left: parent.left
                right: parent.right
            }
            clip: true
            Component.onCompleted: backend.attach(canvas)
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
                    label: qsTr("Draw")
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
                Divider {}
                Repeater {
                    model: 4
                    Row {
                        id: inkLayer
                        required property int index
                        rightPadding: 6
                        property bool onLayer: !!(backend.mask & (1 << index))
                        Tool {
                            id: swatch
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
                            implicitWidth: 30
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
                    label: win.width > 900 ? qsTr("Annotations") : ""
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
                        model: [["Ctrl+I / Ctrl+V", qsTr("Add / paste images")], ["V / H", qsTr("Select / pan")], ["Ctrl+O", qsTr("Open board")], ["D / E", qsTr("Draw / erase stroke")], ["Ctrl+S", qsTr("Save board")], ["1 – 4", qsTr("Choose ink")], ["Ctrl+Shift+S", qsTr("Save as")], ["A", qsTr("Toggle annotations")], ["Ctrl+Z", qsTr("Undo")], ["F", qsTr("Focus selection")], ["Ctrl+Shift+Z", qsTr("Redo")], ["Ctrl+F", qsTr("Fit all")], ["Ctrl+A", qsTr("Select all")], ["+ (=) / − / 0", qsTr("Zoom in / out / reset")], ["Del", qsTr("Delete selection")], ["L / Ctrl+P", qsTr("Arrange images")], ["Esc", qsTr("Clear selection / exit tool")], ["? / Q", qsTr("Help / quit")], ["Ctrl+N", qsTr("New board")]]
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
                    text: qsTr("Drag to move or box-select. Shift-click to group images. Drag the lower-right handle to resize. Double-click to focus.") + "\n" + qsTr("Pan with Space-drag, middle or right drag, or two fingers. Zoom with the wheel or pinch.") + "\n" + qsTr("Draw with a pen or mouse. Marks started on an image follow it. Use the eye beside each ink to hide its marks.")
                }
            }
        }
    }
}
