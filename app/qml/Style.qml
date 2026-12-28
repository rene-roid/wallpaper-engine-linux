pragma Singleton
import QtQuick

QtObject {
    readonly property var ui: backend.ui
    readonly property bool dark: ui.theme === "system" ? Application.styleHints.colorScheme !== Qt.ColorScheme.Light : ui.theme !== "light"
    readonly property color accent: ui.accent
    readonly property color window: dark ? "#16191e" : "#f3f4f6"
    readonly property color panel: dark ? "#1e2228" : "#ffffff"
    readonly property color line: dark ? "#2c323b" : "#dcdfe4"
    readonly property color well: dark ? "#0e1013" : "#e3e6ea"
    readonly property color dim: dark ? "#9aa4b2" : "#5a6472"
    readonly property color danger: dark ? "#ff8d75" : "#b3321a"
    readonly property var locale: Qt.locale(ui.language)
    readonly property int gap: 12
    readonly property int sidebar: 204

    readonly property var types: ({ scene: qsTr("Scene"), video: qsTr("Video"), web: qsTr("Web"), application: qsTr("Application") })
    readonly property var origins: ({ Workshop: qsTr("Workshop"), Official: qsTr("Official"), Local: qsTr("Local") })
    function count(n) { return n.toLocaleString(locale, "f", 0); }
}
