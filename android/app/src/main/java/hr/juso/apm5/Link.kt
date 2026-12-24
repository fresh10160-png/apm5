// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

/**
 * The phone's half of the link: F0 7D 41 50 cmd .. F7. Both sides hold the whole pattern and send only what changes.
 * No Android in here, so the tests run it against the FM-1's own firmware in the simulator.
 */
class Link(private val send: (ByteArray) -> Unit, private val now: () -> Long) {
    class Status(val b: ByteArray) {
        val playing get() = b[0].toInt() and 1 != 0; val rec get() = b[0].toInt() and 2 != 0; val dirty get() = b[0].toInt() and 4 != 0
        val ext get() = b[0].toInt() and 8 != 0; val synced get() = b[0].toInt() and 16 != 0; val quiet get() = b[0].toInt() and 32 != 0
        val step get() = b[1].toInt(); val pat get() = w(2); val want get() = w(4); val bpm10 get() = w(6); val track get() = b[8].toInt() and 3
        val steps get() = b[9].toInt() == 127; val fegRec get() = b[10].toInt(); val voices get() = b[11].toInt(); val roll get() = b[12].toInt(); val bar get() = b[13].toInt()
        val version get() = b[14].toInt(); val saves get() = b[15].toInt(); val sum get() = w(25); val cpu get() = b[27].toInt()
        fun knob(i: Int) = w(17 + 2 * i)
        private fun w(i: Int) = b[i].toInt() shl 7 or b[i + 1].toInt()
    }

    val pat = Pattern.blank()                 // what the panel shows and edits
    private val theirs = pat.copyOf()         // what the FM-1 is known to have
    var orig = pat.copyOf(); private set      // the pattern as it was loaded
    @Volatile var status: Status? = null; private set
    val names = arrayOfNulls<String>(NPAT); val used = BooleanArray(NPAT)
    var connected = false; private set        // the FM-1 has answered
    var onChange: () -> Unit = {}
    private var lastRx = 0L; private var lastHello = 0L; private var hellos = 0
    private var takeOrig = true; private var synced = false
    private val out = ArrayDeque<ByteArray>()  // commands waiting their turn
    private var sent = 0; private var acked = 0; private var ackAt = 0L; private var nameAt = NPAT; private var nameAsked = 0L
    val live get() = connected && synced

    @Synchronized fun open() { connected = false; synced = false; status = null; out.clear(); sent = 0; acked = 0; hello() }
    @Synchronized fun close() { connected = false; synced = false; status = null; out.clear() }
    private fun hello() { lastHello = now(); hellos++; sent = 0; acked = 0; tx(0x10); nameAt = 0 }

    @Synchronized fun cmd(c: Int, vararg v: Int) { if (connected) out.addLast(frame(c, v)) }
    fun midi(a: Int, b: Int, c: Int) { if (connected) send(byteArrayOf(a.toByte(), b.toByte(), c.toByte())) }
    fun play(on: Int) = cmd(0x11, on)
    fun select(n: Int) { cmd(0x12, n shr 7, n and 127) }
    fun save(slot: Int) { cmd(0x13, slot shr 7, slot and 127) }
    fun roll(n: Int) = cmd(0x14, n)
    fun rec(on: Boolean) = cmd(0x15, if (on) 1 else 0)
    fun fegRec(mask: Int) = cmd(0x16, mask)
    fun follow(o: Int) = cmd(0x19, o shr 7, o and 127)
    fun track(t: Int) = cmd(0x1A, t)
    fun reload() = cmd(0x1D)
    /** the Scene: worked out on both sides alike, so only its position goes over */
    @Synchronized fun scene(x: Int) { val was = pat.copyOf(); Pattern.morph(pat, x); if (!connected) return
        for (i in 0 until O.FEG) if (pat[i] != was[i]) theirs[i] = pat[i]
        if (out.lastOrNull()?.get(4)?.toInt() == 0x1B) out.removeLast(); out.addLast(frame(0x1B, intArrayOf(x))) }
    @Synchronized fun sceneStore(n: Int) { Pattern.scene(pat, n); pat[O.SCENE] = (if (n == 1) 127 else 0).toByte(); cmd(0x1C, n) }
    /** Called every few milliseconds: changed bytes out, as fast as the FM-1 takes them and no faster. */
    @Synchronized fun tick() {
        val t = now()
        if (!connected) { if (t - lastHello > 700 && hellos < 100000) hello(); return }
        if (t - lastRx > 2500) { connected = false; synced = false; status = null; onChange(); return }
        if (acked != sent && t - ackAt > 600) { acked = sent }
        while (out.isNotEmpty() && room()) {
            if (synced && out.first()[4].toInt().let { it == 0x13 || it == 0x1C } && pending()) { flush(); if (pending()) break; continue }   // what is to be kept, there first
            raw(out.removeFirst()) }
        if (synced && out.isEmpty()) flush()
        if (nameAt < NPAT && t - nameAsked > 30 && out.isEmpty() && synced && room()) { nameAsked = t; tx(0x18, nameAt shr 7, nameAt and 127, 8); nameAt += 8 }
    }
    private var odd = 0
    private fun sum(): Int { var x = 7; for (i in 4 until O.SIZE) x = x * 31 + (theirs[i].toInt() and 255); return x and 0x3FFF }
    private fun room() = (sent - acked and 127) < 12
    private fun pending(): Boolean { for (i in 4 until O.SIZE) if (pat[i] != theirs[i]) return true; return false }
    private fun flush() { var i = 4
        while (i < O.SIZE) { if (pat[i] == theirs[i]) { i++; continue }
            if (!room()) return
            var k = i; while (k + 1 < O.SIZE && k + 1 - i < 48 && (pat[k + 1] != theirs[k + 1] || (k + 2 < O.SIZE && pat[k + 2] != theirs[k + 2]))) k++
            if (two(i - 1) && pat[i - 1] == theirs[i - 1]) i--      // both halves of a two-byte value together
            else if (two(k) && k + 1 < O.SIZE) k++
            val v = IntArray(2 + 2 * (k + 1 - i)); v[0] = i shr 7; v[1] = i and 127
            for (j in i..k) { val x = pat[j].toInt() and 255; v[2 + 2 * (j - i)] = x shr 7; v[3 + 2 * (j - i)] = x and 127; theirs[j] = pat[j] }
            raw(frame(0x17, v)); i = k + 1 } }
    private fun two(o: Int) = o == O.BPM || o == O.GATE || o == O.FXT || o - O.EL in TWO
    private fun frame(c: Int, v: IntArray) = ByteArray(6 + v.size).also { it[0] = 0xF0.toByte(); it[1] = 0x7D; it[2] = 0x41; it[3] = 0x50; it[4] = c.toByte(); v.forEachIndexed { i, x -> it[5 + i] = (x and 127).toByte() }; it[it.size - 1] = 0xF7.toByte() }
    private fun tx(c: Int, vararg v: Int) = raw(frame(c, v))
    private fun raw(f: ByteArray) { if (sent == acked) ackAt = now(); sent = sent + 1 and 127; send(f) }

