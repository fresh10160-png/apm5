// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

import android.content.Context
import android.graphics.Canvas
import android.view.*
import kotlin.math.*

interface Host { val shelf: Shelf; fun importFile(); fun exportFile(name: String, data: ByteArray); fun rename(); fun monitor(on: Boolean); fun record(on: Boolean); fun buzz(); fun busy(): Boolean = false; fun silent(): Boolean = false; fun install() {} }

/** The whole instrument's phone half: one view, drawn by hand, many fingers at once. */
class Panel(ctx: Context, val link: Link, private val host: Host) : View(ctx) {
    private val d = Draw().also { it.wide = ctx.resources.getFont(R.font.michroma); it.skin = Skin(ctx.resources) }; private var u = 1f; private var W = 880f; 
    enum class Tab(val label: String) { PANEL("PANEL"), STEPS("STEPS"), FEG("FREE EG"), EDIT("EDIT"), LIB("PATTERNS"), SONG("SONG"), SOUND("SOUND") }
    var tab = Tab.PANEL; set(v) { field = v; popup = null; build() }
    val p get() = link.pat
    var track = 0; private var egSel = 0; private var lane = 0; private var fegSel = 0; private var group = 0; private var mode = 0; private var oct = 0      // mode: what the sixteen pads are: steps, keys, Pattern Select, Transpose
    private val keys get() = mode == 1; private var takes = 0; private val took = intArrayOf(-1, -1, -1, -1); private var tookPat = -2; private var allSteps = false; private var cur = 0; private var songSc = 0f; private val taps = ArrayList<Long>()
    private var shown: Prm? = null; private var shownAt = 0L; private var msg = ""; private var msgAt = 0L
    // the sound page, filled in by the activity
    @Volatile var level = -99f; @Volatile var usbIn = false; @Volatile var monitoring = false; @Volatile var recording = false; @Volatile var recSecs = 0; @Volatile var soundNote = ""; val scope = FloatArray(256)
    // files opened
    private var found = Files.Found(emptyList(), emptyMap(), null); private var fileName = ""; val items get() = found.items; private var voiceSel = -1; private var voiceAt = 0L

    // ------------------------------------------------------------- widgets
    abstract inner class Wd(val x: Float, val y: Float, val w: Float, val h: Float) { var down = false; abstract fun draw(); open fun press(px: Float, py: Float) {}; open fun drag(px: Float, py: Float, dx: Float, dy: Float) {}; open fun up(px: Float, py: Float, tap: Boolean) {}; open fun hold(): Boolean = false
        open fun has(px: Float, py: Float) = px >= x && px < x + w && py >= y && py < y + h }
    private val ui = android.os.Handler(android.os.Looper.getMainLooper())
    private val wd = ArrayList<Wd>(); private var popup: Pop? = null

    inner class Knob(val q: Prm, x: Float, y: Float, w: Float, h: Float, val label: String? = null) : Wd(x, y, w, h) {
        private val rad = min(21f, (w - 3) / 2.92f); private var acc = 0f; private var last = 0L
        override fun draw() { val v = q.get(p); val sp = (q.hi - q.lo).toFloat(); val cy = y + h / 2 - 5
            val b = nth(q)
            d.knob(x + w / 2, cy, rad, ((v - q.lo) / sp).coerceIn(0f, 1f), ((q.get(link.orig) - q.lo) / sp).coerceIn(0f, 1f), q.mid >= 0, down, b)
            d.text(if (down) Params.text(q, p) else label ?: Params.name(q, p), x + w / 2, cy + rad * 1.36f + 8.5f, 10f, if (down) 0xFFC01418.toInt() else C.INK, 1, max = w - 2) }
        override fun press(px: Float, py: Float) { acc = 0f; val t = link0(); if (t - last < 320) { set(q, q.get(link.orig)); host.buzz() }; last = t; touch(q) }
        override fun drag(px: Float, py: Float, dx: Float, dy: Float) { val sp = q.hi - q.lo; acc += (dx * .5f - dy) * (if (sp < 24) sp / 110f else sp / 170f); val n = acc.toInt(); if (n != 0) { acc -= n; var v = q.get(p); val o = v; v = (v + n).coerceIn(q.lo, q.hi)
            if (q.mid >= 0 && (o - q.mid).toLong() * (v - q.mid) < 0) { v = q.mid; acc = 0f; host.buzz() }; set(q, v) } } }

    /** which of the FM-1's four knobs turns this now, 1..4, or 0 */
    private fun nth(q: Prm) = link.status?.let { s -> (0..3).firstOrNull { s.knob(it) == q.at }?.plus(1) } ?: 0
    private fun badge(q: Prm, x: Float, y: Float) { val b = nth(q); if (b > 0) { d.dot(x, y, 6f, C.RED); d.text("$b", x, y, 9.5f, C.WHITE, 1) } }

    /** a button that steps through a parameter's choices, its lights beside it */
    inner class Sel(val q: Prm, x: Float, y: Float, w: Float, h: Float, val title: String, val list: Boolean = true) : Wd(x, y, w, h) {
        override fun draw() { val o = Params.opts(q, p) ?: return; val v = q.get(p) - q.lo; d.text(title, x + w / 2, y + 7, 9.5f, C.INK, 1, max = w - 4); d.button(x + 7, y + 13, w - 14, 17f, "", false, down); badge(q, x + 8, y + 7)
            if (list && o.size <= 7) { val st = min(10.6f, (h - 43f) / (o.size - 1)); val lx = x + 12; for (i in o.indices) { val yy = y + 36 + i * st; d.led(lx, yy, i == v, 2.3f); d.text(o[i], lx + 7, yy, min(9.2f, st + .5f), if (i == v) C.INK else C.GREY, b = i == v, max = w - 22) } }
            else { d.well(x + 4, y + 36.5f, w - 8, 23f); d.text(o.getOrElse(v) { "?" }, x + w / 2, y + 48.5f, 11.5f, C.RED, 1, max = w - 14) } }
        override fun press(px: Float, py: Float) { touch(q) }
        override fun up(px: Float, py: Float, tap: Boolean) { if (!tap) return; val o = Params.opts(q, p) ?: return; if (o.size > 7) pick(q) else set(q, q.lo + (q.get(p) - q.lo + 1) % o.size) }
        override fun hold(): Boolean { pick(q); return true } }
    /** a choice as a black window with its value in red (the EDIT page) */
    inner class Win(val q: Prm, x: Float, y: Float, w: Float, h: Float) : Wd(x, y, w, h) {
        override fun draw() { d.well(x + 5, y + h / 2 - 20, w - 10, 26f); d.text(Params.text(q, p), x + w / 2, y + h / 2 - 6.5f, 12f, C.RED, 1, max = w - 18); d.text(Params.name(q, p), x + w / 2, y + h / 2 + 17, 10f, C.INK, 1, max = w - 2); badge(q, x + 8, y + h / 2 - 24) }
        override fun press(px: Float, py: Float) { touch(q) }
        override fun up(px: Float, py: Float, tap: Boolean) { if (tap) { val n = q.hi - q.lo + 1; if (n == 2) set(q, q.lo + 1 - (q.get(p) - q.lo)) else pick(q) } } }
    /** the same for a setting of the FM-1 itself, which no pattern holds */
    inner class Cho(x: Float, y: Float, w: Float, h: Float, val name: String, val opts: List<String>, val get: () -> Int, val put: (Int) -> Unit) : Wd(x, y, w, h) { private var v = -1; private var at = 0L
        private fun now() = if (link0() - at < 500) v else get()          // what was chosen, until the FM-1 says so too
        private fun go(i: Int) { if (!link.live || link.old) { say("CONNECT THE FM-1 FIRST"); return }; v = i; at = link0(); put(i) }
        override fun draw() { d.well(x + 5, y + h / 2 - 20, w - 10, 26f); d.text(if (link.live) opts.getOrElse(now()) { "?" } else "--", x + w / 2, y + h / 2 - 6.5f, 12f, C.RED, 1, max = w - 18); d.text(name, x + w / 2, y + h / 2 + 17, 10f, C.INK, 1, max = w - 2) }
        override fun up(px: Float, py: Float, tap: Boolean) { if (tap) { if (opts.size <= 4) go((now() + 1) % opts.size) else popup = Pop(name, opts.size, now(), if (opts.size > 12) 4 else 3, { opts[it] }) { go(it) } } } }
    /** in the orange: the sound of the track in hand. The synth's by itself, out of any pattern; a rhythm track's in all the steps that have it, and in the silent ones */
    private inner class SoundPick(x: Float, y: Float, w: Float, h: Float) : Wd(x, y, w, h) { private val aw = 30f; private var px0 = 0f
        fun cur() = if (link0() - voiceAt < 600) voiceSel else link.status?.let { if (it.voice >= 0) it.voice else it.pat } ?: -1
        override fun has(px: Float, py: Float) = !(link.old && track == 0) && px >= x - 4 && px < x + w + 3 && py >= y - 9 && py < y + h + 9
        override fun draw() { if (link.old && track == 0) return; val c = cur(); d.rect(x, y, w, h, 0xFFF3C470.toInt(), 3f); if (down) { if (px0 < x + aw) d.rect(x, y, aw, h, C.ORANGE2, 3f) else if (px0 > x + w - aw) d.rect(x + w - aw, y, aw, h, C.ORANGE2, 3f) }
            d.text("\u25C0", x + aw / 2, y + h / 2, 9f, C.INK, 1); d.text("\u25B6", x + w - aw / 2, y + h / 2, 9f, C.INK, 1)
            d.text(if (track > 0) "${TRK[track]}   ${T.kindName(T.kind(soundOf(track)))}" else if (c < 0) Pattern.name(p) else "SOUND ${link.nameOf(c)}  ${link.names[c] ?: ""}", x + w / 2, y + h / 2, 10.5f, C.INK, 1, max = w - 2 * aw - 4) }
        override fun press(px: Float, py: Float) { px0 = px }
        private fun go(n: Int) { voiceSel = n; voiceAt = link0(); take(n, 1) }
        override fun up(px: Float, py: Float, tap: Boolean) { if (!tap) return; val s = if (px < x + aw) -1 else if (px > x + w - aw) 1 else 0
            if (track > 0) { val t = track; val k = T.kind(soundOf(t)); if (s == 0) popup = Pop("THE SOUND OF ${TRK[t]}", T.KINDS, k, 5, { T.kindName(it) }) { setSound(t, it) } else if (k + s in 0 until T.KINDS) setSound(t, k + s); return }
            if (!link.live) { say("CONNECT THE FM-1 FIRST"); return }; val c = cur()
            if (s == 0) pickPattern("ONLY THE SYNTH'S SOUND: STEPS AND RHYTHM STAY", c) { if (link.used[it]) go(it) else say("NOTHING IS SAVED THERE") } else { var n = c + s; while (n in 0 until link.npat && !link.used[n]) n += s; if (n in 0 until link.npat) go(n) } } }
    private fun snd(t: Int, i: Int) = u8(O.seq(t, O.Q_NOTE, i)).coerceAtMost(120)
    /** a rhythm track's sound: the one most of its strokes have, the first of them when even */
    private fun soundOf(t: Int): Int { val on = (0 until u8(O.BEAT)).filter { on(t, it) }.ifEmpty { (0..15).toList() }.map { snd(t, it) }
        val k = on.groupingBy { T.kind(it) }.eachCount().maxByOrNull { it.value }!!.key; return on.first { T.kind(it) == k } }
    private fun setSound(t: Int, k: Int) { val was = T.kind(soundOf(t)); synchronized(link) { for (i in 0..15) { val n = snd(t, i); if (T.kind(n) == was) p[O.seq(t, O.Q_NOTE, i)] = T.ofKind(k, n).toByte() } }; hear(t, soundOf(t)); host.buzz(); postInvalidateOnAnimation() }
    /** one step's sound; when no other stroke has the old one, the silent steps go along, so that the next one switched on has it too */
    private fun setStep(t: Int, i: Int, n: Int) { val was = snd(t, i); val all = (0..15).none { it != i && on(t, it) && snd(t, it) == was }; synchronized(link) { for (k in 0..15) if (k == i || all && !on(t, k) && snd(t, k) == was) p[O.seq(t, O.Q_NOTE, k)] = n.toByte() }; postInvalidateOnAnimation() }
    /** a rhythm sound at once, also when nothing plays */
    private fun hear(t: Int, n: Int) { val s = link.status ?: return; if (s.rec) return; val ch = channel(t); if (ch < 0) return; link.midi(0x90 or ch, n, 110); postDelayed({ link.midi(0x80 or ch, n, 0) }, 350) }
    /** the MIDI channel the FM-1 listens to for a track, -1 none */
    private fun channel(t: Int) = when (val c = link.status?.set(SET_CH + t) ?: 0) { 0 -> t; in 1..16 -> c - 1; else -> -1 }
    inner class Btn(x: Float, y: Float, w: Float, h: Float, val name: () -> String, val on: () -> Boolean = { false }, val size: Float = 10.5f, val light: Boolean = true, val dim: () -> Boolean = { false }, val long: (() -> Unit)? = null, val dn: (() -> Unit)? = null, val rel: (() -> Unit)? = null, val tap: () -> Unit = {}) : Wd(x, y, w, h) {
        constructor(x: Float, y: Float, w: Float, h: Float, name: String, on: () -> Boolean = { false }, size: Float = 10.5f, light: Boolean = true, tap: () -> Unit) : this(x, y, w, h, { name }, on, size, light, tap = tap)
        override fun draw() = d.button(x, y, w, h, name(), on(), down, size, light, dim())
        override fun press(px: Float, py: Float) { dn?.invoke() }
        override fun up(px: Float, py: Float, tap: Boolean) { rel?.invoke(); if (tap) this.tap() }
        override fun hold(): Boolean { long ?: return false; long.invoke(); return true } }

