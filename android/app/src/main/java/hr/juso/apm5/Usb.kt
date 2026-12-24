// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

import android.content.Context
import android.media.midi.*
import android.os.*

/** The FM-1 on the USB cable, as Android's MIDI service sees it. */
class Usb(ctx: Context, private val link: () -> Link) {
    private val mm: MidiManager? = ctx.getSystemService(MidiManager::class.java)
    private val th = HandlerThread("midi", Process.THREAD_PRIORITY_URGENT_AUDIO).also { it.start() }; private val h = Handler(th.looper)
    private var dev: MidiDevice? = null; private var inp: MidiInputPort? = null; private var outp: MidiOutputPort? = null; private var id = -1; private var lookAt = 0L
    /** the FM-1 is on the cable, but another app (the installer's browser tab, say) has hold of it */
    @Volatile var busy = false; private set
    @Volatile private var openAt = 0L
    /** on the cable, open, and saying nothing: another firmware is on it */
    val silent get() = openAt != 0L && !link().connected && SystemClock.elapsedRealtime() - openAt > 2500
    @Volatile private var want = true
    /** in the background the FM-1 is let go, so that the installer's page (or another app) can have it */
    fun front(on: Boolean) { want = on; h.post { if (on) { lookAt = 0L } else { busy = false; drop() } } }
    private val rx = object : MidiReceiver() { override fun onSend(m: ByteArray, off: Int, n: Int, t: Long) = link().receive(m, off, n) }
    fun send(b: ByteArray) { try { inp?.send(b, 0, b.size) } catch (e: java.io.IOException) { h.post { drop() } } }
    private val cb = object : MidiManager.DeviceCallback() { override fun onDeviceAdded(i: MidiDeviceInfo) { h.post { take(i) } }; override fun onDeviceRemoved(i: MidiDeviceInfo) { h.post { busy = false; if (i.id == id) drop() } } }
    private fun name(i: MidiDeviceInfo) = listOf(MidiDeviceInfo.PROPERTY_NAME, MidiDeviceInfo.PROPERTY_PRODUCT, MidiDeviceInfo.PROPERTY_MANUFACTURER).joinToString(" ") { i.properties.getString(it) ?: "" }.uppercase()
    private fun take(i: MidiDeviceInfo) { if (!want || dev != null || i.type != MidiDeviceInfo.TYPE_USB || i.inputPortCount == 0 || i.outputPortCount == 0) return; val n = name(i); if ("APM-5" !in n && "FM-1" !in n && "FM1" !in n) return
        id = i.id; mm?.openDevice(i, { d -> if (d == null) { id = -1; return@openDevice }; dev = d; inp = d.openInputPort(0); outp = d.openOutputPort(0); outp?.connect(rx); if (inp == null || outp == null) { busy = true; drop() } else { busy = false; if (!want) drop() else { openAt = SystemClock.elapsedRealtime(); link().open() } } }, h) }
    private fun drop() { link().close(); try { outp?.disconnect(rx); inp?.close(); outp?.close(); dev?.close() } catch (_: java.io.IOException) {}; dev = null; inp = null; outp = null; id = -1; openAt = 0L; link().onChange() }
    private val tick = object : Runnable { override fun run() { if (dev != null) link().tick() else { val t = SystemClock.elapsedRealtime(); if (t - lookAt > 1500) { lookAt = t; look() } }; h.postDelayed(this, if (dev != null) 5L else 200L) } }
    @Suppress("DEPRECATION") private fun look() { if (id == -1) mm?.devices?.forEach { take(it) } }
    fun start() { val m = mm ?: return; m.registerDeviceCallback(cb, h); h.post { look() }; h.post(tick) }
    fun stop() { mm?.unregisterDeviceCallback(cb); h.removeCallbacks(tick); h.post { drop(); th.quitSafely() } }
}
