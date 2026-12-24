// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

/** The pattern, byte for byte as the FM-1 holds it (pat_t in the firmware), and what every byte means. */
object O {
    const val NAME = 4; const val UNI = 15; const val DET = 16; const val BEAT = 17; const val SWING = 18; const val REVERSE = 19
    const val BPM = 20; const val GATE = 22; const val GAIN = 24; const val DRIVE = 25; const val AMP = 26; const val DLPF = 27; const val DLEVEL = 28
    const val EQ = 29; const val FTRIG = 36; const val FLOOP = 37; const val FLEN = 38; const val FPRM = 39; const val FON = 43
    const val SCENE = 47; const val BAL = 48; const val FXT = 49; const val FXV = 50; const val FXP = 51; const val MUTE = 52
    const val PART = 53; const val EL = 73; const val SC = 195; const val SEQ = 243; const val FEG = 651; const val SIZE = 1420
    const val FEG_N = 192; const val Q_SIZE = 102
    const val Q_NOTE = 6; const val Q_VEL = 0x16; const val Q_GL = 0x26; const val Q_PIT = 0x36; const val Q_GH = 0x46; const val Q_MUTE = 0x56
    const val NONE = 0x3FFF
    const val SONG = SIZE; const val MEAS = 256; const val KEYS = SONG + 7 * MEAS; const val NKEY = 36; const val MEM = KEYS + NKEY      // after the pattern: the Song in hand, Pattern Select's keys
    fun seq(t: Int, q: Int, i: Int) = SEQ + Q_SIZE * t + q + i
    fun part(t: Int, m: Int) = PART + 5 * t + m
}

/** el(): an address of the voice's element as Yamaha published it, in the pattern. */
fun el(a: Int) = O.EL + a

enum class Kind { B1, B2, LE16, FX }

/** One parameter: where, its range, the middle (or -1) and how its value reads. */
class Prm(val name: String, val at: Int, val lo: Int, val hi: Int, val mid: Int = -1, val kind: Kind = Kind.B1, val opts: Array<String>? = null, val fmt: ((Int) -> String)? = null) {
    val bytes get() = if (kind == Kind.B1) 1 else 2
    fun get(p: ByteArray): Int { val a = p[at].toInt() and 255
        return when (kind) { Kind.B1 -> a; Kind.B2 -> (a and 1 shl 7) or (p[at + 1].toInt() and 127); Kind.LE16 -> a or (p[at + 1].toInt() and 255 shl 8)
            Kind.FX -> { val v = p[at + 1].toInt() and 255; if (a == 0) v else 1 + a * 3 + v } } }
    fun put(p: ByteArray, v0: Int) { val v = v0.coerceIn(lo, hi)
        when (kind) { Kind.B1 -> p[at] = v.toByte(); Kind.B2 -> { p[at] = (v shr 7 and 1).toByte(); p[at + 1] = (v and 127).toByte() }
            Kind.LE16 -> { p[at] = v.toByte(); p[at + 1] = (v shr 8).toByte() }
            Kind.FX -> { p[at] = (if (v < 4) 0 else (v - 1) / 3).toByte(); p[at + 1] = (if (v < 4) v else (v - 1) % 3).toByte() } } }
    fun text(v: Int): String = opts?.let { it.getOrElse(v - lo) { "?" } } ?: fmt?.invoke(v) ?: if (mid >= 0) signed(v - mid) else v.toString()
    companion object { fun signed(v: Int) = if (v > 0) "+$v" else "$v" }
}