    /** a list over the panel */
    inner class Pop(val title: String, val n: Int, val cur: Int, val cols: Int, val name: (Int) -> String, val sub: (Int) -> Boolean = { true }, val wide: Float = 122f, val go: (Int) -> Unit) : Wd(0f, 0f, 9999f, 400f) {
        val rows = (n + cols - 1) / cols; val rh = 32f; val ph = min(rows * rh + 40, 380f); val pw = min(cols * wide + 16, W - 40); val px0 = (W - pw) / 2; val py0 = (400 - ph) / 2; var sc = 0f; val maxSc = max(0f, rows * rh + 40 - ph); private var moved = 0f
        init { if (cur >= 0) sc = ((cur / cols) * rh - ph / 2 + 50).coerceIn(0f, maxSc) }
        override fun draw() { d.rect(-50f, 0f, W + 100, 400f, 0xA0081018.toInt()); d.rect(px0 - 3, py0 - 3, pw + 6, ph + 6, C.ORANGE, 8f); d.rect(px0, py0, pw, ph, C.NAVY2, 6f); d.text(title, px0 + 12, py0 + 16, 14f, C.ORANGE, max = pw - 24)
            d.c.save(); d.c.clipRect(px0, py0 + 30, px0 + pw, py0 + ph - 5); val cw = (pw - 16) / cols
            for (i in 0 until n) { val yy = py0 + 32 + (i / cols) * rh - sc; if (yy < py0 || yy > py0 + ph) continue; val xx = px0 + 8 + (i % cols) * cw; d.rect(xx + 2, yy + 1, cw - 4, rh - 4, if (i == cur) C.RED else C.LINE, 4f); d.text(name(i), xx + cw / 2, yy + rh / 2 - 1, 12.5f, if (sub(i)) C.WHITE else 0xFF8FA6BA.toInt(), 1, max = cw - 12) }
            d.c.restore(); if (maxSc > 0) d.rect(px0 + pw - 5, py0 + 32 + (ph - 40) * sc / (rows * rh), 3f, (ph - 40) * (ph - 40) / (rows * rh), C.ORANGE, 1.5f) }
        override fun press(px: Float, py: Float) { moved = 0f }
        override fun drag(px: Float, py: Float, dx: Float, dy: Float) { moved += abs(dy); sc = (sc - dy).coerceIn(0f, maxSc) }
        override fun up(px: Float, py: Float, tap: Boolean) { if (moved > 8) return; if (px < px0 || px > px0 + pw || py < py0 || py > py0 + ph) { popup = null; return }
            val c = ((px - px0 - 8) / ((pw - 16) / cols)).toInt(); val r = floor((py - py0 - 32 + sc) / rh).toInt(); val i = r * cols + c; if (c in 0 until cols && r >= 0 && i in 0 until n) { popup = null; go(i); host.buzz() } } }
    fun pick(q: Prm) { val o = Params.opts(q, p); val n = o?.size ?: (q.hi - q.lo + 1); popup = Pop(q.name, n, q.get(p) - q.lo, if (n > 40) 5 else if (n > 12) 4 else if (n > 6) 3 else 2, { o?.getOrNull(it) ?: q.text(q.lo + it) }) { set(q, q.lo + it) } }

    // ------------------------------------------------------------- what the panel does
    private fun link0() = System.nanoTime() / 1000000
    fun say(s: String) { msg = s; msgAt = link0(); postInvalidateOnAnimation() }
    fun set(q: Prm, v: Int) { synchronized(link) { q.put(p, v); if (q === Params.sync && v == 0 && p[el(0x17)] > 4) p[el(0x17)] = 0
            if (q === Params.beat) p[O.BEAT] = (if (v < 10) 8 else if (v < 14) 12 else 16).toByte()
            // recording: the knob takes the next Free EG track armed, as on the FM-1
            val s = link.status; if (s != null && s.fegRec != 0 && s.playing) FEG_OF[q.at]?.let { id -> if ((0..3).none { s.fegRec shr it and 1 == 1 && p[O.FPRM + it].toInt() == id }) (0..3).firstOrNull { s.fegRec shr it and 1 == 1 && p[O.FPRM + it].toInt() == 0 }?.let { t -> p[O.FPRM + t] = id.toByte(); p[O.FON + t] = 1 } } }
        shown = q; shownAt = link0(); postInvalidateOnAnimation() }
    private fun touch(q: Prm) { shown = q; shownAt = link0(); link.status?.let { s -> if ((0..3).none { s.knob(it) == q.at }) link.follow(q.at) } }
    private fun byte(a: Int, v: Int) { synchronized(link) { p[a] = v.toByte() }; postInvalidateOnAnimation() }
    private fun u8(a: Int) = p[a].toInt() and 255
    private fun pickTrack(t: Int) { track = t; trkAt = link0(); link.track(t) }
    private fun gate(t: Int, i: Int) = u8(O.seq(t, O.Q_GH, i)) shl 7 or u8(O.seq(t, O.Q_GL, i))
    private fun setGate(t: Int, i: Int, v0: Int) { val v = v0.coerceIn(0, 1023); byte(O.seq(t, O.Q_GH, i), v shr 7); byte(O.seq(t, O.Q_GL, i), v and 127) }
    private fun on(t: Int, i: Int) = u8(O.seq(t, O.Q_MUTE, i)) == 0
    private fun toggle(t: Int, i: Int) { byte(O.seq(t, O.Q_MUTE, i), if (on(t, i)) 1 else 0); host.buzz() }
    private fun guarded(): Boolean { if (link.status?.set(SET_PROT) != 1) return false; say("MEMORY PROTECT IS ON: SEE EDIT, UTILITY"); return true }
    fun saveTo() { if (guarded()) return; val s = link.status; val first = s?.pat?.let { if (it >= link.fact) it - link.fact else null } ?: (0 until link.nuser).firstOrNull { !link.used[link.fact + it] } ?: 0; val n = link.nuser
        popup = Pop("SAVE \"${Pattern.name(p)}\" TO", n + 1, first, 4, { if (it == n) "ON THE PHONE" else "U.%03d  %s".format(it + 1, if (link.used[link.fact + it]) link.names[link.fact + it] ?: "" else "-") }, { it == n || link.used[link.fact + it] }) { if (it == n) toPhone(listOf(synchronized(link) { p.copyOf(O.SIZE) })) else if (link.live) link.save(it) else say("CONNECT THE FM-1 TO SAVE") } }
    private fun toPhone(l: List<ByteArray>): Boolean { try { l.forEach { host.shelf.add(it) } } catch (e: java.io.IOException) { say("NO ROOM ON THIS PHONE"); return false }; if (l.size == 1) say("${Pattern.name(l[0])} IS KEPT ON THE PHONE"); build(); return true }
    /** one of the phone's own: all of it, or its sound, steps or drums, into the pattern in hand */
    private fun fromPhone(i: Int, w: Int) { val a = host.shelf.get(i) ?: return; synchronized(link) { fun cp(from: Int, to: Int) = a.copyInto(p, from, from, to)
            when (w) { 0 -> cp(4, O.SIZE); 1 -> { cp(14, O.BEAT); cp(O.GAIN, O.MUTE); cp(O.PART, O.PART + 5); cp(O.EL, O.SEQ); cp(O.FEG, O.SIZE) }; 2 -> cp(O.SEQ, O.SEQ + O.Q_SIZE); else -> cp(O.SEQ + O.Q_SIZE, O.FEG) } }
        host.buzz(); say(if (w == 0) "${host.shelf.name(i)} IS IN THE PATTERN: SAVE IT TO HAVE IT ON THE FM-1" else "${WHAT[w]} OF ${host.shelf.name(i)}") }
    private fun offPhone(i: Int) { popup = Pop("TAKE ${host.shelf.name(i)} OFF THE PHONE FOR GOOD?", 2, -1, 2, { if (it == 0) "YES, DELETE IT" else "NO" }, wide = 200f) { if (it == 0) { host.shelf.remove(i); build() } } }
    /** Yamaha's Copy Voice and Copy Sequence, and the rhythm: out of another pattern into this one */
    /** the synth's note as it is picked, when nothing plays */
    private fun hearNote(n: Int) { val s = link.status ?: return; if (s.playing || s.rec) return; link.midi(0x90, n, 100); postDelayed({ link.midi(0x80, n, 0) }, 420) }
    private fun take(n: Int, w: Int) { if (!link.live) { say("CONNECT THE FM-1 FIRST"); return }; if (link.old) { say("THIS NEEDS APM-5 0.3 ON THE FM-1"); return }
        link.take(n, MASK[w]); if (w < 4) took[w] = n; host.buzz(); say("${WHAT[w]} OF ${link.nameOf(n)} ${link.names[n] ?: ""}")
        if (w == 1 && link.status?.playing != true) { val nt = (0..15).firstOrNull { on(0, it) }?.let { u8(O.seq(0, O.Q_NOTE, it)) } ?: 60; postDelayed({ link.midi(0x90, nt, 100) }, 140); postDelayed({ link.midi(0x80, nt, 0) }, 640) } }     // heard at once, also when nothing plays
    private fun pickPattern(title: String, cur: Int, go: (Int) -> Unit) { popup = Pop(title, link.npat, cur, 4, { "${link.nameOf(it)}  ${if (link.used[it]) link.names[it] ?: "" else "-"}" }, { link.used[it] }, go = go) }
    private fun tapTempo() { val t = link0(); if (taps.isNotEmpty() && t - taps.last() > 2000) taps.clear(); taps += t; if (taps.size > 5) taps.removeAt(0); if (taps.size > 2) set(Params.bpm, (600000L * (taps.size - 1) / (t - taps.first()).coerceAtLeast(1)).toInt()) else say("TAP ON"); host.buzz() }
    private fun playStop() { val s = link.status; if (!link.connected) say("CONNECT THE FM-1 FIRST") else if (tab == Tab.SONG && s?.playing != true && !link.old) { if (Song.len(p) == 0) say("THIS SONG IS EMPTY: GIVE MEASURE 1 A PATTERN") else { link.songAt(min(cur, Song.len(p) - 1)); link.songPlay(1) } } else link.play(2) }
    fun opened(name: String, f: Files.Found) { found = f; fileName = name; tab = Tab.LIB; if (f.items.isEmpty() && f.slots.isEmpty()) say("NOTHING OF AN AN200 OR AN1X IN THAT FILE") else showItems() }
    private fun showItems() { val top = ArrayList<Pair<String, () -> Unit>>(); val f = found; val songs = f.slots.keys.count { it > 127 }
        if (f.slots.isNotEmpty()) top += "RESTORE THIS BACKUP" to { popup = Pop("PUT BACK ${f.slots.size - songs} PATTERNS, $songs SONGS? THEY REPLACE WHAT IS IN THOSE PLACES", 2, -1, 2, { if (it == 0) "YES, RESTORE" else "NO" }, wide = 240f) { if (it == 0) { val t = Fit(f.slots, f.keys, link.fact, (0 until link.nuser).toList())
                putBack(t.put, "RESTORED" + if (t.rest.isEmpty()) "" else ", ${t.rest.size} MORE ON THE PHONE") { t.keys?.let { k -> synchronized(link) { k.copyInto(p, O.KEYS) } }; toPhone(t.rest) } } } }
        if (items.count { it.whole || it.steps } > 1) top += "ALL ${items.count { it.whole || it.steps }} INTO FREE PLACES" to { allIn(items.filter { it.whole || it.steps }) }
        val t = top.size; popup = Pop("$fileName: TAP ONE FOR THIS PATTERN" + (if (items.any { it.steps }) ", ITS SOUND STAYS" else ""), items.size + t, -1, 3, { if (it < t) top[it].first else "${items[it - t].name}  ·  ${items[it - t].kind}" }, wide = 200f) { i -> if (i < t) top[i].second() else { synchronized(link) { items[i - t].put(p); sane(p) }; say("${items[i - t].name} IS IN THE PATTERN") } } }
    /** each into a user pattern where nothing is saved; steps alone get the sound now in hand */
    private fun allIn(l: List<Files.Item>) { if (!link.live || link.old) { say("CONNECT THE FM-1 FIRST"); return }; val free = (0 until link.nuser).filter { !link.used[link.fact + it] }
        val now = synchronized(link) { p.copyOf(O.SIZE) }; val all = l.map { x -> (if (x.whole) Pattern.blank() else now.copyOf()).also { x.put(it); sane(it) } }; val m = LinkedHashMap<Int, ByteArray>(); for ((i, x) in all.take(free.size).withIndex()) m[free[i]] = x; val rest = all.drop(free.size)
        if (free.isEmpty()) { if (toPhone(rest)) say("THE FM-1'S USER PATTERNS ARE FULL: ${rest.size} ARE ON THE PHONE"); return }
        putBack(m, "SAVED, FROM ${link.nameOf(link.fact + free[0])}" + if (rest.isEmpty()) "" else ", ${rest.size} MORE ON THE PHONE") { toPhone(rest) } }
    private fun putBack(m: Map<Int, ByteArray>, done: String, then: () -> Unit) { if (!link.live || link.old) { say("CONNECT THE FM-1 FIRST"); return }; if (guarded()) return; if (link.progress >= 0) return
        link.writeAll(m) { r -> ui.post { if (r == null) say("THE FM-1 STOPPED ANSWERING: TRY AGAIN") else { then(); say(if (r.size == m.size) "${r.size} $done" else "${r.size} OF ${m.size} $done") } } } }
    private fun export() { val nm = Pattern.name(p).ifEmpty { "PATTERN" }; popup = Pop("EXPORT AS .SYX", 2, -1, 1, { if (it == 0) "THIS PATTERN: $nm" else "BACKUP: ALL USER PATTERNS AND SONGS" }, wide = 280f) { k -> val o = java.io.ByteArrayOutputStream()
            if (k == 0) { synchronized(link) { Files.write(p, 0, o) }; host.exportFile("$nm.syx", o.toByteArray()) } else if (!link.live || link.old) say("CONNECT THE FM-1 FIRST") else { val keys = synchronized(link) { p.copyOfRange(O.KEYS, O.MEM) }
                link.readAll { m -> ui.post { if (m == null) say("THE FM-1 STOPPED ANSWERING: TRY AGAIN") else { Files.backup(m, keys, o); host.exportFile("APM-5 BACKUP.syx", o.toByteArray()) } } } } } }
    private fun sane(p: ByteArray) { fun lim(a: Int, lo: Int, hi: Int) { p[a] = (p[a].toInt() and 255).coerceIn(lo, hi).toByte() }
        lim(O.UNI, 0, 1); lim(O.DET, 1, 32); lim(O.GAIN, 0, 2); lim(O.AMP, 0, 3); lim(O.EQ + 4, 10, 120); lim(O.FTRIG, 0, 3); lim(O.FLOOP, 0, 4); for (i in 0..3) { lim(O.FPRM + i, 0, 64); lim(O.FON + i, 0, 1) }
        for (i in 0 until 0x7A) p[O.EL + i] = (p[O.EL + i].toInt() and 127).toByte(); for (t in 1..3) for (i in 0..15) lim(O.seq(t, O.Q_NOTE, i), 0, 120); lim(O.FXT, 0, 3); lim(O.FXV, 0, if (p[O.FXT].toInt() == 0) 3 else 2) }

