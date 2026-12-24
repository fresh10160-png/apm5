package hr.juso.apm5
import android.app.Application
import android.graphics.*
import android.view.MotionEvent
import org.junit.*
import org.junit.Assert.*
import org.junit.runner.RunWith
import org.robolectric.*
import org.robolectric.annotation.*
import java.io.*

@RunWith(RobolectricTestRunner::class) @Config(sdk = [35], application = Application::class) @GraphicsMode(GraphicsMode.Mode.NATIVE)
class UiTest {
    private val dir = File("/tmp/ui").also { it.mkdirs() }
    private inner class H : Host { var n = ""; override fun importFile() { n = "import" }; override fun exportFile() { n = "export" }; override fun rename() { n = "rename" }; override fun monitor(on: Boolean) { n = "mon" }; override fun record(on: Boolean) { n = "rec" }; override fun buzz() {}; var sil = false; override fun silent() = sil; override fun install() { n = "install" } }
    private val host = H()
    private lateinit var v: Panel; private lateinit var s: Sim; private var U = 1f; private var T = 1000L
    private fun open(w: Int, h: Int, live: Boolean = true) { s = Sim(); s.run(300); if (live) { s.link.open(); s.run(1000) }; v = Panel(RuntimeEnvironment.getApplication(), s.link, host); size(w, h) }
    private fun size(w: Int, h: Int) { v.measure(android.view.View.MeasureSpec.makeMeasureSpec(w, 1 shl 30), android.view.View.MeasureSpec.makeMeasureSpec(h, 1 shl 30)); v.layout(0, 0, w, h); U = h / 400f }
    private fun shot(n: String) { val b = Bitmap.createBitmap(v.width, v.height, Bitmap.Config.ARGB_8888); v.draw(Canvas(b)); File(dir, "$n.png").outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) } }
    private fun ev(a: Int, vararg p: Triple<Int, Float, Float>) { val pp = p.map { MotionEvent.PointerProperties().apply { id = it.first; toolType = 1 } }.toTypedArray(); val pc = p.map { MotionEvent.PointerCoords().apply { x = it.second * U; y = it.third * U; pressure = 1f; size = 1f } }.toTypedArray(); T += 16; val e = MotionEvent.obtain(1000, T, a, p.size, pp, pc, 0, 0, 1f, 1f, 0, 0, 0, 0); v.onTouchEvent(e); e.recycle() }
    private fun tap(x: Float, y: Float) { ev(0, Triple(0, x, y)); ev(1, Triple(0, x, y)); s.run(80) }
    private fun drag(x: Float, y: Float, x2: Float, y2: Float) { ev(0, Triple(0, x, y)); for (i in 1..20) { ev(2, Triple(0, x + (x2 - x) * i / 20, y + (y2 - y) * i / 20)); if (i % 4 == 0) s.run(10) }; ev(1, Triple(0, x2, y2)); s.run(80) }
    private fun find(q: Prm): Panel.Wd { val f = Panel::class.java.getDeclaredField("wd").apply { isAccessible = true }; @Suppress("UNCHECKED_CAST") return (f.get(v) as List<Panel.Wd>).first { (it is Panel.Knob && it.q === q) || (it is Panel.Sel && it.q === q) || (it is Panel.Win && it.q === q) } }
    private fun btn(n: String): Panel.Wd { val f = Panel::class.java.getDeclaredField("wd").apply { isAccessible = true }; @Suppress("UNCHECKED_CAST") return (f.get(v) as List<Panel.Wd>).first { it is Panel.Btn && it.name() == n } }
    private fun mid(w: Panel.Wd) = (w.x + w.w / 2) to (w.y + w.h / 2 - 5)

    @Test fun pages() { open(2400, 1080); shot("0panel"); val (kx, ky) = mid(find(Params.cutoff)); val was = Params.cutoff.get(s.link.pat); drag(kx, ky, kx, ky - 60); val now = Params.cutoff.get(s.link.pat); assertTrue("$was -> $now", now > was + 25); s.expect("el51", now); assertTrue(s.bad.toString(), s.bad.isEmpty())
        // two fingers: cutoff up and resonance down together
        val (rx, ry) = mid(find(Params.reso)); val r0 = Params.reso.get(s.link.pat); ev(0, Triple(0, kx, ky)); ev(5 or (1 shl 8), Triple(0, kx, ky), Triple(1, rx, ry)); for (i in 1..10) ev(2, Triple(0, kx, ky + 4 * i), Triple(1, rx, ry + 5 * i)); shot("1two"); ev(6 or (1 shl 8), Triple(0, kx, ky + 40), Triple(1, rx, ry + 50)); ev(1, Triple(0, kx, ky + 40)); s.run(80); assertTrue(Params.reso.get(s.link.pat) < r0 - 20); assertTrue(Params.cutoff.get(s.link.pat) < now - 15)
        val w2 = mid(find(Params.wave2)); val a = Params.wave2.get(s.link.pat); tap(w2.first, w2.second); assertEquals((a + 1) % 6, Params.wave2.get(s.link.pat)); s.expect("el32", (a + 1) % 6)
        mid(btn("PLAY")).let { tap(it.first, it.second) }; s.run(900); assertTrue(s.link.status!!.playing); shot("2play")
        mid(btn("STEPS")).let { } ; v.tab = Panel.Tab.STEPS; s.run(200); shot("3steps"); mid(btn("RHY 1")).let { tap(it.first, it.second + 5) }; s.run(300); assertEquals(1, v.track); assertEquals(1, s.link.status!!.track); shot("3stepsR")
        s.link.select(18); s.run(2600); v.tab = Panel.Tab.FEG; shot("4feg"); drag(300f, 200f, 500f, 120f); shot("4feg2")
        v.tab = Panel.Tab.EDIT; shot("5edit"); btn("DIST, EQ").let { tap(it.x + 10, it.y + 8) }; shot("5edit2"); btn("MATRIX").let { tap(it.x + 10, it.y + 8) }; shot("5matrix")
        v.tab = Panel.Tab.LIB; shot("6lib"); btn("VOICE").let { tap(it.x + 20, it.y + 10) }; val was2 = s.link.pat.copyOf(O.SIZE); tap(200f, 130f); s.run(300); shot("6take"); assertFalse(was2.copyOfRange(O.EL, O.SEQ).contentEquals(s.link.pat.copyOfRange(O.EL, O.SEQ))); assertArrayEquals(was2.copyOfRange(O.SEQ, O.FEG), s.link.pat.copyOfRange(O.SEQ, O.FEG)); btn("WHOLE PATTERN").let { tap(it.x + 20, it.y + 10) }; mid(btn("SAVE TO ...")).let { tap(it.first, it.second) }; shot("6save"); tap(3f, 200f)
        v.tab = Panel.Tab.SOUND; v.usbIn = true; v.monitoring = true; v.level = .6f; for (i in v.scope.indices) v.scope[i] = (Math.sin(i * .11) * .5 + Math.sin(i * .31) * .2).toFloat(); shot("7sound")
        v.tab = Panel.Tab.PANEL; v.pick(Params.lfoWave); shot("8pop"); v.back(); mid(btn("STEPS")).let {}; assertTrue(s.bad.toString(), s.bad.isEmpty()); s.cmd("shot a_fm1.png"); s.run(20); s.close() }
    @Test fun otherScreens() { open(1920, 1080, false); shot("b169"); host.sil = true; shot("silent"); val W = 1920 / U; tap(W * .6f, 49f); assertEquals("install", host.n); host.sil = false; s.link.open(); s.run(1000); size(2000, 1200); shot("btab"); size(2340, 1080); v.track = 0; mid(btn("STEPS")).let { }; s.close() }
    @Test fun songPage() { open(2400, 1080); v.tab = Panel.Tab.SONG; shot("9song"); btn("PLAY FROM 1").let { tap(it.x + 20, it.y + 10) }; s.run(4500); assertTrue(s.link.status!!.song); shot("9song2"); mid(btn("STOP")).let { tap(it.first, it.second) }; s.run(200); assertFalse(s.link.status!!.song)
        tap(200f, 95f); shot("9song3"); val f = Song.get(s.link.pat, 3, Song.SWING); println("cursor ${s.link.status!!.cursor} $f"); val x0 = 12 + 3 + 0f; drag(420f, 235f, 420f, 180f); s.run(100); shot("9song4"); assertTrue(s.link.status!!.songDirty); tap(60f, 235f); shot("9pick"); assertTrue(v.back())
        val m = btn("STEPS").let { w -> (v.javaClass.getDeclaredField("wd").apply { isAccessible = true }.get(v) as List<*>).filterIsInstance<Panel.Btn>().last { it.name() == "STEPS" } }; tap(m.x + 10, m.y + 10); tap(m.x + 10, m.y + 10); shot("9select"); s.link.play(1); s.run(200); tap(200f, 365f); tap(200f, 365f); tap(260f, 365f); s.run(100); shot("9queue"); assertEquals(2, s.link.status!!.queue); tap(m.x + 10, m.y + 10); tap(520f, 365f); s.run(60); shot("9trans"); assertEquals("transposed", 4, s.link.status!!.pitch); tap(m.x + 10, m.y + 10); s.run(60); assertEquals(0, s.link.status!!.pitch); v.tab = Panel.Tab.STEPS; shot("9steps"); assertTrue(s.bad.toString(), s.bad.isEmpty()); s.close() }
    @Test fun hero() { open(2400, 1080); s.link.select(10); s.run(400); s.link.play(1); s.run(1300); shot("h1"); v.tab = Panel.Tab.STEPS; shot("h2"); s.link.select(18); s.run(2500); v.tab = Panel.Tab.FEG; shot("h3"); v.tab = Panel.Tab.EDIT; shot("h4"); s.link.play(0); s.run(200); s.link.select(37); s.run(500); v.tab = Panel.Tab.LIB; shot("h5a"); s.link.play(1); s.run(300); btn("RHYTHM").let { tap(it.x + 20, it.y + 10) }; tap(700f - 180f, 130f); btn("VOICE").let { tap(it.x + 20, it.y + 10) }; tap(230f, 160f); s.run(3600); shot("h5"); s.link.play(0); s.link.songPick(1); s.run(500); v.tab = Panel.Tab.SONG; s.link.songPlay(2); s.run(8600); shot("h6"); v.tab = Panel.Tab.EDIT; btn("PLAY").let { }; s.close() }
    @Test fun icon() { val c = RuntimeEnvironment.getApplication(); val b = Bitmap.createBitmap(432, 432, Bitmap.Config.ARGB_8888); val cv = Canvas(b); for (r in intArrayOf(R.drawable.icon_bg, R.drawable.icon_fg)) c.getDrawable(r)!!.let { it.setBounds(0, 0, 432, 432); it.draw(cv) }; File(dir, "icon.png").outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) } }
    @Test fun keysAndScene() { open(2400, 1080); val f = Panel::class.java.getDeclaredField("mode").apply { isAccessible = true }; f.set(v, 1); ev(0, Triple(0, 40f, 370f)); s.run(60); shot("9keys"); assertEquals(1, Integer.bitCount(s.link.status!!.voices)); ev(1, Triple(0, 40f, 370f)); s.run(60); val W = 2400 / U; drag(W - 100, 319f, W - 30, 319f); assertEquals(127, s.link.pat[O.SCENE].toInt()); s.expect("scene", 127); s.expect("el51", s.link.pat[el(0x33)].toInt()); assertTrue(s.bad.toString(), s.bad.isEmpty()); shot("9scene2"); s.close() }
}
