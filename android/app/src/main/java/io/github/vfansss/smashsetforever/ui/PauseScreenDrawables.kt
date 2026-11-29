package io.github.vfansss.smashsetforever.ui

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapShader
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.ColorFilter
import android.graphics.Outline
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PixelFormat
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.drawable.Drawable
import android.util.AttributeSet
import android.view.View
import io.github.vfansss.smashsetforever.R

// The launcher follows the web portal's "Pause Screen" design (web/DESIGN.md): a dotted grey floor, the
// stage framed like the game's pause panel, isometric brick slabs in the three logo colours. Everything is
// drawn here from scratch; no original game asset is used.

private fun Context.dp(value: Float): Float = value * resources.displayMetrics.density

/** Floor Grey ground with a 1 dp dot every 4 dp (web: `ground` + `ground-dot`). */
class DottedGroundDrawable(context: Context) : Drawable() {
    private val paint = Paint().apply {
        val step = context.dp(4f).toInt().coerceAtLeast(2)
        val dot = context.dp(1f).toInt().coerceAtLeast(1)
        val tile = Bitmap.createBitmap(step, step, Bitmap.Config.ARGB_8888)
        tile.eraseColor(context.getColor(R.color.ground))
        Canvas(tile).drawRect(0f, 0f, dot.toFloat(), dot.toFloat(), Paint().apply { color = context.getColor(R.color.ground_dot) })
        shader = BitmapShader(tile, Shader.TileMode.REPEAT, Shader.TileMode.REPEAT)
    }

    override fun draw(canvas: Canvas) = canvas.drawRect(bounds, paint)
    override fun setAlpha(alpha: Int) = Unit
    override fun setColorFilter(colorFilter: ColorFilter?) = Unit
    @Deprecated("Deprecated in Java")
    override fun getOpacity(): Int = PixelFormat.OPAQUE
}

/**
 * The stage as the pause panel: a 6 dp Pause Cyan frame, a 2 dp white inner line and the pale cyan interior
 * with 2 dp white scanlines on a 4 dp period, 10 dp corners.
 */
class StageDrawable(context: Context) : Drawable() {
    private val radius = context.dp(10f)
    private val frame = context.dp(6f)
    private val line = context.dp(2f)
    private val framePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = context.getColor(R.color.pause_frame) }
    private val linePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.WHITE }
    private val fillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        val period = context.dp(4f).toInt().coerceAtLeast(2)
        val scan = (period / 2).coerceAtLeast(1)
        val tile = Bitmap.createBitmap(1, period, Bitmap.Config.ARGB_8888)
        tile.eraseColor(context.getColor(R.color.pause_fill))
        Canvas(tile).drawRect(0f, 0f, 1f, scan.toFloat(), Paint().apply { color = Color.argb(71, 255, 255, 255) })
        shader = BitmapShader(tile, Shader.TileMode.REPEAT, Shader.TileMode.REPEAT)
    }
    private val rect = RectF()

    override fun draw(canvas: Canvas) {
        rect.set(bounds)
        canvas.drawRoundRect(rect, radius, radius, framePaint)
        rect.inset(frame, frame)
        canvas.drawRoundRect(rect, radius - frame / 2, radius - frame / 2, linePaint)
        rect.inset(line, line)
        canvas.drawRoundRect(rect, radius - frame / 2 - line, radius - frame / 2 - line, fillPaint)
    }

    override fun getOutline(outline: Outline) = outline.setRoundRect(bounds, radius)
    override fun setAlpha(alpha: Int) = Unit
    override fun setColorFilter(colorFilter: ColorFilter?) = Unit
    @Deprecated("Deprecated in Java")
    override fun getOpacity(): Int = PixelFormat.TRANSLUCENT
}

/**
 * Numbered step marker: a 6 dp rounded block. Pink and green are two-tone (the `-hi` band over the top 32%),
 * blue is flat so its white numeral keeps its contrast.
 */
class StepMarkDrawable(context: Context, private val hi: Int, private val base: Int, private val twoTone: Boolean) : Drawable() {
    private val radius = context.dp(6f)
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val rect = RectF()
    private val path = Path()

    override fun draw(canvas: Canvas) {
        rect.set(bounds)
        paint.color = base
        canvas.drawRoundRect(rect, radius, radius, paint)
        if (twoTone) {
            canvas.save()
            canvas.clipRect(rect.left, rect.top, rect.right, rect.top + rect.height() * 0.32f)
            path.reset()
            path.addRoundRect(rect, radius, radius, Path.Direction.CW)
            paint.color = hi
            canvas.drawPath(path, paint)
            canvas.restore()
        }
    }

    override fun getOutline(outline: Outline) = outline.setRoundRect(bounds, radius)
    override fun setAlpha(alpha: Int) = Unit
    override fun setColorFilter(colorFilter: ColorFilter?) = Unit
    @Deprecated("Deprecated in Java")
    override fun getOpacity(): Int = PixelFormat.TRANSLUCENT

    companion object {
        fun pink(context: Context) =
            StepMarkDrawable(context, context.getColor(R.color.block_pink_hi), context.getColor(R.color.block_pink), true)

        fun green(context: Context) =
            StepMarkDrawable(context, context.getColor(R.color.block_green_hi), context.getColor(R.color.block_green), true)

        fun blue(context: Context) =
            StepMarkDrawable(context, context.getColor(R.color.block_blue), context.getColor(R.color.block_blue), false)
    }
}

/**
 * One row of isometric brick slabs across the top of the stage, cycling the three logo colours with their
 * top, front and side tones (web: `bricks-a` / `bricks-b`). Set [offset] to 1 for the second row.
 */
class BrickRowView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null,
) : View(context, attrs) {
    var offset: Int = 0
        set(value) {
            field = value
            invalidate()
        }

    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val path = Path()

    // [top, front, side] per block colour: pink, green, blue.
    private val tones = arrayOf(
        intArrayOf(R.color.block_pink_hi, R.color.block_pink_front, R.color.block_pink_side),
        intArrayOf(R.color.block_green_hi, R.color.block_green_front, R.color.block_green_side),
        intArrayOf(R.color.block_blue_hi, R.color.block_blue_front, R.color.block_blue_side),
    ).map { ids -> ids.map { context.getColor(it) } }

    init {
        importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO
    }

    override fun onDraw(canvas: Canvas) {
        // Slab geometry in a 24-unit-high design space, one slab every 50 units (matches the web SVG).
        val s = height / 24f
        var index = 0
        var x0 = 0f
        while (x0 * s < width) {
            val (top, front, side) = tones[(index + offset) % 3]
            fill(canvas, top, s, x0, floatArrayOf(7f, 2f, 48f, 2f, 41f, 10f, 0f, 10f))
            fill(canvas, front, s, x0, floatArrayOf(0f, 10f, 41f, 10f, 41f, 22f, 0f, 22f))
            fill(canvas, side, s, x0, floatArrayOf(41f, 10f, 48f, 2f, 48f, 14f, 41f, 22f))
            x0 += 50f
            index++
        }
    }

    private fun fill(canvas: Canvas, color: Int, s: Float, x0: Float, points: FloatArray) {
        path.reset()
        path.moveTo((x0 + points[0]) * s, points[1] * s)
        var i = 2
        while (i < points.size) {
            path.lineTo((x0 + points[i]) * s, points[i + 1] * s)
            i += 2
        }
        path.close()
        paint.color = color
        canvas.drawPath(path, paint)
    }
}