    // ------------------------------------------------------------- layout
    override fun onSizeChanged(w: Int, h: Int, ow: Int, oh: Int) = fit(w, h)
    private fun fit(w: Int, h: Int) { if (w == 0 || h == 0) return; u = min(h / 400f, (w - paddingLeft - paddingRight) / 640f); W = (w - paddingLeft - paddingRight) / u; vy = (h / u - 400f) / 2; popup = null; build() }
    private var vy = 0f                         // on a squarer screen the panel sits in the middle
    /** clear of the camera's hole, as much on both sides: the panel stays in the middle */
    override fun onApplyWindowInsets(i: WindowInsets): WindowInsets { if (android.os.Build.VERSION.SDK_INT >= 28) i.displayCutout.let { val e = max(it?.safeInsetLeft ?: 0, it?.safeInsetRight ?: 0); setPadding(e, 0, e, 0); fit(width, height) }; return super.onApplyWindowInsets(i) }
    private val L = 12f
    private fun build() { wd.clear(); val R = W - L; val top = 66f; val bot = 288f
        // header: the LED window, the name, tempo, the pages
        wd += object : Wd(L, 11f, 128f, 47f) { override fun draw() { val s = link.status; val q = shown; val t = if (q != null && link0() - shownAt < 1500) { val v = q.get(p); val tx = Params.text(q, p); if (tx.all { it.isDigit() || it == '-' || it == '+' || it == '.' || it == '%' }) tx.replace("+", "").replace("%", "") else "${v - q.lo}" } else if (s == null) "----" else if (s.lead > 0) "-${s.lead}" else link.nameOf(if (s.song) s.pat else s.want); d.leds(t, x, y, w, h) }
            override fun up(px: Float, py: Float, tap: Boolean) { if (tap) this@Panel.tab = Tab.LIB } }
        wd += object : Wd(L + 134, 11f, 150f, 47f) { private var acc = 0f
            override fun draw() { val s = link.status; val q = shown; val t = link0()
                if (q != null && t - shownAt < 1500) { d.text(Params.name(q, p), x + 4, y + 11, 11f, C.ORANGE, max = w - 8); d.text(Params.text(q, p), x + 4, y + 32, 18f, C.WHITE, max = w - 8) }
                else { d.text(Pattern.name(p) + if (s?.dirty == true) " *" else "", x + 4, y + 13, 18f, C.WHITE, max = w - 8); val b = s?.bpm10 ?: Params.bpm.get(p); d.text("BPM", x + 4, y + 36, 11f, C.ORANGE); d.text("${b / 10}.${b % 10}", x + 31, y + 36, 15f, if (s?.ext == true) C.RED else C.WHITE) } }
            override fun press(px: Float, py: Float) { acc = 0f }
            override fun drag(px: Float, py: Float, dx: Float, dy: Float) { acc += (dx * .5f - dy) / 3; val n = acc.toInt(); if (n != 0) { acc -= n; set(Params.bpm, (Params.bpm.get(p) / 10 + n) * 10) } }
            override fun up(px: Float, py: Float, tap: Boolean) { if (tap) { if (py > y + 25) tapTempo() else host.rename() } } }
        val tx = L + 292; val tw = (R - tx + 4) / Tab.values().size
        for ((i, t) in Tab.values().withIndex()) wd += Btn(tx + i * tw, 11f, tw - 5, 25f, t.label, { tab == t }, 11.5f) { tab = t }
        wd += object : Wd(tx, 38f, R - tx, 22f) { override fun up(px: Float, py: Float, tap: Boolean) { if (tap && (!link.connected && host.silent() || link.old)) host.install() }; override fun draw() { val s = link.status; val live = link.live; d.led(x + 5, y + 11, live, 3f); var xx = d.text(if (link.old) "AN EARLIER APM-5 IS ON THE FM-1: TAP HERE TO UPDATE IT" else if (live) "FM-1 CONNECTED" else if (link.connected) "READING THE PATTERN" else if (host.busy()) "THE FM-1 IS IN USE: CLOSE THE BROWSER TAB THAT INSTALLED IT" else if (host.silent()) "THIS FM-1 HAS ANOTHER FIRMWARE: TAP HERE TO INSTALL APM-5" else "CONNECT THE FM-1 WITH A USB CABLE", x + 13, y + 11, 11f, if (live && !link.old) C.WHITE else C.ORANGE) + 16
                val pc = link.progress; if (pc >= 0) d.text("WORKING ON THE FM-1'S MEMORY: $pc %", R, y + 11, 11f, C.ORANGE, 2, max = R - xx) else if (link0() - msgAt < 3500) d.text(msg, R, y + 11, 11f, C.ORANGE, 2, max = R - xx) else if (link.old) {} else if (s != null) { fun fl(n: String, o: Boolean) { d.led(xx, y + 11, o, 2.6f); xx = d.text(n, xx + 7, y + 11, 10.5f, C.PALE) + 14 }; fl("PLAY", s.playing && s.step and 3 < 2); fl("REC", s.rec || s.fegRec != 0); fl("EXT CLOCK", s.ext); for (i in 0..4) d.led(xx + i * 9, y + 11, s.voices shr i and 1 == 1, 2.6f); xx = d.text("VOICES", xx + 46, y + 11, 10.5f, C.PALE) + 14
                    val t = if (s.song) "SONG ${s.songNo + 1}  MEASURE ${s.meas + 1}/${Song.len(p)}" else if (s.want != s.pat || s.queue > 0) "NEXT ${link.nameOf(s.want)}" + (if (s.queue > 0) "  ${link.nameOf(s.queued)}" else "") + (if (s.queue > 1) "  +${s.queue - 1}" else "") else if (s.pitch != 0) "TRANSPOSED ${Prm.signed(s.pitch)}" else ""; if (t != "") { d.text(t, xx, y + 11, 10.5f, C.ORANGE, max = R - xx); return } }
                if (pc < 0 && link0() - msgAt >= 3500 && xx < R - 84) d.name(R, y + 11) } }
        when (tab) { Tab.PANEL -> panel(top, bot); Tab.STEPS -> steps(top, bot); Tab.FEG -> feg(top, bot); Tab.EDIT -> edit(top, bot); Tab.LIB -> lib(top, bot); Tab.SONG -> song(top, bot); Tab.SOUND -> sound(top, bot) }
        bottom(); postInvalidate() }