object T {
    val WAVE1 = arrayOf("SAW", "PULSE", "SAW2", "MIX", "MULTI"); val WAVE1S = arrayOf("SAW", "PULSE", "INNER1", "INNER2", "INNER3", "SQUARE", "NOISE")
    val WAVE2 = arrayOf("SAW", "PULSE", "SAW2", "MIX", "TRI", "SINE"); val SYNC = arrayOf("OFF", "1 M>S", "2 > 1"); val KEY = arrayOf("POLY", "MONO", "LEGATO")
    val FT = arrayOf("24 DB", "18 DB", "12 DB", "BPF", "HPF", "BEF"); val ON = arrayOf("OFF", "ON")
    val LFO = arrayOf("SINE", "SIN +", "SIN ++", "S180 +", "S180 ++", "TRI", "TRI +", "TRI ++", "T180 +", "T180 ++", "SQUARE", "SQ ++", "SQ180 ++", "SAW DN", "S DN ++", "SAW UP", "S UP ++", "S/H", "S/H ++", "S/H 2", "S/H2 ++")
    val SRC = arrayOf("FIXED", "PEG", "FEG", "LFO1", "LFO2"); val FM2 = arrayOf("VCO2 F", "VCO1", "SUB", "PEG", "FEG", "LFO1", "LFO2", "VCO2")
    val PWS = arrayOf("FIXED", "PEG", "FEG", "LFO1", "LFO2", "LFO2 P", "LFO2 F", "VCO"); val VSW = arrayOf("VCO1", "VCO2", "BOTH"); val FMA = arrayOf("BOTH", "MASTER", "SLAVE")
    val FX = arrayOf("DELAY 1", "DELAY 2", "DELAY 3", "REVERB", "FLANGER 1", "FLANGER 2", "CHORUS", "PHASER 1", "PHASER 2", "PHASER 3", "AMP 1", "AMP 2", "AMP 3")
    val AMP = arrayOf("OFF", "STACK", "COMBO", "TUBE"); val GAIN = arrayOf("0 DB", "+6 DB", "+12 DB"); val DIR = arrayOf("FWD", "REV")
    val LOOP = arrayOf("OFF", "FORWARD", "FWD HALF", "ALTERNATE", "ALT HALF"); val TRIG = arrayOf("FREE", "MIDI", "NOTES", "SEQ")
    val FEGP = arrayOf("OFF", "PEG DEC", "PEG DEPTH", "PEG SW", "PORTA", "LFO1 WAVE", "LFO1 SPEED", "LFO1 DELAY", "LFO2 SPEED", "SYNC", "SYNC PITCH", "SYNC DEPTH", "SYNC SRC", "SYNC SW", "FM DEPTH", "FM SRC1", "FM SRC2",
        "VCO1 WAVE", "VCO1 PITCH", "VCO1 FINE", "VCO1 EDGE", "VCO1 PW", "VCO1 PWM", "PWM1 SRC", "PITCH MOD1", "VCO2 WAVE", "VCO2 PITCH", "VCO2 FINE", "VCO2 EDGE", "VCO2 PW", "VCO2 PWM", "PWM2 SRC", "PITCH MOD2",
        "VCO1 LEVEL", "VCO2 LEVEL", "RING", "NOISE", "FEG ATTACK", "FEG DECAY", "FEG SUSTAIN", "FEG RELEASE", "HPF", "VCF TYPE", "CUTOFF", "RESONANCE", "FEG DEPTH", "FEG VELO", "KEY TRACK", "FILTER MOD",
        "AEG ATTACK", "AEG DECAY", "AEG SUSTAIN", "AEG RELEASE", "FEEDBACK", "VOLUME", "AEG VELO", "AMP MOD", "PEG ATTACK", "LFO2 WAVE", "FM ALGO", "VCO 1/2", "FX PARAM", "FX WET", "PAN", "LEVEL")
    private val MP2F = intArrayOf(0, 0, 0, 0, 1, 2, 4, 6, 7, 8, 10, 11, 14, 18, 19, 20, 21, 22, 24, 26, 27, 28, 29, 30, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 43, 44, 45, 48, 49, 50, 51, 52, 53, 54, 56, 0, 57)
    val MXP = Array(47) { when (it) { 0 -> "OFF"; 1 -> "TUNE"; 2 -> "BEND +"; 3 -> "BEND -"; 45 -> "DIST"; else -> FEGP[MP2F[it]] } }
    val MXS = Array(115) { when { it == 0 -> "OFF"; it in 96..106 -> arrayOf("AFTER T", "BEND", "KEY TRACK", "VELOCITY", "KEY RANDOM", "MOD WHEEL", "FOOT V", "FOOT CTRL", "FOOT SW", "RIBBON X", "RIBBON Z")[it - 96]; it > 106 -> "KNOB ${it - 106}"; else -> "CC $it" } }
    private val DRUMG = listOf(0 to "PULSE BASS", 12 to "SINE BASS", 24 to "PICK BASS", 36 to "KICK", 51 to "SNARE", 65 to "RIM", 67 to "HH CL 1", 68 to "HH OP 1", 69 to "HH CL 2", 70 to "HH OP 2", 71 to "HH CL 3", 72 to "HH OP 3", 73 to "HH CL 4", 74 to "HH OP 4",
        75 to "TOM", 80 to "CRASH", 81 to "RIDE", 82 to "BELL", 83 to "TAMBOURINE", 84 to "TABLA", 87 to "UDU", 90 to "CLAVES", 91 to "MARACAS", 92 to "SHAKER", 93 to "CLAP", 94 to "SCRATCH", 98 to "RIPPER", 99 to "ZAP", 101 to "REV LOW", 102 to "VIBRASLAP",
        103 to "METAL", 104 to "CLICK", 105 to "GTR ATTACK", 106 to "GTR POWER", 107 to "STAB", 108 to "SLOW BASS", 109 to "FINGER BASS", 110 to "SYNTH BASS", 114 to "DIGITAL", 121 to "")
    /** the rhythm sounds as a list to choose from: the three basses once each, their notes stay with the steps; then all the others */
    const val KINDS = 88
    fun kind(n: Int) = if (n < 36) n / 12 else n - 33
    fun ofKind(k: Int, was: Int) = if (k < 3) k * 12 + (if (was < 36) was % 12 else 0) else k + 33
    fun kindName(k: Int) = if (k < 3) DRUMG[k].second else DRUM[k + 33]
    val DRUM = Array(121) { n -> val g = DRUMG.indexOfLast { it.first <= n }; if (DRUMG[g + 1].first - DRUMG[g].first > 1) "${DRUMG[g].second} ${n - DRUMG[g].first + 1}" else DRUMG[g].second }
    private val N = arrayOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")
    fun note(n: Int) = N[n % 12] + (n / 12 - 2)
    fun hz(v: Int): String { if (v >= 60) return "THRU"; val h = 20 * Math.pow(2.0, v / 6.0); return if (h >= 1000) "%.1fK".format(java.util.Locale.US, h / 1000) else "%.0f".format(java.util.Locale.US, h) }
    fun pan(v: Int) = when { v == 0 -> "RND"; v == 64 -> "CTR"; v < 64 -> "L${64 - v}"; else -> "R${v - 64}" }
    fun len(v: Int) = when (v) { 2 -> "1/2 BAR"; 3 -> "1 BAR"; 4 -> "3/2 BAR"; 5 -> "2 BARS"; 6 -> "3 BARS"; 7 -> "4 BARS"; 8 -> "6 BARS"; 9 -> "8 BARS"; else -> "${v / 10}.${v % 10} S" }
}

