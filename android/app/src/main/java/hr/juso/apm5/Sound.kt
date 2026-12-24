// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

import android.annotation.SuppressLint
import android.content.*
import android.media.*
import android.os.*
import android.provider.MediaStore
import java.io.*
import kotlin.math.*

/** The FM-1's own sound off the USB cable: heard through the phone, and kept as a WAV file. */
class Sound(private val ctx: Context, private val ui: () -> Panel) {
    private val am = ctx.getSystemService(AudioManager::class.java); private val main = Handler(Looper.getMainLooper())
    @Volatile private var run = false; private var th: Thread? = null; @Volatile private var mon = false; @Volatile private var rec: Wav? = null
    private fun source() = am.getDevices(AudioManager.GET_DEVICES_INPUTS).firstOrNull { it.type == AudioDeviceInfo.TYPE_USB_DEVICE || it.type == AudioDeviceInfo.TYPE_USB_HEADSET }
    /** headphones if there are any, else the phone's speaker: never back into the FM-1 */
    private fun sink(): AudioDeviceInfo? { val o = am.getDevices(AudioManager.GET_DEVICES_OUTPUTS); return listOf(AudioDeviceInfo.TYPE_WIRED_HEADPHONES, AudioDeviceInfo.TYPE_WIRED_HEADSET, AudioDeviceInfo.TYPE_BLUETOOTH_A2DP, AudioDeviceInfo.TYPE_BUILTIN_SPEAKER).firstNotNullOfOrNull { t -> o.firstOrNull { it.type == t } } }
    private val cb = object : AudioDeviceCallback() { override fun onAudioDevicesAdded(a: Array<out AudioDeviceInfo>) = look(); override fun onAudioDevicesRemoved(a: Array<out AudioDeviceInfo>) = look() }
    fun start() { am.registerAudioDeviceCallback(cb, main); look() }
    fun stop() { am.unregisterAudioDeviceCallback(cb); mon = false; endRec(); run = false }
    private fun look() { val s = source(); ui().usbIn = s != null; if (s == null && run) { endRec(); mon = false; run = false; ui().monitoring = false; ui().recording = false }; ui().postInvalidate() }
    fun monitor(on: Boolean) { mon = on; ui().monitoring = on; go() }
    fun record(on: Boolean) { if (on) { if (source() == null) { ui().say("NO SOUND FROM THE FM-1 ON THE CABLE"); return }; try { rec = Wav(ctx, "APM-5 ${java.text.SimpleDateFormat("yyyy-MM-dd HH.mm.ss", java.util.Locale.US).format(java.util.Date())}.wav"); ui().recording = true; ui().recSecs = 0 } catch (e: IOException) { ui().say("NO ROOM TO RECORD") } } else endRec(); go() }
    private fun endRec() { val r = rec ?: return; rec = null; ui().recording = false; main.postDelayed({ try { r.close(); ui().soundNote = "SAVED: ${r.where}"; ui().say("SAVED IN ${r.where}") } catch (e: IOException) { ui().say("THE RECORDING COULD NOT BE SAVED") }; ui().invalidate() }, 120) }
    private fun go() { if ((mon || rec != null) && !run) { if (source() == null) { mon = false; ui().monitoring = false; ui().say("NO SOUND FROM THE FM-1 ON THE CABLE"); return }; run = true; th = Thread({ loop() }, "sound").also { it.start() } }; ui().postInvalidate() }