    private inner class Sec(x: Float, y: Float, w: Float, h: Float, val name: String) : Wd(x, y, w, h) { override fun draw() = d.section(x, y, w, h, name); override fun has(px: Float, py: Float) = false }
    /** a row of sections, each so many cells wide */
    private fun row(y: Float, h: Float, vararg s: Pair<String, List<(Float, Float, Float, Float) -> Wd>>) { val n = s.sumOf { it.second.size }; val gap = 7f; val cw = (W - 2 * L - gap * (s.size - 1) - 4 * s.size) / n; var x = L
        for ((name, cells) in s) { wd += Sec(x, y, cells.size * cw + 4, h, name); cells.forEachIndexed { i, f -> wd += f(x + 2 + i * cw, y + 17, cw, h - 18) }; x += cells.size * cw + 4 + gap } }
    private fun k(q: Prm, l: String? = null): (Float, Float, Float, Float) -> Wd = { x, y, w, h -> Knob(q, x, y, w, h, l) }
    private fun s(q: Prm, t: String, list: Boolean = true): (Float, Float, Float, Float) -> Wd = { x, y, w, h -> Sel(q, x, y, w, h, t, list) }
    private fun panel(top: Float, bot: Float) { val ph = (bot - top - 8) / 2
        val vw = (W - 2 * L - 37) / 11 * 4 + 4
        row(top, ph, "VCO" to listOf(s(Params.wave1, "VCO 1"), s(Params.wave2, "VCO 2"), k(Params.bal), k(Params.fmDep)), "SYNC" to listOf(s(Params.sync, "MODE"), k(Params.syncPit, "PITCH")), "NOISE" to listOf(k(Params.noise, "LEVEL")), "FILTER" to listOf(s(Params.ftype, "TYPE"), k(Params.cutoff), k(Params.reso), k(Params.fegDep)))
        val eg = List(4) { i -> { x: Float, y: Float, w: Float, h: Float -> object : Wd(x, y, w, h) { val a = Knob(Params.feg[i], x, y, w, h); val b = Knob(Params.aeg[i], x, y, w, h)     // FEG, AEG or both at once
            fun m() = if (egSel == 1) b else a
            override fun draw() { a.down = down; b.down = down; m().draw() }; override fun press(px: Float, py: Float) = m().press(px, py)
            override fun drag(px: Float, py: Float, dx: Float, dy: Float) { m().drag(px, py, dx, dy); if (egSel == 2) set(Params.aeg[i], Params.feg[i].get(p)) } } as Wd } }
        val egs = { x: Float, y: Float, w: Float, h: Float -> object : Wd(x, y, w, h) { override fun draw() { d.text("SELECT", x + w / 2, y + 7, 9.5f, C.INK, 1); d.button(x + 7, y + 13, w - 14, 17f, "", false, down); for ((i, n) in arrayOf("FEG", "AEG", "BOTH").withIndex()) { d.led(x + 12, y + 37 + i * 11, egSel == i, 2.3f); d.text(n, x + 19, y + 37f + i * 11, 9.2f, if (egSel == i) C.INK else C.GREY, b = egSel == i) } }
            override fun up(px: Float, py: Float, tap: Boolean) { if (tap) { egSel = (egSel + 1) % 3; link.follow((if (egSel == 1) Params.aeg else Params.feg)[0].at) } } } as Wd }
        val ks = { x: Float, y: Float, w: Float, h: Float -> object : Wd(x, y, w, h) { fun v() = if (u8(O.UNI) != 0) 3 else u8(el(0)).coerceAtMost(2)
            override fun draw() { d.text("MODE", x + w / 2, y + 7, 9.5f, C.INK, 1); d.button(x + 7, y + 13, w - 14, 17f, "", false, down); for ((i, n) in arrayOf("POLY", "MONO", "LEGATO", "UNISON").withIndex()) { d.led(x + 12, y + 37 + i * 10.6f, v() == i, 2.3f); d.text(n, x + 19, y + 37 + i * 10.6f, 9.2f, if (v() == i) C.INK else C.GREY, b = v() == i, max = w - 21) } }
            override fun press(px: Float, py: Float) = touch(Params.key)
            override fun up(px: Float, py: Float, tap: Boolean) { if (tap) { val n = (v() + 1) % 4; byte(O.UNI, if (n == 3) 1 else 0); byte(el(0), if (n == 3) 1 else n) } } } as Wd }
        row(top + ph + 8, ph, "ENVELOPE" to (listOf(egs) + eg), "LFO" to listOf(s(Params.lfoWave, "WAVE", false), k(Params.lfoSpd)), "KEYS" to listOf(ks, k(Params.porta)), "EFFECT" to listOf(s(Params.fx, "TYPE", false), k(Params.fxp), k(Params.wet, "WET")), "DIST" to listOf(s(Params.dist, "SWITCH")))
        wd += SoundPick(L + 44, top + 1.8f, vw - 48, 13f) }

    // ------------------------------------------------------------- steps
    private fun steps(top: Float, bot: Float) { val lx = L + 4; val lw = 78f; val gx = L + lw + 12; val rw = 82f; val cw = (W - L - gx - 8 - rw) / 16; val rx = W - L - rw - 3
        wd += Sec(L, top, W - 2 * L, 112f, "PATTERN"); val rh = 22.6f
        wd += object : Wd(gx, top, cw * 16, 112f) { override fun has(px: Float, py: Float) = false       // the steps' numbers in the orange, a black window for all four tracks
            override fun draw() { val s = link.status; val n = u8(O.BEAT); d.well(x - 3.4f, y + 16.4f, w + 6.8f, 4 * rh + 4f)
                for (i in 0 until n) { val h = s?.playing == true && s.step == i; val m = x + (i + .5f) * cw; if (h) d.rect(m - 10, y + 2.2f, 20f, 12f, 0xFF0B0D10.toInt(), 1.5f); d.wide("${i + 1}", m, y + 8.2f, if (i and 3 == 0 || h) 8f else 6.6f, if (h) C.RED else if (i and 3 == 0) C.INK else 0xFF7A5210.toInt(), 1) }
                for (i in 4..12 step 4) if (i < n) d.rect(x + i * cw - .7f, y + 18.6f, 1.4f, 4 * rh - .4f, 0xFF5B6874.toInt()) } }
        for (t in 0..3) { val ry = top + 18 + t * rh
            wd += Btn(lx, ry + 1, lw - 26, rh - 4, { TRK[t] }, { track == t }, 9.5f, long = { byte(O.MUTE, u8(O.MUTE) xor (1 shl t)) }) { pickTrack(t); build() }
            wd += Btn(rx, ry + 1, rw, rh - 4, { "COPY FROM .." }, light = false, size = 9.5f) { pickPattern("${TRK[t]}: THE STEPS OF", link.status?.pat ?: -1) { take(it, if (t == 0) 2 else 3 + t) } }
            wd += Btn(lx + lw - 23, ry + 1, 24f, rh - 4, { "M" }, { u8(O.MUTE) shr t and 1 == 1 }, 9.5f) { byte(O.MUTE, u8(O.MUTE) xor (1 shl t)) }
            wd += object : Wd(gx, ry, cw * 16, rh) { private var set = 0; private var li = -1; private var mv = 0f
                override fun draw() { val s = link.status; val n = u8(O.BEAT)
                    for (i in 0 until n) { val xx = x + i * cw; val o = on(t, i); val here = s?.playing == true && s.step == i; val v = u8(O.seq(t, O.Q_VEL, i))
                        if (!o) { d.rect(xx + 2, y + 1.8f, cw - 4, rh - 3.4f, if (here) 0xFF3B444E.toInt() else 0xFF1B2026.toInt(), 1f); continue }
                        d.rect(xx + 2, y + 1.8f, cw - 4, rh - 3.4f, d.step(v, here), 1f)
                        d.text(if (t == 0) T.note(u8(O.seq(0, O.Q_NOTE, i))) else T.DRUM[u8(O.seq(t, O.Q_NOTE, i)).coerceAtMost(120)], xx + cw / 2, y + rh / 2 - (if (t == 0) 1f else 0f), 9.5f, if (v > 74 || here) C.INK else 0xFFFFC9C2.toInt(), 1, max = cw - 8) }
                    if (t == 0) for (i in 0 until n) if (on(0, i)) { val a = x + i * cw + 2; val b = min(a + max(cw * (gate(0, i) + 1) / 64f - 4, 3f), x + n * cw - 2); d.rect(a, y + rh - 4f, b - a, 2f, C.ORANGE) } }     // how long each note is held
                fun at(px: Float) = ((px - x) / cw).toInt().coerceIn(0, 15)
                override fun press(px: Float, py: Float) { if (track != t) pickTrack(t); li = at(px); set = if (on(t, li)) 1 else 0; byte(O.seq(t, O.Q_MUTE, li), set); host.buzz() }
                override fun drag(px: Float, py: Float, dx: Float, dy: Float) { val i = at(px); if (i != li && i < u8(O.BEAT)) { li = i; byte(O.seq(t, O.Q_MUTE, i), set) } } } }
        val sy = top + 120; val sh = bot - sy; wd += Sec(L, sy, W - 2 * L, sh, "STEP: ${TRK[track]}"); if (track > 0) wd += SoundPick(gx - 3, sy + 1.8f, cw * 16 + 6, 13f)
        val names = if (track == 0) arrayOf("NOTE", "VELOCITY", "GATE") else arrayOf("SOUND", "VELOCITY", "GATE", "PITCH"); if (lane >= names.size) lane = 0; val bh = (sh - 20) / 4
        names.forEachIndexed { i, n -> wd += Btn(lx, sy + 18 + i * bh, lw, bh - 4, n, { lane == i }, 10f) { lane = i } }
        wd += Btn(rx, sy + 18, rw, bh - 4, "ALL STEPS", { allSteps }, 9.5f) { allSteps = !allSteps; say(if (allSteps) "ONE FINGER SETS ALL 16" else "EACH STEP BY ITSELF") }
        wd += Two(rx, sy + 18 + bh, rw, bh - 4, "<", "MOVE", ">") { move(it) }
        wd += Two(rx, sy + 18 + 2 * bh, rw, bh - 4, "-", "PITCH", "+") { transposeTrack(it) }
        wd += Btn(rx, sy + 18 + 3 * bh, rw, bh - 4, "CLEAR", { false }, 9.5f) { for (i in 0..15) byte(O.seq(track, O.Q_MUTE, i), 1); say("${TRK[track]} CLEARED") }
        wd += object : Wd(gx, sy + 17, cw * 16, sh - 20) { private var v0 = 0f; private var i0 = 0; private var moved = 0f
            fun rng() = when (lane) { 0 -> if (track == 0) { val n = (0..15).filter { on(0, it) }.map { u8(O.seq(0, O.Q_NOTE, it)) }; val c = if (n.isEmpty()) 60 else (n.min() + n.max()) / 2; c - 14 to c + 14 } else 0 to 120; 1 -> 0 to 127; 2 -> 0 to 256; else -> -64 to 24 }
            fun v(i: Int) = when (lane) { 0 -> u8(O.seq(track, O.Q_NOTE, i)); 1 -> u8(O.seq(track, O.Q_VEL, i)); 2 -> gate(track, i) + 1; else -> u8(O.seq(track, O.Q_PIT, i)).let { if (it > 63) it - 128 else it } }
            fun put(i: Int, x: Int) { if (!allSteps) one(i, x) else if (lane == 0 && track == 0) { val g = x - v(i); if (g != 0) transposeTrack(g) } else for (k in 0..15) one(k, x) }
            fun one(i: Int, x: Int) { when (lane) { 0 -> if (track == 0) byte(O.seq(track, O.Q_NOTE, i), x.coerceIn(0, 127)) else setStep(track, i, x.coerceIn(0, 120)); 1 -> byte(O.seq(track, O.Q_VEL, i), x.coerceIn(1, 127)); 2 -> setGate(track, i, x - 1); else -> byte(O.seq(track, O.Q_PIT, i), x.coerceIn(-64, 24) and 127) } }
            override fun draw() { val (a, b) = rng(); val hh = h - 14; val nb = u8(O.BEAT); d.well(x - 3.4f, y - .8f, cw * 16 + 6.8f, hh + 3f); val y0 = y + 3; val fh = hh - 4
                if (lane == 0 && track == 0) for (k in a..b) if (k % 12 == 0) { val q = y0 + fh * (1 - (k - a).toFloat() / (b - a)); d.rect(x, q - .4f, cw * nb, .8f, 0xFF2E3740.toInt()) }
                for (i in 4..12 step 4) if (i < nb) d.rect(x + i * cw - .7f, y + 1.4f, 1.4f, hh - .8f, 0xFF5B6874.toInt())
                for (i in 0 until nb) { val xx = x + i * cw; val o = on(track, i); val vv = v(i); val f = ((vv - a).toFloat() / (b - a)).coerceIn(0f, 1f); val here = link.status?.let { it.playing && it.step == i } == true; val col = if (here && o) 0xFFFFC2B8.toInt() else if (o) 0xFFFF3630.toInt() else 0xFF4A2426.toInt()
                    if (here) d.rect(xx + 1.5f, y + 1.4f, cw - 3, hh - .8f, 0xFF242B32.toInt())
                    when (lane) { 0 -> { val q = y0 + (fh - 5) * (1 - f); val wd = if (track == 0 && o) (cw * (gate(0, i) + 1) / 64f - 4).coerceIn(4f, cw * (nb - i) - 4) else cw - 4; d.rect(xx + 2, q, wd, 5f, col, 1f) }
                        3 -> { val z = y0 + fh * (1 - 64f / 88); val t = y0 + fh * (1 - f); d.rect(xx + 4, z - .5f, cw - 8, 1f, 0xFF5B6874.toInt()); d.rect(xx + 6, min(z, t) - 1, cw - 12, abs(z - t) + 2, col) }
                        else -> { val n = 12; val st = fh / n; val top = f * n; for (k in 0 until n) { val q = y0 + fh - (k + 1) * st; d.rect(xx + 6, q + .6f, cw - 12, st - 1.2f, 0xFF1D1517.toInt()); val g = (top - k).coerceIn(0f, 1f); if (g > .08f) d.rect(xx + 6, q + .6f + (st - 1.2f) * (1 - g), cw - 12, (st - 1.2f) * g, col) } } }     // a ladder of lamps
                    d.text(when (lane) { 0 -> if (track == 0) T.note(vv) else T.DRUM[vv.coerceIn(0, 120)]; 2 -> "${vv * 100 / 64}%"; else -> "$vv" }, xx + cw / 2, y + h - 6f, 9.5f, if (o) C.INK else 0xFF8A95A4.toInt(), 1, max = cw - 4) } }
            override fun press(px: Float, py: Float) { i0 = ((px - x) / cw).toInt().coerceIn(0, u8(O.BEAT) - 1); moved = 0f; v0 = v(i0).toFloat(); if (lane != 0) paint(px, py) }
            fun paint(px: Float, py: Float) { val i = ((px - x) / cw).toInt().coerceIn(0, u8(O.BEAT) - 1); val (a, b) = rng(); put(i, (a + (b - a) * (1 - (py - y - 1) / (h - 14)).coerceIn(0f, 1f)).roundToInt()) }
            override fun drag(px: Float, py: Float, dx: Float, dy: Float) { moved += abs(dx) + abs(dy); if (lane != 0) paint(px, py) else { val o = v0.roundToInt(); v0 -= dy / (if (track == 0) 4.5f else 3f); v0 = v0.coerceIn(0f, 127f); if (v0.roundToInt() != o) put(i0, v0.roundToInt()) } }
            override fun up(px: Float, py: Float, tap: Boolean) { if (lane == 0 && tap && moved < 6) { val i = i0; if (track == 0) popup = Pop("STEP ${i + 1}: NOTE", 84, u8(O.seq(0, O.Q_NOTE, i)) - 24, 6, { T.note(24 + it) }) { put(i, 24 + it); byte(O.seq(0, O.Q_MUTE, i), 0); hearNote(24 + it) } else popup = Pop(if (allSteps) "ALL STEPS: SOUND" else "ONLY STEP ${i + 1}: SOUND", 121, u8(O.seq(track, O.Q_NOTE, i)), 5, { T.DRUM[it] }) { val t = track; byte(O.seq(t, O.Q_MUTE, i), 0); put(i, it); hear(t, it) } } } } }