    // --- in: any bytes, frames cut anywhere, realtime bytes inside
    private val buf = ByteArray(8192); private var n = -1
    var onSysex: ((ByteArray) -> Unit)? = null
    fun receive(d: ByteArray, off: Int = 0, cnt: Int = d.size) {
        for (i in off until off + cnt) { val b = d[i].toInt() and 255
            when { b == 0xF0 -> n = 0; b == 0xF7 -> { if (n > 0) got(buf.copyOf(n)); n = -1 }; b >= 0xF8 -> {}; b >= 0x80 -> n = -1; n in 0 until buf.size -> buf[n++] = b.toByte() } } }
    @Synchronized private fun got(f: ByteArray) {
        if (f.size < 4 || f[0].toInt() != 0x7D || f[1].toInt() != 0x41 || f[2].toInt() != 0x50) { onSysex?.invoke(f); return }
        val t = now(); lastRx = t
        when (f[3].toInt()) {
            1 -> if (f.size >= 32) { val s = Status(f.copyOfRange(4, f.size)); val o = status; status = s
                if (!connected) { connected = true; onChange() }
                if (o != null && (o.pat != s.pat || o.dirty && !s.dirty)) takeOrig = true
                if (o != null && o.saves != s.saves && s.pat < NPAT) { names[s.pat] = Pattern.name(pat); used[s.pat] = true }
                if (s.synced && !synced) { synced = true; takeOrig = true }
                if (takeOrig && s.synced) { orig = theirs.copyOf(); takeOrig = false }
                if (s.synced && synced && out.isEmpty() && sent == acked && !pending() && s.sum != sum()) { if (++odd > 2) { odd = 0; tx(0x1E) } } else odd = 0
                onChange() }
            2 -> { val at = f[4].toInt() shl 7 or f[5].toInt(); for (i in 0 until f[6].toInt()) { val k = 7 + 11 * i; if (at + i >= NPAT || k + 11 > f.size) break; used[at + i] = f[k].toInt() != 0; names[at + i] = String(f, k + 1, 10, Charsets.US_ASCII).trimEnd() }; onChange() }
            3 -> { acked = f[4].toInt(); ackAt = t }
            4 -> { var o = f[4].toInt() shl 7 or f[5].toInt(); var i = 6
                while (i + 1 < f.size && o < O.SIZE) { val v = (f[i].toInt() shl 7 or f[i + 1].toInt()).toByte(); val mine = synced && pat[o] != theirs[o]; theirs[o] = v; if (!mine) pat[o] = v; o++; i += 2 }
                onChange() }
        }
    }
    companion object { const val NPAT = 152; val TWO = setOf(0x0A, 0x0D, 0x1E, 0x27, 0x35) }
}
