// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

import android.graphics.*

/** The look: navy panel, orange sections, silver body, black knobs, red LEDs. Everything in units of 1/400 of the screen's height. */
object C {
    const val NAVY = 0xFF193850.toInt(); const val NAVY2 = 0xFF122B40.toInt(); const val DEEP = 0xFF0E2436.toInt(); const val LINE = 0xFF3A5C76.toInt(); const val ORANGE = 0xFFE8A238.toInt(); const val ORANGE2 = 0xFFB87C24.toInt()
    const val SIL = 0xFFD6DBE5.toInt(); const val SIL2 = 0xFFB9C1CF.toInt(); const val CELL = 0xFFCAD1DF.toInt(); const val SH = 0xFF9AA5B6.toInt(); const val INK = 0xFF12171D.toInt(); const val GREY = 0xFF5C6878.toInt()
    const val WHITE = 0xFFFAFCFF.toInt(); const val PALE = 0xFFB4C8DA.toInt(); const val RED = 0xFFFF282C.toInt(); const val OFF = 0xFF3C0C0E.toInt(); const val BLACK = 0xFF0A0A0C.toInt(); const val BLUE = 0xFF78BEEB.toInt()
    val FEG = intArrayOf(ORANGE, WHITE, RED, BLUE)
}

class Draw {
    val p = Paint(Paint.ANTI_ALIAS_FLAG); private val tp = Paint(Paint.ANTI_ALIAS_FLAG or Paint.SUBPIXEL_TEXT_FLAG); private val r = RectF(); private val path = Path()
    private val bold = Typeface.create("sans-serif-condensed", Typeface.BOLD); private val plain = Typeface.create("sans-serif-condensed", Typeface.NORMAL)
    lateinit var c: Canvas; var wide: Typeface = bold