    @SuppressLint("MissingPermission")
    private fun loop() { Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO); val sr = 48000; var r: AudioRecord? = null; var t: AudioTrack? = null
        try { val fi = AudioFormat.Builder().setSampleRate(sr).setChannelMask(AudioFormat.CHANNEL_IN_STEREO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build(); val min = AudioRecord.getMinBufferSize(sr, AudioFormat.CHANNEL_IN_STEREO, AudioFormat.ENCODING_PCM_16BIT)
            r = AudioRecord.Builder().setAudioSource(if (am.getProperty(AudioManager.PROPERTY_SUPPORT_AUDIO_SOURCE_UNPROCESSED) == "true") MediaRecorder.AudioSource.UNPROCESSED else MediaRecorder.AudioSource.VOICE_RECOGNITION).setAudioFormat(fi).setBufferSizeInBytes(max(min, 4096) * 2).build(); r.preferredDevice = source()
            val omin = AudioTrack.getMinBufferSize(sr, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT)
            t = AudioTrack.Builder().setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build()).setAudioFormat(AudioFormat.Builder().setSampleRate(sr).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build()).setBufferSizeInBytes(max(omin, 2048)).setPerformanceMode(AudioTrack.PERFORMANCE_MODE_LOW_LATENCY).build(); t.preferredDevice = sink()
            r.startRecording(); t.play(); val b = ShortArray(384); val zero = ShortArray(384); var frames = 0L; var lv = 0f; var cnt = 0; var from: Wav? = null
            while (run && (mon || rec != null)) { val n = r.read(b, 0, b.size); if (n <= 0) break
                val w = rec; if (w != null) { if (w !== from) { from = w; frames = 0 }; try { w.write(b, n) } catch (e: IOException) { endRec() }; frames += n / 2; ui().recSecs = (frames / sr).toInt() }
                t.write(if (mon) b else zero, 0, n, AudioTrack.WRITE_NON_BLOCKING)
                var pk = 0; for (i in 0 until n) pk = max(pk, abs(b[i].toInt())); lv = max(pk / 32768f, lv * .97f); if (++cnt % 6 == 0) { val sc = ui().scope; for (i in 0 until 128) { sc[2 * i] = b[min(2 * i, n - 1)] / 32768f; sc[2 * i + 1] = b[min(2 * i + 2, n - 2) and 1.inv()] / 32768f }; ui().level = 20 * log10(max(lv, 1e-5f)); ui().postInvalidateOnAnimation() } }
        } catch (e: Exception) { ui().post { ui().say("THE PHONE DID NOT OPEN THE FM-1'S SOUND") } }
        finally { try { r?.stop() } catch (_: Exception) {}; r?.release(); try { t?.stop() } catch (_: Exception) {}; t?.release(); run = false; mon = false; ui().monitoring = false; ui().level = -99f; ui().postInvalidate() } }

    /** 16-bit stereo WAV, in Music/APM-5 */
    class Wav(private val ctx: Context, val name: String) { private val uri: android.net.Uri?; private val f: RandomAccessFile?; private val pfd: ParcelFileDescriptor?; private val out: BufferedOutputStream; private val ch: java.nio.channels.FileChannel; private var bytes = 0L; val where: String
        init { if (Build.VERSION.SDK_INT >= 29) { val v = ContentValues().apply { put(MediaStore.Audio.Media.DISPLAY_NAME, name); put(MediaStore.Audio.Media.MIME_TYPE, "audio/x-wav"); put(MediaStore.Audio.Media.RELATIVE_PATH, "Music/APM-5"); put(MediaStore.Audio.Media.IS_PENDING, 1) }
                uri = ctx.contentResolver.insert(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, v) ?: throw IOException(); pfd = ctx.contentResolver.openFileDescriptor(uri, "rw") ?: throw IOException(); f = null; val o = FileOutputStream(pfd.fileDescriptor); ch = o.channel; out = BufferedOutputStream(o, 65536); where = "MUSIC/APM-5" }
            else { uri = null; pfd = null; @Suppress("DEPRECATION") val d = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "APM-5"); d.mkdirs(); val o = FileOutputStream(File(d, name)); f = null; ch = o.channel; out = BufferedOutputStream(o, 65536); where = "MUSIC/APM-5" }
            out.write(head(0)) }
        private fun head(n: Long): ByteArray = java.nio.ByteBuffer.allocate(44).order(java.nio.ByteOrder.LITTLE_ENDIAN).put("RIFF".toByteArray()).putInt((n + 36).toInt()).put("WAVEfmt ".toByteArray()).putInt(16).putShort(1).putShort(2).putInt(48000).putInt(192000).putShort(4).putShort(16).put("data".toByteArray()).putInt(n.toInt()).array()
        private val bb = ByteArray(8192)
        fun write(s: ShortArray, n: Int) { for (i in 0 until n) { bb[2 * i] = s[i].toByte(); bb[2 * i + 1] = (s[i].toInt() shr 8).toByte() }; out.write(bb, 0, 2 * n); bytes += 2 * n }
        fun close() { out.flush(); ch.position(0); ch.write(java.nio.ByteBuffer.wrap(head(bytes))); out.close(); pfd?.close(); if (uri != null) ctx.contentResolver.update(uri, ContentValues().apply { put(MediaStore.Audio.Media.IS_PENDING, 0) }, null, null) } }
}
