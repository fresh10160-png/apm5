// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

/**
 * Sounds from files the player has: SysEx dumps (.syx) or MIDI files holding them (.mid), of the AN200 (user patterns, the
 * current pattern) or the AN1x (voices); and this pattern written as the AN200's own dump, for any editor that reads it.
 */
object Files {
    class Item(val name: String, val kind: String, val put: (ByteArray) -> Unit)

    /** every F0..F7 in the file, F0 left out; a MIDI file's too, where a length comes after F0 */
    fun frames(d: ByteArray): List<ByteArray> { val out = ArrayList<ByteArray>(); var i = 0
        val mid = d.size > 14 && String(d, 0, 4, Charsets.ISO_8859_1) == "MThd"
        while (i < d.size) { if (d[i].toInt() and 255 != 0xF0) { i++; continue }
            var k = i + 1
            if (mid) { var len = 0; var c = 0; do { if (k >= d.size) return out; val b = d[k++].toInt() and 255; len = len shl 7 or (b and 127); c++ } while (b and 128 != 0 && c < 4)
                if (len in 2..(d.size - k) && d[k + len - 1].toInt() and 255 == 0xF7) { out += d.copyOfRange(k, k + len - 1); i = k + len } else i++ }
            else { while (k < d.size && d[k].toInt() and 128 == 0) k++; if (k < d.size && d[k].toInt() and 255 == 0xF7) out += d.copyOfRange(i + 1, k); i = maxOf(k, i + 1) } }
        return out }

    private const val COMMON = 0x668; private const val ELS = 0x7A
    /** an address of Yamaha's voice common block, in the pattern */
    private fun common(o: Int) = when { o < 10 -> O.NAME + o; o == 0x0A -> 14; o == 0x0C -> O.UNI; o == 0x0F -> O.DET; o == 0x1B -> O.GAIN; o == 0x1D -> O.DRIVE; o == 0x1F -> O.AMP; o == 0x21 -> O.DLPF; o == 0x23 -> O.DLEVEL
        o in 0x28..0x2E -> O.EQ + o - 0x28; o == 0x5C -> O.FTRIG; o == 0x5D -> O.FLOOP; o == 0x5E -> O.FLEN; o in 0x60..0x67 -> (if (o and 1 == 0) O.FPRM else O.FON) + (o - 0x60 shr 1); else -> -1 }
    private fun putCommon(p: ByteArray, d: ByteArray, from: Int) {
        for (o in 0 until 0x68) { val a = common(o); if (a >= 0) p[a] = d[from + o] }
        val hi = d[from + 0x10].toInt(); val bpm = (((hi and 3) shl 7) or d[from + 0x11].toInt()) * 10 + (hi shr 3 and 15)
        Params.bpm.put(p, bpm)
        for (k in 0 until 4 * O.FEG_N) p[O.FEG + k] = ((d[from + 0x68 + 2 * k].toInt() and 1 shl 7) or d[from + 0x69 + 2 * k].toInt()).toByte() }
    private fun getCommon(p: ByteArray): ByteArray { val d = ByteArray(COMMON)
        for (o in 0 until 0x68) { val a = common(o); if (a >= 0) d[o] = p[a] }
        val b = Params.bpm.get(p); d[0x10] = ((b / 10 shr 7) or (b % 10 shl 3)).toByte(); d[0x11] = (b / 10 and 127).toByte()
        for (k in 0 until 4 * O.FEG_N) { val v = p[O.FEG + k].toInt() and 255; d[0x68 + 2 * k] = (v shr 7).toByte(); d[0x69 + 2 * k] = (v and 127).toByte() }
        return d }
    private class Blk(val model: Int, val h: Int, val m: Int, val d: ByteArray)
    private fun blocks(fs: List<ByteArray>): List<Blk> = fs.mapNotNull { x ->
        if (x.size < 9 || x[0].toInt() != 0x43 || x[1].toInt() and 0x70 != 0 || (x[2].toInt() != 0x5C && x[2].toInt() != 0x6D)) return@mapNotNull null
        val n = x[3].toInt() shl 7 or x[4].toInt(); if (x.size != n + 9 || x.drop(3).sumOf { it.toInt() } and 127 != 0) return@mapNotNull null
        Blk(x[2].toInt(), x[5].toInt(), x[6].toInt(), x.copyOfRange(8, 8 + n)) }
    private fun nm(d: ByteArray) = String(CharArray(10) { val c = d[it].toInt(); if (c in 32..126) c.toChar() else ' ' }).trim().ifEmpty { "-" }