/** Every parameter, by the group it is edited in. */
object Params {
    private fun e(n: String, a: Int, lo: Int = 0, hi: Int = 127, o: Array<String>? = null, f: ((Int) -> String)? = null) = Prm(n, el(a), lo, hi, -1, Kind.B1, o, f)
    private fun s(n: String, a: Int, lo: Int = 0, hi: Int = 127) = Prm(n, el(a), lo, hi, 64)
    private fun w(n: String, a: Int, lo: Int = 0, mid: Int = -1) = Prm(n, el(a), lo, 255, mid, Kind.B2)
    val cutoff = e("CUTOFF", 0x33); val reso = Prm("RESONANCE", el(0x34), 13, 127, 25); val fegDep = w("FEG DEPTH", 0x35, 0, 128); val ftype = e("TYPE", 0x32, 0, 5, T.FT)
    val porta = e("PORTAMENTO", 0x07); val bal = Prm("VCO 1/2", O.BAL, 0, 127, 64); val fmDep = s("FM DEPTH", 0x14); val syncPit = s("SYNC PITCH", 0x10); val noise = e("NOISE", 0x2C)
    val key = e("KEY MODE", 0, 0, 2, T.KEY); val uni = Prm("UNISON", O.UNI, 0, 1, opts = T.ON); val wave1 = Prm("VCO 1", el(0x17), 0, 6, opts = T.WAVE1S); val sync = e("SYNC", 0x0F, 0, 2, T.SYNC); val wave2 = e("VCO 2", 0x20, 0, 5, T.WAVE2)
    val aeg = listOf(e("ATTACK", 0x3A), e("DECAY", 0x3B), e("SUSTAIN", 0x3C), e("RELEASE", 0x3D)); val feg = listOf(e("ATTACK", 0x2D), e("DECAY", 0x2E), e("SUSTAIN", 0x2F), e("RELEASE", 0x30))
    val lfoSpd = w("SPEED", 0x0A); val lfoWave = e("WAVE", 0x09, 0, 20, T.LFO)
    val fx = Prm("TYPE", O.FXT, 0, 12, -1, Kind.FX, T.FX); val fxp = Prm("PARAM", O.FXP, 0, 127); val dist = e("DIST", 0x43, 0, 1, T.ON)
    val bpm = Prm("BPM", O.BPM, 200, 3000, -1, Kind.LE16) { "${it / 10}.${it % 10}" }; val swing = Prm("SWING", O.SWING, 50, 83) { "$it%" }; val beat = Prm("BEAT", O.BEAT, 8, 16) { "$it" }
    val gate = Prm("GATE TIME", O.GATE, 1, 200, -1, Kind.LE16) { "$it%" }; val rev = Prm("PLAY", O.REVERSE, 0, 1, opts = T.DIR)
    fun part(t: Int, m: Int): Prm = PARTS[t][m]
    private val PARTS = Array(4) { t -> arrayOf(Prm("VOLUME", O.part(t, 0), 0, 127), Prm("PAN", O.part(t, 1), if (t == 0) 1 else 0, 127, 64) { T.pan(it) }, Prm("FX SEND", O.part(t, 2), 0, 127), Prm("CUTOFF", O.part(t, 3), 0, 127, 64), Prm("RESO", O.part(t, 4), 0, 127, 64)) }
    val wet = PARTS[0][2]
    val fegLen = Prm("LENGTH", O.FLEN, 2, 0x60) { T.len(it) }; val fegLoop = Prm("LOOP", O.FLOOP, 0, 4, opts = T.LOOP); val fegTrig = Prm("TRIGGER", O.FTRIG, 0, 3, opts = T.TRIG)
    class Group(val name: String, val p: List<Prm>)
    val groups = listOf(
        Group("VCO 1", listOf(wave1, e("EDGE", 0x1A), e("PULSE W", 0x1B), s("PWM DEPTH", 0x1C), e("PWM SRC", 0x1D, 0, 7, T.PWS), s("COARSE", 0x18), s("FINE", 0x19, 14, 114), w("PITCH MOD", 0x1E, 1, 128), Prm("OCTAVE", el(0x75), 0x3E, 0x42, 64))),
        Group("VCO 2", listOf(wave2, e("EDGE", 0x23), e("PULSE W", 0x24), s("PWM DEPTH", 0x25), e("PWM SRC", 0x26, 0, 7, T.PWS), s("COARSE", 0x21), s("FINE", 0x22, 14, 114), w("PITCH MOD", 0x27, 1, 128))),
        Group("SYNC, FM", listOf(sync, syncPit, s("SYNC DEPTH", 0x11), e("SYNC SRC", 0x12, 0, 4, T.SRC), e("PITCH TO", 0x13, 1, 3, T.FMA), fmDep, e("FM DEP SRC", 0x15, 0, 4, T.SRC), e("FM SOURCE", 0x16, 0, 7, T.FM2), e("FM ALGO", 0x79, 1, 3, T.FMA))),
        Group("MIXER", listOf(e("VCO 1", 0x29), e("VCO 2", 0x2A), e("RING", 0x2B), noise, bal, e("FEEDBACK", 0x3E), e("VOLUME", 0x3F), uni, Prm("DETUNE", O.DET, 1, 32))),
        Group("FILTER", listOf(ftype, cutoff, reso, e("HPF", 0x31), fegDep, s("FEG VELO", 0x37), s("KEY TRACK", 0x38, 0x20, 0x7F))),
        Group("ENVELOPES", aeg.mapIndexed { i, q -> Prm("AEG " + q.name, q.at, 0, 127) } + feg.map { Prm("FEG " + it.name, it.at, 0, 127) } + listOf(e("PEG ATTACK", 0x76), e("PEG DECAY", 0x03), s("PEG DEPTH", 0x04), e("PEG TO", 0x05, 1, 3, T.VSW), s("AEG VELO", 0x40))),
        Group("LFO", listOf(lfoSpd, lfoWave, e("DELAY", 0x0B + 1), e("RESET", 0x08, 0, 1, T.ON), s("TO AMP", 0x41), s("TO FILTER", 0x39), w("TO PITCH 1", 0x1E, 1, 128), w("TO PITCH 2", 0x27, 1, 128), w("LFO 2 SPEED", 0x0D), e("LFO 2 WAVE", 0x77, 0, 20, T.LFO))),
        Group("KEYS", listOf(key, porta, e("PORTA MODE", 0x06, 0, 1, arrayOf("NORMAL", "FINGERED")), s("BEND +", 0x01, 0x28, 0x58), s("BEND -", 0x02, 0x28, 0x58))),
        Group("MATRIX", List(45) { i -> val n = i / 3 + 1; when (i % 3) { 0 -> e("$n SOURCE", 0x44 + i, 0, 114, T.MXS); 1 -> e("$n PARAM", 0x44 + i, 0, 46, T.MXP); else -> s("$n DEPTH", 0x44 + i) } }),
        Group("DIST, EQ", listOf(dist, Prm("DRY / WET", el(0x42), 1, 127, 64) { if (it == 64) "D=W" else if (it < 64) "D${64 - it}" else "W${it - 64}" }, Prm("DRIVE", O.DRIVE, 0, 100), Prm("AMP", O.AMP, 0, 3, opts = T.AMP), Prm("LPF", O.DLPF, 0x22, 0x3C) { T.hz(it) }, Prm("LEVEL", O.DLEVEL, 0, 100), Prm("GAIN", O.GAIN, 0, 2, opts = T.GAIN),
            Prm("LOW FREQ", O.EQ, 4, 0x28) { T.hz(it) }, Prm("LOW", O.EQ + 1, 0x34, 0x4C, 64), Prm("MID FREQ", O.EQ + 2, 0x0E, 0x36) { T.hz(it) }, Prm("MID", O.EQ + 3, 0x34, 0x4C, 64), Prm("MID Q", O.EQ + 4, 10, 120) { "${it / 10}.${it % 10}" }, Prm("HIGH FREQ", O.EQ + 5, 0x1C, 0x3A) { T.hz(it) }, Prm("HIGH", O.EQ + 6, 0x34, 0x4C, 64))),
        Group("EFFECT", listOf(fx, fxp, wet)),
        Group("TRACKS", (0..3).flatMap { t -> val n = if (t == 0) "SYNTH" else "RHYTHM $t"; PARTS[t].take(if (t == 0) 3 else 5).map { q -> Prm((if (t == 0) "SYN " else "R$t ") + q.name, q.at, q.lo, q.hi, q.mid, fmt = q.fmt) } }),
        Group("PLAY", listOf(bpm, swing, beat, gate, rev)), Group("UTILITY", emptyList()))
    /** VCO 1's list of waves depends on SYNC. */
    fun opts(q: Prm, p: ByteArray): Array<String>? = if (q === wave1 && p[el(0x0F)].toInt() == 0) T.WAVE1 else q.opts
    fun text(q: Prm, p: ByteArray): String { val v = q.get(p); val o = opts(q, p); return if (o != null) o.getOrElse(v - q.lo) { "?" } else q.text(v) }
    /** as the FM-1 names them once the wave is another thing */
    fun name(q: Prm, p: ByteArray): String { val noSync = p[el(0x0F)].toInt() == 0; val multi = noSync && p[el(0x17)] >= 4
        return when { multi && q.at == el(0x1B) -> "MULTI MIX"; multi && q.at == el(0x1C) -> "MULTI DET"; p[el(0x20)] >= 4 && q.at == el(0x25) -> "CROSS MOD"; else -> q.name } }
}

