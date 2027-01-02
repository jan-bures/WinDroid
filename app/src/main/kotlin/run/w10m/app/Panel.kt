package run.w10m.app

import android.annotation.SuppressLint
import android.app.Activity
import android.content.res.ColorStateList
import android.graphics.Typeface
import android.graphics.text.LineBreaker
import android.view.Gravity
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView

/** What is seen while Windows is not there: how far it is, what went wrong, or that it is off. One picture, one line, at most three buttons. */
@SuppressLint("ViewConstructor")
class Panel(activity: Activity, private val session: Session, private val import: () -> Unit, private val logs: () -> Unit) : ScrollView(activity) {
    private val look = Look(activity)
    private val ring = Ring(activity, look)
    private val logo = look.icon(R.drawable.ic_tiles, R.color.accent)
    private val percent = look.text(38f, medium = true).apply { gravity = Gravity.CENTER }
    private val title = look.text(23f, medium = true).apply { gravity = Gravity.CENTER }
    private val amount = look.text(15f, medium = true).apply { gravity = Gravity.CENTER }
    private val pace = look.text(14f, R.color.text_soft).apply { gravity = Gravity.CENTER }
    private val hint = look.text(14.5f, R.color.text_soft).apply {
        gravity = Gravity.CENTER
        breakStrategy = LineBreaker.BREAK_STRATEGY_BALANCED
        setLineSpacing(0f, 1.2f)
    }
    private val detail = look.text(11f, R.color.text_soft).apply {
        typeface = Typeface.MONOSPACE
        background = look.shape(look.color(R.color.card), 16)
        val p = look.dp(14)
        setPadding(p, p, p, p)
        setTextIsSelectable(true)
    }
    private val first = look.button(Look.Kind.MAIN)
    private val second = look.button(Look.Kind.TONAL)
    private val third = look.button(Look.Kind.PLAIN)

    private val actions = listOf(first, second, third)

    init {
        background = look.page()
        isFillViewport = true
        val dp = look::dp
        val body = look.column().apply {
            gravity = Gravity.CENTER
            setPadding(dp(32), dp(72), dp(32), dp(48))
            addView(FrameLayout(activity).apply {
                addView(ring, FrameLayout.LayoutParams(MATCH_PARENT, MATCH_PARENT))
                addView(logo, FrameLayout.LayoutParams(dp(68), dp(68), Gravity.CENTER))
                addView(percent, FrameLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT, Gravity.CENTER))
            }, LinearLayout.LayoutParams(dp(176), dp(176)))
            fun line(v: View, above: Int) = addView(v, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = dp(above) })
            line(title, 32)
            line(amount, 12)
            line(pace, 4)
            line(hint, 12)
            line(detail, 20)
            addView(View(activity), LinearLayout.LayoutParams(1, dp(28)))
            for (b in actions) addView(b, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = dp(10) })
        }
        addView(body)
    }

    // The Activity survives a fold. Measure against this window, including its actual padding.
    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val body = getChildAt(0)
        val available = MeasureSpec.getSize(widthMeasureSpec) - paddingLeft - paddingRight - body.paddingLeft - body.paddingRight
        val width = if (MeasureSpec.getMode(widthMeasureSpec) == MeasureSpec.UNSPECIFIED) look.dp(320)
                    else available.coerceIn(0, look.dp(320))
        for (button in actions) button.layoutParams.width = width
        super.onMeasure(widthMeasureSpec, heightMeasureSpec)
    }

    private fun write(view: TextView, text: CharSequence?) {
        view.visibility = if (text.isNullOrEmpty()) GONE else VISIBLE
        if (view.text.toString() != text.toString()) view.text = text
    }

    private fun button(button: Button, text: Int?, tap: () -> Unit = {}) {
        button.visibility = if (text == null) GONE else VISIBLE
        if (text != null) button.setText(text)
        button.setOnClickListener { tap() }
    }

    fun show(s: Session.State) {
        val c = context
        val done = (s as? Session.State.Unpacking)?.done
        val busy = s is Session.State.Unpacking || s == Session.State.Starting || s == Session.State.Closing
        ring.show(if (busy) Ring.Shows.PROGRESS else Ring.Shows.NOTHING, done)
        logo.visibility = if (done == null) VISIBLE else GONE
        logo.imageTintList = ColorStateList.valueOf(
            look.color(if (s is Session.State.Failed) R.color.bad else if (s == Session.State.Off) R.color.text_soft else R.color.accent),
        )
        write(percent, done?.let { "${(it * 100).toInt()}%" })
        write(amount, (s as? Session.State.Unpacking)?.amount)
        write(pace, (s as? Session.State.Unpacking)?.pace)
        write(detail, null)
        button(first, null)
        button(second, null)
        button(third, null)
        when (s) {
            is Session.State.Unpacking -> {
                write(title, c.getString(s.work.title))
                write(hint, c.getString(s.work.hint))
                if (s.work == Windows.Work.DOWNLOAD) button(second, R.string.cancel_download, session::cancelDownload)
            }
            Session.State.Starting -> {
                write(title, c.getString(if (session.settingUp) R.string.setting_up else R.string.starting))
                write(hint, if (session.settingUp) c.getString(R.string.setting_up_hint) else null)
            }
            Session.State.Closing -> {
                write(title, c.getString(R.string.closing))
                write(hint, c.getString(if (session.goesOn) R.string.closing_then else R.string.closing_hint))
            }
            is Session.State.Choose -> {
                write(title, c.getString(if (s.wrong != null) R.string.ask_wrong else s.ask.title))
                write(hint, s.wrong ?: c.getString(s.ask.text))
                val what = if (session.windows.downloaded() > 0) R.string.download_go_on else R.string.download_image
                button(first, what, session::download)
                button(second, R.string.pick, import)
                if (!session.windows.lacksPack()) button(third, R.string.skip_update, session::start)
            }
            is Session.State.Failed -> {
                write(title, c.getString(R.string.failed))
                // The end of the log may follow what is said about it.
                write(hint, s.why.substringBefore("\n\n"))
                write(detail, s.why.substringAfter("\n\n", "").trim())
                button(first, R.string.retry) { session.start() }
                button(second, R.string.view_log, logs)
            }
            Session.State.Off -> {
                write(title, c.getString(R.string.off))
                write(hint, c.getString(R.string.off_hint))
                button(first, R.string.turn_on) { session.start() }
            }
            // The page of the limit, and Windows itself, are over it or in its place.
            Session.State.Limited, Session.State.Running -> {
                write(title, null)
                write(hint, null)
            }
        }
    }
}
