import QtQuick
Window { // drags TEST_URL as a file
    visible: true; width: 300; height: 200; title: "Drag source"; color: "#335"
    Rectangle { id: box; anchors.centerIn: parent; width: 280; height: 180; color: "#88a"
        Drag.active: m.drag.active; Drag.dragType: Drag.Automatic
        Drag.mimeData: ({ "text/uri-list": Qt.application.arguments[Qt.application.arguments.length - 1] })
        MouseArea { id: m; anchors.fill: parent; drag.target: Item {} } }
}
