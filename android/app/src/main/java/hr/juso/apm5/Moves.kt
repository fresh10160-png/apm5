// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5
import java.io.*

/** The patterns kept on this phone: a file each, the whole pattern as both sides hold it. */
class Shelf(private val dir: File) {
    private val files = ArrayList<File>(); private val named = ArrayList<String>()
    init { read() }
    private fun read() { files.clear(); named.clear(); for (f in dir.listFiles().orEmpty().filter { it.name.endsWith(".pat") && it.length() == O.SIZE.toLong() }.sortedBy { it.name }) { files += f; named += Pattern.name(f.readBytes()).ifEmpty { "-" } } }
    val size get() = files.size
    fun name(i: Int) = named.getOrNull(i) ?: ""
    fun get(i: Int): ByteArray? = try { files.getOrNull(i)?.readBytes()?.takeIf { it.size == O.SIZE } } catch (e: IOException) { null }
    /** the same one twice is one; what differs stands beside those of the same name */
    fun add(p: ByteArray) { dir.mkdirs(); val b = p.copyOf(O.SIZE); val n = Pattern.name(b).filter { it.isLetterOrDigit() || it == ' ' || it == '-' }.trim().ifEmpty { "PATTERN" }; var k = 1
        while (true) { val f = File(dir, if (k == 1) "$n.pat" else "$n $k.pat"); if (!f.exists()) { val t = File(dir, "new.tmp"); t.writeBytes(b); if (!t.renameTo(f)) throw IOException(); break }; if (f.readBytes().copyOfRange(4, O.SIZE).contentEquals(b.copyOfRange(4, O.SIZE))) break; k++ }; read() }
    fun remove(i: Int) { files.getOrNull(i)?.delete(); read() }
}

/** Patterns out of a file or an earlier FM-1 into the places there are. What a Song or a key of Pattern Select plays comes first, then the rest in order, each where it
 *  was if it can; Songs and keys follow to the new places, and what finds none is for the phone. */
class Fit(m: Map<Int, ByteArray>, keys: ByteArray?, private val fact: Int, free: Collection<Int>) {
    val put = java.util.TreeMap<Int, ByteArray>(); val rest = ArrayList<ByteArray>(); val keys = keys?.copyOf(); val to = HashMap<Int, Int>()
    init { val used = LinkedHashSet<Int>(); fun own(c: Byte) { val n = Song.num(c.toInt() and 255, fact) - fact; if (n >= 0 && n in m) used += n }
        for ((k, d) in m) if (k > 127) for (i in 0 until O.MEAS) { if (d[4 + 7 * i].toInt() and 255 == Song.END) break; own(d[4 + 7 * i]) }
        keys?.forEach { own(it) }; val all = m.keys.filter { it < 128 }.sorted(); used += all; val take = used.take(free.size); val left = free.toSortedSet()
        for (n in take) if (n in left) { to[n] = n; left -= n }; for (n in take) if (n !in to) { to[n] = left.first(); left -= left.first() }
        for (n in all) to[n].let { if (it != null) put[it] = m[n]!! else rest += m[n]!! }
        fun code(c: Byte): Byte { val n = Song.num(c.toInt() and 255, fact) - fact; return if (n < 0 || n !in m) c else to[n]?.let { Song.code(fact + it, fact).toByte() } ?: 0 }
        for ((k, d) in m) if (k > 127) put[k] = d.copyOf().also { b -> for (i in 0 until O.MEAS) if (b[4 + 7 * i].toInt() and 255 == Song.END) break else b[4 + 7 * i] = code(b[4 + 7 * i]) }
        this.keys?.let { b -> for (i in b.indices) b[i] = code(b[i]) } }
}

/** Firmware 0.4 gives the flash to its sounds: it has 36 user patterns, 0.3 had 128, and all that was saved lay where the sounds are now. So the app keeps what an earlier FM-1
 *  holds as soon as it sees it, and puts it back when 0.4 is on: Songs, keys and as many patterns as fit; the others go to the phone's own. */
class Moves(private val link: Link, dir: File, private val shelf: Shelf, private val say: (String) -> Unit) {
    private val before = File(dir, "before 0.4.syx"); private val kept = File(dir, "kept from 0.3.syx")
    private var done = false                    // once for each time the FM-1 is there
    @Synchronized fun look() { if (!link.connected) { done = false; return }; val s = link.status ?: return; if (done || !link.live || link.old || !link.named || link.progress >= 0) return
        done = true; if (s.version < 4) keep() else if (before.exists()) back() }
    private fun keep() { val keys = synchronized(link) { link.pat.copyOfRange(O.KEYS, O.MEM) }
        link.readAll { m -> if (m != null && m.isNotEmpty()) try { val o = ByteArrayOutputStream(); Files.backup(m, keys, o); before.writeBytes(o.toByteArray()); say("YOUR ${m.keys.count { it < 128 }} PATTERNS ARE KEPT ON THIS PHONE: THE FM-1 CAN BE UPDATED") } catch (e: IOException) { say("NO ROOM ON THIS PHONE TO KEEP YOUR PATTERNS: MAKE A BACKUP BEFORE UPDATING") } } }
    private fun back() { val b = before.inputStream().use { Files.open(before.name, it) }; val f = Fit(b.slots, b.keys, link.fact, (0 until link.nuser).filter { !link.used[link.fact + it] }); val n = f.put.keys.count { it < 128 }
        fun end() { try { f.rest.forEach { shelf.add(it) } } catch (e: IOException) { say("NO ROOM ON THIS PHONE FOR ALL YOUR PATTERNS"); return }; f.keys?.let { k -> synchronized(link) { k.copyInto(link.pat, O.KEYS) } }; before.renameTo(kept)
            if (n + f.rest.size > 0) say("YOUR PATTERNS ARE BACK: $n ON THE FM-1" + if (f.rest.isEmpty()) "" else ", ${f.rest.size} ON THE PHONE") }
        if (f.put.isEmpty()) end() else link.writeAll(f.put) { r -> if (r != null && r.size == f.put.size) end() else say("SWITCH MEMORY PROTECT OFF AND PLUG THE FM-1 IN AGAIN: YOUR PATTERNS WAIT ON THIS PHONE") } }
}