    private inner class Two(x: Float, y: Float, w: Float, h: Float, val a: String, val n: String, val b: String, val go: (Int) -> Unit) : Wd(x, y, w, h) { private var side = 0
        override fun draw() { d.button(x, y, w, h, n, false, false, 9.5f, false); d.rect(x + 20, y + 3, 1f, h - 6, 0xFF565E68.toInt()); d.rect(x + w - 21, y + 3, 1f, h - 6, 0xFF565E68.toInt()); d.text(a, x + 10, y + h / 2 - .5f, 13f, if (down && side < 0) C.RED else C.WHITE, 1); d.text(b, x + w - 10, y + h / 2 - .5f, 13f, if (down && side > 0) C.RED else C.WHITE, 1) }
        override fun press(px: Float, py: Float) { side = if (px < x + w / 2) -1 else 1 }
        override fun up(px: Float, py: Float, tap: Boolean) { if (tap) { go(side); host.buzz() } } }
    /** Move Step: the track starts a step later or earlier */
    private fun move(e: Int) { val n = u8(O.BEAT); synchronized(link) { for (q in intArrayOf(O.Q_NOTE, O.Q_VEL, O.Q_GL, O.Q_PIT, O.Q_GH, O.Q_MUTE)) { val a = ByteArray(n) { p[O.seq(track, q, it)] }; for (i in 0 until n) p[O.seq(track, q, (i + e + n) % n)] = a[i] } }; say(if (e > 0) "A STEP LATER" else "A STEP EARLIER") }
    /** Transpose Pattern, a track of it */
    private fun transposeTrack(e: Int) { synchronized(link) { for (i in 0..15) if (track == 0) { val a = O.seq(0, O.Q_NOTE, i); p[a] = (p[a] + e).coerceIn(0, 127).toByte() } else { val a = O.seq(track, O.Q_PIT, i); val v = u8(a).let { if (it > 63) it - 128 else it }; p[a] = ((v + e).coerceIn(-64, 24) and 127).toByte() } }; postInvalidateOnAnimation() }

    // ------------------------------------------------------------- Free EG
    private fun feg(top: Float, bot: Float) { wd += Sec(L, top, W - 2 * L, bot - top, "FREE EG"); val lw = 118f; val rw = 96f; val fh = (bot - top - 20) / 4; val lx = L + 6
        for (t in 0..3) { val fy = top + 18 + t * fh
            wd += Btn(lx, fy + 1, lw - 30, fh - 6, { if (u8(O.FPRM + t) == 0) "${t + 1}  -" else "${t + 1}  ${T.FEGP[u8(O.FPRM + t).coerceAtMost(64)]}" }, { fegSel == t }, 10.5f, long = { fegParam(t) }) { if (fegSel == t || u8(O.FPRM + t) == 0) { fegSel = t; fegParam(t) } else fegSel = t }
            wd += Btn(lx + lw - 27, fy + 1, 26f, fh - 6, { "ON" }, { u8(O.FON + t) == 1 }, 9.5f) { byte(O.FON + t, 1 - u8(O.FON + t)) } }
        val rx = W - L - rw - 5; val rh = (bot - top - 20) / 5
        for ((i, q) in listOf(Params.fegLen, Params.fegLoop, Params.fegTrig).withIndex()) wd += object : Wd(rx, top + 18 + i * rh, rw, rh) { override fun draw() { d.text(q.name, x + 3, y + 6, 9.5f, C.INK); d.well(x, y + 12, w, rh - 16); d.text(q.text(q.get(p)), x + w / 2, y + 12 + (rh - 16) / 2, 12f, C.RED, 1, max = w - 8) }; override fun up(px: Float, py: Float, tap: Boolean) { if (tap) pick(q) } }
        wd += Btn(rx, top + 20 + 3 * rh, rw, rh - 6, { if ((link.status?.fegRec ?: 0) != 0) "STOP REC" else "REC KNOBS" }, { (link.status?.fegRec ?: 0) != 0 }) { val s = link.status; if (s == null) say("CONNECT THE FM-1 FIRST") else if (s.fegRec != 0) link.fegRec(0) else { var m = 0; for (t in 0..3) if (u8(O.FPRM + t) == 0) m = m or (1 shl t); if (m == 0) say("ALL FOUR TRACKS ARE IN USE: CLEAR ONE") else { link.fegRec(m); if (!s.playing) link.play(1); say("TURN ANY KNOB, HERE OR ON THE FM-1") } } }
        wd += Btn(rx, top + 20 + 4 * rh, rw, rh - 6, "CLEAR TRACK", { false }) { synchronized(link) { p[O.FPRM + fegSel] = 0; p[O.FON + fegSel] = 0; for (i in 0 until 192) p[O.FEG + 192 * fegSel + i] = 0 } }
        val gx = lx + lw + 6; wd += object : Wd(gx, top + 19, rx - gx - 8, bot - top - 24) { private var li = -1; private var lv = 0
            override fun draw() { d.well(x - 2, y - 2, w + 4, h + 4); d.rect(x, y, w, h, C.DEEP, 1.6f); for (i in 1..15) d.line(x + w * i / 16, y + 3, x + w * i / 16, y + h - 3, if (i and 3 == 0) C.LINE else 0xFF1C3C54.toInt(), if (i and 3 == 0) 1.2f else .8f); d.line(x + 3, y + h / 2, x + w - 3, y + h / 2, C.LINE, .8f)
                for (k in 0..4) { val t = if (k == 4) fegSel else k; if (k < 4 && (t == fegSel || u8(O.FPRM + t) == 0)) continue; if (u8(O.FPRM + t) == 0) { d.text("PICK WHAT TRACK ${t + 1} MOVES, THEN DRAW ITS CURVE HERE", x + w / 2, y + h / 2, 12f, C.PALE, 1, max = w - 20); continue }
                    var px = 0f; var py = 0f; for (i in 0 until 192) { val xx = x + 3 + (w - 6) * i / 191; val yy = y + 4 + (h - 8) * (1 - u8(O.FEG + 192 * t + i) / 255f); if (i > 0) d.line(px, py, xx, yy, if (t == fegSel) C.FEG[t] else C.FEG[t] and 0x60FFFFFF, if (t == fegSel) 2.6f else 1.4f); px = xx; py = yy } } }
            fun paint(px: Float, py: Float) { if (u8(O.FPRM + fegSel) == 0) return; val i = ((px - x - 3) / (w - 6) * 191).roundToInt().coerceIn(0, 191); val v = ((1 - (py - y - 4) / (h - 8)) * 255).roundToInt().coerceIn(0, 255); if (li < 0) { li = i; lv = v }
                synchronized(link) { val n = abs(i - li); for (k in 0..n) { val a = if (n == 0) v else lv + (v - lv) * k / n; p[O.FEG + 192 * fegSel + li + (if (i > li) k else -k)] = a.toByte() } }; li = i; lv = v }
            override fun press(px: Float, py: Float) { li = -1; if (u8(O.FPRM + fegSel) == 0) fegParam(fegSel) else paint(px, py) }
            override fun drag(px: Float, py: Float, dx: Float, dy: Float) { if (popup == null) paint(px, py) } } }
    private fun fegParam(t: Int) { popup = Pop("FREE EG TRACK ${t + 1} MOVES", 65, u8(O.FPRM + t), 5, { T.FEGP[it] }) { i -> synchronized(link) { if (u8(O.FPRM + t) == 0 && i > 0) { val q = FEG_OF.entries.firstOrNull { it.value == i }?.key; val v = q?.let { a -> val w = a - O.EL in Link.TWO; if (w) (u8(a) and 1 shl 7) or u8(a + 1) else u8(a) * 2 } ?: 128; for (k in 0 until 192) p[O.FEG + 192 * t + k] = v.coerceIn(0, 255).toByte() }; p[O.FPRM + t] = i.toByte(); p[O.FON + t] = (if (i > 0) 1 else 0).toByte() } } }