    fun rect(x: Float, y: Float, w: Float, h: Float, col: Int, round: Float = 0f) { p.style = Paint.Style.FILL; p.shader = null; p.color = col; if (round > 0) { r.set(x, y, x + w, y + h); c.drawRoundRect(r, round, round, p) } else c.drawRect(x, y, x + w, y + h, p) }
    fun grad(x: Float, y: Float, w: Float, h: Float, a: Int, b: Int, round: Float = 0f) { p.style = Paint.Style.FILL; p.color = -1; p.shader = LinearGradient(0f, y, 0f, y + h, a, b, Shader.TileMode.CLAMP); r.set(x, y, x + w, y + h); c.drawRoundRect(r, round, round, p); p.shader = null }
    fun frame(x: Float, y: Float, w: Float, h: Float, col: Int, t: Float, round: Float = 0f) { p.style = Paint.Style.STROKE; p.strokeWidth = t; p.shader = null; p.color = col; r.set(x, y, x + w, y + h); c.drawRoundRect(r, round, round, p) }
    fun line(x: Float, y: Float, x2: Float, y2: Float, col: Int, t: Float) { p.style = Paint.Style.STROKE; p.strokeCap = Paint.Cap.ROUND; p.strokeWidth = t; p.shader = null; p.color = col; c.drawLine(x, y, x2, y2, p) }
    fun dot(x: Float, y: Float, rad: Float, col: Int) { p.style = Paint.Style.FILL; p.shader = null; p.color = col; c.drawCircle(x, y, rad, p) }
    private fun tpt(size: Float, col: Int, b: Boolean, wide: Float, sp: Float) { tp.textSize = size; tp.color = col; tp.typeface = if (b) bold else plain; tp.textScaleX = wide; tp.letterSpacing = sp }
    /** al: 0 left, 1 middle, 2 right; y the text's middle; squeezed to fit max */
    fun text(s: String, x: Float, y: Float, size: Float, col: Int, al: Int = 0, b: Boolean = true, max: Float = 0f, wide: Float = 1f, sp: Float = 0.02f): Float {
        tpt(size, col, b, wide, sp); var w = tp.measureText(s); if (max > 0 && w > max) { tp.textScaleX = wide * max / w; w = max }
        val x0 = if (al == 0) x else if (al == 1) x - w / 2 else x - w; c.drawText(s, x0, y + size * 0.355f, tp); return x0 + w }
    /** the instrument's own lettering: wide and leaning, on the sections and the sixteen keys; y the capitals' middle */
    fun wide(s: String, x: Float, y: Float, size: Float, col: Int, al: Int = 0, max: Float = 0f, lean: Float = -.17f): Float {
        tp.textSize = size; tp.color = col; tp.typeface = wide; tp.textScaleX = 1f; tp.letterSpacing = 0f; tp.textSkewX = lean; tp.isFakeBoldText = true; var w = tp.measureText(s); if (max > 0 && w > max) { tp.textScaleX = max / w; w = max }
        val x0 = if (al == 0) x else if (al == 1) x - w / 2 else x - w; c.drawText(s, x0 + size * .06f, y + size * .37f, tp); tp.textSkewX = 0f; tp.isFakeBoldText = false; return x0 + w }
    fun mix(a: Int, b: Int, f: Float): Int { val k = f.coerceIn(0f, 1f); var o = 255 shl 24; for (s in intArrayOf(16, 8, 0)) { val p = a ushr s and 255; o = o or ((p + ((b ushr s and 255) - p) * k).toInt() shl s) }; return o }
    /** a section: the orange band with its name, the light plate under it */
    fun section(x: Float, y: Float, w: Float, h: Float, name: String) { rect(x - 1.5f, y - 1.5f, w + 3, h + 3, C.DEEP, 5f); rect(x, y, w, h, C.ORANGE, 4f); grad(x + 2, y + 16, w - 4, h - 18, C.SIL, C.CELL, 3f); if (name.length < 14) wide(name.replace(" ", "  "), x + 7, y + 8.2f, 8.6f, C.INK, max = w - 12, lean = 0f) else text(name, x + 7, y + 8.4f, 10.5f, C.INK, wide = 1.2f, sp = 0.1f, max = w - 12) }
    fun led(x: Float, y: Float, on: Boolean, rad: Float = 2.6f) { dot(x, y, rad + 0.8f, 0xFF20242A.toInt()); if (on) { dot(x, y, rad * 2.1f, 0x40FF282C); dot(x, y, rad, C.RED); dot(x - rad * .3f, y - rad * .3f, rad * .35f, 0xFFFFB0A8.toInt()) } else dot(x, y, rad, 0xFF6A2A2C.toInt()) }
    /** a black button with a red light along its top */
    fun button(x: Float, y: Float, w: Float, h: Float, name: String, on: Boolean, down: Boolean = false, size: Float = 10.5f, light: Boolean = true, dim: Boolean = false) {
        rect(x - 1, y - 0.5f, w + 2, h + 2.5f, 0x66000000, 4f); grad(x, y, w, h, if (down) 0xFF14171A.toInt() else 0xFF3A4046.toInt(), if (down) 0xFF2A2E33.toInt() else 0xFF14171A.toInt(), 3.5f)
        if (light) { val lw = minOf(w * .5f, 26f); if (on) rect(x + w / 2 - lw / 2 - 2, y - 0.5f, lw + 4, 6.5f, 0x50FF282C, 3f); rect(x + w / 2 - lw / 2, y + 1, lw, 3.4f, if (on) C.RED else C.OFF, 1.2f) }
        text(name, x + w / 2, y + h / 2 + (if (light) 2f else 0f), size, if (dim) 0xFF7A8492.toInt() else C.WHITE, 1, max = w - 5) }
    /** one of the sixteen keys: a grey rubber cap in a dark slot, in it a lens with the step's lamp behind it, the harder the step the brighter. dark: a black key's lens */
    fun pad(x: Float, y: Float, w: Float, h: Float, lit: Float, here: Boolean, dark: Boolean, down: Boolean) {
        rect(x, y, w, h, 0xFF4F5965.toInt(), 3.6f); val t = if (down) 2f else 0f; val foot = if (down) 1f else 3f; val top = if (lit > 0) 0xFFEFE2E2.toInt() else 0xFFDDE2EA.toInt()
        rect(x + 1.1f, y + 1.1f + t, w - 2.2f, h - 2.2f - t, 0xFF97A1AF.toInt(), 2.8f); rect(x + 1.1f, y + 1.1f + t, w - 2.2f, h - 2.2f - t - foot, top, 2.8f); rect(x + 3f, y + 1.1f + t, w - 6f, .9f, 0xFFF7F9FB.toInt())       // the cap, its front edge, the light on its rim
        val lx = x + 4.6f; val lw = w - 9.2f; val ly = y + (if (dark) 4.6f else 18.5f) + t; val lh = y + h - 7.2f - ly; rect(lx - .8f, ly - .8f, lw + 1.6f, lh + 1.6f, 0xFF7C8794.toInt(), 1.8f)
        rect(lx, ly, lw, lh, if (here && lit > 0) 0xFFFFD2CA.toInt() else if (lit > 0) mix(0xFFD98A82.toInt(), 0xFFFF332E.toInt(), (lit - .3f) / .6f) else if (here) C.WHITE else if (dark) 0xFF15191E.toInt() else 0xFFB3BBC7.toInt(), 1.2f)
        if (lit > 0 || here) rect(lx + 1f, ly + 1f, lw - 2f, 1.1f, 0x55FFFFFF, .5f) }
    /** the running light: a small lamp in its hole */
    fun lamp(x: Float, y: Float, on: Boolean) { dot(x, y, 2.6f, 0xFF4B5560.toInt()); dot(x, y, 1.9f, if (on) 0xFFFF2E28.toInt() else 0xFF6A3436.toInt()); if (on) dot(x, y, .9f, 0xFFFFC4BA.toInt()) }
    /** a step in a black window: dark until it plays, the harder the brighter */
    fun step(v: Int, here: Boolean) = if (here) 0xFFFFC2B8.toInt() else mix(0xFF7E1A1C.toInt(), 0xFFFF3630.toInt(), (v - 20) / 95f)
    fun knob(cx: Float, cy: Float, rad: Float, v: Float, org: Float, mid: Boolean, touched: Boolean, badge: Int = 0) {
        val ro = rad * 1.36f; val t = rad * .2f
        p.style = Paint.Style.STROKE; p.strokeCap = Paint.Cap.BUTT; p.strokeWidth = t; p.shader = null; r.set(cx - ro, cy - ro, cx + ro, cy + ro)
        p.color = 0xFFA3AEBF.toInt(); c.drawArc(r, 135f, 270f, false, p)
        val a = if (mid) minOf(v, .5f) else 0f; val b = if (mid) maxOf(v, .5f) else v
        p.color = C.ORANGE; c.drawArc(r, 135f + 270 * a - (if (mid && b - a < .01f) 2f else 0f), maxOf(270 * (b - a), if (mid) 4f else 0f), false, p)
        for (i in 0..10) { val an = Math.toRadians(135.0 + 27 * i); val s = Math.sin(an).toFloat(); val q = Math.cos(an).toFloat(); line(cx + q * (ro - t * .5f), cy + s * (ro - t * .5f), cx + q * (ro + t * .5f), cy + s * (ro + t * .5f), 0x55101418, .8f) }
        if (org >= 0) { val an = Math.toRadians(135.0 + 270 * org); val s = Math.sin(an).toFloat(); val q = Math.cos(an).toFloat(); line(cx + q * (ro - t * .2f), cy + s * (ro - t * .2f), cx + q * (ro + t * .9f), cy + s * (ro + t * .9f), C.INK, 1.8f) }
        p.style = Paint.Style.FILL; p.color = -1; p.shader = RadialGradient(cx, cy + rad * .22f, rad * 1.16f, intArrayOf(0x90000000.toInt(), 0x60000000, 0), floatArrayOf(0f, .8f, 1f), Shader.TileMode.CLAMP); c.drawCircle(cx, cy + rad * .22f, rad * 1.16f, p)
        p.shader = LinearGradient(cx, cy - rad, cx, cy + rad, 0xFFE8ECF2.toInt(), 0xFF6E7886.toInt(), Shader.TileMode.CLAMP); c.drawCircle(cx, cy, rad, p)
        p.shader = LinearGradient(cx, cy - rad, cx, cy + rad, 0xFF4A5054.toInt(), 0xFF15181A.toInt(), Shader.TileMode.CLAMP); c.drawCircle(cx, cy, rad * .92f, p)
        p.shader = LinearGradient(cx, cy - rad * .7f, cx, cy + rad * .7f, 0xFF23272A.toInt(), 0xFF383D41.toInt(), Shader.TileMode.CLAMP); c.drawCircle(cx, cy, rad * .7f, p); p.shader = null
        val an = Math.toRadians(135.0 + 270 * v); val s = Math.sin(an).toFloat(); val q = Math.cos(an).toFloat()
        line(cx + q * rad * .34f, cy + s * rad * .34f, cx + q * rad * .8f, cy + s * rad * .8f, if (touched) C.RED else C.WHITE, rad * .19f)
        if (badge > 0) { val bx = cx - ro - 1f; val by = cy - ro + 4f; dot(bx, by, 6f, C.RED); text("$badge", bx, by, 9.5f, C.WHITE, 1) } }

