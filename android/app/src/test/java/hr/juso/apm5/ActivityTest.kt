package hr.juso.apm5
import android.app.*
import android.content.Intent
import android.net.Uri
import org.junit.*
import org.junit.Assert.*
import org.junit.runner.RunWith
import org.robolectric.*
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.*

@RunWith(RobolectricTestRunner::class) @Config(sdk = [35]) @GraphicsMode(GraphicsMode.Mode.NATIVE) @LooperMode(LooperMode.Mode.PAUSED)
class ActivityTest {
    private fun <T> priv(a: Any, n: String): T { val f = a.javaClass.getDeclaredField(n).apply { isAccessible = true }; @Suppress("UNCHECKED_CAST") return f.get(a) as T }
    @Test fun wholeLife() { val c = Robolectric.buildActivity(MainActivity::class.java).setup(); val a = c.get(); val p: Panel = priv(a, "panel"); val l: Link = priv(a, "link"); assertTrue(p.width > 0); shadowOf(android.os.Looper.getMainLooper()).idle()
        val b = java.io.ByteArrayOutputStream(); Files.write(Pattern.blank(), 0, b); Files.write(Pattern.blank().also { Pattern.setName(it, "SECOND") }, 1, b); val u = Uri.parse("content://x/tutor"); shadowOf(a.contentResolver).registerInputStream(u, b.toByteArray().inputStream()); a.importFile(); val i = shadowOf(a).nextStartedActivityForResult; assertEquals(Intent.ACTION_OPEN_DOCUMENT, i.intent.action); shadowOf(a).receiveResult(i.intent, Activity.RESULT_OK, Intent().setData(u)); repeat(100) { if (p.items.isEmpty()) { Thread.sleep(10); org.robolectric.shadows.ShadowLooper.idleMainLooper() } }; assertEquals(2, p.items.size); p.items[1].put(l.pat); assertEquals("SECOND", Pattern.name(l.pat)); assertTrue(p.back())
        a.rename(); val d = org.robolectric.shadows.ShadowAlertDialog.getLatestDialog() as AlertDialog; d.getButton(AlertDialog.BUTTON_POSITIVE).performClick(); shadowOf(android.os.Looper.getMainLooper()).idle()
        a.monitor(true); a.record(true); a.monitor(false); a.record(false); a.buzz(); p.saveTo(); p.back(); p.tab = Panel.Tab.EDIT; assertTrue(p.back()); @Suppress("DEPRECATION") a.onBackPressed(); assertFalse(a.isFinishing); @Suppress("DEPRECATION") a.onBackPressed(); assertTrue(a.isFinishing); c.pause().stop().destroy() }
}
