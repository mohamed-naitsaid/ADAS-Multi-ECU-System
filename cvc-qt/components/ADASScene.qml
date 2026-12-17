
import QtQuick

Item {
    id: root

    width: 460
    height: 520

    property real distanceCm: 100

    readonly property real proximity:
        1 - Math.max(0, Math.min(1,
        (distanceCm - 20) / 380))

    property color hazardColor:
        distanceCm <= 25 ? "#EF3838" :
        distanceCm <= 60 ? "#FFB347" :
        "#62C54B"

    // Road background
    Image {
        id: road

        anchors.fill: parent
        source: "../assets/road_background.png"
        fillMode: Image.PreserveAspectCrop
        clip: true
        smooth: true
    }

    Rectangle {
        anchors.fill: parent
        color: "#000000"
        opacity: 0.18
    }

    // Detection corridor
    Canvas {
        id: detectionZone

        anchors.fill: parent

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)

            var cx = width / 2

            ctx.beginPath()

            ctx.moveTo(cx - width * 0.065,
                       height * 0.44)

            ctx.lineTo(cx + width * 0.065,
                       height * 0.44)

            ctx.lineTo(cx + width * 0.44,
                       height * 0.92)

            ctx.lineTo(cx - width * 0.44,
                       height * 0.92)

            ctx.closePath()

            ctx.globalAlpha = 0.22
            ctx.fillStyle = root.hazardColor
            ctx.fill()

            ctx.globalAlpha = 0.85
            ctx.strokeStyle = root.hazardColor
            ctx.lineWidth = 2
            ctx.stroke()

            ctx.globalAlpha = 1
        }
    }

    onHazardColorChanged: detectionZone.requestPaint()

    // Dynamic obstacle
    Rectangle {
        id: obstacle

        width: 35 + root.proximity * 105
        height: width * 0.75

        anchors.horizontalCenter: parent.horizontalCenter

        y: root.height *
           (0.44 + root.proximity * 0.19) - height

        radius: 4

        border.color: root.hazardColor
        border.width: 3

        gradient: Gradient {
            GradientStop {
                position: 0
                color: "#62666A"
            }

            GradientStop {
                position: 1
                color: "#25282B"
            }
        }

        Behavior on width {
            NumberAnimation { duration: 200 }
        }

        Behavior on y {
            NumberAnimation { duration: 200 }
        }

        Row {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 4

            Repeater {
                model: 4

                Rectangle {
                    width: (obstacle.width - 28) / 4
                    height: obstacle.height - 16
                    color: "#404346"
                    border.color: "#777A7D"
                    border.width: 1
                    radius: 2
                }
            }
        }
    }

   // Obstacle distance
Rectangle {
    anchors.bottom: obstacle.top
    anchors.bottomMargin: 12
    anchors.horizontalCenter: obstacle.horizontalCenter

    z: 10

        width: 124
        height: 40
        radius: 8

        color: "#D9101113"
        border.color: root.hazardColor

        Text {
            anchors.centerIn: parent

            text: root.distanceCm.toFixed(0) + " cm"
            color: root.hazardColor
            font.pixelSize: 23
            font.bold: true
        }
    }

    // Ferrari
    Image {
        id: vehicle

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 30

        width: parent.width * 0.68
        height: parent.height * 0.32

        source: "../assets/ferrari_rear.png"
        fillMode: Image.PreserveAspectFit
        smooth: true
    }

    // Scene border
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: "#35383B"
        border.width: 1
    }
}

