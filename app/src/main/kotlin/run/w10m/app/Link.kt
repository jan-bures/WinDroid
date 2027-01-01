package run.w10m.app

import android.graphics.Rect
import android.net.LocalSocket
import android.net.LocalSocketAddress
import android.system.Os
import java.io.ByteArrayOutputStream
import java.io.FileDescriptor
import java.io.FileInputStream
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.channels.FileChannel
import java.util.concurrent.Executors
import java.util.concurrent.RejectedExecutionException

/** The kernel's screen: memory it shares, with 4 bytes for a pixel, blue first, and lines that are `stride` bytes apart. */
class Frame(val width: Int, val height: Int, val stride: Int, val memory: ByteBuffer, val generation: Long, val boot: Long, val source: Int = 0) {
    val posts = java.util.concurrent.atomic.AtomicLong()
    init {
        require(width > 0 && height > 0 && stride >= width * 4 && memory.isDirect && memory.capacity() >= stride.toLong() * height) { "a frame of $width x $height" }
    }
}

/**
 * The app's end of the kernel's session socket. The protocol is in kernel/src/win32k/host.cpp: lines of text; the
 * frame's memory comes as a descriptor with the line that describes it, and input goes the other way.
 */
class Link(private val name: String, private var width: Int, private var height: Int, private val listener: Listener, private val sound: Sound, val display: DisplaySession) {
    /** Called on a thread of the link. */
    interface Listener {
        /** The frame is there, or this part of it has changed. */
        fun onFrame(sender: Link, frame: Frame, part: Rect?)

        /** What Windows wants of the phone's cameras; see [Camera.take]. The descriptor is the listener's from now on. */
        fun onCamera(line: String, memory: FileDescriptor?)

        /** What Windows wants of the phone's Wi-Fi; see [Wifi.take]. */
        fun onWifi(line: String)

        /** The connection has ended. */
        fun onGone()

        /** Windows was shut down, or is to start again. */
        fun onEnded(sender: Link, restart: Boolean, trialRestart: Boolean)
    }

    // One thread writes, so that input arrives in order and nothing waits on the main thread.
    private val out = Executors.newSingleThreadExecutor()
    @Volatile private var open = true
    @Volatile private var socket: LocalSocket? = null

    private val boot = android.os.SystemClock.elapsedRealtimeNanos()

    fun connect() {
        Thread(::run, "link").start()
    }

    fun close() {
        open = false
        out.shutdownNow()
        // shutdown() wakes the reading thread; close() alone does not.
        runCatching { socket?.shutdownInput() }
        runCatching { socket?.close() }
    }

    /** The size of the view that shows the screen; 0, 0 when nobody sees it. */
    @Synchronized
    fun size(w: Int, h: Int) {
        if (w == width && h == height) return
        width = w
        height = h
        send(hello())
    }

    /** All fingers of one moment, each as `finger state x y`; the states are in docs/research/08-input.md. */
    fun touch(ms: Long, fingers: List<String>, generation: Long, source: Int) {
        if (source != 0 && (source != 1 || !display.continuum)) return
        val letter = if (source == 1) "E" else "T"
        send("$letter $ms ${fingers.size}" + fingers.joinToString("") { " $it" } + " g $generation")
    }

    /** The last line of each kind that tell() was given: a kernel that connects later hears it as well. */
    private val told = LinkedHashMap<Char, String>()

    /** Something that lasts: the battery, the network, the time zone (Device). The first letter is its kind. */
    fun tell(line: String) {
        synchronized(this) { told[line[0]] = line }
        send(line)
    }

    fun key(code: Int, down: Boolean) = send("k $code ${if (down) 1 else 0}")

    /** Starts a program, as `program<TAB>argument...`. */
    fun start(program: String) = send("r\t$program")

    /** Windows shuts down, and says `x 0` at the end of it. */
    fun turnOff() = send("X")

    // Bind trial permission to this link. Never replay it on another session.
    val viewports = DisplayGeometry.History()
    private val scaleRestart = ScaleRestart(display.canArm())

    fun armScale(requested: Boolean) {
        if (scaleRestart.arm(requested)) send(if (requested) "?scale-arm" else "?scale-cancel")
    }

    fun requestViewport(now: Long, w: Int, h: Int, frame: Frame): Boolean {
        val line = display.consumeViewport(now, w, h, frame.width, frame.height, frame.generation) ?: return false
        checkpoint()
        send(line)
        return true
    }

    fun attachDock(): Boolean {
        if (!display.consumeDock()) return false
        send("?dock")
        return true
    }

    fun restoreStock() {
        display.cancelViewport()
        if (display.usedViewport()) send("?stock")
    }

    fun checkpoint() {
        if (display.samples) send("?panel")
    }

