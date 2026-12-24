// SPDX-License-Identifier: MPL-2.0
package hr.juso.apm5

import android.content.res.Resources
import android.graphics.*

/** The solid things on the panel: knobs, keys, lamps, windows, modelled and rendered beforehand (android/render), four pixels to a unit. */
class Skin(r: Resources) {
    private val o = BitmapFactory.Options().apply { inScaled = false }; private fun b(r: Resources, id: Int) = BitmapFactory.decodeResource(r, id, o).also { it.setHasMipMap(true) }
    val knob = b(r, R.drawable.r_knob); val ptr = b(r, R.drawable.r_ptr); val ptrd = b(r, R.drawable.r_ptrd); val key = b(r, R.drawable.r_key); val keyd = b(r, R.drawable.r_keyd); val bar0 = b(r, R.drawable.r_bar0); val bar1 = b(r, R.drawable.r_bar1)
    val led0 = b(r, R.drawable.r_led0); val led1 = b(r, R.drawable.r_led1); val slot = b(r, R.drawable.r_slot); val fad = b(r, R.drawable.r_fad); val fadd = b(r, R.drawable.r_fadd); val well = b(r, R.drawable.r_well); val glow = b(r, R.drawable.r_glow); val grain = b(r, R.drawable.r_grain)
    /** the sixteen keys: [black key][off, lit, sounding][up, down] */
    val pad = arrayOf(arrayOf(arrayOf(b(r, R.drawable.r_pad_off), b(r, R.drawable.r_pad_off_d)), arrayOf(b(r, R.drawable.r_pad_on), b(r, R.drawable.r_pad_on_d)), arrayOf(b(r, R.drawable.r_pad_white), b(r, R.drawable.r_pad_white_d))),
        arrayOf(arrayOf(b(r, R.drawable.r_pad_darkk), b(r, R.drawable.r_pad_darkk_d)), arrayOf(b(r, R.drawable.r_pad_onk), b(r, R.drawable.r_pad_onk_d)), arrayOf(b(r, R.drawable.r_pad_whitek), b(r, R.drawable.r_pad_whitek_d))))
}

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
    lateinit var c: Canvas; var wide: Typeface = bold; lateinit var skin: Skin
    private val bp = Paint(Paint.FILTER_BITMAP_FLAG); private val gp = Paint(); private val gm = Matrix(); private val sr = Rect(); private val dr = RectF()
    /** a piece of a picture, in its pixels, to a place on the panel */
    private fun put(b: Bitmap, a: Int, e: Int, f: Int, g: Int, x: Float, y: Float, x2: Float, y2: Float, al: Int = 255) { sr.set(a, e, f, g); dr.set(x, y, x2, y2); bp.alpha = al; c.drawBitmap(b, sr, dr, bp) }
    private fun all(b: Bitmap, x: Float, y: Float, w: Float, h: Float, al: Int = 255) = put(b, 0, 0, b.width, b.height, x, y, x + w, y + h, al)
    /** a picture with m units of shadow around it and corners of q units: these keep their shape, the rest stretches */
    private fun nine(b: Bitmap, m: Float, q: Float, x: Float, y: Float, w: Float, h: Float, al: Int = 255) { val s = ((m + q) * 4).toInt(); val k = minOf(1f, (w + 2 * m) / (2 * (m + q)), (h + 2 * m) / (2 * (m + q))) * (m + q); val x0 = x - m; val x3 = x + w + m; val y0 = y - m; val y3 = y + h + m; val bw = b.width; val bh = b.height
        for (i in 0..2) { val ya = if (i == 0) y0 else if (i == 1) y0 + k else y3 - k; val yb = if (i == 0) y0 + k else if (i == 1) y3 - k else y3; val sa = if (i == 0) 0 else if (i == 1) s else bh - s; val sb = if (i == 0) s else if (i == 1) bh - s else bh; if (yb - ya < .01f) continue
            put(b, 0, sa, s, sb, x0, ya, x0 + k, yb, al); if (x3 - x0 > 2 * k + .01f) put(b, s, sa, bw - s, sb, x0 + k, ya, x3 - k, yb, al); put(b, bw - s, sa, bw, sb, x3 - k, ya, x3, yb, al) } }
    private fun glow(x: Float, y: Float, w: Float, h: Float, al: Int = 255) = all(skin.glow, x - w / 2, y - h / 2, w, h, al)
    /** the fine grain of paint and plastic, a grain to a pixel of the screen */
    fun grain(x: Float, y: Float, w: Float, h: Float, round: Float, px: Float, al: Int) { if (gp.shader == null) gp.shader = BitmapShader(skin.grain, Shader.TileMode.REPEAT, Shader.TileMode.REPEAT); gm.setScale(1 / px, 1 / px); gp.shader.setLocalMatrix(gm); gp.alpha = al; r.set(x, y, x + w, y + h); c.drawRoundRect(r, round, round, gp) }
    var px = 2.7f                               // the screen's pixels to a unit
    /** a dark window in a bevelled frame */
    fun well(x: Float, y: Float, w: Float, h: Float) = nine(skin.well, 3f, 6f, x, y, w, h)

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
    /** the instrument's name at the panel's edge, before it the sign of its series, HALFBOX: a box with one half filled */
    fun name(right: Float, y: Float) { tp.typeface = wide; tp.textSize = 12f; tp.textScaleX = 1f; tp.letterSpacing = 0f; val x = right - tp.measureText("APM-5") - 19; rect(x, y - 5.2f, 5.2f, 10.4f, C.WHITE); frame(x + 6.9f, y - 4.6f, 4f, 9.2f, C.WHITE, 1.2f); wide("APM-5", right, y, 12f, C.WHITE, 2, lean = 0f) }
    fun mix(a: Int, b: Int, f: Float): Int { val k = f.coerceIn(0f, 1f); var o = 255 shl 24; for (s in intArrayOf(16, 8, 0)) { val p = a ushr s and 255; o = o or ((p + ((b ushr s and 255) - p) * k).toInt() shl s) }; return o }
    /** a section: the orange band with its name, the light plate under it */
    fun section(x: Float, y: Float, w: Float, h: Float, name: String) { rect(x - 1.5f, y - 1.5f, w + 3, h + 3, C.DEEP, 5f); rect(x, y, w, h, C.ORANGE, 4f); grad(x + 2, y + 16, w - 4, h - 18, C.SIL, C.CELL, 3f); grain(x, y, w, h, 4f, px, 62); if (name.length < 14) wide(name.replace(" ", "  "), x + 7, y + 8.2f, 8.6f, C.INK, max = w - 12, lean = 0f) else text(name, x + 7, y + 8.4f, 10.5f, C.INK, wide = 1.2f, sp = 0.1f, max = w - 12) }
    fun led(x: Float, y: Float, on: Boolean, rad: Float = 2.6f) { val k = rad * 2.5f; if (on) glow(x, y, rad * 8.4f, rad * 8.4f, 200); all(if (on) skin.led1 else skin.led0, x - k, y - k, 2 * k, 2 * k) }
    /** a black key, its lamp in the top edge */
    fun button(x: Float, y: Float, w: Float, h: Float, name: String, on: Boolean, down: Boolean = false, size: Float = 10.5f, light: Boolean = true, dim: Boolean = false) {
        nine(if (down) skin.keyd else skin.key, 5f, 5.4f, x + .9f, y + .9f, w - 1.8f, h - 1.2f)
        if (light) { val lw = minOf(w * .5f, 26f); val k = lw / 26f; if (on) glow(x + w / 2, y + 3f, lw * 2.1f, 22f, 230); all(if (on) skin.bar1 else skin.bar0, x + w / 2 - 17 * k, y - 3.2f + (if (down) .5f else 0f), 34 * k, 12f) }
        text(name, x + w / 2, y + h / 2 + (if (light) 2f else 0f) + (if (down) .6f else 0f), size, if (dim) 0xFF7A8492.toInt() else C.WHITE, 1, max = w - 9) }
    /** one of the sixteen keys: a grey rubber cap in a dark slot, in it a lens with the step's lamp behind it, the harder the step the brighter. dark: a black key's lens */
    fun pad(kx: Float, ky: Float, kw: Float, kh: Float, lit: Float, here: Boolean, dark: Boolean, down: Boolean) { val x = kx + 1f; val y = ky + .5f; val w = kw - 2f; val h = kh - 1.6f; val q = skin.pad[if (dark) 1 else 0]; val d = if (down) 1 else 0
        fun one(b: Bitmap, al: Int) { val s = 60; val m = 5f; val k = 15f; put(b, 0, 0, s, b.height, x - m, y - m, x - m + k, y + h + m, al); put(b, s, 0, b.width - s, b.height, x - m + k, y - m, x + w + m - k, y + h + m, al); put(b, b.width - s, 0, b.width, b.height, x + w + m - k, y - m, x + w + m, y + h + m, al) }
        one(q[0][d], 255); if (here) one(q[2][d], if (lit > 0) 255 else 215) else if (lit > 0) one(q[1][d], (120 + 135 * ((lit - .3f) / .55f).coerceIn(0f, 1f)).toInt()) }
    /** the running light: a small lamp in its hole */
    fun lamp(x: Float, y: Float, on: Boolean) = led(x, y, on, 1.9f)
    /** the slider: its slot from a to b, its handle at k */
    fun slider(a: Float, b: Float, y: Float, k: Float, fill: Float, down: Boolean) { nine(skin.slot, 4f, 2.8f, a, y - 2.8f, b - a, 5.6f); if (fill > .5f) rect(a + 1.6f, y - 1.1f, fill, 2.2f, C.ORANGE, 1.1f); all(if (down) skin.fadd else skin.fad, k - 13f, y - 19.5f, 26f, 39f) }
    /** a step in a black window: dark until it plays, the harder the brighter */
    fun step(v: Int, here: Boolean) = if (here) 0xFFFFC2B8.toInt() else mix(0xFF7E1A1C.toInt(), 0xFFFF3630.toInt(), (v - 20) / 95f)
    /** a knob of black rubber in a silver collar; its grooves turn with it: twelve pictures from one groove to the next */
    fun knob(cx: Float, cy: Float, rad: Float, v: Float, org: Float, mid: Boolean, touched: Boolean, badge: Int = 0) {
        val ro = rad * 1.36f; val t = rad * .19f
        p.style = Paint.Style.STROKE; p.strokeCap = Paint.Cap.BUTT; p.strokeWidth = t; p.shader = null; r.set(cx - ro, cy - ro, cx + ro, cy + ro)
        p.color = 0xFFA6B0C0.toInt(); c.drawArc(r, 135f, 270f, false, p)
        val a = if (mid) minOf(v, .5f) else 0f; val b = if (mid) maxOf(v, .5f) else v
        p.color = C.ORANGE; c.drawArc(r, 135f + 270 * a - (if (mid && b - a < .01f) 2f else 0f), maxOf(270 * (b - a), if (mid) 4f else 0f), false, p)
        for (i in 0..10) { val an = Math.toRadians(135.0 + 27 * i); val s = Math.sin(an).toFloat(); val q = Math.cos(an).toFloat(); line(cx + q * (ro - t * .5f), cy + s * (ro - t * .5f), cx + q * (ro + t * .62f), cy + s * (ro + t * .62f), 0xB014191F.toInt(), .8f) }
        if (org >= 0) { val an = Math.toRadians(135.0 + 270 * org); val s = Math.sin(an).toFloat(); val q = Math.cos(an).toFloat(); line(cx + q * (ro - t * .2f), cy + s * (ro - t * .2f), cx + q * (ro + t * .9f), cy + s * (ro + t * .9f), C.INK, 1.8f) }
        val rot = -135f + 270f * v; val k = rad / 20f; val g = ((-rot / 22.5f).let { it - Math.floor(it.toDouble()).toFloat() } * 12).toInt().coerceIn(0, 11); val z = skin.knob.height / 3
        put(skin.knob, g % 4 * z, g / 4 * z, g % 4 * z + z, g / 4 * z + z, cx - 32 * k, cy - 32 * k, cx + 32 * k, cy + 32 * k)
        c.save(); c.rotate(rot, cx, cy); all(if (touched) skin.ptrd else skin.ptr, cx - 9 * k, cy - 32 * k, 18 * k, 34 * k); c.restore()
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
    fun leds(s: String, x: Float, y: Float, w: Float, h: Float) { well(x - 2, y - 2, w + 4, h + 4)
        val ch = CharArray(4) { ' ' }; val dt = BooleanArray(4); var k = 3; var d = false
        for (i in s.indices.reversed()) { if (k < 0) break; if (s[i] == '.') { d = true; continue }; ch[k] = s[i]; dt[k] = d; d = false; k-- }
        val dh = h * .7f; val st = (w - 8) / 4; for (i in 0..3) digit(x + 5 + i * st, y + (h - dh) / 2, dh, seg(ch[i]), dt[i]) }
}
