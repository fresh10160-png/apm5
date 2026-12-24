package hr.juso.apm5
import org.junit.*
import org.junit.Assert.*
import java.io.File
import java.util.Random

class LinkTest {
    private fun up() = Sim().also { it.run(300); it.link.open(); it.run(900) }
    @Test fun connects() { val s = up(); assertTrue(s.link.live); assertEquals("ACID LOW", Pattern.name(s.link.pat)); assertEquals("NIGHT BUS", s.link.names[1]); assertFalse(s.link.used[24]); assertTrue(s.link.used[23]); assertArrayEquals(s.link.pat, s.link.orig)
        s.link.select(40); s.run(700); val a = s.link.pat.copyOf(); val b = Pattern.blank(); val df = a.indices.filter { a[it] != b[it] }; assertTrue("INIT differs at $df: ${df.map { a[it] }} / ${df.map { b[it] }}", df.isEmpty()); s.close() }
    @Test fun knobsBothWays() { val s = up(); synchronized(s.link) { Params.cutoff.put(s.link.pat, 91); Params.fegDep.put(s.link.pat, 200); Params.bpm.put(s.link.pat, 1337) }; s.run(60); s.expect("el51", 91); s.expect("el53", 1); s.expect("el54", 72); s.expect("bpm", 1337); s.expect("dirty", 1)
        s.cmd("turn K1 -4"); s.run(80); assertTrue(Params.cutoff.get(s.link.pat) < 91); assertEquals(38, Params.cutoff.get(s.link.orig)); assertTrue(s.bad.toString(), s.bad.isEmpty()); s.close() }
    /** two hands on forty knobs for ten seconds: in the end both hold the same pattern */
    @Test fun storm() { val s = up(); val r = Random(5); val q = Params.groups.flatMap { it.p }.filter { it !== Params.wave1 && it !== Params.beat }
        repeat(1000) { n -> synchronized(s.link) { repeat(4) { val a = q[r.nextInt(q.size)]; a.put(s.link.pat, a.lo + r.nextInt(a.hi - a.lo + 1)) }; repeat(6) { s.link.pat[O.FEG + r.nextInt(768)] = r.nextInt().toByte() } }; if (n % 50 == 7) s.link.scene(r.nextInt(128)); if (n % 90 == 3) s.cmd("turn K2 ${r.nextInt(5) - 2}"); if (n % 97 == 5) s.link.sceneStore(r.nextInt(2)); s.run(10) }
        s.run(800); val mine = s.link.pat.copyOf(); assertTrue(s.link.live); s.link.cmd(0x1E); s.run(600); val df = mine.indices.filter { mine[it] != s.link.pat[it] }; assertTrue("differ: $df ${df.map { mine[it] }} ${df.map { s.link.pat[it] }}", df.isEmpty()); println("storm: ${s.frames} frames out, ${s.bytesIn} bytes in"); s.close() }
    @Test fun sceneIsTheSame() { val s = up(); for (pt in intArrayOf(0, 4, 10, 18)) { s.link.select(pt); s.run(200); for (x in 0..127 step 3) { s.link.scene(x); s.run(20); val a = s.link.pat.copyOf(); s.link.cmd(0x1E); s.run(130); val df = a.indices.filter { a[it] != s.link.pat[it] }; assertTrue("pattern $pt scene $x: $df", df.isEmpty()) } }; s.close() }
    @Test fun playSaveNames() { val s = up(); s.link.play(1); s.run(700); assertTrue(s.link.status!!.playing); s.link.select(5); s.run(100); assertEquals(5, s.link.status!!.want); assertEquals(0, s.link.status!!.pat); s.run(2300); assertEquals("VINYL BASS", Pattern.name(s.link.pat)); println("pat ${s.link.status!!.pat} synced ${s.link.status!!.synced} diff ${(0 until O.SIZE).filter { s.link.pat[it] != s.link.orig[it] }}"); assertArrayEquals(s.link.pat, s.link.orig)
        synchronized(s.link) { Pattern.setName(s.link.pat, "Moj zvuk"); Params.reso.put(s.link.pat, 111) }; s.link.save(9); s.run(500); assertEquals("MOJ ZVUK", s.link.names[33]); assertEquals(33, s.link.status!!.pat); assertFalse(s.link.status!!.dirty); assertEquals(111, Params.reso.get(s.link.orig))
        s.link.select(0); s.run(2600); s.link.select(33); s.run(2600); assertEquals(111, Params.reso.get(s.link.pat)); s.link.play(0); s.link.follow(Params.syncPit.at); s.link.track(2); s.run(80); assertTrue((0..3).any { s.link.status!!.knob(it) == Params.syncPit.at }); assertEquals(2, s.link.status!!.track)
        s.link.midi(0x90, 60, 100); s.run(60); assertEquals(1, Integer.bitCount(s.link.status!!.voices)); s.link.midi(0x80, 60, 0); s.close() }
    @Test fun cableOut() { val s = up(); s.cmd("usb unplug"); s.run(2700); assertFalse(s.link.connected); s.cmd("usb plug"); s.run(1800); assertTrue(s.link.live); s.close() }
    @Test fun files() { val b = java.io.ByteArrayOutputStream(); val s = up(); s.link.select(18); s.run(300); val a = s.link.pat.copyOf(); Files.write(a, 3, b); val l = Files.read(b.toByteArray()); assertEquals(1, l.size); assertEquals("FEG RIDER", l[0].name); val c = Pattern.blank(); l[0].put(c)
        val df = a.indices.filter { a[it] != c[it] }; assertTrue("round trip: $df", df.all { it in intArrayOf(O.BEAT, O.SWING, O.GATE, O.GATE + 1, O.REVERSE, O.MUTE) }); assertTrue(Files.read(ByteArray(500) { (it * 7).toByte() }).isEmpty())
        // the FM-1 takes the same dump byte for byte
        s.link.select(40); s.run(300); for (f in Files.frames(b.toByteArray())) { s.cmd("sysex F0" + f.joinToString("") { "%02X".format(it) } + "F7"); s.run(60) }; val dg = a.indices.filter { a[it] != s.link.pat[it] }; assertTrue("FM-1: $dg", dg.all { it in intArrayOf(O.BEAT, O.SWING, O.GATE, O.GATE + 1, O.REVERSE, O.MUTE) || it in O.PART until O.EL || it in O.FXT..O.FXP || it in O.SEQ + 102 until O.FEG }); s.close() }
    @Test fun an1xVoices() { val dir = File(System.getenv("AN1X_DIR") ?: "none"); Assume.assumeTrue(dir.exists())   // the MIDI files of the AN1x Quick Disk, not in this repository
       ; val s = up(); var n = 0; for (f in dir.listFiles()!!.sorted()) if (f.name.endsWith(".MID")) { val l = Files.read(f.readBytes()); println("${f.name}: ${l.size} voices, ${l.take(4).map { it.name }}"); n += l.size
            for (v in l.filterIndexed { i, _ -> i % 9 == 0 }) { synchronized(s.link) { v.put(s.link.pat) }; s.run(120); val a = s.link.pat.copyOf(); assertEquals(v.name, Pattern.name(a).trim()); s.link.cmd(0x1E); s.run(300); val df = a.indices.filter { a[it] != s.link.pat[it] }; assertTrue("${v.name}: put right at $df ${df.map { a[it] }} ${df.map { s.link.pat[it] }}", df.isEmpty()) } }
        assertEquals(192, n); s.close() }
}
