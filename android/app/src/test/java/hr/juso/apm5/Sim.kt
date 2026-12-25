package hr.juso.apm5
import java.io.*

/** The real firmware, built for this computer (fm1-base's simulator), on the other end of the app's link. */
class Sim(private val home: String = System.getenv("APM5_HOST") ?: "../../app/build/host/apm-5_host") {
    private val pr = ProcessBuilder("stdbuf", "-oL", home, "/dev/stdin", "/tmp").redirectErrorStream(true).start(); private val o = pr.outputStream.bufferedWriter(); private val i = pr.inputStream.bufferedReader()
    var t = 0L; val out = ArrayList<ByteArray>(); val bad = ArrayList<String>(); var frames = 0; var bytesIn = 0
    val link = Link({ out += it }) { t }
    fun cmd(s: String) { o.write(s + "\n") }
    fun run(ms: Int) { var left = ms; while (left > 0) { link.tick(); for (f in out) { if (f[0].toInt() and 255 == 0xF0) cmd("sysex " + f.joinToString("") { "%02X".format(it) }) else cmd("midi USB " + f.joinToString(" ") { "%02X".format(it) }); frames++ }; out.clear()
            cmd("wait 10"); cmd("sysex_out"); cmd("expect zzz 0"); o.flush(); t += 10; left -= 10
            while (true) { val l = i.readLine() ?: error("simulator gone"); if ("zzz" in l) break; val k = l.indexOf("F0"); if (k >= 0 && l.trimEnd().endsWith("F7")) { val h = l.substring(k).filter { it != ' ' }; val b = ByteArray(h.length / 2) { h.substring(2 * it, 2 * it + 2).toInt(16).toByte() }; bytesIn += b.size
                    var a = 0; while (a < b.size) { val n = minOf(37, b.size - a); link.receive(b, a, n); a += n } }        // in odd pieces, as USB hands them over
                else if ("FAIL" in l || "ERR" in l) bad += l } } }
    fun expect(w: String, v: Int) { cmd("expect $w $v"); run(10) }
    fun shot(n: String) { cmd("shot $n"); run(10) }
    fun close() { o.close(); pr.destroy() }
}
