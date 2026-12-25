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
        val version get() = b[14].toInt(); val whole get() = b.size >= 41 && version >= 3       // 0.3 or later: Songs, Pattern Select, copying
        private fun x(i: Int) = if (whole) b[i].toInt() else 0
        val song get() = x(28) and 1 != 0; val loop get() = x(28) and 2 != 0; val songDirty get() = x(28) and 4 != 0; val songNo get() = x(29); val meas get() = if (whole) w(30) else 0; val cursor get() = if (whole) w(32) else 0
        val queue get() = x(34); val queued get() = if (whole) w(35) else 0; val pitch get() = if (whole) b[37].toInt() - 64 else 0; val lead get() = x(38); val metro get() = x(39); val fact get() = if (whole) b[40].toInt() else 24
        val saves get() = b[15].toInt(); val sum get() = w(25); val cpu get() = b[27].toInt()
        /** the pattern the synth's voice was taken from, -1 its own; the Utility and MIDI setup, by the FM-1's own numbers 4.. */
        val voice get() = if (b.size >= 43 && whole) w(41).let { if (it == O.NONE) -1 else it } else -1
        fun set(i: Int) = if (b.size > 39 + i && whole) b[39 + i].toInt() else 0
        fun knob(i: Int) = w(17 + 2 * i)
        private fun w(i: Int) = b[i].toInt() shl 7 or b[i + 1].toInt()
    }

    val pat = Pattern.blank().copyOf(O.MEM).also { Song.clear(it); for (i in 0 until O.NKEY) it[O.KEYS + i] = ((i + 31) % 36 + 1).toByte() }     // what the panel shows and edits: the pattern, the Song, Pattern Select's keys
    private val theirs = pat.copyOf()         // what the FM-1 is known to have
    var orig = pat.copyOf(); private set      // the pattern as it was loaded
    @Volatile var status: Status? = null; private set
    /** the pattern last seen, until the FM-1 is on the cable */
    @Synchronized fun seen(d: ByteArray) { if (d.size >= O.SIZE) { d.copyInto(pat, 0, 0, O.SIZE); orig = pat.copyOf() } }
    val names = arrayOfNulls<String>(NPAT); val used = BooleanArray(NPAT)
    val fact get() = status?.fact ?: 64; val nuser get() = if ((status?.version ?: 4) < 4) 128 else 36; val npat get() = minOf(fact + nuser, NPAT); val old get() = status?.whole == false     // the FM-1 has an earlier APM-5
    private val mem get() = if (old) O.SIZE else O.MEM
    fun nameOf(n: Int) = Pattern.patName(n, fact)
    var connected = false; private set        // the FM-1 has answered
    var onChange: () -> Unit = {}
    private var lastRx = 0L; private var lastHello = 0L; private var hellos = 0
    private var takeOrig = true; private var synced = false
    private val out = ArrayDeque<ByteArray>()  // commands waiting their turn
    private var sent = 0; private var acked = 0; private var ackAt = 0L; private var nameAt = NPAT; private var nameAsked = 0L
    val live get() = connected && synced
    val named get() = nameAt >= npat          // it has said which user patterns are in use

    @Synchronized fun open() { drop(); connected = false; synced = false; status = null; out.clear(); sent = 0; acked = 0; hello() }
    @Synchronized fun close() { drop(); connected = false; synced = false; status = null; out.clear() }
    private fun drop() { val j = job; job = null; j?.end?.invoke(null) }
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
    /** Copy Voice, Copy Sequence, the rhythm: out of pattern n into this one */
    fun take(n: Int, what: Int) = cmd(0x1F, n shr 7, n and 127, what)
    fun songPlay(how: Int) = cmd(0x20, how)
    fun songPick(n: Int) = cmd(0x21, n)
    fun songAt(k: Int) = cmd(0x22, k shr 7, k and 127)
    fun songSave() = cmd(0x23)
    fun songLoop(on: Boolean) = cmd(0x24, if (on) 1 else 0)
    fun psel(n: Int) = cmd(0x25, n shr 7, n and 127)
    fun pselClear() = cmd(0x26)
    fun lead(n: Int) = cmd(0x28, n)
    fun half(dbl: Boolean) = cmd(0x29, if (dbl) 1 else 0)
    fun transpose(n: Int) = cmd(0x2A, n + 64)
    fun setup(i: Int, v: Int) = cmd(0x2E, i, v)

    // --- everything saved, out of the FM-1 and back into it: slots 0.. the user's patterns (36; 128 before 0.4), 128..137 the Songs
    private class Job(val slots: List<Int>, val data: Map<Int, ByteArray>?, val end: (Map<Int, ByteArray>?) -> Unit) { var k = 0; var at = 0; var wait = 0L; var tries = 0; val got = LinkedHashMap<Int, ByteArray>(); var buf = ByteArray(0) }
    private var job: Job? = null
    /** how far, in percent; -1 nothing of the kind going on */
    val progress get() = job?.let { it.k * 100 / it.slots.size.coerceAtLeast(1) } ?: -1
    @Synchronized fun readAll(end: (Map<Int, ByteArray>?) -> Unit) { if (job == null && live && !old) job = Job((0 until nuser).filter { used[fact + it] } + (128..137), null, end) }
    /** the ones that got there come back; fewer than asked for when the FM-1 refuses */
    @Synchronized fun writeAll(m: Map<Int, ByteArray>, end: (Map<Int, ByteArray>?) -> Unit) { if (job == null && live && !old && m.isNotEmpty()) job = Job(m.keys.toList(), m, end) }
    private fun work(t: Long) { val j = job ?: return
        if (j.k >= j.slots.size) { job = null; if (j.data != null) nameAt = 0; j.end(j.got); onChange(); return }
        if (j.wait != 0L) { if (t - j.wait < 1500) return; if (++j.tries > 3) { job = null; j.end(null); onChange(); return }; j.wait = 0; j.at = 0; j.buf = ByteArray(0) }     // no answer: once more
        val n = j.slots[j.k]
        if (j.data == null) { if (room()) { tx(0x2B, n shr 7, n and 127); j.wait = t }; return }
        val d = j.data[n]!!; while (j.at < d.size && room()) { val c = minOf(80, d.size - j.at); raw(frame(0x2C, intArrayOf(j.at shr 7, j.at and 127) + pairs(d, j.at, c))); j.at += c }
        if (j.at >= d.size && room()) { tx(0x2D, n shr 7, n and 127); j.wait = t } }
    private fun slotIn(f: ByteArray) { val j = job ?: return; if (j.data != null || j.k >= j.slots.size || f.size < 8) return; val n = f[4].toInt() shl 7 or f[5].toInt(); val at = f[6].toInt() shl 7 or f[7].toInt(); if (n != j.slots[j.k]) return
        if (at != j.buf.size) return; j.wait = now(); j.buf += ByteArray((f.size - 8) / 2) { (f[8 + 2 * it].toInt() shl 7 or f[9 + 2 * it].toInt()).toByte() }
        if (f.size == 8 || j.buf.size >= slotSize(n)) { if (f.size > 8) j.got[n] = j.buf; j.buf = ByteArray(0); j.k++; j.wait = 0; j.tries = 0 } }
    private fun slotOut(n: Int, ok: Boolean) { val j = job ?: return; val d = j.data ?: return; if (j.k >= j.slots.size || n != j.slots[j.k]) return; if (ok) j.got[n] = d[n]!!; j.k++; j.at = 0; j.wait = 0; j.tries = 0 }
    /** the Scene: worked out on both sides alike, so only its position goes over */
    @Synchronized fun scene(x: Int) { val was = pat.copyOf(); Pattern.morph(pat, x); if (!connected) return
        for (i in 0 until O.FEG) if (pat[i] != was[i]) theirs[i] = pat[i]
        if (out.lastOrNull()?.get(4)?.toInt() == 0x1B) out.removeLast(); out.addLast(frame(0x1B, intArrayOf(x))) }
    @Synchronized fun sceneStore(n: Int) { Pattern.scene(pat, n); pat[O.SCENE] = (if (n == 1) 127 else 0).toByte(); cmd(0x1C, n) }
    /** Called every few milliseconds: changed bytes out, as fast as the FM-1 takes them and no faster. */
    @Synchronized fun tick() {
        val t = now()
        if (!connected) { if (t - lastHello > 700 && hellos < 100000) hello(); return }
        if (t - lastRx > 2500) { drop(); connected = false; synced = false; status = null; onChange(); return }
        if (acked != sent && t - ackAt > 600) { acked = sent }
        while (out.isNotEmpty() && room()) {
            if (synced && out.first()[4].toInt().let { it == 0x13 || it == 0x1C || it == 0x1F || it == 0x20 || it == 0x23 } && pending()) { flush(); if (pending()) break; continue }   // what is to be kept, there first
            raw(out.removeFirst()) }
        if (synced && out.isEmpty()) flush()
        if (synced && out.isEmpty()) work(t)
        if (nameAt < npat && t - nameAsked > 30 && out.isEmpty() && synced && room()) { nameAsked = t; tx(0x18, nameAt shr 7, nameAt and 127, 8); nameAt += 8 }
    }
    private var odd = 0
    private fun sum(): Int { var x = 7; for (i in 4 until mem) x = x * 31 + (theirs[i].toInt() and 255); return x and 0x3FFF }
    private fun room() = (sent - acked and 127) < 12
    private fun pending(): Boolean { for (i in 4 until mem) if (pat[i] != theirs[i]) return true; return false }
    private fun flush() { var i = 4; val end = mem
        while (i < end) { if (pat[i] == theirs[i]) { i++; continue }
            if (!room()) return
            var k = i; while (k + 1 < end && k + 1 != O.SIZE && k + 1 != O.KEYS && k + 1 - i < 48 && (pat[k + 1] != theirs[k + 1] || (k + 2 < end && pat[k + 2] != theirs[k + 2]))) k++
            if (two(i - 1) && pat[i - 1] == theirs[i - 1]) i--      // both halves of a two-byte value together
            else if (two(k) && k + 1 < end) k++
            val v = IntArray(2 + 2 * (k + 1 - i)); v[0] = i shr 7; v[1] = i and 127
            for (j in i..k) { val x = pat[j].toInt() and 255; v[2 + 2 * (j - i)] = x shr 7; v[3 + 2 * (j - i)] = x and 127; theirs[j] = pat[j] }
            raw(frame(0x17, v)); i = k + 1 } }
    private fun two(o: Int) = o == O.BPM || o == O.GATE || o == O.FXT || o - O.EL in TWO || (o in O.SONG until O.KEYS && (o - O.SONG) % 7 == 2)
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
                if (!connected) { connected = true; if (o == null || o.fact != s.fact) { names.fill(null); used.fill(false); nameAt = 0 }; onChange() }
                if (o != null && (o.pat != s.pat || o.dirty && !s.dirty)) takeOrig = true
                if (o != null && o.saves != s.saves && s.pat < npat) { names[s.pat] = Pattern.name(pat); used[s.pat] = true }
                if (s.synced && !synced) { synced = true; takeOrig = true }
                if (takeOrig && s.synced) { orig = theirs.copyOf(); takeOrig = false }
                if (s.synced && synced && out.isEmpty() && sent == acked && !pending() && s.sum != sum()) { if (++odd > 2) { odd = 0; tx(0x1E) } } else odd = 0
                onChange() }
            2 -> { val at = f[4].toInt() shl 7 or f[5].toInt(); for (i in 0 until f[6].toInt()) { val k = 7 + 11 * i; if (at + i >= npat || k + 11 > f.size) break; used[at + i] = f[k].toInt() != 0; names[at + i] = String(f, k + 1, 10, Charsets.US_ASCII).trimEnd() }; onChange() }
            3 -> { acked = f[4].toInt(); ackAt = t }
            5 -> { slotIn(f); if (job != null) onChange() }
            6 -> { slotOut(f[4].toInt() shl 7 or f[5].toInt(), f[6].toInt() == 1); onChange() }
            4 -> { var o = f[4].toInt() shl 7 or f[5].toInt(); var i = 6
                while (i + 1 < f.size && o < O.MEM) { val v = (f[i].toInt() shl 7 or f[i + 1].toInt()).toByte(); val mine = synced && pat[o] != theirs[o]; theirs[o] = v; if (!mine) pat[o] = v; o++; i += 2 }
                onChange() }
        }
    }
    companion object { const val NPAT = 254; fun slotSize(n: Int) = if (n < 128) O.SIZE else 4 + O.KEYS - O.SONG
        /** bytes as they go over: each its top bit, then the other seven */
        fun pairs(d: ByteArray, at: Int, n: Int) = IntArray(2 * n) { val v = d[at + it / 2].toInt() and 255; if (it and 1 == 0) v shr 7 else v and 127 }
        val TWO = setOf(0x0A, 0x0D, 0x1E, 0x27, 0x35) }
}
