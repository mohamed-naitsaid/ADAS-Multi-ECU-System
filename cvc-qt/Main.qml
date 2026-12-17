
import QtQuick
import QtQuick.Controls
import QtQuick.Window
import "components"

ApplicationWindow {
    id: window
    // ADAS_FINAL_VISUAL_V5

    x: 0
    y: 0

    width: 1920
    height: 1080

    flags: Qt.Window | Qt.FramelessWindowHint

    visibility: Window.Windowed

    title: "ADAS Digital Cockpit"
    color: "#0B0D0E"

    property bool accRequested: false
    readonly property bool physicalMode: vehicle.physicalCan
    readonly property bool distanceAvailable: !physicalMode ||
        (vehicle.canBusOpen && vehicle.measuredDistanceCm >= 0)
    readonly property bool speedAvailable: !physicalMode ||
        (vehicle.canBusOpen && vehicle.speedMeasurementValid)

    function syncInputs() {
        if (window.physicalMode) {
            if (benchTarget) vehicle.setPhysicalInputs(benchTarget.value, window.accRequested)
            return
        }
        if (targetControl && speedSlider && distanceSlider) {
            vehicle.setSimulationInputs(
                targetControl.targetSpeed,
                speedSlider.value,
                distanceSlider.value,
                window.accRequested,
                true
            )
        }
    }

    Component.onCompleted: syncInputs()
    onActiveChanged: {
        if (!active && physicalMode && vehicle.benchActive) {
            console.warn("QML_STOP_REASON=FOCUS_LOST")
            vehicle.stopBench()
        }
    }
    Shortcut {
        sequence: "F11"
        onActivated: {
            if (window.physicalMode) vehicle.stopBench()
            window.visibility = window.visibility === Window.FullScreen ? Window.Maximized : Window.FullScreen
        }
    }
    onClosing: { if (physicalMode) vehicle.stopBench() }
    Shortcut { sequence: "Escape"; enabled: window.physicalMode; onActivated: vehicle.stopBench() }
    Dialog {
        id: benchConfirm
        title: "Essai sur banc uniquement"
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label {
            text: "Roues soulevees et fixees, personne a proximite.\\n"
                + "Batterie compatible, coupure physique accessible.\\n"
                + "Vehicule immobile (verification physique); zone libre (>= "
                + vehicle.benchStartDistanceCm + " cm).\\n"
                + "Essai unique: " + (vehicle.benchDurationMs / 1000).toLocaleString(Qt.locale(), "f", 1)
                + " s maximum. Confirmer ces conditions."
        }
        onAccepted: vehicle.startBench()
    }

    Dialog {
        id: resetConfirm
        title: "Rearmement AEB sur banc"
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel

        Label {
            text: "Alimentation moteur physiquement coupee.\n"
                + "Deux roues completement immobiles.\n"
                + "Obstacle retire. Confirmer ces conditions."
        }

        onAccepted: vehicle.requestBenchAebReset()
    }

    onAccRequestedChanged: syncInputs()

    Connections {
        target: targetControl

        function onTargetSpeedChanged() {
            window.syncInputs()
        }
    }

    Connections {
        target: speedSlider

        function onValueChanged() {
            window.syncInputs()
        }
    }

    Connections {
        target: distanceSlider

        function onValueChanged() {
            window.syncInputs()
        }
    }

    // ==========================================
    // RESPONSIVE DASHBOARD
    // ==========================================

    Item {
        id: dashboard

        width: 1280
        height: 780

        anchors.centerIn: parent

        transformOrigin: Item.Center

        scale: Math.min(
            parent.width / width,
            parent.height / height
        )
        
Rectangle {
    id: canSafetyIndicator

    width: 280
    height: 36

    anchors.top: dashboard.top
    anchors.left: dashboard.left

    anchors.topMargin: 20
    anchors.leftMargin: 30

    radius: 8
    z: 90

    color: "#15181B"

    border.color: canSafetyText.color

    Text {
        id: canSafetyText

        anchors.centerIn: parent

        text: (window.physicalMode ? "PHYSICAL CAN: " : "CAN: ")
              + vehicle.canSafetyState

        color: vehicle.canSafetyState === "NORMAL"
               ? "#62C54B"
               : vehicle.canSafetyState === "DEGRADED"
                 ? "#EF4444"
                 : "#FFB347"

        font.pixelSize: 13
        font.bold: true
    }
}

Rectangle {
    id: canSafetyWarning

    width: 700
    height: 34

    anchors.horizontalCenter: dashboard.horizontalCenter
    anchors.bottom: dashboard.bottom
    anchors.bottomMargin: 20

    visible: window.physicalMode || vehicle.canSafetyState !== "NORMAL"

    radius: 6
    z: 90

    color: vehicle.canSafetyState === "DEGRADED"
           ? "#341B1B"
           : "#30271B"

    border.color: safetyWarningText.color

    Text {
        id: safetyWarningText

        anchors.centerIn: parent

        text: window.physicalMode
              ? (!vehicle.canBusOpen ? "CAN CLOSED - STOP"
                 : vehicle.benchMode ? "BANC UNIQUEMENT | ESC = STOP | " + vehicle.physicalStatus
                                     : "DRY | BATTERIE DEBRANCHEE | AUCUN MOUVEMENT")
              : vehicle.canSafetyState === "DEGRADED"
              ? "CAN COMMUNICATION LOST - DRIVING INHIBITED"
              : vehicle.canSafetyState === "AWAITING RESET"
                ? "CAN RESTORED - RESET REQUIRED"
                : "CAN INITIALIZATION"

        color: vehicle.canSafetyState === "DEGRADED"
               ? "#EF4444"
               : "#FFB347"

        font.pixelSize: 14
        font.bold: true
    }
}

        // TITLE

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 25

            text: vehicle.demo515 ? "ADAS | BANC 5 / 15 cm" : "ADAS DIGITAL COCKPIT"
            color: "#F1EEE8"
            font.pixelSize: 28
            font.letterSpacing: 3
        }

        Rectangle {
            id: canMonitorButton

            width: 165
            height: 36

            anchors.top: dashboard.top
            anchors.right: dashboard.right
            anchors.topMargin: 20
            anchors.rightMargin: 30

            z: 90
            visible: !canMonitorPage.visible
            radius: 8

            color: monitorMouse.containsMouse
                   ? "#30271B"
                   : "#15181B"

            border.color: "#A77932"

            Text {
                anchors.centerIn: parent
                text: "CAN MONITOR"
                color: "#FFB347"
                font.pixelSize: 14
                font.bold: true
            }

            MouseArea {
                id: monitorMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor

                onClicked: {
                    canMonitorPage.visible = true
                }
            }
        }

        // ======================================
        // LEFT PANEL
        // ======================================

        Column {
            id: leftPanel

            x: 30
            y: 90
            spacing: 15

            Item {
                width: 380
                height: 130

                TargetSpeed {
                    id: targetControl
                    anchors.fill: parent
                    visible: !window.physicalMode
                    enabled: !window.physicalMode
                }

                Rectangle {
                    anchors.fill: parent
                    visible: window.physicalMode
                    radius: 12
                    color: "#15181B"
                    border.color: "#A77932"
                    Column {
                        anchors.centerIn: parent
                        spacing: 6
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "CONSIGNE CONDUCTEUR (cm/s)"
                            color: "#FFB347"
                            font.pixelSize: 14
                            font.bold: true
                        }
                        SpinBox {
                            id: benchTarget
                            anchors.horizontalCenter: parent.horizontalCenter
                            from: 12; to: 100; value: 20; stepSize: 1
                            enabled: true
                            onValueChanged: window.syncInputs()
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "MODELE : " + vehicle.modelTargetCmps.toFixed(1) + " cm/s"
                            color: "#F1EEE8"; font.pixelSize: 14
                        }
                    }
                }
            }

            Item {
                width: 380
                height: 300

                SpeedGauge {
                    anchors.fill: parent
                    measurementValid: window.speedAvailable
                    speed: window.physicalMode ? vehicle.actualSpeedKmh / 0.036 : vehicle.actualSpeedKmh
                    maximumSpeed: window.physicalMode ? 130 : 8
                    unit: window.physicalMode ? "cm/s" : "km/h"
                }
            }

            Slider {
                id: speedSlider

                enabled: !window.physicalMode && !vehicle.automaticMode
                visible: !window.physicalMode

                width: 380
                height: 28

                from: 0
                to: 8
                value: 3.2
                stepSize: 0.1
            }

            // ADAS_INLINE_START_CONFIRMATION
            CheckBox {
                id: startSafety
                width: 380
                height: 64
                visible: window.physicalMode && vehicle.benchMode && !vehicle.benchActive
                enabled: visible && vehicle.benchReady
                checked: false
                text: "Je confirme : roues soulevees et fixees, personne a proximite, vehicule immobile, batterie compatible, coupure physique accessible, distance >= " + vehicle.benchStartDistanceCm + " cm."
                onEnabledChanged: if (!enabled) checked = false
                contentItem: Text {
                    text: startSafety.text
                    color: startSafety.enabled ? "#F1EEE8" : "#888888"
                    font.pixelSize: 12
                    leftPadding: startSafety.indicator.width + startSafety.spacing
                    wrapMode: Text.WordWrap
                    verticalAlignment: Text.AlignVCenter
                }
                Connections {
                    target: window
                    function onActiveChanged() {
                        if (!window.active) startSafety.checked = false
                    }
                }
            }

            Button {
                id: simulationModeButton

                width: 380
                height: 36

                enabled: !window.physicalMode || vehicle.benchActive || (vehicle.benchReady && startSafety.checked)

                text: window.physicalMode
                      ? (vehicle.benchActive ? "STOP"
                         : (vehicle.benchDurationMs === 0
                            ? "START | CONTINU"
                            : "START | " + (vehicle.benchDurationMs / 1000).toFixed(1) + " s"))
                      : (vehicle.automaticMode ? "AUTO MODE" : "MANUAL MODE")

                onClicked: {
                    if (window.physicalMode) {
                        if (vehicle.benchActive) vehicle.stopBench()
                        else if (vehicle.benchReady && startSafety.checked) {
                            startSafety.checked = false
                            vehicle.startBench()
                        }
                        return
                    }
                    if (vehicle.automaticMode) {
                        speedSlider.value =
                            vehicle.actualSpeedKmh

                        vehicle.setAutomaticMode(false)
                    } else {
                        vehicle.setAutomaticMode(true)
                    }

                    window.syncInputs()
                }
                
                background: Rectangle {
                    radius: 8

                    color: !window.physicalMode && vehicle.automaticMode
                           ? "#193322"
                           : "#30271B"

                    border.color: !window.physicalMode && vehicle.automaticMode
                                  ? "#62C54B"
                                  : "#FFB347"

                    border.width: 1
                }

                contentItem: Text {
                    text: simulationModeButton.text

                    color: !window.physicalMode && vehicle.automaticMode
                           ? "#62C54B"
                           : "#FFB347"

                    font.pixelSize: 14
                    font.bold: true

                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Text {
                anchors.horizontalCenter:
                    parent.horizontalCenter

                width: 380
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: window.physicalMode ? ("can0 | PWM : " + (vehicle.pwmPercent < 0 ? "--" : vehicle.pwmPercent + "%")
                      + (vehicle.benchMode && !vehicle.benchActive ? "\n" + vehicle.benchStartHint : "")) : "SIMULATION MODE"
                color: "#FFB347"
                font.pixelSize: 14
            }
        }

        // ======================================
        // CENTRAL PANEL
        // ======================================

        Column {
            x: 435
            y: 90
            spacing: 10

            Item {
                width: 450
                height: 520

                ADASScene {
                    id: adasScene
                    anchors.fill: parent
                    visible: window.distanceAvailable
                    distanceCm: window.physicalMode
                                ? Math.max(0, vehicle.measuredDistanceCm)
                                : distanceSlider.value
                    hazardColor: !vehicle.sensorValid
                                 ? "#888888"
                                 : vehicle.aebActive
                                   ? "#EF3838"
                                   : vehicle.fcwActive
                                     ? "#FFB347"
                                     : "#62C54B"
                }

                Rectangle {
                    anchors.fill: parent
                    visible: !window.distanceAvailable
                    radius: 12
                    color: "#15181B"
                    border.color: "#55585A"
                    Column {
                        anchors.centerIn: parent
                        spacing: 12
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "-- cm"
                            color: "#F1EEE8"
                            font.pixelSize: 48
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "DISTANCE UNAVAILABLE"
                            color: "#FFB347"
                            font.pixelSize: 16
                            font.bold: true
                        }
                    }
                }
            }

            Slider {
                id: distanceSlider
                enabled: !window.physicalMode
                visible: !window.physicalMode

                width: 450
                height: 28

                from: 20
                to: 100
                value: 100
                stepSize: 1
            }

            Text {
                anchors.horizontalCenter:
                    parent.horizontalCenter

                text: !window.physicalMode ? "OBSTACLE DISTANCE - SIMULATION"
                      : window.distanceAvailable
                        ? "HC-SR04: " + vehicle.measuredDistanceCm.toFixed(1) + " cm"
                            + (vehicle.demo515 ? (vehicle.measuredDistanceCm <= 5 ? " | ZONE AEB" : vehicle.measuredDistanceCm <= 15 ? " | ZONE FCW" : " | ZONE NORMALE") : "")
                        : "HC-SR04: NO VALID DATA"
                color: "#A7AAAD"
                font.pixelSize: 13
            }
        }

        // ======================================
        // ACC COMMAND PANEL
        // ======================================

        Rectangle {
            id: accPanel

            x: 910
            y: 90

            width: 340
            height: 180
            radius: 14

            border.width: 1

            border.color: window.accRequested
                          ? "#62C54B"
                          : "#55585A"

            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: "#292B2D"
                }

                GradientStop {
                    position: 1
                    color: "#111315"
                }
            }

            Text {
                x: 20
                y: 15

                text: "ACC"
                color: "#F1EEE8"
                font.pixelSize: 28
                font.bold: true
            }

            Text {
                x: 20
                y: 50

                text: "Adaptive Cruise Control"
                color: "#A7AAAD"
                font.pixelSize: 15
            }

            Button {
                id: accButton
                enabled: true

                x: 20
                y: 82

                width: 300
                height: 48

                text: window.accRequested
                      ? "ACC ON"
                      : "ACC OFF"

                onClicked: {
                    window.accRequested =
                        !window.accRequested
                }

                background: Rectangle {
                    radius: 8

                    color: window.accRequested
                           ? "#193B23"
                           : "#303234"

                    border.color: window.accRequested
                                  ? "#62C54B"
                                  : "#777777"
                }

                contentItem: Text {
                    text: accButton.text

                    color: window.accRequested
                           ? "#62C54B"
                           : "#A7AAAD"

                    font.pixelSize: 22
                    font.bold: true

                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Text {
                anchors.horizontalCenter:
                    parent.horizontalCenter

                y: 145

                text: window.physicalMode && vehicle.modelPreview ? "CVC: VITESSE INCONNUE (APERCU)"
                      : vehicle.accActive
                      ? "CVC: ACC ACTIVE"
                      : window.accRequested
                        ? "CVC: STANDBY"
                        : "CVC: ACC DISABLED"

                color: "#888888"
                font.pixelSize: 12
            }
        }

        // ======================================
        // AEB RESET COMMAND
        // ======================================

        Rectangle {
            x: 910
            y: 285

            width: 340
            height: 105
            radius: 12

            color: "#191B1D"
            border.color: "#55585A"

            Text {
                x: 18
                y: 12

                text: window.physicalMode && vehicle.benchMode && !vehicle.speedMeasurementValid
                      ? "RESET : confirmation sur banc"
                      : "Emergency Braking Reset"
                color: "#A7AAAD"
                font.pixelSize: 15
            }

            Button {
                id: resetButton
                enabled: vehicle.aebResetReady

                x: 18
                y: 42

                width: 304
                height: 48

                text: "AEB RESET"

                onClicked: {
        if (window.physicalMode && vehicle.benchMode &&
            !vehicle.speedMeasurementValid)
            resetConfirm.open()
        else
            vehicle.requestAebReset()
    }

                background: Rectangle {
                    radius: 8

                    color: resetButton.down
                           ? "#594324"
                           : "#292B2D"

                    border.color: "#FFB347"
                }

                contentItem: Text {
                    text: resetButton.text
                    color: "#FFB347"

                    font.pixelSize: 20
                    font.bold: true

                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        // ======================================
        // CVC STATUS PANEL
        // ======================================

        Column {
            x: 910
            y: 405
            spacing: 10

            Repeater {
                model: [
                    {
                          name: vehicle.demo515 ? "FCW 15 cm" : "FCW",

    status: !vehicle.sensorValid
            ? "UNAVAILABLE"
            : vehicle.fcwActive
              ? "WARNING"
              : "STANDBY",

    accent: !vehicle.sensorValid
            ? "#888888"
            : vehicle.fcwActive
              ? "#FFB347"
              : "#A7AAAD"
                    },
                    {
                        name: window.physicalMode ? (vehicle.demo515 ? "AEB TX 5 cm" : "AEB TX") : "AEB",

                        status: window.physicalMode && !vehicle.canBusOpen ? "--" : window.physicalMode ? (vehicle.aebCommand === 0 ? "NORMAL" : vehicle.aebCommand === 1 ? "BRAKING" : "HOLD")
                                : vehicle.aebActive
                                ? "ACTIVE"
                                : vehicle.sensorValid
                                  ? "READY"
                                  : "UNAVAILABLE",

                        accent: window.physicalMode && !vehicle.sensorValid
                                ? "#888888"
                                : vehicle.aebActive
                                ? "#EF3838"
                                : vehicle.sensorValid
                                  ? "#62C54B"
                                  : "#888888"
                    },
                    {
                        name: "TTC",

                        status: vehicle.ttc >= 0
                                ? vehicle.ttc.toFixed(2) + " s"
                                : "--",

                        accent: window.physicalMode && !vehicle.sensorValid
                                ? "#888888"
                                : vehicle.aebActive
                                ? "#EF3838"
                                : vehicle.fcwActive
                                  ? "#FFB347"
                                  : "#F1EEE8"
                    },
                    {
                        name: window.physicalMode ? "TARGET TX" : "CVC CMD",

                        status: window.physicalMode ? (vehicle.commandSpeedKmh / 0.036).toFixed(1) + " cm/s" : vehicle.commandSpeedKmh.toFixed(2) + " km/h",

                        accent: "#FFB347"
                    }
                ]

                Rectangle {
                    width: 340
                    height: 54
                    radius: 10

                    border.color: modelData.accent

                    gradient: Gradient {
                        GradientStop {
                            position: 0
                            color: "#292B2D"
                        }

                        GradientStop {
                            position: 1
                            color: "#111315"
                        }
                    }

                    Text {
                        x: 16

                        anchors.verticalCenter:
                            parent.verticalCenter

                        text: modelData.name
                        color: "#F1EEE8"
                        font.pixelSize: 20
                        font.bold: true
                    }

                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 16

                        anchors.verticalCenter:
                            parent.verticalCenter

                        text: modelData.status
                        color: modelData.accent
                        font.pixelSize: 19
                        font.bold: true
                    }
                }
            }
        }
    }

Rectangle {
    id: canMonitorPage

    anchors.fill: parent

    color: "#0B0D0E"

    visible: false
    z: 100
    clip: true

    CanMonitor {
        id: canMonitor

        width: 1280
        height: 800

        anchors.centerIn: parent

        transformOrigin: Item.Center

        scale: Math.min(
            parent.width / width,
            parent.height / height
        )

        backend: vehicle

        onBackRequested: {
            canMonitorPage.visible = false
        }
    }
}

Shortcut {
    sequence: "Ctrl+M"

    onActivated: {
        canMonitorPage.visible =
            !canMonitorPage.visible
    }
}

}
