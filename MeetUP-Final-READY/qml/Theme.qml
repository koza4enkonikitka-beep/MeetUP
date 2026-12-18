pragma Singleton
import QtQuick
import QtCore

QtObject {
    id: root
    property bool darkMode: false
    readonly property color background: darkMode ? "#101218" : "#F5F6FA"
    readonly property color surface: darkMode ? "#1B1E27" : "#FFFFFF"
    readonly property color surfaceMuted: darkMode ? "#262A35" : "#EEF0F6"
    readonly property color text: darkMode ? "#F3F4F6" : "#17202A"
    readonly property color textMuted: darkMode ? "#A7ADBB" : "#667085"
    readonly property color primary: darkMode ? "#8178F5" : "#4F46E5"
    readonly property color primaryPressed: darkMode ? "#6D61E8" : "#4338CA"
    readonly property color primarySoft: darkMode ? "#29264A" : "#EAE9FF"
    readonly property color success: darkMode ? "#4ADE80" : "#16A34A"
    readonly property color warning: darkMode ? "#FB923C" : "#EA580C"
    readonly property color danger: darkMode ? "#F87171" : "#DC2626"
    readonly property color dangerSurface: darkMode ? "#B91C1C" : "#DC2626"
    readonly property color border: darkMode ? "#353A47" : "#E2E5EC"
    readonly property int radius: 16
    readonly property int spacing: 16

    property var settings: Settings {
        category: "Appearance"
        property alias darkMode: root.darkMode
    }
}