object Pattern {
    val INIT: ByteArray by lazy { blank() }
    fun name(p: ByteArray) = String(CharArray(10) { val c = p[O.NAME + it].toInt() and 127; if (c < 32) ' ' else c.toChar() }).trimEnd()
    fun setName(p: ByteArray, s: String) { val u = s.uppercase(); for (i in 0..9) p[O.NAME + i] = (u.getOrElse(i) { ' ' }.code.let { if (it in 32..90) it else 32 }).toByte() }
    /** the firmware's empty pattern */
    fun blank(): ByteArray { val b = ByteArray(O.SIZE); fun s(a: Int, v: Int) { b[a] = v.toByte() }
        "AMP5".forEachIndexed { i, c -> s(i, c.code) }; setName(b, "INIT")
        val e = intArrayOf(1, 0x42, 2, 0x3E, 4, 0x40, 5, 3, 0x0B, 0x53, 0x0E, 0x1F, 0x10, 0x40, 0x11, 0x40, 0x13, 3, 0x14, 0x40, 0x18, 0x40, 0x19, 0x40, 0x1A, 100, 0x1B, 0x40, 0x1C, 0x40, 0x1D, 4, 0x1E, 1, 0x21, 0x40, 0x22, 0x40, 0x23, 127, 0x24, 0x40, 0x25, 0x40, 0x26, 4, 0x27, 1,
            0x29, 127, 0x2E, 64, 0x2F, 127, 0x30, 85, 0x33, 100, 0x34, 25, 0x35, 1, 0x36, 0x20, 0x37, 0x40, 0x38, 0x40, 0x39, 0x40, 0x3B, 64, 0x3C, 127, 0x3D, 36, 0x3F, 105, 0x40, 0x40, 0x41, 0x40, 0x42, 1, 0x75, 0x40, 0x77, 5, 0x79, 3)
        for (i in e.indices step 2) s(el(e[i]), e[i + 1])
        for (i in 0..14) s(el(0x46 + 3 * i), 0x40)
        s(O.DET, 6); s(O.BEAT, 16); s(O.SWING, 50); s(O.BPM, 1200 and 255); s(O.BPM + 1, 1200 shr 8); s(O.GATE, 100); s(O.DRIVE, 50); s(O.AMP, 1); s(O.DLPF, 0x30); s(O.DLEVEL, 60)
        intArrayOf(0x11, 0x40, 0x28, 0x40, 0x0A, 0x34, 0x40).forEachIndexed { i, v -> s(O.EQ + i, v) }
        s(O.FTRIG, 3); s(O.FLOOP, 1); s(O.FLEN, 5); s(O.BAL, 64)
        for (t in 0..3) { s(O.part(t, 0), intArrayOf(100, 121, 91, 116)[t]); s(O.part(t, 1), 64); s(O.part(t, 3), 64); s(O.part(t, 4), 64); s(O.SEQ + 102 * t, 7); s(O.SEQ + 102 * t + 1, 16)
            for (i in 0..15) { s(O.seq(t, O.Q_NOTE, i), intArrayOf(60, 50, 73, 63)[t]); s(O.seq(t, O.Q_VEL, i), if (t > 0) 112 else 100); s(O.seq(t, O.Q_GL, i), if (t > 0) 0x3F else 0x3C); s(O.seq(t, O.Q_GH, i), if (t > 0) 1 else 0); s(O.seq(t, O.Q_MUTE, i), 1) } }
        scene(b, 0); scene(b, 1); return b }
    /** a scene's 24 bytes against the element: S address to E address (two-byte ones marked) */
    private val SCE = intArrayOf(0, 0x0A, 1, 0x0B, 2, 0x3A, 3, 0x3B, 4, 0x3C, 5, 0x3D, 6, 0x2D, 7, 0x2E, 8, 0x2F, 9, 0x30, 10, 7, 11, 0x10, 12, 0x14, 13, 0x2C, 14, 0x32, 15, 0x33, 16, 0x34, 17, 0x35, 18, 0x36)
    fun scene(p: ByteArray, n: Int, e: (Int) -> Byte = { p[el(it)] }) { val q = O.SC + 24 * n
        for (i in SCE.indices step 2) p[q + SCE[i]] = e(SCE[i + 1])
        p[q + 0x13] = p[O.BAL]; p[q + 0x14] = p[O.PART]; p[q + 0x15] = p[O.PART + 1]; p[q + 0x16] = p[O.PART + 2]; p[q + 0x17] = p[O.FXP] }
    /** the FM-1's Scene knob, done here when no FM-1 is connected */
    fun morph(p: ByteArray, x: Int) { val a = O.SC; val b = O.SC + 24; p[O.SCENE] = x.toByte()
        fun mix(i: Int) = ((p[a + i].toInt() and 127) * (127 - x) + (p[b + i].toInt() and 127) * x + 63) / 127
        fun mix2(i: Int) = (((p[a + i].toInt() and 1 shl 7) + (p[a + i + 1].toInt() and 127)) * (127 - x) + ((p[b + i].toInt() and 1 shl 7) + (p[b + i + 1].toInt() and 127)) * x + 63) / 127
        for (i in SCE.indices step 2) { val s = SCE[i]; if (s == 1 || s == 18) continue
            if (s == 0 || s == 17) { val v = mix2(s); p[el(SCE[i + 1])] = (v shr 7).toByte(); p[el(SCE[i + 1]) + 1] = (v and 127).toByte() }
            else if (s == 14) p[el(0x32)] = p[(if (x < 64) a else b) + 14] else p[el(SCE[i + 1])] = mix(s).toByte() }
        p[O.BAL] = mix(0x13).toByte(); p[O.PART] = mix(0x14).toByte(); p[O.PART + 1] = mix(0x15).toByte(); p[O.PART + 2] = mix(0x16).toByte(); p[O.FXP] = mix(0x17).toByte() }
    fun patName(n: Int, fact: Int) = if (n < fact) "P.%03d".format(n + 1) else "U.%03d".format(n - fact + 1)
}

