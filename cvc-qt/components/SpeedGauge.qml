import QtQuick

// ADAS_FINAL_VISUAL_V5
Item {
    id: root
    property string unit: "cm/s"
    property real speed: 0
    property real maximumSpeed: 130
    property bool measurementValid: true
    property real displayedSpeed: speed
    property color accentColor: "#FFB347"
    readonly property bool valid: measurementValid && isFinite(speed) && speed >= 0
    onSpeedChanged: dial.requestPaint()
    onValidChanged: dial.requestPaint()
    onMaximumSpeedChanged: dial.requestPaint()
    onAccentColorChanged: dial.requestPaint()

    Canvas {
        id: dial
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)
            var k = Math.min(width / 380, height / 300)
            ctx.translate((width - 380*k)/2, (height - 300*k)/2)
            ctx.scale(k,k)
            var cx=190, cy=158, r=137
            var start=135*Math.PI/180, span=270*Math.PI/180
            function arc(rad,a,b,c,w) {
                ctx.beginPath(); ctx.arc(cx,cy,rad,a,b,false)
                ctx.strokeStyle=c; ctx.lineWidth=w; ctx.stroke()
            }
            var bg=ctx.createRadialGradient(cx,cy,10,cx,cy,r)
            bg.addColorStop(0,"#181D22"); bg.addColorStop(1,"#0B1014")
            ctx.beginPath(); ctx.arc(cx,cy,r,0,2*Math.PI)
            ctx.fillStyle=bg; ctx.fill()
            arc(r, start, start+span,"#535C63",2)
            arc(r-8,start,start+span,"#29333B",13)
            var ratio=root.valid ? Math.max(0,Math.min(1,root.speed/Math.max(1,root.maximumSpeed))) : 0
            if (ratio>0) {
                ctx.lineCap="round"
                arc(r-8,start,start+span*ratio,root.accentColor,11)
                ctx.lineCap="butt"
            }
            var majors=root.maximumSpeed===130 ? 13 : 8
            for(var i=0;i<=majors*2;i++) {
                var a=start+span*i/(majors*2), major=i%2===0
                var ro=r-21, ri=ro-(major?10:5)
                ctx.beginPath(); ctx.moveTo(cx+ri*Math.cos(a),cy+ri*Math.sin(a))
                ctx.lineTo(cx+ro*Math.cos(a),cy+ro*Math.sin(a))
                ctx.lineWidth=major?1.6:1; ctx.strokeStyle=major?"#D7DDE1":"#68737B"; ctx.stroke()
                if(major) {
                    var lr=r-45
                    ctx.fillStyle="#CED6DC"; ctx.font="12px sans-serif"
                    ctx.textAlign="center"; ctx.textBaseline="middle"
                    ctx.fillText(String(Math.round(root.maximumSpeed*i/(majors*2))),cx+lr*Math.cos(a),cy+lr*Math.sin(a))
                }
            }
            if(root.valid) {
                var a2=start+span*ratio
                arc(r-8,a2-0.009,a2+0.009,"#FFFFFF",12)
            }
        }
    }
    Column {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: 3
        spacing: 2
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "VITESSE MESUREE"; color: "#A7B0B8"
            font.pixelSize: Math.min(root.width,root.height)*0.042
            font.letterSpacing: 1
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.valid ? root.speed.toFixed(1) : "--"
            color: "#F4F5F5"; font.bold: true
            font.pixelSize: Math.min(root.width,root.height)*0.22
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.unit; color: "#ABB5BD"
            font.pixelSize: Math.min(root.width,root.height)*0.07
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.valid ? "ADAS" : "NON MESUREE"
            color: root.accentColor; font.bold: true
            font.pixelSize: Math.min(root.width,root.height)*0.04
        }
    }
}
