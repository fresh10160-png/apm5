// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

import java.io.*

/**
 * What the player has in files: SysEx dumps (.syx) or MIDI files holding them (.mid), of the AN200 (user patterns, the
 * current pattern) or the AN1x (voices); MIDI files of patterns as the AN200 plays them out (channels 1 to 4); a zip of
 * any of these; and a backup of the FM-1. The other way: this pattern, or everything, written as the AN200's own dumps.
 */
object Files {
    /** whole: a pattern with all it holds; else what it sets leaves the rest of the pattern in hand as it is */
    class Item(val name: String, val kind: String, val whole: Boolean = false, val steps: Boolean = false, val put: (ByteArray) -> Unit)
    /** what a file had in it: single things, and the slots of a backup */
    class Found(val items: List<Item>, val slots: Map<Int, ByteArray>, val keys: ByteArray?)

    /** a file, or every .syx and .mid in a zip */
    fun open(name: String, s: InputStream): Found { val b = BufferedInputStream(s); b.mark(8); val h = ByteArray(4); val n = b.read(h); b.reset()
        if (n < 4 || h[0].toInt() != 'P'.code || h[1].toInt() != 'K'.code) return all(name, take(b, 8 shl 20))
        val items = ArrayList<Item>(); val an = ArrayList<Item>(); var slots = emptyMap<Int, ByteArray>(); var keys: ByteArray? = null; val z = java.util.zip.ZipInputStream(b); val fs = ArrayList<Pair<String, ByteArray>>(); var sum = 0
        while (true) { val e = z.nextEntry ?: break; val l = e.name.lowercase(); if (e.isDirectory || "__macosx" in l || !(l.endsWith(".syx") || l.endsWith(".mid") || l.endsWith(".midi"))) continue; val d = take(z, 4 shl 20); sum += d.size; if (sum > 24 shl 20) break; fs += e.name.substringAfterLast('/') to d }
        for ((f, d) in fs.sortedBy { it.first.lowercase() }) { val r = all(f, d); if (r.slots.isNotEmpty()) { slots = r.slots; keys = r.keys }; (if (drums(d)) an else items) += r.items }
        val out = (if (an.isNotEmpty()) an + items.filter { !it.steps } else items); val seen = HashSet<Int>(); return Found(out.filter { !it.steps || seen.add(look(it)) }, slots, keys) }     // the AN200's own, when some are; each only once
    private fun take(s: InputStream, max: Int): ByteArray { val o = ByteArrayOutputStream(); val t = ByteArray(65536); while (true) { val n = s.read(t); if (n < 0) break; o.write(t, 0, n); if (o.size() > max) throw IOException("too long") }; return o.toByteArray() }
    private fun look(i: Item): Int { val p = Pattern.blank(); i.put(p); var h = 0; for (t in 0..3) for (s in 0..15) h = h * 131 + (if (p[O.seq(t, O.Q_MUTE, s)].toInt() != 0) 128 else p[O.seq(t, O.Q_NOTE, s)] + 256 * p[O.seq(t, O.Q_PIT, s)]); return h }
    private fun all(name: String, d: ByteArray): Found { val (s, k) = slots(d); return Found(read(d).ifEmpty { steps(d, name.substringBeforeLast('.')) }, s, k) }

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
        for (x in b.filter { it.model == 0x5C && it.h == 0x20 && it.d.size == 0x748 }) out += Item(nm(x.d), "AN200 PATTERN ${x.m + 1}", true) { p ->
            putCommon(p, x.d, 0); x.d.copyInto(p, O.EL, COMMON, COMMON + ELS); x.d.copyInto(p, O.SEQ, COMMON + ELS, 0x748)
            one(0x5C, 0x22, x.m)?.let { a -> p[O.SCENE] = a[0]; p[O.BAL] = a[1] }
            for (s in 0..1) one(0x5C, 0x40 + s, x.m)?.let { a -> a.copyInto(p, O.SC + 24 * s, 0, minOf(24, a.size)) } ?: Pattern.scene(p, s)
            one(0x6D, 0x30, x.m)?.let { a -> a.copyInto(p, O.FXT, 0, 3) }
            for (t in 0..2) one(0x6D, 0x20 + t, x.m)?.let { a -> a.copyInto(p, O.SEQ + 102 * (t + 1), 0, minOf(102, a.size)) }
            for (t in 0..3) one(0x6D, 0x40 + (if (t == 0) 8 else t - 1), x.m)?.let { a -> parts(p, t, a) }
            p[O.MUTE] = 0 }
        for (x in b.filter { it.model == 0x5C && it.h == 0x10 && it.m == 0 && it.d.size == COMMON }) out += Item(nm(x.d), if (one(0x5C, 0x10, 0x0E) == null) "AN200 VOICE" else "AN200 CURRENT", one(0x5C, 0x10, 0x0E) != null) { p -> val bpm = Params.bpm.get(p); val tr = p[O.FTRIG]; putCommon(p, x.d, 0); if (one(0x5C, 0x10, 0x0E) == null) { Params.bpm.put(p, bpm); p[O.FTRIG] = tr }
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

    // --- a MIDI file of patterns: channels 1 to 4 are the four tracks, each different bar an item
    private class Smf(val div: Int, val ev: List<IntArray>, val bpm10: Int, val steps: Int)        // ev: tick, status, two bytes
    private fun smf(d: ByteArray): Smf? { if (d.size < 22 || String(d, 0, 4, Charsets.ISO_8859_1) != "MThd") return null; fun u(i: Int) = d[i].toInt() and 255
        val div = u(12) shl 8 or u(13); if (div == 0 || div and 0x8000 != 0) return null; val ev = ArrayList<IntArray>(); var bpm = 0; var steps = 0; var i = 14
        try { while (i + 8 <= d.size) { val len = u(i + 4) shl 24 or (u(i + 5) shl 16) or (u(i + 6) shl 8) or u(i + 7); val mine = String(d, i, 4, Charsets.ISO_8859_1) == "MTrk"; i += 8; if (len < 0 || len > d.size - i) break; val end = i + len; if (!mine) { i = end; continue }
            var t = 0; var run = 0; fun v(): Int { var x = 0; do { val b = u(i++); x = x shl 7 or (b and 127) } while (b and 128 != 0); return x }
            while (i < end) { t += v(); if (u(i) and 128 != 0) run = u(i++)
                if (run == 0xFF) { val k = u(i++); val n = v(); if (k == 0x51 && n == 3 && bpm == 0) bpm = (u(i) shl 16 or (u(i + 1) shl 8) or u(i + 2)).coerceAtLeast(1).let { (600000000L + it / 2) / it }.toInt(); if (k == 0x58 && n >= 2 && steps == 0) steps = u(i) * 16 shr u(i + 1); i += n; run = 0 }
                else if (run == 0xF0 || run == 0xF7) { val n = v(); i += n; run = 0 } else if (run < 128) return null
                else { val two = run and 0xF0 != 0xC0 && run and 0xF0 != 0xD0; ev += intArrayOf(t, run, u(i), if (two) u(i + 1) else 0); i += if (two) 2 else 1 } }
            i = end } } catch (e: IndexOutOfBoundsException) { return null }
        ev.sortBy { it[0] }; return Smf(div, ev, bpm, if (steps == 8 || steps == 12) steps else 16) }
    /** the pitch of a rhythm sound goes out as NRPN 24, as nobody but the AN200's kind would send it */
    private fun drums(d: ByteArray): Boolean { val m = smf(d) ?: return false; return (0xB1..0xB3).count { c -> m.ev.any { it[1] == c && it[2] == 99 && it[3] == 24 } } > 1 }
    private class Nt(val at: Int, val t: Int, val n: Int, val v: Int, val pit: Int) { var len = 0 }
    fun steps(d: ByteArray, name: String): List<Item> { val m = smf(d) ?: return emptyList(); val st = m.div / 4f; val ns = ArrayList<Nt>(); val open = HashMap<Int, Nt>(); val msb = IntArray(4); val lsb = IntArray(4); val pit = Array(4) { IntArray(128) { 64 } }
        for (e in m.ev) { val c = e[1] and 15; if (c > 3) continue; val k = c shl 7 or e[2]
            when (e[1] and 0xF0) { 0x90, 0x80 -> { open.remove(k)?.let { it.len = e[0] - it.at }; if (e[1] and 0xF0 == 0x90 && e[3] > 0) Nt(e[0], c, e[2], e[3], pit[c][e[2]]).let { ns += it; open[k] = it } }
                0xB0 -> when (e[2]) { 99 -> msb[c] = e[3]; 98 -> lsb[c] = e[3]; 100, 101 -> msb[c] = 0; 6 -> if (msb[c] == 24) pit[c][lsb[c]] = e[3] } } }
        if (ns.isEmpty()) return emptyList()
        // where the steps lie: the swing, and how late the recording runs
        var best = Float.MAX_VALUE; var sw = 50; var off = 0f; val few = if (ns.size > 1200) ns.subList(0, 1200) else ns
        for (s in 50..83) for (g in -4..12) { val o = g * st / 24; var c = (s - 50) * .0004f * few.size; for (n in few) { val x = (n.at - o + 4 * st) % (2 * st); val a = 2 * st * s / 100; c += minOf(x, kotlin.math.abs(x - a), 2 * st - x, st / 3) / st; if (c >= best) break }; if (c < best) { best = c; sw = s; off = o } }
        run { var a = 0f; var na = 0; var b = 0f; var nb = 0; for (n in few) { val x = (n.at - off + 4 * st) % (2 * st); val o = 2 * st * sw / 100; val e = if (x > st * 1.7f && 2 * st - x < kotlin.math.abs(x - o)) x - 2 * st else x; if (kotlin.math.abs(e) < kotlin.math.abs(e - o)) { a += e; na++ } else { b += e; nb++ } }      // finer, from the averages
            if (na > 7 && nb > 7) sw = Math.round(50 * (b / nb - a / na) / st).coerceIn(50, 83); if (na > 7) off += a / na }
        class Bar { val got = arrayOfNulls<Nt>(64); var times = 1; var first = 0 }
        val bars = java.util.TreeMap<Int, Bar>(); val odd = 2 * st * sw / 100
        for (n in ns) { val x = maxOf(0f, n.at - off); val b = (x / (2 * st)).toInt(); val r = x - b * 2 * st; val k = 2 * b + (if (r < odd / 2) 0 else if (r < (odd + 2 * st) / 2) 1 else 2); val at = n.t * 16 + k % m.steps; val bar = bars.getOrPut(k / m.steps) { Bar() }; val was = bar.got[at]; if (was == null || n.v > was.v) bar.got[at] = n }
        fun same(a: Bar, b: Bar, part: Boolean) = (0 until 64).all { i -> val x = a.got[i]; val y = b.got[i]; if (x == null) part || y == null else y != null && x.n == y.n && (x.pit == y.pit || part) }
        val out = ArrayList<Bar>(); for ((k, b) in bars) { b.first = k + 1; val o = out.firstOrNull { same(b, it, false) }; if (o != null) o.times++ else out += b; if (out.size >= 128) break }
        if (out.size > 1 && out.last().let { it.times == 1 && it.first == bars.lastKey() + 1 && out.dropLast(1).any { o -> same(it, o, true) } }) out.removeAt(out.size - 1)     // the recording's tail
        val nm = name.uppercase().filter { it.code in 32..90 }.trim()
        return out.mapIndexed { i, b -> val nn = if (out.size == 1) nm.take(10) else nm.take(9 - "${i + 1}".length).trim() + " ${i + 1}"
            Item(nn, "BAR ${b.first}" + if (b.times > 1) " x${b.times}" else "", steps = true) { p -> Pattern.setName(p, nn); if (m.bpm10 > 0) Params.bpm.put(p, m.bpm10); p[O.SWING] = sw.toByte(); p[O.BEAT] = m.steps.toByte(); p[O.REVERSE] = 0; p[O.MUTE] = 0; Params.gate.put(p, 100)
                for (t in 0..3) { val rest = b.got.copyOfRange(16 * t, 16 * t + 16).firstOrNull { it != null }?.n ?: if (t == 0) 60 else u8(p, O.seq(t, O.Q_NOTE, 0))
                    for (s in 0..15) { val n = b.got[16 * t + s]; p[O.seq(t, O.Q_MUTE, s)] = (if (n == null) 1 else 0).toByte(); p[O.seq(t, O.Q_NOTE, s)] = (n?.n ?: rest).coerceAtMost(if (t == 0) 127 else 120).toByte(); p[O.seq(t, O.Q_VEL, s)] = (n?.v ?: 100).toByte()
                        val g = ((n?.let { it.len / st } ?: .75f) * 64 - 1).toInt().coerceIn(0, 1023); p[O.seq(t, O.Q_GH, s)] = (g shr 7).toByte(); p[O.seq(t, O.Q_GL, s)] = (g and 127).toByte(); if (t > 0) p[O.seq(t, O.Q_PIT, s)] = ((n?.pit ?: 64) - 64 and 127).toByte() } } } } }
    private fun u8(p: ByteArray, a: Int) = p[a].toInt() and 255

    // --- a backup: the user's patterns as the AN200 would dump them all, and every slot as the FM-1 has it
    fun backup(slots: Map<Int, ByteArray>, keys: ByteArray, out: ByteArrayOutputStream) {
        fun own(c: Int, h: IntArray, d: ByteArray) { out.write(byteArrayOf(0xF0.toByte(), 0x7D, 0x41, 0x50, c.toByte())); (h + Link.pairs(d, 0, d.size)).forEach { out.write(it) }; out.write(0xF7) }
        own(4, intArrayOf(O.KEYS shr 7, O.KEYS and 127), keys); for ((n, d) in slots) { if (n < 128) write(d, n, out); own(5, intArrayOf(n shr 7, n and 127, 0, 0), d) } }
    private fun slots(d: ByteArray): Pair<Map<Int, ByteArray>, ByteArray?> { val m = java.util.TreeMap<Int, ByteArray>(); var keys: ByteArray? = null
        for (f in frames(d)) { if (f.size < 8 || f[0].toInt() != 0x7D || f[1].toInt() != 0x41 || f[2].toInt() != 0x50) continue; fun un(o: Int) = ByteArray((f.size - o) / 2) { (f[o + 2 * it].toInt() shl 7 or f[o + 1 + 2 * it].toInt()).toByte() }
            val a = f[4].toInt() shl 7 or f[5].toInt(); if (f[3].toInt() == 5 && a < 138) { val x = un(8); if (x.size == Link.slotSize(a)) m[a] = x } else if (f[3].toInt() == 4 && a == O.KEYS) { val x = un(6); if (x.size == O.NKEY) keys = x } }
        return m to keys }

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