/** The Song in hand, in the same memory after the pattern: 256 measures of seven bytes (PROTOCOL.md). A measure sets nothing where it holds 0. */
object Song {
    const val END = 255; const val PIT = 0; const val BPM = 1; const val SWING = 2; const val GATE = 3; const val BEAT = 4; const val WAY = 5; const val MUTE = 6
    val NAMES = arrayOf("PITCH", "BPM", "SWING", "GATE TIME", "BEAT", "PLAY", "MUTES")
    private val LO = intArrayOf(1, 200, 50, 1, 1, 1, 128); private val HI = intArrayOf(49, 3000, 83, 200, 3, 2, 143)
    private fun u(m: ByteArray, k: Int, b: Int) = m[O.SONG + 7 * k + b].toInt() and 255
    private fun w(m: ByteArray, k: Int, b: Int, v: Int) { m[O.SONG + 7 * k + b] = v.toByte() }
    /** a pattern's code in a measure or on a key: 1.. the factory's, 127.. the player's own */
    fun code(n: Int, fact: Int) = if (n < fact) n + 1 else 127 + n - fact
    fun num(c: Int, fact: Int) = if (c == 0 || c == END) -1 else if (c < 127) (if (c <= fact) c - 1 else 0) else fact + c - 127
    fun pat(m: ByteArray, k: Int) = u(m, k, 0)
    fun len(m: ByteArray): Int { for (k in 0 until O.MEAS) if (pat(m, k) == END) return k; return O.MEAS }
    fun setPat(m: ByteArray, k: Int, c: Int) { if (c != END) for (i in len(m) until k) if (pat(m, i) == END) w(m, i, 0, 0); w(m, k, 0, c) }
    fun get(m: ByteArray, k: Int, e: Int): Int { val v = when (e) { PIT -> u(m, k, 1); BPM -> u(m, k, 2) or (u(m, k, 3) and 15 shl 8); SWING -> u(m, k, 4); GATE -> u(m, k, 5); BEAT -> u(m, k, 3) shr 4 and 3; WAY -> (u(m, k, 3) shr 6).let { if (it > 2) 0 else it }; else -> if (u(m, k, 6) and 128 != 0) u(m, k, 6) and 143 else 0 }
        return if (v == 0) 0 else v.coerceIn(LO[e], HI[e]) }
    fun set(m: ByteArray, k: Int, e: Int, v0: Int) { val v = if (v0 == 0) 0 else v0.coerceIn(LO[e], HI[e])
        when (e) { PIT -> w(m, k, 1, v); BPM -> { w(m, k, 2, v and 255); w(m, k, 3, u(m, k, 3) and 0xF0 or (v shr 8)) }; SWING -> w(m, k, 4, v); GATE -> w(m, k, 5, v); BEAT -> w(m, k, 3, u(m, k, 3) and 0xCF or (v shl 4)); WAY -> w(m, k, 3, u(m, k, 3) and 0x3F or (v shl 6)); else -> w(m, k, 6, v) } }
    fun any(m: ByteArray, k: Int) = (1..6).any { u(m, k, it) != 0 }
    /** what is in force at measure k: the last one set, or what the pattern has */
    fun now(m: ByteArray, k: Int, e: Int): Int { for (i in k downTo 0) get(m, i, e).let { if (it != 0) return it }
        return when (e) { PIT -> 25; BPM -> Params.bpm.get(m); SWING -> Params.swing.get(m); GATE -> Params.gate.get(m); BEAT -> when (Params.beat.get(m)) { 8 -> 3; 12 -> 2; else -> 1 }; WAY -> 1 + (m[O.REVERSE].toInt() and 1); else -> 128 } }
    fun playing(m: ByteArray, k: Int, fact: Int): Int { for (i in minOf(k, O.MEAS - 1) downTo 0) num(pat(m, i), fact).let { if (it >= 0) return it }; return -1 }
    fun shift(m: ByteArray, k: Int, ins: Boolean) { val a = O.SONG + 7 * k; if (ins) { m.copyInto(m, a + 7, a, O.KEYS - 7); m.fill(0, a, a + 7) } else { m.copyInto(m, a, a + 7, O.KEYS); m.fill(0, O.KEYS - 7, O.KEYS); m[O.KEYS - 7] = END.toByte() } }
    fun clear(m: ByteArray) { for (k in 0 until O.MEAS) for (b in 0..6) w(m, k, b, if (b == 0) END else 0) }
    fun text(e: Int, v: Int): String = if (v == 0) "----" else when (e) { PIT -> Prm.signed(v - 25); BPM -> "${v / 10}.${v % 10}"; BEAT -> arrayOf("16", "12", "8")[v - 1]; WAY -> if (v == 2) "REVERSE" else "FORWARD"; MUTE -> "S123".mapIndexed { i, c -> if (v shr i and 1 == 1) '-' else c }.joinToString(""); else -> "$v%" }
}
