package run.w10m.app

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.PixelFormat
import android.graphics.Rect
import android.os.Handler
import android.os.HandlerThread
import android.os.SystemClock
import android.util.Log
import android.view.MotionEvent
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import java.nio.ByteBuffer

/** Shows the kernel's screen and gives it the touches. */
class Screen(context: Context) : SurfaceView(context), SurfaceHolder.Callback {
    /** Whether the view is there to be drawn on. */
    var onSeen: (Boolean) -> Unit = {}
    var onTouch: (ms: Long, fingers: List<String>, generation: Long, source: Int) -> Unit = { _, _, _, _ -> }

    private val thread = HandlerThread("screen").apply { start() }
    private val handler = Handler(thread.looper)
    /** The surface as `Native` knows it, 0 without one. Of `holder`. */
    private var window = 0L
    private var bufferWidth = 0
    private var bufferHeight = 0
    private var requestedWidth = Session.WIDTH
    private var requestedHeight = Session.HEIGHT
    private val touches = LinkedHashMap<Int, Pair<Int, Int>>()
    @Volatile private var drawn: Frame? = null  // written under holder
    var onFirstDraw: () -> Unit = {}
    fun drawnFrame(): Frame? = drawn?.takeIf { it === frame }
    private var gestureGeneration = 0L
    private var gestureSource = 0
    private var discardGesture = false
    @Volatile private var frame: Frame? = null
    /** What has changed since it was drawn last; empty: nothing, and nobody is about to draw. Its own lock. */
    private val changed = Rect()
    private var released = false
    private val stats = Stats()

    init {
        holder.setFixedSize(Session.WIDTH, Session.HEIGHT)
        holder.setFormat(PixelFormat.RGBX_8888)
        holder.addCallback(this)
        isFocusable = true
    }

    /** The frame is new, or this part of it has changed. From any thread; changes that come faster than the display are drawn once. */
    fun show(f: Frame, part: Rect? = null) {
        val resized = synchronized(changed) {
            if (released) return
            val previous = frame
            val newSize = previous == null || previous.width != f.width || previous.height != f.height || previous.generation != f.generation || previous.source != f.source || previous.boot != f.boot
            frame = f
            val idle = changed.isEmpty
            if (part == null || newSize) changed.set(0, 0, f.width, f.height) else changed.union(part)
            if (idle && !changed.isEmpty) handler.post(::draw)
            newSize
        }
        if (resized) post {
            val latest = frame ?: return@post
            if (gestureGeneration != latest.generation || gestureSource != latest.source) cancelTouches()
            if (latest.width != requestedWidth || latest.height != requestedHeight) {
                cancelTouches()
                requestedWidth = latest.width
                requestedHeight = latest.height
                holder.setFixedSize(requestedWidth, requestedHeight)
                requestLayout()
                Log.i("W10M.performance", "guest_frame=${requestedWidth}x$requestedHeight")
            }
        }
    }

    /** Keep the actual guest frame's aspect ratio, rather than assuming any one guest mode. */
    override fun onMeasure(widthSpec: Int, heightSpec: Int) {
        val f = frame
        val fit = DisplayGeometry.fit(MeasureSpec.getSize(widthSpec), MeasureSpec.getSize(heightSpec),
            f?.width ?: Session.WIDTH, f?.height ?: Session.HEIGHT)
        setMeasuredDimension(fit[0], fit[1])
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        cancelTouches()
    }

    private fun draw() {
        val (f, part) = synchronized(changed) {
            val current = frame ?: return
            current to Rect(changed).also { changed.setEmpty() }
        }
        synchronized(holder) {
            // Never copy a frame into a surface with stale pixel dimensions. surfaceChanged
            // submits a full redraw after Android has allocated the correctly sized buffer.
            if (frame !== f || window == 0L || bufferWidth != f.width || bufferHeight != f.height || part.isEmpty) return
            // Pixel for pixel, by the CPU. The system enlarges it to the view. Not with the GPU: that of the silidroid VM
            // (Android 16) takes large pictures from some pages too early, which shifts them.
            val began = System.nanoTime()
            val copying = Native.draw(window, f.memory, f.stride, f.width, f.height, part.left, part.top, part.right, part.bottom)
            if (copying >= 0) {
                val first = drawn !== f
                drawn = f
                f.posts.incrementAndGet()
                if (first) post { if (drawnFrame() === f) onFirstDraw() }
                stats.add(copying, System.nanoTime() - began)
            }
        }
    }

