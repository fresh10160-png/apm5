// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

import android.Manifest
import android.app.*
import android.content.*
import android.content.pm.PackageManager
import android.os.*
import android.text.InputFilter
import android.text.InputType
import android.view.*
import android.widget.EditText

class MainActivity : Activity(), Host {
    private lateinit var usb: Usb; private lateinit var link: Link; private lateinit var panel: Panel; private lateinit var sound: Sound; private lateinit var moves: Moves; override lateinit var shelf: Shelf; private var after: (() -> Unit)? = null; private var backAt = -9999L
    override fun onCreate(b: Bundle?) { super.onCreate(b)
        usb = Usb(this) { link }; link = Link({ usb.send(it) }) { SystemClock.elapsedRealtime() }
        getSharedPreferences("app", MODE_PRIVATE).getString("pattern", null)?.let { link.seen(android.util.Base64.decode(it, 0)) }     // last seen, until the FM-1 is on the cable
        shelf = Shelf(java.io.File(filesDir, "patterns")); panel = Panel(this, link, this); moves = Moves(link, filesDir, shelf) { t -> panel.post { panel.say(t) } }; link.onChange = { panel.postInvalidateOnAnimation(); panel.post { moves.look() } }; sound = Sound(this) { panel }
        setContentView(panel); window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON); usb.start(); sound.start(); hide(); intent?.data?.let { open(it) } }
    override fun onNewIntent(i: Intent) { super.onNewIntent(i); i.data?.let { open(it) } }
    override fun onWindowFocusChanged(f: Boolean) { super.onWindowFocusChanged(f); if (f) hide() }
    override fun onPause() { super.onPause(); getSharedPreferences("app", MODE_PRIVATE).edit().putString("pattern", android.util.Base64.encodeToString(synchronized(link) { link.pat.copyOf(O.SIZE) }, 0)).apply() }
    override fun onDestroy() { sound.stop(); usb.stop(); super.onDestroy() }
    @Suppress("DEPRECATION") private fun hide() { if (Build.VERSION.SDK_INT >= 30) { window.setDecorFitsSystemWindows(false); window.insetsController?.let { it.hide(WindowInsets.Type.systemBars()); it.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE } }
        else window.decorView.systemUiVisibility = View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or View.SYSTEM_UI_FLAG_FULLSCREEN or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION or View.SYSTEM_UI_FLAG_LAYOUT_STABLE }
    @Deprecated("") override fun onBackPressed() { if (panel.back()) return; val t = SystemClock.elapsedRealtime(); if (t - backAt < 2000) { @Suppress("DEPRECATION") super.onBackPressed() } else { backAt = t; panel.say("BACK AGAIN TO CLOSE") } }

    override fun busy() = usb.busy
    override fun silent() = usb.silent
    override fun install() { try { startActivity(Intent(Intent.ACTION_VIEW, android.net.Uri.parse("https://fresh10160-png.github.io/apm5/install/"))) } catch (e: ActivityNotFoundException) { panel.say("NO BROWSER ON THIS PHONE") } }
    override fun onStart() { super.onStart(); usb.front(true) }
    override fun onStop() { usb.front(false); super.onStop() }
    override fun buzz() { panel.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY) }
    override fun importFile() { try { startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), 1) } catch (e: ActivityNotFoundException) { panel.say("NO FILE PICKER ON THIS PHONE") } }
    private var toWrite: ByteArray? = null
    override fun exportFile(name: String, data: ByteArray) { toWrite = data; try { startActivityForResult(Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE, name), 2) } catch (e: ActivityNotFoundException) { panel.say("NO FILE PICKER ON THIS PHONE") } }
    override fun onActivityResult(q: Int, r: Int, d: Intent?) { super.onActivityResult(q, r, d); val u = d?.data ?: return; if (r != RESULT_OK) return
        if (q == 1) open(u) else if (q == 2) try { val b = toWrite ?: throw java.io.IOException(); contentResolver.openOutputStream(u, "wt")!!.use { it.write(b) }; toWrite = null; panel.say("SAVED") } catch (e: Exception) { panel.say("COULD NOT WRITE THAT FILE") } }
    private fun open(u: android.net.Uri) { try { val name = contentResolver.query(u, arrayOf(android.provider.OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } ?: "FILE"
            panel.say("READING THE FILE"); Thread { try { val f = contentResolver.openInputStream(u)!!.use { Files.open(name, it) }; panel.post { panel.opened(name.uppercase(), f) } } catch (e: Exception) { panel.post { panel.say("COULD NOT READ THAT FILE") } } }.start() } catch (e: Exception) { panel.say("COULD NOT READ THAT FILE") } }
    override fun rename() { val e = EditText(this).apply { setText(Pattern.name(link.pat)); setSelection(text.length); filters = arrayOf(InputFilter.LengthFilter(10), InputFilter.AllCaps()); inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS; imeOptions = android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI }
        AlertDialog.Builder(this).setTitle("PATTERN NAME").setView(e).setPositiveButton("OK") { _, _ -> synchronized(link) { Pattern.setName(link.pat, e.text.toString()) }; panel.invalidate() }.setNegativeButton("CANCEL", null).setOnDismissListener { hide() }.show() }
    private fun withMic(f: () -> Unit) { val need = mutableListOf(Manifest.permission.RECORD_AUDIO); if (Build.VERSION.SDK_INT < 29) need += Manifest.permission.WRITE_EXTERNAL_STORAGE; if (need.all { checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED }) f() else { after = f; requestPermissions(need.toTypedArray(), 7) } }
    override fun onRequestPermissionsResult(q: Int, p: Array<out String>, g: IntArray) { if (q == 7) { if (g.isNotEmpty() && g.all { it == PackageManager.PERMISSION_GRANTED }) after?.invoke() else panel.say("ANDROID CALLS THE USB SOUND A MICROPHONE: ALLOW IT TO HEAR THE FM-1"); after = null } }
    override fun monitor(on: Boolean) { if (on) withMic { sound.monitor(true) } else sound.monitor(false) }
    override fun record(on: Boolean) { if (on) withMic { sound.record(true) } else sound.record(false) }
}