    // ------------------------------------------------------------- every parameter
    private var scroll = 0f
    private fun edit(top: Float, bot: Float) { val g = Params.groups; g[group].p.firstOrNull()?.let { link.follow(it.at) }; val lw = 176f; val rh = (bot - top) / ((g.size + 1) / 2)
        g.forEachIndexed { i, x -> wd += Btn(L + (i % 2) * (lw / 2), top + (i / 2) * rh, lw / 2 - 5, rh - 5, x.name, { group == i }, 11f) { group = i; scroll = 0f; build() } }
        val gx = L + lw + 4; val gw = W - L - gx; wd += Sec(gx, top, gw, bot - top, g[group].name); val q = g[group].p; val cols = max(3, (gw / 80).toInt()).let { if (g[group].name == "MATRIX") it / 3 * 3 else it }; val cw = (gw - 6) / cols; val ch = (bot - top - 18) / 2
        val util = if (g[group].name == "UTILITY") { val ch16 = List(16) { "${it + 1}" } + "OFF"; val s = link; fun st(i: Int) = s.status?.set(i) ?: 0
            listOf(Triple("LEAD-IN", listOf("1 BAR", "2 BARS", "OFF"), SET_LEAD), Triple("ROLL", listOf("LO", "MID", "HI"), SET_ROLL), Triple("MEMORY PROTECT", listOf("OFF", "ON"), SET_PROT), Triple("CLOCK", listOf("AUTO", "INTERNAL"), SET_CLK), Triple("START AND STOP", listOf("ON", "OUT", "IN", "OFF"), SET_MCTL), Triple("KNOBS AS CC", listOf("NORM", "ALL"), SET_CC), Triple("NOTES OUT", listOf("ON", "OFF"), SET_NOTES), Triple("USB LEVEL", listOf("FULL", "-6 DB"), SET_USB))
                .map { (n, o, i) -> { x: Float, y: Float, w: Float, h: Float -> Cho(x, y, w, h, n, o, { if (i == SET_LEAD) s.status?.metro ?: 0 else st(i) }) { v -> if (i == SET_LEAD) s.lead(v) else s.setup(i, v) } } } +
                (0..3).map { t -> { x: Float, y: Float, w: Float, h: Float -> Cho(x, y, w, h, "${TRK[t]} CHANNEL", ch16, { st(SET_CH + t) - 1 }) { v -> s.setup(SET_CH + t, v + 1) } } } } else emptyList()
        val rows = (q.size + util.size + cols - 1) / cols; val inner = ArrayList<Wd>(); q.forEachIndexed { i, a -> val x = gx + 3 + (i % cols) * cw; val y = top + 17 + (i / cols) * ch; inner += if (a.opts != null || a === Params.wave1) Win(a, x, y, cw, ch) else Knob(a, x, y, cw, ch) }; util.forEachIndexed { i, f -> inner += f(gx + 3 + (i % cols) * cw, top + 17 + (i / cols) * ch, cw, ch) }
        if (g[group].name == "PLAY") { val y = top + 17 + ch; var k = 5; fun cell(w: Int = 1, f: (Float, Float, Float) -> Wd) { val c = k % cols; inner += f(gx + 3 + c * cw + 4, top + 17 + (k / cols) * ch + ch / 2 - 17, cw * w - 8); k += w }
            if (cols < 8) k = cols
            cell { a, b, w -> Btn(a, b, w, 34f, "HALF TIME") { link.half(false); say("THE NEXT BAR AT HALF THE SPEED") } }; cell { a, b, w -> Btn(a, b, w, 34f, "DOUBLE TIME") { link.half(true); say("THE NEXT BAR AT DOUBLE SPEED") } } }
        if (rows <= 2) wd += inner else wd += object : Wd(gx, top + 17, gw, bot - top - 18) { private var act: Wd? = null; private var mv = 0f; val mx = rows * ch - h     // more than fits: slides sideways to scroll, a knob turns up and down
            override fun draw() { d.c.save(); d.c.clipRect(x, y, x + w, y + h); d.c.translate(0f, -scroll); inner.forEach { if (it.y + it.h > y + scroll && it.y < y + h + scroll) it.draw() }; d.c.restore(); d.rect(x + w - 6, y + 2 + (h - 4) * scroll / (mx + h), 3f, (h - 4) * h / (mx + h), C.ORANGE2, 1.5f) }
            override fun press(px: Float, py: Float) { mv = 0f; act = inner.firstOrNull { it.has(px, py + scroll) && (it !is Knob || hypot(px - it.x - it.w / 2, py + scroll - it.y - it.h / 2 + 5) < 30) }; act?.let { it.down = true; it.press(px, py + scroll) } }
            override fun drag(px: Float, py: Float, dx: Float, dy: Float) { mv += abs(dy); if (act is Knob) act!!.drag(px, py, dx, dy) else scroll = (scroll - dy).coerceIn(0f, mx) }
            override fun up(px: Float, py: Float, tap: Boolean) { act?.let { it.down = false; it.up(px, py + scroll, tap && mv < 8) }; act = null } } }

    // ------------------------------------------------------------- patterns and files
    private var libSc = 0f; private var libUser = 0f; private fun toUser() = libSc < libUser - 14
    private fun lib(top: Float, bot: Float) { val rw = 132f; val lw = W - 2 * L - rw - 8; wd += Sec(L, top, lw, bot - top, "PATTERNS ON THE FM-1, THEN THE PHONE'S: EACH HOLDS A VOICE, A MELODY AND A RHYTHM"); val tl = 62f; val bw = (lw - tl - 8) / 4.8f
        wd += Btn(L + 4 + tl + 4 * bw, top + 19, bw * .8f - 3, 25f, { if (toUser()) "USER" else "PRESET" }, light = false, size = 11f) { libSc = if (toUser()) libUser else 0f }
        wd += object : Wd(L + 4, top + 18, tl, 26f) { override fun draw() { d.text("A TAP TAKES", x + 3, y + 13, 10f, C.INK, max = tl - 6) }; override fun has(px: Float, py: Float) = false }
        for (i in 0..3) wd += Btn(L + 4 + tl + i * bw, top + 19, bw - 5, 25f, WHAT[i], { takes == i }, 11f) { takes = i; say(arrayOf("ALL OF IT, WHEN THE BAR ENDS", "ONLY ITS SOUND: STEPS AND RHYTHM STAY", "ONLY ITS SYNTH STEPS: SOUND AND RHYTHM STAY", "ONLY ITS DRUMS: SYNTH STAYS")[i]) }
        wd += object : Wd(L + 4, top + 48, lw - 8, bot - top - 51) { val cols = max(3, (lw / 140).toInt()); val cw = w / cols; val rh = 28f; val first = (link.npat + cols - 1) / cols; val rows get() = first + (host.shelf.size + cols - 1) / cols; val mx get() = rows * rh - h; private var mv = 0f; private var hit = -1
            /** a place in the list: below npat the FM-1's, from there on the phone's */
            private fun at(px: Float, py: Float): Int { val r = floor((py - y + libSc) / rh).toInt(); val c = ((px - x) / cw).toInt().coerceIn(0, cols - 1); val i = r * cols + c; return if (r < first) (if (i in 0 until link.npat) i else -1) else (i - first * cols).let { if (it < host.shelf.size) link.npat + it else -1 } }
            init { libUser = min(mx, link.fact / cols * rh); libSc = libSc.coerceIn(0f, mx) }
            override fun draw() { val s = link.status; if (s != null && s.pat != tookPat) { tookPat = s.pat; took.fill(-1) }; d.c.save(); d.c.clipRect(x, y, x + w, y + h); for (i in 0 until link.npat) { val yy = y + (i / cols) * rh - libSc; if (yy < y - rh || yy > y + h) continue; val xx = x + (i % cols) * cw; val cur = s?.pat == i; val want = s?.want == i
                    d.rect(xx + 2, yy + 1.5f, cw - 4, rh - 4, if (cur) C.NAVY else if (want) C.ORANGE else 0xFFE9EDF3.toInt(), 3.5f); d.text(link.nameOf(i), xx + 8, yy + rh / 2 - .5f, 11.5f, if (cur) C.RED else 0xFFB02024.toInt()); val used = link.used[i]; d.text(if (used) link.names[i] ?: "" else "-", xx + 45, yy + rh / 2 - .5f, 11.5f, if (cur) C.WHITE else if (used) C.INK else C.SH, max = cw - 52 - 13 * (1..3).count { took[it] == i })
                    var mx0 = xx + cw - 12; if (s != null && !link.old) took[1] = s.voice; for (k in 3 downTo 1) if (took[k] == i) { d.rect(mx0 - 5.5f, yy + rh / 2 - 7.5f, 11f, 13f, C.RED, 2f); d.text("VSR"[k - 1].toString(), mx0, yy + rh / 2 - 1, 9.5f, C.WHITE, 1); mx0 -= 13 } }
                for (i in 0 until host.shelf.size) { val yy = y + (first + i / cols) * rh - libSc; if (yy < y - rh || yy > y + h) continue; val xx = x + (i % cols) * cw; d.rect(xx + 2, yy + 1.5f, cw - 4, rh - 4, 0xFFFBE7C3.toInt(), 3.5f); d.text("PHONE", xx + 8, yy + rh / 2 - .5f, 9.5f, 0xFF7A5210.toInt()); d.text(host.shelf.name(i), xx + 45, yy + rh / 2 - .5f, 11.5f, C.INK, max = cw - 52) }
                d.c.restore(); d.rect(x + w - 3, y + h * libSc / (mx + h), 3f, h * h / (mx + h), C.ORANGE2, 1.5f) }
            override fun press(px: Float, py: Float) { mv = 0f; hit = at(px, py) }
            override fun hold(): Boolean { if (mv > 8 || hit < link.npat) return false; offPhone(hit - link.npat); return true }
            override fun drag(px: Float, py: Float, dx: Float, dy: Float) { mv += abs(dy); libSc = (libSc - dy).coerceIn(0f, mx) }
            override fun up(px: Float, py: Float, tap: Boolean) { if (mv > 8) return; val i = at(px, py); if (i >= link.npat) fromPhone(i - link.npat, takes) else if (i >= 0) { if (!link.connected) say("CONNECT THE FM-1 FIRST") else if (takes == 0) link.select(i) else if (link.used[i]) take(i, takes) else say("NOTHING IS SAVED THERE") } } }
        val b = listOf<Pair<String, () -> Unit>>("SAVE TO ..." to { saveTo() }, "RENAME" to { host.rename() }, "BACK TO SAVED" to { if (link.connected) link.reload() else synchronized(link) { link.orig.copyInto(p, 0, 0, O.SIZE) } }, "OPEN A FILE" to { if (items.isNotEmpty() || found.slots.isNotEmpty()) popup = Pop("SOUNDS FROM FILES", 2, -1, 2, { if (it == 0) fileName else "ANOTHER FILE ..." }, wide = 200f) { if (it == 0) showItems() else host.importFile() } else host.importFile() }, "EXPORT, BACKUP" to { export() })
        val bh = (bot - top + 5) / b.size; b.forEachIndexed { i, (n, f) -> wd += Btn(W - L - rw, top + i * bh, rw, bh - 6, n, { false }, 12f) { f() } } }

