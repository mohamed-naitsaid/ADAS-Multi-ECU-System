
import QtQuick
import QtQuick.Controls.Basic as Basic

Rectangle {
    id: root

    width: 400
    height: 120
    radius: 16

    readonly property real targetSpeed: speedInput.value / 10

    border.color: "#A78049"
    border.width: 1

    gradient: Gradient {
        GradientStop {
            position: 0
            color: "#292B2D"
        }

        GradientStop {
            position: 0.5
            color: "#151719"
        }

        GradientStop {
            position: 1
            color: "#101112"
        }
    }

    Column {
        anchors.centerIn: parent
        spacing: 12

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "TARGET SPEED"
            color: "#F1EEE8"
            font.pixelSize: 18
            font.letterSpacing: 2
        }

        Basic.SpinBox {
            id: speedInput

            width: 300
            height: 54

            from: 0
            to: 80
            value: 60
            stepSize: 1
            editable: true

            validator: DoubleValidator {
                bottom: 0
                top: 8
                decimals: 1
                locale: speedInput.locale.name
            }

            textFromValue: function(value, locale) {
                return Number(value / 10)
                    .toLocaleString(locale, 'f', 1)
            }

            valueFromText: function(text, locale) {
                return Math.round(
                    Number.fromLocaleString(locale, text) * 10
                )
            }

            contentItem: TextInput {
                text: speedInput.displayText

                color: "#FFB347"
                font.pixelSize: 36
                font.bold: true

                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter

                readOnly: !speedInput.editable
                validator: speedInput.validator
                inputMethodHints: Qt.ImhFormattedNumbersOnly
                selectByMouse: true
            }

            background: Rectangle {
                color: "#0D0F11"
                radius: 8
                border.color: "#494949"
            }

            up.indicator: Rectangle {
                x: speedInput.width - width
                implicitWidth: 55
                implicitHeight: 54
                radius: 8

                color: speedInput.up.pressed ?
                       "#69502C" : "#303234"

                Text {
                    anchors.centerIn: parent
                    text: "+"
                    color: "#FFB347"
                    font.pixelSize: 32
                }
            }

            down.indicator: Rectangle {
                x: 0
                implicitWidth: 55
                implicitHeight: 54
                radius: 8

                color: speedInput.down.pressed ?
                       "#69502C" : "#303234"

                Text {
                    anchors.centerIn: parent
                    text: "-"
                    color: "#FFB347"
                    font.pixelSize: 32
                }
            }
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "km/h"
            color: "#A7AAAD"
            font.pixelSize: 13
        }
    }
}
