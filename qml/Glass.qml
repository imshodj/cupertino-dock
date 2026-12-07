import QtQuick

// Place it at the panel's rect; the shadow extends past the item's bounds.
Item {
    id: root
    property real radius: 12
    property real inset: 18
    property real shadow: 0.28
    property point tail: Qt.point(0, 0) // relative to this item
    property real tailSize: 0
    property color fill: backend.dark ? Qt.rgba(0.11, 0.11, 0.12, 0.44) : Qt.rgba(0.96, 0.96, 0.97, 0.42)
    property color rim: backend.dark ? Qt.rgba(1, 1, 1, 0.24) : Qt.rgba(1, 1, 1, 0.6)
    property color hairline: backend.dark ? Qt.rgba(0, 0, 0, 0.5) : Qt.rgba(0, 0, 0, 0.16)

    ShaderEffect {
        anchors.fill: parent
        anchors.margins: -root.inset
        readonly property real radius: root.radius
        readonly property real inset: root.inset
        readonly property real shadow: root.shadow
        readonly property size size: Qt.size(width, height)
        readonly property point tail: Qt.point(root.tail.x + root.inset, root.tail.y + root.inset)
        readonly property real tailSize: root.tailSize
        readonly property real px: 1 / Screen.devicePixelRatio
        // vec4 rather than color: ShaderEffect would premultiply a color.
        function raw(c) { return Qt.vector4d(c.r, c.g, c.b, c.a) }
        readonly property vector4d fill: raw(root.fill)
        readonly property vector4d rim: raw(root.rim)
        readonly property vector4d hairline: raw(root.hairline)
        fragmentShader: "qrc:/shaders/glass.frag.qsb"
    }
}