    override fun surfaceCreated(h: SurfaceHolder) = synchronized(holder) { window = Native.open(h.surface) }

    override fun surfaceChanged(h: SurfaceHolder, format: Int, width: Int, height: Int) {
        synchronized(holder) { bufferWidth = width; bufferHeight = height }
        onSeen(true)
        synchronized(changed) { frame?.let { show(it) } }
    }

    override fun surfaceDestroyed(h: SurfaceHolder) {
        cancelTouches()
        synchronized(holder) {
            drawn = null
            bufferWidth = 0
            bufferHeight = 0
            if (window != 0L) Native.close(window)
            window = 0L
        }
        onSeen(false)
    }

    /** Every finger that is down is named each time, with what has become of it; Windows takes ten. */
    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        val f = frame ?: return true
        if (width <= 0 || height <= 0 || f.width != requestedWidth || f.height != requestedHeight ||
            !synchronized(holder) { drawn === f && bufferWidth == f.width && bufferHeight == f.height }) {
            cancelTouches()
            discardGesture = true
            return true
        }
        if (e.actionMasked == MotionEvent.ACTION_DOWN) {
            gestureGeneration = f.generation
            gestureSource = f.source
            discardGesture = false
        } else if (gestureGeneration != f.generation || gestureSource != f.source) {
            cancelTouches()
            return true
        }
        if (discardGesture) return true
        val changed = when (e.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> 'd'
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> 'u'
            MotionEvent.ACTION_MOVE -> 'm'
            MotionEvent.ACTION_CANCEL -> 'c'
            else -> return true
        }
        onTouch(e.eventTime, (0 until minOf(e.pointerCount, 10)).map { i ->
            val state = if (changed == 'c' || i == e.actionIndex) changed else 'm'
            val x = DisplayGeometry.coordinate(e.getX(i), width, f.width)
            val y = DisplayGeometry.coordinate(e.getY(i), height, f.height)
            val id = e.getPointerId(i)
            if (state == 'u' || state == 'c') touches.remove(id) else touches[id] = x to y
            "$id $state $x $y"
        }, gestureGeneration, gestureSource)
        return true
    }

    private fun cancelTouches() {
        if (touches.isEmpty()) return
        onTouch(SystemClock.uptimeMillis(), touches.map { (id, point) -> "$id c ${point.first} ${point.second}" }, gestureGeneration, gestureSource)
        touches.clear()
        discardGesture = true
    }

    fun release() {
        cancelTouches()
        synchronized(changed) {
            released = true
            frame = null
            changed.setEmpty()
        }
        synchronized(holder) { drawn = null }
        handler.removeCallbacksAndMessages(null)
        thread.quitSafely()
    }
}

/** crates/w10m-screen */
internal object Native {
    init {
        System.loadLibrary("w10mscreen")
    }

    /** 0 if the surface is gone. */
    @JvmStatic external fun open(surface: Surface): Long

    @JvmStatic external fun close(window: Long)

    /** Shows a part of the picture. Gives the microseconds that copying took, or less than 0 if the window is not there. */
    @JvmStatic external fun draw(window: Long, picture: ByteBuffer, stride: Int, width: Int, height: Int, left: Int, top: Int, right: Int, bottom: Int): Int
}

/** What drawing costs, in the log every two seconds: `adb shell setprop log.tag.W10M.frames DEBUG`. */
private class Stats {
    private var since = System.nanoTime()
    private var copying = 0L // microseconds
    private var longest = 0
    private var all = 0L
    private var count = 0

    fun add(us: Int, ns: Long) {
        count++
        copying += us
        longest = maxOf(longest, us)
        all += ns
        val now = System.nanoTime()
        if (now - since < 2_000_000_000) return
        if (Log.isLoggable(TAG, Log.DEBUG)) {
            Log.d(TAG, "%.1f frames a second; copying %.2f ms each, %.2f at most; with waiting for a buffer %.2f".format(count * 1e9 / (now - since), copying / 1e3 / count, longest / 1e3, all / 1e6 / count))
        }
        since = now
        copying = 0
        longest = 0
        all = 0
        count = 0
    }

    private companion object {
        const val TAG = "W10M.frames"
    }
}