    /** seven segments, slanted, the dark ones just visible */
    fun digit(x: Float, y: Float, h: Float, seg: Int, dot: Boolean) { val w = h * .54f; val t = h * .115f
        c.save(); c.translate(x, y); c.skew(-.1f, 0f); c.translate(h * .1f, 0f); val m = h / 2; val g = t * .28f
        fun hs(yy: Float, on: Boolean) { path.rewind(); path.moveTo(g + t * .1f, yy); path.lineTo(g + t * .6f, yy - t / 2); path.lineTo(w - g - t * .6f, yy - t / 2); path.lineTo(w - g - t * .1f, yy); path.lineTo(w - g - t * .6f, yy + t / 2); path.lineTo(g + t * .6f, yy + t / 2); path.close(); sg(on) }
        fun vs(xx: Float, a: Float, b: Float, on: Boolean) { path.rewind(); path.moveTo(xx, a + g); path.lineTo(xx + t / 2, a + g + t * .5f); path.lineTo(xx + t / 2, b - g - t * .5f); path.lineTo(xx, b - g); path.lineTo(xx - t / 2, b - g - t * .5f); path.lineTo(xx - t / 2, a + g + t * .5f); path.close(); sg(on) }
        val a = t / 2; val z = h - t / 2
        hs(a, seg and 1 != 0); vs(w, a, m, seg and 2 != 0); vs(w, m, z, seg and 4 != 0); hs(z, seg and 8 != 0); vs(0f, m, z, seg and 16 != 0); vs(0f, a, m, seg and 32 != 0); hs(m, seg and 64 != 0)
        if (dot) dot(w + t * 1.35f, z, t * .55f, C.RED)
        c.restore() }
    private fun sg(on: Boolean) { p.style = Paint.Style.FILL; p.shader = null; p.color = if (on) C.RED else 0xFF2A0A0C.toInt(); c.drawPath(path, p) }
    private val D = intArrayOf(0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F)
    private fun seg(ch: Char) = when (ch) { in '0'..'9' -> D[ch - '0']; '-' -> 0x40; 'P' -> 0x73; 'U' -> 0x3E; 'L' -> 0x38; 'E' -> 0x79; 'F' -> 0x71; 'S' -> 0x6D; else -> 0 }
    fun leds(s: String, x: Float, y: Float, w: Float, h: Float) { rect(x - 2, y - 2, w + 4, h + 4, 0xFF8894A2.toInt(), 4f); rect(x, y, w, h, C.BLACK, 3f)
        val ch = CharArray(4) { ' ' }; val dt = BooleanArray(4); var k = 3; var d = false
        for (i in s.indices.reversed()) { if (k < 0) break; if (s[i] == '.') { d = true; continue }; ch[k] = s[i]; dt[k] = d; d = false; k-- }
        val dh = h * .7f; val st = (w - 8) / 4; for (i in 0..3) digit(x + 5 + i * st, y + (h - dh) / 2, dh, seg(ch[i]), dt[i]) }
}
