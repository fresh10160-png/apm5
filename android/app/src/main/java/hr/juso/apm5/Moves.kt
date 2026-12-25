// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5
import java.io.*

/** Firmware 0.4 has sounds where 0.3 kept U.001 to U.050. So the app keeps what an earlier FM-1 holds as soon as it sees it, and puts those back when 0.4 is on. */
class Moves(private val link: Link, dir: File, private val say: (String) -> Unit) {
    private val before = File(dir, "before 0.4.syx"); private val kept = File(dir, "kept from 0.3.syx")
    private var done = false                    // once for each time the FM-1 is there
    @Synchronized fun look() { if (!link.connected) { done = false; return }; val s = link.status ?: return; if (done || !link.live || link.old || !link.named || link.progress >= 0) return
        done = true; if (s.version < 4) keep() else if (before.exists()) back() }
    private fun keep() { val keys = synchronized(link) { link.pat.copyOfRange(O.KEYS, O.MEM) }
        link.readAll { m -> val n = m?.keys?.count { it < 128 } ?: 0; if (m != null && n > 0) try { val o = ByteArrayOutputStream(); Files.backup(m, keys, o); before.writeBytes(o.toByteArray()); say("YOUR $n PATTERNS ARE KEPT ON THIS PHONE TOO: THE FM-1 CAN BE UPDATED") } catch (e: IOException) { say("NO ROOM ON THIS PHONE TO KEEP YOUR PATTERNS: MAKE A BACKUP BEFORE UPDATING") } } }
    private fun back() { val m = before.inputStream().use { Files.open(before.name, it) }.slots.filterKeys { it < 50 && !link.used[link.fact + it] }; if (m.isEmpty()) { before.renameTo(kept); return }
        link.writeAll(m) { r -> if (r != null && r.size == m.size) { before.renameTo(kept); say("YOUR ${r.size} PATTERNS FROM U.001 TO U.050 ARE BACK") } else say("SWITCH MEMORY PROTECT OFF AND PLUG THE FM-1 IN AGAIN: YOUR PATTERNS WAIT ON THIS PHONE") } }
}
