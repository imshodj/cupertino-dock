import QtQuick

Window {
    id: dock
    required property var overlay
    required property var ghost
    readonly property var self: dock

    color: "transparent"
    flags: Qt.FramelessWindowHint

    // ---- Metrics -------------------------------------------------------
    readonly property string edge: config.position
    readonly property bool vertical: edge !== "bottom"
    readonly property real mainLength: vertical ? height : width
    property real units: 1 // total length of all tiles, in cells
    readonly property real cellRatio: 1.07
    readonly property real iconRatio: 1 / cellRatio
    // Like the Mac Dock, shrink when everything no longer fits.
    readonly property real tile: Math.max(16, Math.min(liveTile > 0 ? liveTile : config.tileSize, Math.floor((mainLength - 80) / (units * cellRatio))))
    readonly property real cell: tile * cellRatio
    readonly property int margin: 5
    readonly property real pad: liveTile > 0 ? Math.max(6, tile * 0.16) : Math.round(Math.max(6, tile * 0.16))
    readonly property real barThickness: tile + pad * 2
    readonly property real radius: barThickness * 0.31
    readonly property real maxScale: config.magnification ? Math.max(1, config.magnifiedSize / tile) : 1
    readonly property real reach: cell * 3
    readonly property real amp: (maxScale - 1) * reach * 2 / Math.PI
    readonly property int envelope: Math.ceil(margin + pad + tile * maxScale) + 2
    // Room for the largest tile, whatever the current one: if the surface followed the tile size, its origin would
    // move under the pointer during a resize, and every step would wait for the compositor.
    readonly property int maxTile: 128 // as clamped in config.h
    readonly property int thickness: margin + Math.ceil(maxTile * 0.16) + Math.max(maxTile, config.magnification ? config.magnifiedSize : 0) + 2
                                     + (vertical ? 340 : Math.ceil(maxTile * 0.75) + 64)

    // ---- Animated state ------------------------------------------------
    property bool ready: false
    property bool animating: false
    property real pointer: 0  // along the dock
    property real across: 0   // distance from the screen edge
    property bool hovering: false
    property real mag: 0
    property real magV: 0
    property real hidden: config.hiding === "never" ? 0 : 1
    property real hideV: 0
    readonly property real slide: hidden * (barThickness + margin + 24)
    property real barStart: 0
    property real barEnd: 0
    property string hoverKey: ""
    property string pressedKey: ""
    property string dropKey: ""
    property string dragKey: ""
    property bool dragOut: false
    property bool covered: false // a window overlaps the dock (dodge mode)
    readonly property bool held: overlay.open // menu or stack showing: freeze
    readonly property bool revealed: config.hiding === "never" || hovering || held || dragKey !== "" || dropArea.containsDrag
                                     || (config.hiding === "dodge" && !covered)

    onRevealedChanged: kick()
    onHeldChanged: if (!held) settleHover.restart(); else kick()
    onTileChanged: kick()
    onMaxScaleChanged: kick()
    onWidthChanged: kick()
    onHeightChanged: kick()
    function kick() { animating = true }

    function place() {
        backend.placeDock(dock, edge, thickness)
        if (ready) reserve.restart(); else reserve.triggered()
        kick()
    }
    Timer { // every change makes maximized windows lay out again, so wait until the size settles
        id: reserve
        interval: 150
        onTriggered: if (!dock.resizing) backend.reserveEdge(dock.edge, config.hiding === "never" ? Math.round(dock.barThickness) + dock.margin : 0)
    }
    onThicknessChanged: if (ready) place()
    onEdgeChanged: if (ready) place()
    onBarThicknessChanged: if (ready) reserve.restart()

    Component.onCompleted: {
        backend.setupLayer(dock, "dock")
        place()
        visible = true
        step(0)
        ready = true
        place() // again, now that the metrics know the real screen and tile count
    }

    Connections {
        target: config
        function onChanged() {
            Qt.callLater(dock.place)
        }
    }
    property string wantedScreen: config.screenName
    onWantedScreenChanged: if (ready) remap.restart()
    Connections {
        target: backend
        function onScreenSwitched() { remap.restart() }
    }
    Timer { // layer surfaces are bound to one output; map again to move
        id: remap
        interval: 300
        onTriggered: {
            dock.visible = false
            backend.setupLayer(dock, "dock")
            dock.place()
            dock.inputKey = ""
            dock.visible = true
            dock.kick()
        }
    }

    // ---- Frame step ----------------------------------------------------
    FrameAnimation {
        running: dock.animating
        onTriggered: dock.step(Math.min(frameTime > 0 ? frameTime : 0.004, 0.034))
    }

    // Displacement field: f(pointer) = pointer, so the tile under the cursor never slides away from it.
    function warp(x) {
        const t = Math.max(-1, Math.min(1, (x - pointer) / reach))
        return x + mag * amp * Math.sin(t * Math.PI / 2)
    }

    // Exact critically damped spring: frame-rate independent at 60 or 240 Hz.
    function spring(x, v, target, omega, dt) {
        const d = x - target, c = v + omega * d, e = Math.exp(-omega * dt)
        return [target + (d + c * dt) * e, (v - omega * c * dt) * e]
    }

    function step(dt) {
        let busy = false
        const magTarget = (hovering || held) && config.magnification && dragKey === "" && !resizing && revealed ? 1 : 0
        let s = spring(mag, magV, magTarget, 30, dt)
        mag = s[0]; magV = s[1]
        if (Math.abs(mag - magTarget) < 0.0005 && Math.abs(magV) < 0.01) { mag = magTarget; magV = 0 } else busy = true

        const hideTarget = revealed ? 0 : 1
        s = spring(hidden, hideV, hideTarget, 16, dt)
        hidden = s[0]; hideV = s[1]
        if (Math.abs(hidden - hideTarget) < 0.0005 && Math.abs(hideV) < 0.01) { hidden = hideTarget; hideV = 0 } else busy = true

        if (liveTile > 0 && !resizing) { // released: ease onto the whole size that was saved
            const d = (liveTile - config.tileSize) * Math.exp(-dt * 24)
            liveTile = Math.abs(d) < 0.01 ? 0 : config.tileSize + d
            busy = true
        }

        const n = tiles.count, gone = []
        let total = 0, u = 0
        for (let i = 0; i < n; ++i) {
            const t = tiles.itemAt(i)
            if (!t) continue
            const want = t.leaving || (t.key === dragKey && dragOut) ? 0 : 1
            if (t.grow !== want) {
                t.grow = want > t.grow ? Math.min(1, t.grow + dt / 0.3) : Math.max(0, t.grow - dt / 0.25)
                busy = true
            }
            if (t.leaving && t.grow === 0) gone.push(t.key)
            if (t.shift !== 0) {
                t.shift *= Math.exp(-dt * 16)
                if (Math.abs(t.shift) < 0.1) t.shift = 0; else busy = true
            }
            const bouncing = (t.launching && config.animateOpening) || t.bouncesLeft > 0
            if (t.phase >= 0 || bouncing) {
                t.phase = Math.max(0, t.phase) + dt / 0.66
                if (t.phase >= 1) {
                    if (t.bouncesLeft > 0) t.bouncesLeft--
                    t.phase = (t.launching && config.animateOpening) || t.bouncesLeft > 0 ? t.phase - 1 : -1
                }
                busy = true
            }
            total += t.unit * cell * t.presence
            if (!t.leaving) u += t.unit
        }
        if (u > 0 && Math.abs(u - units) > 0.001) { units = u; busy = true }

        let at = (mainLength - total) / 2
        const b0 = at
        for (let i = 0; i < n; ++i) {
            const t = tiles.itemAt(i)
            if (!t) continue
            const w = t.unit * cell * t.presence
            t.base = at + t.shift
            const a = warp(t.base), b = warp(t.base + w)
            t.pos = a
            t.len = b - a
            at += w
        }
        barStart = warp(b0) - pad * 0.8
        barEnd = warp(at) + pad * 0.8

        updateHoverKey()
        updateRegions()
        for (const k of gone) dockModel.finishLeaving(k)
        if (!busy) {
            animating = false
            if (!hovering) publish.restart()
        }
    }

    // ---- Regions -------------------------------------------------------
    property string inputKey: ""
    function updateRegions() {
        const bar = [barItem.x, barItem.y, barItem.width, barItem.height, radius]
        if (label.visible) {
            bar.push(label.x, label.y, label.width, label.height, label.radius)
            bar.push(label.x + label.tail.x, label.y + label.tail.y, label.tailSize, 0, -1)
        }
        backend.setBlur(dock, hidden > 0.98 ? [] : bar)

        // Only this rect takes clicks; the rest of the surface passes them through.
        let a = Math.floor(barStart), b = Math.ceil(barEnd), depth = barThickness + margin
        if (!revealed) depth = 3
        else if (hovering) { a -= amp; b += amp; depth = envelope }
        if (hovering || revealed || config.hiding !== "never") {
            a = Math.max(0, Math.round(a / 8) * 8)
            b = Math.min(mainLength, Math.round(b / 8) * 8)
        }
        const r = edge === "bottom" ? Qt.rect(a, height - depth, b - a, depth)
                : edge === "left" ? Qt.rect(0, a, depth, b - a) : Qt.rect(width - depth, a, depth, b - a)
        const k = r.toString()
        if (k !== inputKey) { inputKey = k; backend.setInput(dock, r) }
    }

    // Tell KWin where each window minimizes to.
    Timer {
        id: publish
        interval: 120
        onTriggered: {
            let trash = null, byKey = {}
            for (let i = 0; i < tiles.count; ++i) {
                const t = tiles.itemAt(i)
                if (!t) continue
                byKey[t.key] = t
                if (t.kind === "trash") trash = t
            }
            const put = (uuid, start) => {
                const cross = dock.margin + dock.pad, k = dock.tile
                const r = dock.edge === "bottom" ? Qt.rect(start, dock.height - cross - k, k, k)
                        : dock.edge === "left" ? Qt.rect(cross, start, k, k) : Qt.rect(dock.width - cross - k, start, k, k)
                proxy.x = r.x; proxy.y = r.y; proxy.width = r.width; proxy.height = r.height
                dockModel.publishWindow(uuid, r, proxy)
            }
            for (const uuid of dockModel.visibleWindows()) {
                const app = byKey[dockModel.appKeyOf(uuid)]
                if (config.minimizeToApp && app) put(uuid, app.base)
                else if (trash) put(uuid, trash.base - dock.cell / 2) // the slot a new tile will open in
            }
            for (const key in byKey) if (key.startsWith("win:")) put(key.slice(4), byKey[key].base)
            dock.checkCovered()
        }
    }
    Item { id: proxy }
    function checkCovered() {
        if (config.hiding !== "dodge") return
        const g = dock.screen, t = barThickness + margin
        const a = barStart, l = barEnd - barStart
        covered = dockModel.overlapsWindow(edge === "bottom" ? Qt.rect(g.virtualX + a, g.virtualY + g.height - t, l, t)
                : edge === "left" ? Qt.rect(g.virtualX, g.virtualY + a, t, l) : Qt.rect(g.virtualX + g.width - t, g.virtualY + a, t, l))
    }
    Connections {
        target: dockModel
        function onWindowsChanged() { dock.checkCovered(); publish.restart() }
        function onRowsInserted() { dock.kick() }
        function onRowsRemoved() { dock.kick() }
        function onReordered() {
            // Keep every tile where it was drawn and let the difference decay.
            let total = 0
            for (let i = 0; i < tiles.count; ++i) { const t = tiles.itemAt(i); if (t) total += t.unit * dock.cell * t.presence }
            let at = (dock.mainLength - total) / 2
            for (let i = 0; i < tiles.count; ++i) {
                const t = tiles.itemAt(i)
                if (!t) continue
                if (t.key !== dock.dragKey) t.shift = t.base - at
                else t.shift = 0
                at += t.unit * dock.cell * t.presence
            }
            dock.kick()
        }
        function onOpenFolderRequested(key) {
            const t = dock.tileFor(key)
            if (t) dock.overlay.showStack(key.slice(4), dock.anchorFor(t), dock)
        }
    }

    // ---- Hit testing ---------------------------------------------------
    function tileFor(key) {
        for (let i = 0; i < tiles.count; ++i) { const t = tiles.itemAt(i); if (t && t.key === key) return t }
        return null
    }
    function tileAt(p) { // no dead gaps between tiles
        for (let i = 0; i < tiles.count; ++i) {
            const t = tiles.itemAt(i)
            if (t && !t.leaving && p >= t.pos && p < t.pos + t.len) return t
        }
        return null
    }
    function track(x, y) {
        pointer = vertical ? y : x
        across = edge === "bottom" ? height - y : edge === "left" ? x : width - x
    }
    function inside() {
        if (pointer < barStart || pointer > barEnd || across < 0) return false
        if (across <= margin + barThickness) return true
        const t = tileAt(pointer)
        return !!t && !t.separator && across <= margin + pad + t.iconSize
    }
    function updateHoverKey() {
        if (held) return
        const t = (hovering || dropArea.containsDrag) && dragKey === "" && !resizing ? tileAt(pointer) : null
        hoverKey = t && !t.separator ? t.key : ""
    }
    // Point on screen that menus and stacks grow from.
    function anchorFor(t) {
        const off = margin + pad + (t.separator ? tile * (1 + mag * (maxScale - 1)) : t.iconSize) + 10
        return edge === "bottom" ? Qt.point(t.center, Screen.height - off)
             : edge === "left" ? Qt.point(off, t.center) : Qt.point(Screen.width - off, t.center)
    }
    function showMenu(t, alt) {
        pressedKey = ""
        overlay.showMenu(t.key, dockModel.menu(t.key), anchorFor(t), dock, alt)
    }
    Timer { // after a menu closes, the pointer may be elsewhere with no leave event to say so
        id: settleHover
        interval: 60
        onTriggered: { if (!mouse.containsMouse) dock.hovering = false; dock.kick() }
    }

    // ---- Visuals -------------------------------------------------------
    Glass {
        id: barItem
        readonly property real across: dock.margin - dock.slide
        x: dock.edge === "bottom" ? dock.barStart : dock.edge === "left" ? across : dock.width - across - width
        y: dock.edge === "bottom" ? dock.height - across - height : dock.barStart
        width: dock.vertical ? dock.barThickness : dock.barEnd - dock.barStart
        height: dock.vertical ? dock.barEnd - dock.barStart : dock.barThickness
        radius: dock.radius
    }

    Repeater {
        id: tiles
        model: dockModel
        DockItem { dock: self }
    }

    Glass { // name label
        id: label
        property var target: dock.hoverKey === "" ? null : dock.tileFor(dock.hoverKey)
        readonly property real off: target ? dock.margin + dock.pad + target.iconSize + target.lift + 13 : 0
        visible: !!target && !dock.held && dock.hidden < 0.5 && target.name !== ""
        inset: 10
        shadow: 0.2
        radius: 7
        fill: backend.dark ? Qt.rgba(0.14, 0.14, 0.15, 0.62) : Qt.rgba(0.95, 0.95, 0.96, 0.66)
        width: Math.round(Math.min(labelText.implicitWidth, 300) + 22)
        height: 26
        x: !target ? 0 : dock.edge === "bottom" ? Math.max(4, Math.min(dock.width - width - 4, target.center - width / 2))
                       : dock.edge === "left" ? off : dock.width - off - width
        y: !target ? 0 : dock.edge === "bottom" ? dock.height - off - height : target.center - height / 2
        tailSize: 7
        tail: !target ? Qt.point(0, 0) : dock.edge === "bottom" ? Qt.point(target.center - x, height - 1)
                                       : dock.edge === "left" ? Qt.point(1, height / 2) : Qt.point(width - 1, height / 2)
        Text {
            id: labelText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, 300)
            elide: Text.ElideRight
            text: label.target ? label.target.name : ""
            textFormat: Text.PlainText
            color: backend.dark ? "#f2f2f2" : "#1d1d1f"
            font.pixelSize: 13
        }
    }

    // ---- Pointer -------------------------------------------------------
    property bool resizing: false
    property real liveTile: 0 // size while the separator is dragged, saved on release; 0 = use config
    function endResize() {
        resizing = false
        if (liveTile > 0) config.tileSize = Math.round(liveTile)
        reserve.restart()
        kick()
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        property var pressTile: null
        property string pressKey: ""
        property point start
        property real startTile
        property bool alt // from the press: without keyboard focus there is no other way to know
        cursorShape: {
            const t = dock.resizing || (dock.hovering && dock.dragKey === "" && dock.tileAt(dock.pointer)?.separator)
            return t ? (dock.vertical ? Qt.SplitHCursor : Qt.SplitVCursor) : Qt.ArrowCursor
        }

        function hover(x, y) {
            if (dock.held) return
            dock.track(x, y)
            dock.hovering = dock.inside()
            dock.kick()
        }
        onEntered: hover(mouseX, mouseY)
        onExited: if (!pressed && !dock.held) { dock.hovering = false; dock.kick() }

        onPressed: e => {
            hover(e.x, e.y)
            const t = dock.hovering ? dock.tileAt(dock.pointer) : null
            pressKey = t ? t.key : ""
            if (!t) return
            alt = !!(e.modifiers & Qt.AltModifier)
            if (e.button === Qt.RightButton) { dock.showMenu(t, alt); return }
            start = Qt.point(e.x, e.y)
            startTile = dock.tile // may be smaller than the setting when the dock is full
            if (t.separator) dock.resizing = e.button === Qt.LeftButton
            else dock.pressedKey = t.key
            if (e.button === Qt.LeftButton && !t.separator) holdMenu.restart()
        }
        onPositionChanged: e => {
            if (dock.resizing) {
                const d = dock.edge === "bottom" ? start.y - e.y : dock.edge === "left" ? e.x - start.x : start.x - e.x
                if (d !== 0 || dock.liveTile > 0) dock.liveTile = Math.max(24, Math.min(dock.maxTile, startTile + d))
                return
            }
            if (dock.dragKey !== "") { dock.dragTo(e.x, e.y); return }
            if ((pressedButtons & Qt.LeftButton) && pressKey !== "" && Math.hypot(e.x - start.x, e.y - start.y) > 8) {
                holdMenu.stop()
                const t = dock.tileFor(pressKey)
                if (t && ["app", "launchpad", "folder"].includes(t.kind)) { dock.beginDrag(t); dock.dragTo(e.x, e.y); return }
            }
            hover(e.x, e.y)
            if (pressed && pressKey !== "") {
                const over = dock.hovering ? dock.tileAt(dock.pointer) : null
                dock.pressedKey = over && over.key === pressKey ? pressKey : ""
            }
        }
        onReleased: e => {
            holdMenu.stop()
            const was = dock.pressedKey
            dock.pressedKey = ""
            if (dock.resizing) { dock.endResize(); hover(e.x, e.y); return }
            if (dock.dragKey !== "") { dock.endDrag(); return }
            hover(e.x, e.y)
            if (was === "" || dock.held) return
            if (e.button === Qt.LeftButton) dockModel.activate(was)
            else if (e.button === Qt.MiddleButton) dockModel.newInstance(was)
        }
        onCanceled: {
            holdMenu.stop()
            dock.pressedKey = ""
            if (dock.resizing) dock.endResize()
            if (dock.dragKey !== "") { dock.dragOut = false; dock.endDrag() }
            dock.hovering = false
            dock.kick()
        }
        Timer {
            id: holdMenu
            interval: 600
            onTriggered: { const t = dock.tileFor(mouse.pressKey); if (t && dock.pressedKey === t.key) dock.showMenu(t, mouse.alt) }
        }
    }

    // ---- Dragging tiles ------------------------------------------------
    property bool dragRemovable: false
    function beginDrag(t) {
        pressedKey = ""
        dragKey = t.key
        dragOut = false
        dragRemovable = t.pinned || !t.running
        t.lifted = true
        ghost.begin(t, tile)
        kick()
    }
    function dragTo(x, y) {
        track(x, y)
        ghost.moveTo(edge === "right" ? Screen.width - width + x : x, edge === "bottom" ? Screen.height - height + y : y)
        dragOut = across > margin + barThickness + tile * 0.6
        ghost.removing = dragRemovable && across > margin + barThickness + tile * 1.5
        kick()
        if (dragOut) return
        // Apps live left of the first separator, folders right of the last one.
        const me = tileFor(dragKey)
        let first = tiles.count, last = -1, foldersEnd = -1
        for (let i = 0; i < tiles.count; ++i) {
            const t = tiles.itemAt(i)
            if (t.separator && !t.leaving) { first = Math.min(first, i); last = i }
            if (t.kind === "folder") foldersEnd = i
        }
        const isFolder = me.kind === "folder"
        const lo = isFolder ? last + 1 : 0
        const hi = isFolder ? foldersEnd : (me.index < first ? first - 1 : first)
        let to = lo
        for (let i = lo; i <= hi; ++i) {
            const t = tiles.itemAt(i)
            if (t === me || t.separator) continue
            if (t.base - t.shift + t.unit * cell * t.presence / 2 < pointer) to++
        }
        // A recent app only joins the pinned ones once it is dragged over them.
        if (!isFolder && me.index > first && pointer > tiles.itemAt(first).base) return
        to = Math.min(to, hi)
        if (to !== me.index) dockModel.dragMove(me.index, to)
    }
    function endDrag() {
        const key = dragKey, t = tileFor(key)
        if (ghost.removing) {
            ghost.poof()
            if (t) t.lifted = false
            dockModel.unpin(key)
            dragKey = ""
        } else {
            dragOut = false
            dockModel.commitOrder(key)
            const c = margin + pad + tile / 2, m = t ? t.base + cell / 2 : pointer
            ghost.settle(edge === "bottom" ? m : edge === "left" ? c : Screen.width - c, edge === "bottom" ? Screen.height - c : m,
                         () => { const i = dock.tileFor(key); if (i) i.lifted = false })
            dragKey = ""
        }
        hovering = inside()
        kick()
    }

    // ---- Files from other apps -----------------------------------------
    DropArea {
        id: dropArea
        anchors.fill: parent
        function over(x, y) {
            dock.track(x, y)
            const t = dock.tileAt(dock.pointer)
            dock.dropKey = t && ["app", "folder", "trash"].includes(t.kind) ? t.key : ""
            dock.kick()
        }
        onEntered: d => { d.accepted = d.hasUrls; over(d.x, d.y) }
        onPositionChanged: d => over(d.x, d.y)
        onExited: { dock.dropKey = ""; dock.kick() }
        onDropped: d => {
            const t = dock.tileAt(dock.pointer), key = dock.dropKey
            dock.dropKey = ""
            const launchers = d.urls.every(u => u.toString().endsWith(".desktop"))
            if (key !== "" && !(launchers && key.startsWith("app:"))) dockModel.dropUrls(key, d.urls)
            else dockModel.addUrls(d.urls, t ? t.index : -1)
            d.accept(Qt.CopyAction)
            dock.kick()
        }
    }
}
