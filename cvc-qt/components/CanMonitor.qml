import QtQuick.Controls.Basic as Basic
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    // ADAS_FINAL_VISUAL_V5

    required property var backend
    readonly property bool physicalMode: backend.physicalCan

    signal backRequested()

    color: "#0B0D0E"

    // =====================================
    // REUSABLE COMPONENTS
    // =====================================

    component MonitorButton: Basic.Button {
        id: control

        property color accent: "#FFB347"

        Layout.preferredHeight: 36

        font.pixelSize: 13
        font.bold: true

        background: Rectangle {
            radius: 6

            color: control.down
                ? "#35383B"
                : control.hovered
                ? "#25282B"
                : "#15181B"

            border.color: control.accent
            border.width: 1
        }

        contentItem: Text {
            text: control.text
            color: control.accent
            font: control.font

            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component StatCard: Rectangle {

        property string label
        property string value
        property color accent: "#62C54B"

        Layout.fillWidth: true
        Layout.preferredHeight: 80

        radius: 12
        color: "#15181B"
        border.color: "#303438"

        Column {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 4

            Text {
                text: label
                color: "#A7AAAD"
                font.pixelSize: 13
                font.bold: true
            }

            Text {
                text: value
                color: accent
                font.pixelSize: 30
                font.bold: true
            }
        }
    }

    component EcuCard: Rectangle {

        property string ecuName
        property string hardware
        property bool online: false
        property string onlineLabel: "ONLINE"

        Layout.fillWidth: true
        Layout.preferredHeight: 80

        radius: 10
        color: "#15181B"

        border.color: online
            ? "#487F52"
            : "#A63A3A"

        Column {
            anchors.centerIn: parent
            spacing: 8

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: ecuName
                color: "#F1F1F1"
                font.pixelSize: 17
                font.bold: true
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: hardware
                color: "#A7AAAD"
                font.pixelSize: 13
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 8

                Rectangle {
                    width: 9
                    height: 9
                    radius: 5
                    anchors.verticalCenter: parent.verticalCenter
                    color: online ? "#62C54B" : "#EF4444"
                }

                Text {
                    text: online ? onlineLabel : "NO ACTIVITY"
                    color: online ? "#62C54B" : "#EF4444"
                    font.pixelSize: 12
                    font.bold: true
                }
            }
        }
    }

    component Cell: Text {

        property int columnWidth: 80

        Layout.preferredWidth: columnWidth === 0
            ? 300 : columnWidth

        Layout.fillWidth: columnWidth === 0

        color: "#E5E5E5"
        font.pixelSize: 14
        verticalAlignment: Text.AlignVCenter
    }

    // =====================================
    // MAIN MONITOR
    // =====================================

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 7

        // HEADER

        RowLayout {
            Layout.fillWidth: true

            ColumnLayout {
                spacing: 5

                Text {
                    text: "CAN NETWORK MONITOR"
                    color: "#F2F2F2"
                    font.pixelSize: 29
                    font.bold: true
                }

                Text {
                    text: "ADAS MULTI-ECU PLATFORM"
                    color: "#A7AAAD"
                    font.pixelSize: 13
                }
            }

            Item {
                Layout.fillWidth: true
            }

            Text {
                text: root.backend.canBusOpen
                    ? (root.physicalMode ? "SOCKETCAN OPEN" : "VIRTUAL CAN ACTIVE")
                    : "CAN CLOSED"

                color: root.backend.canBusOpen
                    ? "#62C54B"
                    : "#EF4444"

                font.pixelSize: 14
                font.bold: true
            }
            MonitorButton {
                Layout.preferredWidth: 165
                text: "RETOUR COCKPIT"
                onClicked: root.backRequested()
            }
            MonitorButton {
                visible: root.physicalMode
                enabled: root.backend.benchActive
                Layout.preferredWidth: 110
                text: "STOP"
                accent: "#EF4444"
                onClicked: root.backend.stopBench()
            }

        }

        // ECU STATUS

        RowLayout {
            Layout.fillWidth: true
            spacing: 15

            EcuCard {
                ecuName: "FRONT ECU"
                hardware: "STM32F103"
                online: root.backend.frontEcuOnline
            }

            EcuCard {
                ecuName: "CVC"
                hardware: "Raspberry Pi 5"
                online: root.backend.canBusOpen
                onlineLabel: root.physicalMode ? "SOCKET OPEN" : "CAN ACTIVE"
            }

            EcuCard {
                ecuName: "POWERTRAIN ECU"
                hardware: "NUCLEO-L4R5ZI-P"
                online: root.backend.powertrainEcuOnline
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 30

            color: "#30271B"
            border.color: "#A77932"
            radius: 5

            Text {
                anchors.centerIn: parent
                text: root.physicalMode
                    ? (root.backend.benchActive ? "PHYSICAL CAN / can0 - RUNNING" : "PHYSICAL CAN / can0 - STOPPED")
                    : "VIRTUAL CAN NETWORK"
                color: "#FFB347"
                font.pixelSize: 13
                font.bold: true
            }
        }

        // GLOBAL COUNTERS

        RowLayout {
            Layout.fillWidth: true
            spacing: 15

            StatCard {
                label: "RX FRAMES"
                value: String(root.backend.canRxCount)
                accent: "#62C54B"
            }

            StatCard {
                label: "TX FRAMES"
                value: String(root.backend.canTxCount)
                accent: "#5798D6"
            }

            StatCard {
                label: "SOFTWARE ERRORS"
                value: String(root.backend.canErrorCount)

                accent: root.backend.canErrorCount === 0
                    ? "#62C54B"
                    : "#EF4444"
            }

            StatCard {
                label: "TIMEOUT EVENTS"
                value: String(root.backend.canTimeoutEvents)

                accent: root.backend.canTimeoutEvents === 0
                    ? "#62C54B"
                    : "#FFB347"
            }
        }

        // FRAME TABLE

        Text {
            text: "LIVE CAN FRAMES"
            color: "#F2F2F2"
            font.pixelSize: 17
            font.bold: true
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 34

            color: "#202428"
            radius: 5

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 15
                anchors.rightMargin: 15
                spacing: 10

                Cell {
                    text: "CAN ID"
                    columnWidth: 80
                }

                Cell {
                    text: "DIR"
                    columnWidth: 45
                }

                Cell {
                    text: "DLC"
                    columnWidth: 45
                }

                Cell {
                    text: "PAYLOAD (HEX)"
                    columnWidth: 0
                }

                Cell {
                    text: "COUNT"
                    columnWidth: 90
                }

                Cell {
                    text: "AGE"
                    columnWidth: 80
                }

                Cell {
                    text: "STATUS"
                    columnWidth: 100
                }
            }
        }

        Repeater {
            model: root.backend.canFrames

            delegate: Rectangle {

                required property var modelData

                Layout.fillWidth: true
                Layout.preferredHeight: root.physicalMode ? 33 : 40

                radius: 5
                color: "#15181B"

                border.color: modelData.fresh || modelData.status === "EVENT ONLY"
                    ? "#303438"
                    : "#754040"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 15
                    anchors.rightMargin: 15
                    spacing: 10

                    Cell {
                        text: modelData.id
                        columnWidth: 80
                        color: "#FFB347"
                        font.bold: true
                    }

                    Cell {
                        text: modelData.direction
                        columnWidth: 45

                        color: modelData.direction === "RX"
                            ? "#62C54B"
                            : "#5798D6"
                    }

                    Cell {
                        text: modelData.dlc
                        columnWidth: 45
                    }

                    Cell {
                        text: modelData.payload
                        columnWidth: 0
                        font.family: "monospace"
                        font.pixelSize: 15
                    }

                    Cell {
                        text: String(modelData.count)
                        columnWidth: 90
                    }

                    Cell {
                        text: modelData.age < 0
                            ? "--"
                            : modelData.age + " ms"

                        columnWidth: 80
                    }

                    Cell {
                        text: modelData.status
                        columnWidth: 100

                        color: modelData.status === "EVENT ONLY" ? "#A7AAAD"
                            : modelData.fresh ? "#62C54B" : "#EF4444"

                        font.bold: true
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 38

            spacing: 12

            Text {
                text: root.physicalMode ? "PHYSICAL CAN" : "FAULT INJECTION"
                color: "#FFB347"
                font.pixelSize: 14
                font.bold: true
            }

            Rectangle {
                Layout.preferredWidth: 170
                Layout.preferredHeight: 36

                radius: 6
                color: "#15181B"

                border.color: safetyText.color

                Text {
                    id: safetyText

                    anchors.centerIn: parent

                    text: root.backend.canSafetyState

                    color: root.backend.canSafetyState === "NORMAL"
                        ? "#62C54B"
                        : root.backend.canSafetyState === "DEGRADED"
                        ? "#EF4444"
                        : "#FFB347"

                    font.pixelSize: 13
                    font.bold: true
                }
            }

            Item {
                Layout.fillWidth: true
            }

            Text {
                visible: root.physicalMode
                text: "Fault injection disabled | PWM: " + (root.backend.pwmPercent < 0 ? "--" : root.backend.pwmPercent + "%")
                color: "#A7AAAD"
                font.pixelSize: 13
            }

            MonitorButton {
                enabled: !root.physicalMode
                visible: !root.physicalMode
                Layout.preferredWidth: 180

                text: root.backend.frontCanEnabled
                    ? "DISCONNECT FRONT"
                    : "RECONNECT FRONT"

                accent: root.backend.frontCanEnabled
                    ? "#EF4444"
                    : "#62C54B"

                onClicked: {
                    root.backend.frontCanEnabled =
                    !root.backend.frontCanEnabled
                }
            }

            MonitorButton {
                enabled: !root.physicalMode
                visible: !root.physicalMode
                Layout.preferredWidth: 210

                text: root.backend.speedCanEnabled
                    ? "DISCONNECT POWERTRAIN"
                    : "RECONNECT POWERTRAIN"

                accent: root.backend.speedCanEnabled
                    ? "#EF4444"
                    : "#62C54B"

                onClicked: {
                    root.backend.speedCanEnabled =
                    !root.backend.speedCanEnabled
                }
            }

            MonitorButton {
                enabled: !root.physicalMode
                visible: !root.physicalMode
                Layout.preferredWidth: 130

                text: "CAN RESET"
                accent: "#FFB347"

                onClicked: root.backend.requestCanReset()
            }
        }

        Item {
            Layout.fillHeight: true
        }

        // FOOTER

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: root.physicalMode
                    ? "RX status = frame activity | TX = queued by software | TIMEOUT: 100 ms"
                    : "UI REFRESH: 10 Hz  |  TIMEOUT: 100 ms"
                color: "#A7AAAD"
                font.pixelSize: 12
            }

            Item {
                Layout.fillWidth: true
            }

            Rectangle {
                Layout.preferredWidth: 190
                Layout.preferredHeight: 42

                radius: 8

                color: backMouse.containsMouse
                    ? "#30271B"
                    : "#15181B"

                border.color: "#A77932"

                Text {
                    anchors.centerIn: parent

                    text: "BACK TO COCKPIT"

                    color: "#FFB347"
                    font.pixelSize: 13
                    font.bold: true
                }

                MouseArea {
                    id: backMouse

                    anchors.fill: parent
                    hoverEnabled: true

                    cursorShape: Qt.PointingHandCursor

                    onClicked: root.backRequested()
                }
            }

        }
    }
}