    @Synchronized
    private fun hello() = "z $width $height g" + if (display.continuum) " e" else ""

    private fun send(line: String) {
        try {
            out.execute {
                // Before there is a connection nothing is lost by dropping it: run() says the size then.
                runCatching { socket?.outputStream?.write("$line\n".toByteArray()) }
            }
        } catch (_: RejectedExecutionException) {
        }
    }

    private fun run() {
        while (open) {
            val s = LocalSocket(LocalSocket.SOCKET_STREAM)
            try {
                s.connect(LocalSocketAddress(name, LocalSocketAddress.Namespace.ABSTRACT))
                // Under the lock: a line told meanwhile is either among these or finds the socket.
                synchronized(this) {
                    s.outputStream.write((listOf(hello()) + told.values).joinToString("") { "$it\n" }.toByteArray())
                    socket = s
                }
                frame = null
                externalFrame = null
                read(s)
            } catch (_: IOException) {
                // The kernel is still starting, or has ended; Session knows which.
            } finally {
                if (socket != null) listener.onGone()
                socket = null
                sound.gone()
                runCatching { s.close() }
            }
            if (open) Thread.sleep(50)
        }
    }

    private fun read(s: LocalSocket) {
        val line = ByteArrayOutputStream()
        val buffer = ByteArray(8192)
        // Lines without a descriptor may come before one with, in the same read; nothing comes after it. So it belongs to the
        // last line that began there, which ends with the read or in the next one.
        var pending: FileDescriptor? = null
        while (open) {
            val n = s.inputStream.read(buffer)
            if (n <= 0) return
            var fresh = s.ancillaryFileDescriptors?.firstOrNull()
            for (i in 0 until n) {
                if (buffer[i] != '\n'.code.toByte()) {
                    line.write(buffer[i].toInt())
                    continue
                }
                val text = line.toString()
                line.reset()
                val descriptor = pending ?: fresh.takeIf { i == n - 1 }
                if (descriptor === fresh) fresh = null
                pending = null
                if (text.startsWith("f ") || text.startsWith("F ")) {
                    map(text, descriptor ?: throw IOException("a frame without its memory"), if (text.startsWith("F ")) 1 else 0)
                } else if (text.startsWith("c ")) {
                    listener.onCamera(text, descriptor)
                } else if (text == "a +") {
                    sound.louder()
                } else if (text.startsWith("a ")) { // "a 1": Windows begins to play, "a 0": it stops
                    descriptor?.let(sound::memory)
                    sound.plays(text == "a 1")
                } else {
                    descriptor?.let { runCatching { Os.close(it) } } // nobody knows it
                    take(text)
                }
            }
            fresh?.let { pending = it }
        }
    }

    private var frame: Frame? = null

    private var externalFrame: Frame? = null

    private fun map(line: String, descriptor: FileDescriptor, source: Int) {
        try {
            val fields = line.split(" ").drop(1)
            if (fields.size !in 4..5) throw IOException("invalid frame descriptor")
            val (width, height, stride, start) = fields.take(4).map { it.toInt() }
            val generation = fields.getOrNull(4)?.toLong() ?: 0L
            if (width !in 1..3840 || height !in 1..3840 || stride != width * 4 || start != 4096 ||
                (source == 1 && (!display.continuum || width != 1968 || height != 2184 || generation <= 0)))
                throw IOException("invalid output geometry")
            val all = FileInputStream(descriptor).channel.map(FileChannel.MapMode.READ_ONLY, 0, start + stride.toLong() * height)
            if (source == 1) {
                all.order(java.nio.ByteOrder.LITTLE_ENDIAN)
                if (all.getInt(0) != 0x46544E50 || all.getInt(4) != width || all.getInt(8) != height ||
                    all.getInt(12) != stride || all.getLong(16) == 0L) throw IOException("external frame not presented")
            }
            all.position(start)
            Frame(width, height, stride, all.slice(), generation, boot, source).let {
                if (source == 0) frame = it else externalFrame = it
                listener.onFrame(this, it, null)
            }
        } finally {
            Os.close(descriptor)
        }
    }

    private fun take(line: String) {
        when {
            line.startsWith("d ") || line.startsWith("D ") -> (if (line.startsWith("D ")) externalFrame else frame)?.let { f ->
                val (x, y, w, h) = line.split(" ").drop(1).map { it.toInt() }
                listener.onFrame(this, f, Rect(x, y, x + w, y + h).apply { if (!intersect(0, 0, f.width, f.height)) setEmpty() })
            }
            line.startsWith("x ") -> listener.onEnded(this, line != "x 0", scaleRestart.end(line))
            line.startsWith("W ") -> listener.onWifi(line)
            // The rest is for desktop programs: the caret, the clipboard, a list of windows, sound recording.
        }
    }
}