    // ------------------------------------------------------------- the Song: 256 measures
    private fun songTouched() { postInvalidateOnAnimation() }
    private fun moveTo(k: Int) { cur = k.coerceIn(0, O.MEAS - 1); curAt = link0(); if (link.live && !link.old) link.songAt(min(cur, max(0, Song.len(p) - 1))) }
    private fun song(top: Float, bot: Float) { val rw = 116f; val lw = W - 2 * L - rw - 8; val gh = 112f; link.status?.let { if (it.whole) cur = max(cur, 0) }
        wd += object : Wd(L, top, lw, gh) { override fun draw() { val s = link.status; d.section(x, y, w, h, "SONG ${(s?.songNo ?: 0) + 1}${if (s?.songDirty == true) " *" else ""}:  ${Song.len(p)} MEASURES"); if (s != null && s.song && !s.loop && fing.isEmpty() && follow != s.meas) { follow = s.meas; cur = s.meas; songSc = songSc.coerceIn(max(0f, (cur / 16 - 2) * 30f), max(0f, (cur / 16) * 30f)) }; if (s?.song != true) follow = -1; if (s != null && s.whole && s.cursor != seenCur) { seenCur = s.cursor; if (link0() - curAt > 600 && !s.song) cur = s.cursor } }; override fun has(px: Float, py: Float) = false }
        wd += object : Wd(L + 4, top + 19, lw - 8, gh - 22) { val cw = (w - 5) / 16; val ch = 30f; val mx = 16 * ch - h; private var mv = 0f
            override fun draw() { val s = link.status; val n = Song.len(p); d.c.save(); d.c.clipRect(x, y, x + w, y + h)
                for (k in 0 until O.MEAS) { val yy = y + (k / 16) * ch - songSc; if (yy < y - ch || yy > y + h) continue; val xx = x + (k % 16) * cw; val c = Song.pat(p, k); val f = link.fact; val num = Song.num(c, f)
                    d.rect(xx + 1.5f + (if (k and 3 == 0) 1f else 0f), yy + 1.5f, cw - 3 - (if (k and 3 == 0) 1f else 0f), ch - 4, if (k == n) C.SH else if (k > n) 0xFFB4BDCC.toInt() else if (num >= 0) C.NAVY else 0xFF6C8296.toInt(), 3f)
                    if (k == n) d.text("END", xx + cw / 2, yy + ch / 2 - 1, 10f, C.INK, 1) else if (k < n) { if (num >= 0) { d.text(link.nameOf(num), xx + cw / 2, yy + 9, 10f, C.RED, 1, max = cw - 6); d.text(link.names[num] ?: "", xx + cw / 2, yy + 19.5f, 8.5f, C.WHITE, 1, max = cw - 7) } else d.text("\u2022", xx + cw / 2, yy + ch / 2 - 1, 12f, C.PALE, 1)
                        if (Song.any(p, k)) d.rect(xx + cw - 8, yy + 4, 3.5f, 3.5f, C.ORANGE, 1.7f) } else if (k == cur) d.text("${k + 1}", xx + cw / 2, yy + ch / 2 - 1, 10f, C.GREY, 1)
                    if (s?.song == true && s.meas == k) d.frame(xx + 2, yy + 2, cw - 4, ch - 5, C.RED, 2.4f, 3f); if (k == cur) d.frame(xx + .8f, yy + .8f, cw - 1.6f, ch - 2.6f, C.ORANGE, 2.2f, 3.5f) }
                d.c.restore(); d.rect(x + w - 3, y + h * songSc / (mx + h), 3f, h * h / (mx + h), C.ORANGE2, 1.5f) }
            override fun press(px: Float, py: Float) { mv = 0f }
            override fun drag(px: Float, py: Float, dx: Float, dy: Float) { mv += abs(dy); songSc = (songSc - dy).coerceIn(0f, mx) }
            override fun up(px: Float, py: Float, tap: Boolean) { if (mv > 8) return; val k = floor((py - y + songSc) / ch).toInt() * 16 + ((px - x) / cw).toInt().coerceIn(0, 15); if (k !in 0 until O.MEAS) return; if (k == cur && !(link.status?.song ?: false)) pickMeasure() else moveTo(k); host.buzz() } }
        val sy = top + gh + 7; val sh = bot - sy; wd += object : Wd(L, sy, lw, sh) { override fun draw() = d.section(x, y, w, h, "MEASURE ${cur + 1}:  DRAG TO SET, TAP FOR ---- (AS BEFORE)"); override fun has(px: Float, py: Float) = false }
        val cw = (lw - 6) / 9.6f; wd += object : Wd(L + 3, sy + 17, cw * 1.6f, sh - 19) { override fun draw() { val c = Song.pat(p, cur); val n = Song.num(c, link.fact); val e = cur >= Song.len(p); d.text("PATTERN", x + w / 2, y + 10, 10f, C.INK, 1); d.leds(if (e) "END" else if (n < 0) "----" else link.nameOf(n), x + 5, y + 19, w - 10, 30f)
                val g = Song.playing(p, cur, link.fact); d.text(if (e) "TAP TO ADD" else if (g >= 0) link.names[g] ?: "" else "", x + w / 2, y + 59, 10f, C.INK, 1, max = w - 6) }
            override fun up(px: Float, py: Float, tap: Boolean) { if (tap) pickMeasure() } }
        for (e in 0..6) wd += object : Wd(L + 3 + (1.6f + e) * cw, sy + 17, if (e == 6) cw * 2 else cw, sh - 19) { private var acc = 0f; private var moved = false; private val span = intArrayOf(49, 0, 33, 200, 2, 1, 1)[e]
            override fun draw() { val v = if (cur < Song.len(p)) Song.get(p, cur, e) else 0; d.text(Song.NAMES[e], x + w / 2, y + 10, 10f, C.INK, 1, max = w - 4)
                if (e == Song.MUTE) { val q = Song.now(p, cur, e); val bw = (w - 8) / 4; for (t in 0..3) d.button(x + 4 + t * bw, y + 19, bw - 3, 30f, arrayOf("SYN", "R1", "R2", "R3")[t], q shr t and 1 == 0 && v != 0, false, 10f, dim = q shr t and 1 == 1); d.text(if (v == 0) "AS BEFORE" else if (q and 15 == 0) "ALL PLAY" else "SOME MUTED", x + w / 2, y + 59, 10f, if (v == 0) C.GREY else C.INK, 1) }
                else { d.well(x + 3, y + 19, w - 6, 30f); if (down) d.frame(x + 3, y + 19, w - 6, 30f, C.ORANGE, 1.6f, 3.4f); d.text(Song.text(e, v), x + w / 2, y + 34, 13f, if (v == 0) 0xFF8C2A2C.toInt() else C.RED, 1, max = w - 14); if (v == 0 && cur < Song.len(p)) d.text(Song.text(e, Song.now(p, cur, e)), x + w / 2, y + 59, 10f, C.GREY, 1, max = w - 4) } }
            fun put(v: Int) { synchronized(link) { Song.set(p, cur, e, v) }; songTouched() }
            override fun press(px: Float, py: Float) { acc = 0f; moved = false }
            override fun drag(px: Float, py: Float, dx: Float, dy: Float) { if (e == Song.MUTE || cur >= Song.len(p)) return; acc += (dx * .5f - dy) * (if (e == Song.BPM) .35f else if (span < 5) span / 40f else span / 130f); val n = acc.toInt(); if (n == 0) return; acc -= n; moved = true; val v = Song.get(p, cur, e).let { if (it == 0) Song.now(p, cur, e) else it }; put(max(v + n * (if (e == Song.BPM) 10 else 1), if (e == Song.MUTE) 128 else if (e == Song.BPM) 200 else 1)) }
            override fun up(px: Float, py: Float, tap: Boolean) { if (!tap || moved) return; if (cur >= Song.len(p)) { say("GIVE THE MEASURE A PATTERN FIRST"); return }; val v = Song.get(p, cur, e)
                if (e == Song.MUTE) { if (py < y + 52) put(128 or (Song.now(p, cur, e) and 15 xor (1 shl ((px - x - 4) / ((w - 8) / 4)).toInt().coerceIn(0, 3)))) else put(if (v == 0) Song.now(p, cur, e) else 0) }
                else if (e == Song.BEAT || e == Song.WAY) put(if (v == 0) 1 else if (v > span) 0 else v + 1) else put(if (v == 0) Song.now(p, cur, e) else 0); host.buzz() } }
        val b = listOf<Triple<() -> String, () -> Boolean, () -> Unit>>(Triple({ "SONG ${(link.status?.songNo ?: 0) + 1} .." }, { false }, { popup = Pop("SONG", 10, link.status?.songNo ?: 0, 5, { "SONG ${it + 1}" }) { if (link.live) { link.songPick(it); cur = 0; songSc = 0f } else say("CONNECT THE FM-1 FIRST") } }),
            Triple({ "PLAY FROM 1" }, { link.status?.song == true && link.status?.loop != true }, { if (!link.live) say("CONNECT THE FM-1 FIRST") else if (Song.len(p) == 0) say("THIS SONG IS EMPTY") else link.songPlay(2) }), Triple({ "LOOP MEASURE" }, { link.status?.loop == true }, { link.status?.let { link.songLoop(!it.loop) } }),
            Triple({ "INSERT" }, { false }, { synchronized(link) { Song.shift(p, cur, true) }; songTouched() }), Triple({ "DELETE" }, { false }, { synchronized(link) { Song.shift(p, cur, false) }; songTouched() }), Triple({ "CLEAR SONG" }, { false }, { popup = Pop("CLEAR THE WHOLE SONG?", 2, -1, 2, { if (it == 0) "YES, CLEAR IT" else "NO" }) { if (it == 0) { synchronized(link) { Song.clear(p) }; cur = 0; songSc = 0f } } }), Triple({ "SAVE SONG" }, { link.status?.songDirty == true }, { if (!link.live) say("CONNECT THE FM-1 TO SAVE") else if (!guarded()) link.songSave() }))
        val bh = (bot - top + 5) / b.size; b.forEachIndexed { i, t -> wd += Btn(W - L - rw, top + i * bh, rw, bh - 5, t.first, t.second, 11f) { t.third() } } }
    private var follow = -1; private var seenCur = -1; private var curAt = 0L
    private fun pickMeasure() { val k = cur; val f = link.fact; val c = Song.pat(p, k); val end = k >= Song.len(p)
        popup = Pop("MEASURE ${k + 1} PLAYS", link.npat + 2, if (end) 1 else if (Song.num(c, f) < 0) 0 else Song.num(c, f) + 2, 4, { if (it == 0) "----  AS BEFORE" else if (it == 1) "THE SONG ENDS HERE" else "${link.nameOf(it - 2)}  ${if (link.used[it - 2]) link.names[it - 2] ?: "" else "-"}" }, { it < 2 || link.used[it - 2] }) { i -> synchronized(link) { Song.setPat(p, k, if (i == 0) 0 else if (i == 1) Song.END else Song.code(i - 2, f)) }; songTouched() } }

    // ------------------------------------------------------------- sound through the phone
    private fun sound(top: Float, bot: Float) { val rw = 150f; wd += Sec(L, top, W - 2 * L - rw - 8, bot - top, "SOUND FROM THE FM-1, OVER THE SAME CABLE")
        wd += object : Wd(L + 6, top + 20, W - 2 * L - rw - 20, bot - top - 26) { override fun draw() { d.well(x - 2, y - 2, w + 4, h + 4); d.rect(x, y, w, h, C.DEEP, 1.6f); val m = y + (h - 32) / 2; d.line(x + 4, m, x + w - 4, m, C.LINE, .8f)
                if (usbIn && (monitoring || recording)) { var px = 0f; var py = 0f; for (i in scope.indices) { val xx = x + 4 + (w - 8) * i / (scope.size - 1); val yy = m - scope[i].coerceIn(-1f, 1f) * (h - 42) / 2; if (i > 0) d.line(px, py, xx, yy, C.ORANGE, 1.8f); px = xx; py = yy } }
                else d.text(if (usbIn) "MONITOR PLAYS THE FM-1 THROUGH THE PHONE, RECORD MAKES A WAV" else "NO SOUND FROM THE FM-1 ON THE CABLE YET", x + w / 2, m, 12f, C.PALE, 1, max = w - 20)
                val n = 48; val sw = (w - 16) / n; for (i in 0 until n) { val on = level > i - 48; d.rect(x + 8 + i * sw, y + h - 24, sw - 1.5f, 9f, if (on) (if (i > 45) C.RED else C.ORANGE) else C.NAVY, 1.5f) }     // a decibel each; red: the last two
                for (q in intArrayOf(-48, -36, -24, -18, -12, -6, 0)) d.text("$q", (x + 8 + (q + 48) * sw).coerceAtMost(x + w - 12), y + h - 8, 9f, C.PALE, if (q == -48) 0 else 1) } }
        val bx = W - L - rw; wd += Btn(bx, top, rw, 58f, { "MONITOR" }, { monitoring }, 14f) { host.monitor(!monitoring) }
        wd += Btn(bx, top + 66, rw, 58f, { if (recording) "STOP  %d:%02d".format(recSecs / 60, recSecs % 60) else "RECORD" }, { recording }, 14f) { host.record(!recording) }
        wd += object : Wd(bx, top + 132, rw, bot - top - 132) { override fun draw() { val s = soundNote.split("\n"); s.forEachIndexed { i, t -> d.text(t, x + 4, y + 8 + i * 14, 11f, C.PALE, max = w - 6) } } } }

