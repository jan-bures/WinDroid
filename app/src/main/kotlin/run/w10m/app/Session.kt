package run.w10m.app

import android.content.Context
import android.content.Intent
import android.graphics.Rect
import android.net.Uri
import android.os.Handler
import android.os.Looper
import android.os.PowerManager
import android.os.SystemClock
import android.system.OsConstants
import android.text.format.Formatter
import android.util.Log
import android.widget.Toast
import kotlin.math.ceil

/** The one Windows of this app: unpacks it, runs it, and tells the activity how it is. For the main thread. */
class Session private constructor(private val context: Context) : Link.Listener {
    sealed interface State {
        data object Off : State
        /** Android would end Windows once it has many processes; the user is asked to change that first. */
        data object Limited : State
        /** The app has no files of Windows in it, or a newer image is available. [wrong]: what became of the last try. */
        data class Choose(val ask: Windows.Ask, val wrong: String?) : State
        /** [amount] and [pace], of a download: how much of it is there, and how fast it comes. */
        data class Unpacking(val work: Windows.Work, val done: Float?, val amount: String? = null, val pace: String? = null) : State
        data object Starting : State
        data object Running : State
        /** Windows ends its programs and services and saves; it has been asked to. */
        data object Closing : State
        data class Failed(val why: String) : State
    }

    val windows = Windows(context)
    var state: State = State.Off
        private set
    var onState: (State) -> Unit = {}
    /** Others who want to know of it: the settings, while they are to be seen. */
    private val watchers = LinkedHashSet<(State) -> Unit>()
    /** On a thread of the link. */
    private var onNewFrame: (Frame, Rect?) -> Unit = { _, _ -> }

    fun subscribeScreen(show: (Frame, Rect?) -> Unit) = synchronized(frames) {
        onNewFrame = show
        frame?.let { show(it, null) }
        Unit
    }
    var onScreenStart: () -> Unit = {}
    private val frames = DisplaySession.Frames<Link, Frame>()
    val frame: Frame? get() = frames.latest()
    val link: Link? get() = frames.owner()