    fun read(d: ByteArray): List<Item> { val b = blocks(frames(d)); val out = ArrayList<Item>()
        fun one(model: Int, h: Int, m: Int) = b.lastOrNull { it.model == model && it.h == h && it.m == m }?.d
        for (x in b.filter { it.model == 0x5C && it.h == 0x20 && it.d.size == 0x748 }) out += Item(nm(x.d), "AN200 PATTERN ${x.m + 1}") { p ->
            putCommon(p, x.d, 0); x.d.copyInto(p, O.EL, COMMON, COMMON + ELS); x.d.copyInto(p, O.SEQ, COMMON + ELS, 0x748)
            one(0x5C, 0x22, x.m)?.let { a -> p[O.SCENE] = a[0]; p[O.BAL] = a[1] }
            for (s in 0..1) one(0x5C, 0x40 + s, x.m)?.let { a -> a.copyInto(p, O.SC + 24 * s, 0, minOf(24, a.size)) } ?: Pattern.scene(p, s)
            one(0x6D, 0x30, x.m)?.let { a -> a.copyInto(p, O.FXT, 0, 3) }
            for (t in 0..2) one(0x6D, 0x20 + t, x.m)?.let { a -> a.copyInto(p, O.SEQ + 102 * (t + 1), 0, minOf(102, a.size)) }
            for (t in 0..3) one(0x6D, 0x40 + (if (t == 0) 8 else t - 1), x.m)?.let { a -> parts(p, t, a) }
            p[O.MUTE] = 0 }
        for (x in b.filter { it.model == 0x5C && it.h == 0x10 && it.m == 0 && it.d.size == COMMON }) out += Item(nm(x.d), "AN200 CURRENT") { p -> putCommon(p, x.d, 0)
            one(0x5C, 0x10, 0x10)?.copyInto(p, O.EL, 0, ELS); one(0x5C, 0x10, 0x0E)?.copyInto(p, O.SEQ, 0, 102); one(0x5C, 0x10, 0x0D)?.let { a -> p[O.SCENE] = a[0]; p[O.BAL] = a[1] }
            for (s in 0..1) one(0x5C, 0x10, 0x30 + s)?.copyInto(p, O.SC + 24 * s, 0, 24)
            one(0x6D, 2, 1)?.copyInto(p, O.FXT, 0, 3); for (t in 0..2) one(0x6D, 0x10, t)?.copyInto(p, O.SEQ + 102 * (t + 1), 0, 102)
            for (t in 0..3) one(0x6D, 8, if (t == 0) 8 else t - 1)?.let { a -> parts(p, t, a) }; p[O.MUTE] = 0 }
        for (x in b.filter { it.model == 0x5C && it.h == 0x11 && it.d.size == 1942 }) out += Item(nm(x.d), "AN1X VOICE ${x.m + 1}") { p -> an1x(p, x.d) }
        return out }
    private fun parts(p: ByteArray, t: Int, a: ByteArray) { if (a.size < 0x0C) return; for (i in 0..2) p[O.part(t, i)] = a[5 + i]; p[O.part(t, 3)] = a[0x0A]; p[O.part(t, 4)] = a[0x0B] }

    /** An AN1x voice: its scene 1 as the element, both scenes to morph between. The pattern keeps its rhythm, tempo, steps and effect. */
    private fun an1x(p: ByteArray, d: ByteArray) {
        val bpm = Params.bpm.get(p); val trig = p[O.FTRIG]; putCommon(p, d, 0); Params.bpm.put(p, bpm); p[O.FTRIG] = trig
        p[O.UNI] = (if (d[0x0C].toInt() in intArrayOf(1, 3, 5)) 1 else 0).toByte(); p[O.DET] = d[0x0F].toInt().coerceIn(1, 32).toByte()
        val vari = d[0x1A].toInt() == 0x0D
        fun elem(s: Int) = ByteArray(ELS).also { e -> d.copyInto(e, 0, COMMON + 0x74 * s, COMMON + 0x74 * s + 0x74); val al = e[0x0F].toInt()
            e[0x0F] = (if (al == 0) 0 else 1).toByte(); e[0x79] = (if (al in 1..3) al else 3).toByte(); e[0x75] = 0x40; e[0x76] = 0; e[0x77] = 5; e[0x78] = 0
            for (i in 0x71..0x73) e[i] = 0; if (!vari) e[0x43] = 0; if (e[0x17] > (if (al == 0) 4 else 6)) e[0x17] = 0 }
        val a = elem(0); val b = elem(1); a.copyInto(p, O.EL)
        Pattern.scene(p, 0) { a[it] }; Pattern.scene(p, 1) { b[it] }; p[O.SCENE] = 0 }

    private fun bulk(out: java.io.ByteArrayOutputStream, model: Int, h: Int, m: Int, d: ByteArray) {
        val x = ArrayList<Int>(); x += d.size shr 7; x += d.size and 127; x += h; x += m; x += 0; d.forEach { x += it.toInt() and 127 }
        out.write(0xF0); out.write(0x43); out.write(0); out.write(model); x.forEach { out.write(it) }; out.write(-x.sum() and 127); out.write(0xF7) }
    /** user pattern n as the AN200 would dump it */
    fun write(p: ByteArray, n: Int, out: java.io.ByteArrayOutputStream) {
        bulk(out, 0x5C, 0x20, n, getCommon(p) + p.copyOfRange(O.EL, O.EL + ELS) + p.copyOfRange(O.SEQ, O.SEQ + 102))
        bulk(out, 0x5C, 0x22, n, byteArrayOf(p[O.SCENE], p[O.BAL])); for (s in 0..1) bulk(out, 0x5C, 0x40 + s, n, p.copyOfRange(O.SC + 24 * s, O.SC + 24 * s + 24))
        for (t in 0..2) bulk(out, 0x6D, 0x20 + t, n, p.copyOfRange(O.SEQ + 102 * (t + 1), O.SEQ + 102 * (t + 2)))
        bulk(out, 0x6D, 0x30, n, p.copyOfRange(O.FXT, O.FXT + 3))
        for (t in 0..3) bulk(out, 0x6D, 0x40 + (if (t == 0) 8 else t - 1), n, ByteArray(15).also { a -> for (i in 0..2) a[5 + i] = p[O.part(t, i)]; a[0x0A] = p[O.part(t, 3)]; a[0x0B] = p[O.part(t, 4)] }) }
}