    // ------------------------------------------------------------- transport, tracks, Scene and the sixteen keys
    private fun bottom() { val by = 302f; val bh = 34f; var bx = L; val sw = max(150f, W * .2f); val k = (W - 2 * L - sw - 10) / 12.2f
        fun b(w: Float, f: (Float, Float) -> Wd) { wd += f(bx, w * k - 5); bx += w * k }
        b(1.35f) { a, w -> Btn(a, by, w, bh, { if (link.status?.playing == true) "STOP" else "PLAY" }, { link.status?.let { it.playing && it.step and 3 < 2 } == true }, 13f) { playStop() } }
        b(.85f) { a, w -> Btn(a, by, w, bh, "TOP") { if (tab == Tab.SONG && !link.old) link.songPlay(2) else link.play(3) } }
        b(.85f) { a, w -> Btn(a, by, w, bh, "REC", { link.status?.rec == true }) { link.status?.let { link.rec(!it.rec) } } }
        bx += 5
        for (t in 0..3) b(1.05f) { a, w -> Btn(a, by, w, bh, { TRK[t] }, { track == t }, dim = { u8(O.MUTE) shr t and 1 == 1 }, long = { byte(O.MUTE, u8(O.MUTE) xor (1 shl t)); say(TRK[t] + if (u8(O.MUTE) shr t and 1 == 1) " MUTED" else " ON") }) { pickTrack(t); if (tab == Tab.STEPS) build() } }
        bx += 5
        b(1.1f) { a, w -> Btn(a, by, w, bh, { arrayOf("STEPS", "KEYS", "SELECT", "TRANSP")[mode] }, { mode > 0 }) { if (mode == 3) link.transpose(0); mode = (mode + 1) % (if (link.old) 2 else 4); say(arrayOf("THE PADS ARE STEPS", "THE PADS PLAY NOTES", "PATTERN SELECT: EACH TAP ADDS A PATTERN; HOLD A PAD TO GIVE IT ANOTHER", "TRANSPOSE: THE PATTERN IN ANOTHER KEY AS IT PLAYS")[mode]) } }
        b(.72f) { a, w -> Btn(a, by, w, bh, { "OCT -" }, { oct < 0 }) { oct = max(-4, oct - 1); say("OCTAVE $oct") } }
        b(.72f) { a, w -> Btn(a, by, w, bh, { "OCT +" }, { oct > 0 }) { oct = min(4, oct + 1); say("OCTAVE $oct") } }
        for ((i, n) in intArrayOf(1, 2, 4).withIndex()) b(.75f) { a, w -> Btn(a, by, w, bh, { "ROLL " + arrayOf("LO", "MID", "HI")[i] }, { link.status?.roll.let { it == n || it == 3 && i == 1 } }, 9.5f, dn = { link.roll(n) }, rel = { link.roll(0) }) }
        // the Scene: from one sound to the other
        wd += object : Wd(W - L - sw, by - 2, sw, bh + 4) { private var loc = -1; private var side = 0
            override fun draw() { val v = if (loc >= 0) loc else u8(O.SCENE); val a = x + 30; val b = x + w - 30; val m = y + h / 2; d.button(x, y + 2, 24f, h - 4, "S1", v == 0, down && side == 1); d.button(x + w - 24, y + 2, 24f, h - 4, "S2", v == 127, down && side == 2)
                val kx = a + 7 + (b - a - 14) * v / 127; d.slider(a, b, m, kx, kx - a - 2, down && side == 0) }
            fun put(px: Float) { val a = x + 37; val b = x + w - 37; val v = ((px - a) / (b - a) * 127).roundToInt().coerceIn(0, 127); if (v != loc) { loc = v; link.scene(v) } }
            override fun press(px: Float, py: Float) { side = if (px < x + 27) 1 else if (px > x + w - 27) 2 else 0; if (side == 0) put(px) }
            override fun drag(px: Float, py: Float, dx: Float, dy: Float) { if (side == 0) put(px) }
            override fun up(px: Float, py: Float, tap: Boolean) { if (side > 0 && tap) link.scene(if (side == 1) 0 else 127); loc = -1; side = 0 }
            override fun hold(): Boolean { if (side == 0) return false; link.sceneStore(side - 1); say("STORED AS SCENE $side"); return true } }
        val py = 347.5f; val ph = 41f; val gg = 7f; val pw = (W - 2 * L + 4 - 3 * gg) / 16
        wd += object : Wd(L, 338f, W - 2 * L, 60f) { override fun has(px: Float, py: Float) = false; override fun draw() { val s = link.status; val n = if (mode < 2) u8(O.BEAT) else 0      // the running light over them, the beats under them
            for (i in 0 until n) d.lamp(x + i * pw + i / 4 * gg + pw / 2 - 2, 342.4f, s?.playing == true && s.step == i); for (g in 0..3) d.rect(x + g * (4 * pw + gg) + 1, 391.6f, 4 * pw - 6, 1.8f, C.INK) } }
        for (i in 0..15) wd += object : Wd(L + i * pw + i / 4 * gg, py, pw - 4, ph) { private var note = -1; private var ch = 0
            private fun loc() = (5 + i + 12 * oct).let { if (it in 0 until O.NKEY) it else -1 }
            private fun semi() = i - 5 + 12 * oct
            override fun draw() { val s = link.status
                if (mode == 2) { val l = loc(); val n = if (l < 0) -1 else Song.num(u8(O.KEYS + l), link.fact); val c = n >= 0 && s?.pat == n; val nx = n >= 0 && !c && s?.want == n; d.pad(x, y, w, h, if (c) 1f else if (nx) .3f else 0f, false, false, down); if (n < 0) return
                    d.wide(link.nameOf(n), x + 5f, y + 10.2f, 7.4f, C.INK, 0, max = w - 10); d.text(link.names[n] ?: "", x + w / 2, y + 26.2f, 9f, C.INK, 1, max = w - 15); return }
                if (mode == 3) { val e = semi(); val c = (s?.pitch ?: 0) == e; d.pad(x, y, w, h, if (c) 1f else 0f, false, false, down); if (e in -24..24) d.wide(Prm.signed(e), x + 5f, y + 10.2f, 9f, C.INK, 0, max = w - 10); return }
                val dark = keys && track == 0 && (i % 12) in intArrayOf(1, 3, 6, 8, 10); val o = !keys && on(track, i) && i < u8(O.BEAT); val here = s?.playing == true && s.step == i
                d.pad(x, y, w, h, if (o) .35f + u8(O.seq(track, O.Q_VEL, i)) / 196f else if (keys && down) .8f else 0f, here && !keys, dark, down); if (!keys && i >= u8(O.BEAT)) return
                val col = if (dark) C.WHITE else C.INK; val yy = y + (if (down) 2f else 0f)
                if (keys) { if (track == 0) d.wide(T.note(n()), x + 6.5f, yy + (if (dark) 12.5f else 10.2f), 8.2f, col, 0, max = w - 12) else d.text(T.DRUM[n().coerceIn(0, 120)], x + 5f, yy + 10.2f, 9.6f, col, 0, max = w - 9) }
                else d.wide("${i + 1}", x + 5f, yy + 10.2f, 9.4f, col) }
            fun n() = ((if (track == 0) 48 else 36 + (track - 1) * 16) + i + 12 * oct).coerceIn(0, if (track == 0) 127 else 120)
            override fun hold(): Boolean { if (mode != 2) return false; val l = loc(); if (l < 0) return false; pickPattern("THIS PAD SELECTS", Song.num(u8(O.KEYS + l), link.fact)) { byte(O.KEYS + l, Song.code(it, link.fact)) }; return true }
            override fun press(px: Float, py: Float) { if (mode == 3) { if (semi() in -24..24) link.transpose(semi()) } else if (mode == 2) {} else if (keys) { note = n(); ch = max(0, channel(track)); link.midi(0x90 or ch, note, (50 + 77 * ((py - y) / h).coerceIn(0f, 1f)).toInt()) } else if (i < u8(O.BEAT)) toggle(track, i) }
            override fun up(px: Float, py: Float, tap: Boolean) { if (note >= 0) { link.midi(0x80 or ch, note, 0); note = -1 }; if (mode == 2 && tap) { val l = loc(); val n = if (l < 0) -1 else Song.num(u8(O.KEYS + l), link.fact); if (n >= 0) { if (link.connected) link.psel(n) else say("CONNECT THE FM-1 FIRST"); host.buzz() } } } } }

    // ------------------------------------------------------------- drawing and fingers
    override fun onDraw(c: Canvas) { d.c = c; c.drawColor(C.SIL2); c.save(); c.translate(paddingLeft.toFloat(), 0f); c.scale(u, u); c.translate(0f, vy); link.status?.let { if (it.track != track && link0() - trkAt > 400) { track = it.track; trkAt = link0(); if (tab == Tab.STEPS) post { build() } } }
        val e = paddingLeft / u + 2; val f = max(vy, 0f) + 2; d.px = u; d.grad(-e, -f, W + 2 * e, 400 + 2 * f, 0xFFE2E6ED.toInt(), 0xFFB4BCCA.toInt()); d.grain(-e, -f, W + 2 * e, 400 + 2 * f, 0f, u, 105)
        d.grad(3.6f, 3.4f, W - 7.2f, 291.4f, 0xFF7F8A9A.toInt(), 0xFFF4F6F9.toInt(), 9.4f); d.grad(4.8f, 4.6f, W - 9.6f, 288.8f, 0xFF39424D.toInt(), 0xFF8893A2.toInt(), 8.6f); d.grad(6f, 6f, W - 12, 286f, C.NAVY, C.NAVY2, 8f); d.grain(6f, 6f, W - 12, 286f, 8f, u, 95)      // the navy plate let into the body
        synchronized(link) { for (w in wd) w.draw(); popup?.draw() }
        c.restore(); val t = link0(); if (t - shownAt < 1600 || t - msgAt < 3600) postInvalidateDelayed(200) }
    private var trkAt = 0L
    private class Finger(val w: Panel.Wd, var x: Float, var y: Float, val x0: Float, val y0: Float, val t: Long) { var moved = false; var held = false }
    private val fing = HashMap<Int, Finger>()
    private fun down(id: Int, x: Float, y: Float) { val w = popup ?: wd.lastOrNull { it.has(x, y) } ?: return; if (fing.values.any { it.w === w }) return; val f = Finger(w, x, y, x, y, link0()); fing[id] = f; w.down = true; w.press(x, y)
        postDelayed({ if (fing[id] === f && !f.moved && !f.held) { if (w.hold()) { f.held = true; host.buzz(); invalidate() } } }, 480) }
    private fun move(id: Int, x: Float, y: Float) { val f = fing[id] ?: return; if (f.held) return; if (!f.moved && hypot(x - f.x0, y - f.y0) < 4) return; if (!f.moved) { f.moved = true; f.x = x; f.y = y }; val dx = x - f.x; val dy = y - f.y; f.x = x; f.y = y; f.w.drag(x, y, dx, dy) }
    private fun up(id: Int, x: Float, y: Float, ok: Boolean) { val f = fing.remove(id) ?: return; f.w.down = false; f.w.up(x, y, ok && !f.held && hypot(x - f.x0, y - f.y0) < 14) }
    private fun ux(x: Float) = (x - paddingLeft) / u
    private fun uy(y: Float) = y / u - vy
    override fun onTouchEvent(e: MotionEvent): Boolean { val i = e.actionIndex
        when (e.actionMasked) { MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> down(e.getPointerId(i), ux(e.getX(i)), uy(e.getY(i)))
            MotionEvent.ACTION_MOVE -> for (k in 0 until e.pointerCount) move(e.getPointerId(k), ux(e.getX(k)), uy(e.getY(k)))
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> up(e.getPointerId(i), ux(e.getX(i)), uy(e.getY(i)), true)
            MotionEvent.ACTION_CANCEL -> fing.keys.toList().forEach { up(it, -1f, -1f, false) } }
        invalidate(); return true }
    fun back(): Boolean { if (popup != null) { popup = null; invalidate(); return true }; if (tab != Tab.PANEL) { tab = Tab.PANEL; return true }; return false }

    companion object { const val SET_LEAD = 3; const val SET_ROLL = 4; const val SET_PROT = 5; const val SET_CLK = 6; const val SET_MCTL = 7; const val SET_CC = 8; const val SET_NOTES = 9; const val SET_CH = 10; const val SET_USB = 14
        val TRK = arrayOf("SYNTH", "RHY 1", "RHY 2", "RHY 3"); val WHAT = arrayOf("WHOLE PATTERN", "VOICE", "SYNTH STEPS", "RHYTHM", "RHYTHM 1", "RHYTHM 2", "RHYTHM 3"); private val MASK = intArrayOf(0, 1, 2, 28, 4, 8, 16)
        /** the Free EG's own number for a panel parameter */
        val FEG_OF: Map<Int, Int> = mapOf(0x33 to 43, 0x34 to 44, 0x35 to 45, 0x14 to 14, 0x10 to 10, 0x2C to 36, 0x07 to 4, 0x3A to 49, 0x3B to 50, 0x3C to 51, 0x3D to 52, 0x2D to 37, 0x2E to 38, 0x2F to 39, 0x30 to 40, 0x76 to 57, 0x03 to 1, 0x04 to 2, 0x37 to 46, 0x40 to 55, 0x3F to 54, 0x0A to 6, 0x09 to 5, 0x0C to 7, 0x41 to 56, 0x39 to 48, 0x1E to 24, 0x27 to 32, 0x0D to 8, 0x77 to 58,
            0x17 to 17, 0x1A to 20, 0x1B to 21, 0x1C to 22, 0x18 to 18, 0x19 to 19, 0x1D to 23, 0x20 to 25, 0x23 to 28, 0x24 to 29, 0x25 to 30, 0x21 to 26, 0x22 to 27, 0x26 to 31, 0x0F to 9, 0x11 to 11, 0x12 to 12, 0x15 to 15, 0x16 to 16, 0x79 to 59, 0x29 to 33, 0x2A to 34, 0x2B to 35, 0x32 to 42, 0x31 to 41, 0x38 to 47, 0x3E to 53, 0x13 to 13).entries.associate { el(it.key) to it.value } + mapOf(O.BAL to 60, O.FXP to 61, O.PART + 2 to 62, O.PART + 1 to 63, O.PART to 64) }
}