    private val main = Handler(Looper.getMainLooper())
    private var device: Device? = null
    private var sound: Sound? = null
    /** On Sound's thread. */
    @Volatile var onSoundHint: (Sound.Hint) -> Unit = {}
    @Volatile private var visible = false
    val camera = Camera(context)
    val wifi = Wifi(context)
    private var process: Process? = null
    /** Ends the processes of the last Windows. The next one waits for it, or its own would be ended as well. */
    private var ending: Thread? = null
    // State.Off may precede the asynchronous kernel cleanup. Do not write into the drive while it is still ending.
    fun canPlacePackage() = state == State.Off && ending?.isAlive != true && windows.firstStart() == Windows.FirstStart.DONE
    /** When Windows restarted by itself. */
    private val restarts = ArrayDeque<Long>()
    /** While the drive is unpacked, and while Windows does what it does only once. */
    private val awake = context.getSystemService(PowerManager::class.java).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "w10m:setup").apply { setReferenceCounted(false) }
    /** Whether Windows is still setting itself up, as far as is known. */
    var settingUp = false
        private set
    /** Counts starts and stops: what an earlier one still has to say is not heard. */
    @Volatile private var round = 0
    private var bootStartedMs = 0L
    private var kernelStartedMs = 0L
    private var bootWasSettingUp = false

    private fun become(s: State) {
        val other = s::class != state::class
        if (other) Log.i(TAG, "$s")
        state = s
        // In the other states the service is there.
        if (other && s != State.Off && s != State.Limited && s !is State.Choose && s !is State.Failed) SessionService.update(context)
        onState(s)
        watchers.toList().forEach { it(s) }
    }

    fun watch(watcher: (State) -> Unit) {
        watchers += watcher
        watcher(state)
    }

    fun unwatch(watcher: (State) -> Unit) {
        watchers -= watcher
    }

    /** The user was in the settings and Windows is off: coming back from there is not a wish to start it. */
    var stayOff = false

    /** Whether there is a view that shows the screen. Windows starts with the first one. */
    fun seen(yes: Boolean, viewWidth: Int = 0, viewHeight: Int = 0, fullWindow: Boolean = false) {
        link?.let { if (yes) it.size(it.display.width, it.display.height) else it.size(0, 0) }
        camera.seen(yes)
        wifi.seen(yes)
        visible = yes
        device?.seen(yes)
        if (!yes) return
        val stay = stayOff
        stayOff = false
        when (state) {
            State.Off -> if (!stay) {
                // A visible cold launch may choose the verified native panel. The explicit
                // Settings Start/Retry path remains the unmodified stock recovery.
                val automatic = windows.autoFoldLayout && DisplaySession.autoColdPanel(true,
                    canBootPanel(), fullWindow, viewWidth, viewHeight)
                if (!automatic || !bootPanel(viewWidth, viewHeight)) start()
            }
            State.Limited, is State.Choose, is State.Failed -> {}
            // If the user had left while it was started, Android refused it. Without it Android ends all of Windows in the
            // background, for the processor time that its processes take (02-kernel.md, section 5).
            else -> SessionService.start(context)
        }
    }

    /** Until the app ends, or Android has ended Windows: the user wants it with few processes rather than change Android. */
    private var despite = false

    fun startDespite() {
        despite = true
        start()
    }

    /** What is done once Windows has shut down, if it is not just to be off. */
    private var next: (() -> Unit)? = null
    val goesOn get() = next != null

    /** Whether a new image can be put in place now: not while the drive is worked on or Windows shuts down. */
    val canChangeImage get() = when (state) {
        is State.Unpacking -> false
        else -> state != State.Closing
    }

    /** Whether Windows has to shut down for that first. */
    val on get() = state == State.Running || state == State.Starting

    private fun whenOff(what: () -> Unit) {
        if (!on) return what()
        next = what
        turnOff()
    }

    private fun choose(wrong: String?) {
        end()
        SessionService.stop(context)
        become(State.Choose(windows.ask(), wrong))
    }

    /** Works on the file of the download. The next one waits for it, or both would write to it. */
    private var fetching: Thread? = null

    /**
     * Download [Windows.imageAsset] from GitHub Release [Windows.imageTag], then unpack and start Windows. One that runs is
     * shut down first.
     */
    fun download() {
        if (canChangeImage) whenOff(::fetch)
    }

    private fun fetch() {
        val mine = ++round
        windows.cancelDownload()
        SessionService.start(context)
        val looking = State.Unpacking(Windows.Work.DOWNLOAD, null, context.getString(R.string.downloading_probing))
        become(looking)
        awake.acquire(60 * 60 * 1000L)
        fun later(what: () -> Unit) = main.post { if (round == mine) what() }
        val last = fetching
        fetching = Thread({
            try {
                last?.join()
                var pace = 0.0
                windows.download({ round != mine }) { p ->
                    if (p.bytesPerSec != null) pace = if (pace == 0.0) p.bytesPerSec.toDouble() else pace * 0.9 + p.bytesPerSec * 0.1
                    val now = when {
                        p.host == null -> looking
                        // What follows takes some seconds and says nothing of itself.
                        p.totalBytes != null && p.doneBytes >= p.totalBytes -> State.Unpacking(Windows.Work.DOWNLOAD, 1f, context.getString(R.string.downloading_checking))
                        else -> State.Unpacking(Windows.Work.DOWNLOAD, p.fraction, amount(p), pace(p, pace))
                    }
                    later { become(now) }
                }
                later {
                    awake.release()
                    start()
                }
            } catch (e: Exception) {
                if (round != mine) return@Thread
                Log.i(TAG, "download", e)
                later {
                    awake.release()
                    choose(e.message ?: "$e")
                }
            }
        }, "download").apply { start() }
    }

    private fun amount(p: Windows.DownloadProgress): String {
        val done = Formatter.formatFileSize(context, p.doneBytes)
        return if (p.totalBytes == null) done else "$done / ${Formatter.formatFileSize(context, p.totalBytes)}"
    }

    /** [speed]: bytes a second, evened out, or the time that is left would jump about. */
    private fun pace(p: Windows.DownloadProgress, speed: Double): String? {
        if (speed < 1) return null
        val fast = "${Formatter.formatFileSize(context, speed.toLong())}/s"
        val left = ((p.totalBytes ?: return fast) - p.doneBytes) / speed
        val time = if (left < 60) context.getString(R.string.left_seconds) else context.getString(R.string.left_minutes, ceil(left / 60).toInt())
        return "$fast · $time"
    }

    /**
     * The user stops the download. The partial file remains for a verified resume; the chooser also allows local import or starting an existing drive.
     */
    fun cancelDownload() {
        if ((state as? State.Unpacking)?.work != Windows.Work.DOWNLOAD) return
        windows.cancelDownload()
        choose(null)
    }

    /** Looks at a file that the user has chosen, before shutting down Windows. */
    fun check(pack: Uri, wrong: (why: String) -> Unit, good: (name: String) -> Unit) {
        Thread({
            val name = runCatching { windows.check(pack) }.onFailure { Log.i(TAG, "check", it) }
            main.post { name.fold(good) { wrong(it.message ?: "$it") } }
        }, "check").start()
    }

    /**
     * The user has chosen a local pack file. Copies it, and starts Windows. One that runs is
     * shut down first.
     */
    fun take(pack: Uri) {
        if (!canChangeImage) return
        // The page that has asked for the file may be gone before Windows has shut down, and the right to read it with it.
        runCatching { context.contentResolver.takePersistableUriPermission(pack, Intent.FLAG_GRANT_READ_URI_PERMISSION) }
        whenOff { copy(pack) }
    }

    private fun copy(pack: Uri) {
        val mine = ++round
        SessionService.start(context)
        become(State.Unpacking(Windows.Work.COPY, null))
        awake.acquire(60 * 60 * 1000L)
        fun later(what: () -> Unit) = main.post { if (round == mine) what() }
        Thread({
            try {
                fetching?.join()
                windows.take(pack) { done -> later { become(State.Unpacking(Windows.Work.COPY, done)) } }
                later {
                    awake.release()
                    start()
                }
            } catch (e: Exception) { // that of another app, too, which has the file
                Log.i(TAG, "copy", e)
                later {
                    awake.release()
                    choose(e.message ?: "$e")
                }
            } finally {
                runCatching { context.contentResolver.releasePersistableUriPermission(pack, Intent.FLAG_GRANT_READ_URI_PERMISSION) }
            }
        }, "copy").start()
    }

    fun start() = start(false)

    private fun panelReady() = windows.isImageInstalled() && windows.setupComplete() &&
        windows.displaySamples && !windows.readScaleRange && !windows.lacksPack() && !windows.settingUp()

    fun canBootPanel() = state == State.Off && panelReady()

    fun canBootContinuum(w: Int, h: Int) = canBootPanel() && w == 1968 && h == 2184
    fun bootContinuum(w: Int, h: Int, cold: Boolean = false): Boolean {
        if (!canBootContinuum(w, h)) return false
        start(false, w, h, true, cold)
        return true
    }
    fun canAttachContinuum(w: Int, h: Int): Boolean {
        val f = frame ?: return false
        return state == State.Running && !settingUp && next == null && w == 1968 && h == 2184 &&
            link?.display?.canAttachDock() == true && f.source == 0 && f.width == 1440 && f.height == 2560
    }
    fun attachContinuum(w: Int, h: Int): Boolean {
        if (!canAttachContinuum(w, h)) return false
        return link?.attachDock() == true
    }
    fun canSwapOutput() = state == State.Running && link?.display?.continuum == true && frames.hasExternal()
    fun swapOutput(): Boolean {
        if (!canSwapOutput()) return false
        val source = if (frame?.source == 1) 0 else 1
        return frames.select(source) { onNewFrame(it, null) }
    }

    private val panelRestart = DisplaySession.PanelRestart<Link>()
    fun canRestartPanel(w: Int, h: Int): Boolean {
        val current = link ?: return false
        val drawn = frame ?: return false
        return state == State.Running && !settingUp && next == null && !panelRestart.pending() && panelReady() &&
            current.display.samples && !current.display.range && !current.display.trial && !current.display.continuum &&
            !current.display.pendingViewport() && !current.display.usedViewport() &&
            DisplaySession.panel(w, h) && (drawn.width != w || drawn.height != h)
    }

    fun restartPanel(w: Int, h: Int): Boolean {
        if (!canRestartPanel(w, h)) return false
        val current = link ?: return false
        val drawn = frame ?: return false
        if (!panelRestart.arm(current, w, h, drawn.width, drawn.height)) return false
        turnOff() // waits for a real x 0 acknowledgement, not next/timeout
        return true
    }

    fun canSendGuestShortcut(): Boolean {
        val current = link ?: return false
        return state == State.Running && !settingUp && next == null && !panelRestart.pending() &&
            current.display.guestNavigation() && !current.display.pendingViewport() && !current.display.usedViewport()
    }

    fun sendGuestShortcut(shortcut: DisplaySession.GuestShortcut): Boolean {
        if (!canSendGuestShortcut()) return false
        val current = link ?: return false
        // Ordinary Windows key events, from a finite set of explicit actions.
        // Android may intercept the physical Meta key. Never retry or replay.
        shortcut.send { code, down -> current.key(code, down) }
        return true
    }

    fun bootPanel(w: Int, h: Int): Boolean {
        if (!canBootPanel() || !DisplaySession.bootPanel(w, h)) return false
        start(false, w, h)
        return true
    }

    private fun start(trialRestart: Boolean, w: Int = WIDTH, h: Int = HEIGHT, continuum: Boolean = false, coldDock: Boolean = false) {
        val mine = ++round
        windows.unfit()?.let { return become(State.Failed(it)) }
        if (!windows.packed) {
            val cutOff = windows.copyCutOff()
            if (cutOff) return choose(context.getString(R.string.pack_cut_off))
            if (windows.lacksPack()) {
                return choose(null)
            }
        }
        if (!despite && !windows.limit.lifted()) {
            SessionService.stop(context)
            return become(State.Limited)
        }
        settingUp = windows.settingUp()
        SessionService.start(context)
        become(State.Starting)
        awake.acquire(60 * 60 * 1000L)
        val began = SystemClock.elapsedRealtime()
        bootStartedMs = began
        bootWasSettingUp = settingUp
        fun later(what: () -> Unit) = main.post { if (round == mine) what() }
        val last = ending
        Thread({
            try {
                last?.join()
                windows.endStrays()
                windows.unpack({ p -> main.post { if (round == mine) process = p else p.destroy() } }) { work, done ->
                    later { become(State.Unpacking(work, done)) }
                }
                later {
                    // The time this took does not count between restarts, or a Windows that never comes up would be
                    // started for ever when the drive is put back each time.
                    val took = SystemClock.elapsedRealtime() - began
                    restarts.indices.forEach { restarts[it] += took }
                    startKernel(trialRestart, w, h, continuum, coldDock)
                }
            } catch (e: Exception) {
                Log.i(TAG, "unpack", e)
                // The pack was damaged, and nothing but another one helps.
                later { if (windows.lacksPack()) choose(e.message) else fail(e.message ?: "$e") }
            }
        }, "unpack").start()
    }

    private fun startKernel(trialRestart: Boolean, w: Int, h: Int, continuum: Boolean, coldDock: Boolean) {
        val display = DisplaySession(windows.displaySamples, windows.readScaleRange,
            trialRestart, !settingUp && windows.setupComplete(), w, h, continuum, coldDock)
        val mine = round
        kernelStartedMs = SystemClock.elapsedRealtime()
        become(State.Starting)
        onScreenStart()
        val prefix = "w10m"
        val socket = "$prefix.${android.os.Process.myPid()}.${System.nanoTime()}"
        val p = try {
            windows.startKernel(socket, display.width, display.height, display)
        } catch (e: java.io.IOException) {
            return fail("$e")
        }
        process = p
        val sound = Sound(context) { h -> visible.also { if (it) onSoundHint(h) } }.also { this.sound = it }
        val reader = Link(socket, display.width, display.height, this, sound, display).also { l ->
            device = Device(context, main, l::tell).apply { seen(visible); start() }
            camera.begin(l::tell)
            wifi.begin(l::tell)
        }
        frames.attach(reader)
        reader.connect()
        watchSetup(mine)
        Thread({
            val code = p.waitFor()
            // Later, so that a last word of the kernel on the link, that it ends or restarts, comes first.
            main.postDelayed({
                if (round != mine) return@postDelayed
                if (state == State.Closing) return@postDelayed stop()
                if (code == 128 + OsConstants.SIGKILL) {
                    // Most likely the limit: "Try again" leads to what can be done about it.
                    despite = false
                    windows.limit.told = false
                }
                fail(windows.why(code))
            }, 500)
        }, "kernel").start()
    }

    /** Android must not end Windows, nor put it to sleep, while it sets itself up. Looked at again and again. */
    private fun watchSetup(mine: Int) {
        if (round != mine || state == State.Closing) return
        val busy = windows.settingUp()
        if (busy != settingUp) {
            Log.i(TAG, if (busy) "Windows sets itself up" else "Windows has set itself up")
            settingUp = busy
            SessionService.update(context)
            if (!busy && visible && windows.soundComesLater()) Toast.makeText(context, R.string.sound_later, Toast.LENGTH_LONG).show()
        }
        windows.tidy()
        if (busy) awake.acquire(60 * 60 * 1000L) else awake.release()
        main.postDelayed({ watchSetup(mine) }, 5000)
    }

    /** A volume key. False: Android is to have it. */
    fun volume(code: Int, down: Boolean): Boolean {
        val link = link ?: return false
        // With Android's volume at 0 Windows' keys change nothing that can be heard: Android has them until it is 1.
        if (code != 0xAD && context.getSystemService(android.media.AudioManager::class.java).getStreamVolume(android.media.AudioManager.STREAM_MUSIC) == 0) return false
        if (down) sound?.touched()
        link.key(code, down)
        return true
    }

    private fun fail(why: String) {
        stop()
        become(State.Failed(why))
    }

    /**
     * The user turns Windows off. It does that in order, as a phone does: services write what they still have in memory.
     * About 20 s of it are one service that waits for a modem (UserDataSvc, 02-kernel.md).
     */
    fun turnOff() {
        val link = link
        if (state != State.Running || link == null) return stop()
        val mine = round
        become(State.Closing)
        awake.acquire(CLOSING + 10_000)
        link.turnOff()
        main.postDelayed({
            if (round != mine) return@postDelayed
            Log.w(TAG, "Windows did not end by itself")
            stop()
        }, CLOSING)
    }

    fun stop() = stop(false)

    private fun stop(byItself: Boolean) {
        if (panelRestart.pending()) {
            panelRestart.cancel()
            stayOff = true
            Toast.makeText(context, R.string.panel_restart_cancelled, Toast.LENGTH_LONG).show()
        }
        end(byItself)
        next?.let { what ->
            next = null
            return what()
        }
        SessionService.stop(context)
        become(State.Off)
    }

    /** [byItself]: Windows is just ending, and only has to be waited for. */
    private fun end(byItself: Boolean = false) {
        round++
        windows.cancelDownload()
        device?.stop()
        device = null
        camera.end()
        wifi.end()
        val old = link
        frames.detach()
        old?.close()
        sound?.stop()
        sound = null
        settingUp = false
        awake.release()
        process?.let { ending = Thread { windows.end(it, byItself) }.apply { start() } }
        process = null
    }

    override fun onFrame(sender: Link, frame: Frame, part: Rect?) {
        if (frames.deliverOutput(sender, frame, frame.source, sender.display.continuum) { onNewFrame(frame, part) }) main.post {
            if (sender !== link || state != State.Starting) return@post
            val frameMs = SystemClock.elapsedRealtime()
            if (bootStartedMs > 0 && kernelStartedMs >= bootStartedMs) {
                Log.i("W10M.performance", "first_frame_ms=${frameMs - bootStartedMs} prepare_ms=${kernelStartedMs - bootStartedMs} kernel_ms=${frameMs - kernelStartedMs} setup=$bootWasSettingUp")
                bootStartedMs = 0L
            }
            become(State.Running)
            windows.toStart().forEach { link?.start(it) }
        }
    }

    override fun onCamera(line: String, memory: java.io.FileDescriptor?) = camera.take(line, memory)

    override fun onWifi(line: String) = wifi.take(line)

    override fun onGone() = camera.gone()

    override fun onEnded(sender: Link, restart: Boolean, trialRestart: Boolean) {
        val mine = round
        main.post {
            if (round != mine || sender !== link) return@post
            // Only a matching link's normal shutdown acknowledgement can
            // consume the explicitly requested alternate-panel restart.
            val requestedPanel = panelRestart.pending()
            val target = panelRestart.consume(sender, state == State.Closing, !restart)
            if (requestedPanel && target == null) {
                stayOff = true
                Toast.makeText(context, R.string.panel_restart_cancelled, Toast.LENGTH_LONG).show()
                return@post stop(true)
            }
            if (target != null) {
                if (!panelReady()) {
                    stayOff = true
                    Toast.makeText(context, R.string.panel_restart_cancelled, Toast.LENGTH_LONG).show()
                    return@post stop(true)
                }
                end(true)
                stayOff = false
                start(false, target.width, target.height)
                return@post
            }
            // Whatever the reason: who turns it off does not want it again.
            if (!restart || state == State.Closing) return@post stop(true)
            if (sender.display.stopAfterExit()) {
                stayOff = true
                stop(true)
                Toast.makeText(context, R.string.panel_ended, Toast.LENGTH_LONG).show()
                return@post
            }
            // As a phone does when a process ends that Windows cannot do without. The service stays: while the app is
            // not in front, it could not be started again.
            val now = SystemClock.elapsedRealtime()
            restarts.addLast(now)
            while (now - restarts.first() > RESTARTS_WITHIN) restarts.removeFirst()
            // An app that was being installed when Android ended Windows can cost the next start, and so can each of several:
            // two in a row have been seen, and then all went well (02-kernel.md, section 5).
            if (restarts.size > if (windows.settingUp()) RESTARTS_SETTING_UP else RESTARTS) {
                restarts.clear()
                return@post fail(context.getString(R.string.restarts_often) + "\n\n" + Windows.tail(windows.kernelLog, 600))
            }
            Log.i(TAG, "Windows restarts")
            end(true)
            // A page of ours would be gone before it can be read: the first picture of Windows comes at once.
            Toast.makeText(context, R.string.starting_again, Toast.LENGTH_LONG).show()
            start(trialRestart)
        }
    }

    companion object {
        const val TAG = "W10M"

        /** The phone's screen, whatever the device's is: the system has its pictures and layouts for this one only. */
        const val WIDTH = 1440
        const val HEIGHT = 2560

        /** As long as Windows may take to end, in milliseconds; 21 s were measured. */
        private const val CLOSING = 40_000L

        /** More restarts than this within the time, in milliseconds, and Windows is not started again by itself. */
        private const val RESTARTS = 5
        private const val RESTARTS_SETTING_UP = 8
        private const val RESTARTS_WITHIN = 3 * 60 * 1000L
        private var one: Session? = null

        fun get(context: Context) = one ?: Session(context.applicationContext).also { one = it }
    }
}
