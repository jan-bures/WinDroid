package run.w10m.app

import android.Manifest
import android.app.Activity
import android.app.AlertDialog
import android.content.ActivityNotFoundException
import android.content.Intent
import android.content.pm.PackageManager
import android.content.res.ColorStateList
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.drawable.InsetDrawable
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import android.provider.Settings
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.Toast
import android.window.OnBackInvokedDispatcher

/** The screen of Windows; before it is there, how far it is; and the Menu button over both. */
class MainActivity : Activity() {
    private lateinit var session: Session
    private lateinit var screen: Screen
    private lateinit var root: FrameLayout
    private lateinit var panel: Panel
    private lateinit var guide: Guide
    private lateinit var menu: ImageView
    private var night = false

    private var viewportQueued = false
    private val autoPanel = DisplaySession.AutoPanel<Link>()
    private var autoQueued = false
    private val tryAutoPanel = Runnable { checkAutoPanel() }

    private fun cancelAutoPanel() {
        root.removeCallbacks(tryAutoPanel)
        autoPanel.cancel()
    }

    private fun queueAutoPanel() {
        if (autoQueued || !::root.isInitialized) return
        autoQueued = true
        root.postOnAnimation {
            autoQueued = false
            checkAutoPanel()
        }
    }

    private fun checkAutoPanel() {
        root.removeCallbacks(tryAutoPanel)
        val link = session.link
        val drawn = screen.drawnFrame()
        val bounds = windowManager.currentWindowMetrics.bounds
        val w = bounds.width()
        val h = bounds.height()
        val eligible = session.windows.autoFoldLayout && resumed && root.isAttachedToWindow &&
            root.hasWindowFocus() && !isInMultiWindowMode && !isInPictureInPictureMode &&
            link?.display?.nativeViewport == true && drawn != null && drawn === session.frame &&
            session.canRestartPanel(w, h)
        if (autoPanel.observe(link, eligible, w, h, drawn?.width ?: 0, drawn?.height ?: 0, SystemClock.elapsedRealtime())) {
            if (session.restartPanel(w, h)) Toast.makeText(this, R.string.auto_fold_switching, Toast.LENGTH_SHORT).show()
        } else if (autoPanel.pending()) root.postDelayed(tryAutoPanel, DisplaySession.AutoPanel.STABLE_MS)
    }

    private val tryViewport = Runnable {
        val link = session.link ?: return@Runnable
        if (!link.display.pendingViewport() || !resumed || !root.hasWindowFocus()) return@Runnable
        val f = screen.drawnFrame()
        val bars = root.rootWindowInsets?.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout())
        if (session.state != Session.State.Running || session.settingUp || !session.windows.displaySamples ||
            session.windows.readScaleRange || f == null || f !== session.frame || bars == null ||
            !link.requestViewport(SystemClock.elapsedRealtime(), root.width - bars.left - bars.right,
                root.height - bars.top - bars.bottom, f)) {
            link.display.cancelViewport()
            Toast.makeText(this, R.string.live_refused, Toast.LENGTH_LONG).show()
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (::root.isInitialized) {
            if (hasFocus) queueViewport() else cancelAutoPanel()
        }
    }

    private fun queueViewport() {
        queueAutoPanel()
        if (viewportQueued || session.link?.display?.samples != true) return
        viewportQueued = true
        root.postOnAnimation {
            viewportQueued = false
            if (!root.isAttachedToWindow || session.state != Session.State.Running) return@postOnAnimation
            val link = session.link ?: return@postOnAnimation
            if (!link.display.samples) return@postOnAnimation
            if (resumed && link.display.pendingViewport()) {
                root.removeCallbacks(tryViewport)
                root.postDelayed(tryViewport, 600)
            }
            val drawn = screen.drawnFrame() ?: return@postOnAnimation
            if (drawn !== session.frame) return@postOnAnimation
            val insets = root.rootWindowInsets?.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout())
                ?: return@postOnAnimation
            link.viewports.record(root.width, root.height, insets.left, insets.top, insets.right, insets.bottom,
                screen.width, screen.height, drawn.width, drawn.height, drawn.generation)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        session = Session.get(this)

        screen = Screen(this)
        root = FrameLayout(this).apply {
            setBackgroundColor(Color.BLACK)
            addView(screen, FrameLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT, Gravity.CENTER))
            setOnApplyWindowInsetsListener { _, insets ->
                bars = insets.getInsetsIgnoringVisibility(WindowInsets.Type.statusBars() or WindowInsets.Type.displayCutout()).top
                placeMenu()
                queueViewport()
                insets
            }
        }
        root.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> queueViewport() }
        setContentView(root)
        pages()
        window.insetsController?.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE

        bindScreen()
        session.onScreenStart = {
            // SurfaceView may retain the last posted buffer across a guest shutdown.
            // Replace its queue, dirty state, touch stream and native window together.
            root.removeCallbacks(tryViewport)
            cancelAutoPanel()
            screen.onSeen = {}
            screen.release()
            root.removeView(screen)
            screen = Screen(this)
            bindScreen()
            root.addView(screen, 0, FrameLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT, Gravity.CENTER))
        }
        session.onState = ::show
        volumeControlStream = android.media.AudioManager.STREAM_MUSIC
        session.onSoundHint = { h ->
            val text = when (h) {
                Sound.Hint.ANDROID_IS_SILENT -> R.string.sound_android_is_silent
                Sound.Hint.ANOTHER_APP_PLAYS -> R.string.sound_another_app_plays
                Sound.Hint.NO_STREAM -> R.string.sound_no_stream
            }
            runOnUiThread { Toast.makeText(this, text, Toast.LENGTH_LONG).show() }
        }
        session.camera.onAsk = ::askForCamera
        session.wifi.onAsk = ::askForNames
        show(session.state)

        // For apps that target 36 Android 16 calls nothing else.
        if (Build.VERSION.SDK_INT >= 33) onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, ::back)
        if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(arrayOf(Manifest.permission.POST_NOTIFICATIONS), 1)
        }
    }

    private fun bindScreen() {
        screen.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> placeMenu(); queueViewport() }
        screen.onFirstDraw = ::queueViewport
        screen.onSeen = { yes ->
            val bounds = windowManager.currentWindowMetrics.bounds
            session.seen(yes, bounds.width(), bounds.height(), yes && root.isAttachedToWindow &&
                !isInMultiWindowMode && !isInPictureInPictureMode)
        }
        screen.onTouch = { ms, fingers, generation, source -> session.link?.touch(ms, fingers, generation, source) }
        session.subscribeScreen(screen::show)
    }

    /** The app's own pages, in the colours of the day or the night. */
    private fun pages() {
        night = Look.night(resources.configuration)
        root.removeViews(1, root.childCount - 1)
        panel = Panel(this, session, ::pick) { settings(SettingsActivity.LOGS) }
        guide = Guide(this, session.windows.limit, start = { session.start() }, despite = { session.startDespite() })
        val look = Look(this)
        menu = look.icon(R.drawable.ic_menu, R.color.text).apply {
            contentDescription = getString(R.string.menu)
            setOnClickListener { settings(null) }
        }
        root.addView(panel, FrameLayout.LayoutParams(MATCH_PARENT, MATCH_PARENT))
        root.addView(guide, FrameLayout.LayoutParams(MATCH_PARENT, MATCH_PARENT))
        root.addView(menu, FrameLayout.LayoutParams(look.dp(48), look.dp(48), Gravity.TOP or Gravity.END).apply { marginEnd = look.dp(12) })
        Look.bars(this)
    }

    private fun settings(page: String?) =
        startActivity(Intent(this, SettingsActivity::class.java).putExtra(SettingsActivity.FROM_WINDOWS, true).putExtra(SettingsActivity.PAGE, page))

    /** Android's bar at the top, or what the camera takes of the screen there. */
    private var bars = 0

    /** Beside Windows, where the phone's screen is longer than that of Windows; over it, and hardly to be seen, where it is not. */
    private fun placeMenu() {
        val look = Look(this)
        val windows = session.state == Session.State.Running
        val free = (root.height - screen.height) / 2
        val beside = free >= look.dp(44)
        menu.translationY = (if (!windows) bars + look.dp(4) else if (beside) (free - look.dp(48)) / 2 else 0).toFloat()
        menu.alpha = if (windows && !beside) 0.5f else 1f
    }

    /** Light on a page of the app, and dark over Windows. */
    private fun dressMenu(windows: Boolean) {
        val look = Look(this)
        val color = if (windows) 0x59303A44 else look.color(R.color.card)
        val gap = look.dp(4)
        menu.background = InsetDrawable(look.ripple(look.shape(color, 20), 20), gap)
        menu.imageTintList = ColorStateList.valueOf(if (windows) Color.WHITE else look.color(R.color.on_tonal))
        val p = look.dp(14)
        menu.setPadding(p, p, p, p)
        placeMenu()
    }

    override fun onConfigurationChanged(c: Configuration) {
        super.onConfigurationChanged(c)
        queueViewport()
        if (Look.night(c) == night) return
        pages()
        show(session.state)
    }

    private var resumed = false

    override fun onPause() {
        super.onPause()
        resumed = false
        root.removeCallbacks(tryViewport)
        cancelAutoPanel()
    }

    override fun onResume() {
        super.onResume()
        resumed = true
        queueViewport()
        guide.look()
        askForCamera()
        askForNames()
    }

    /** A question for a permission is on the screen: the camera's, or that for the names of Wi-Fi networks. */
    private var asks = false

    /** A Windows program wants the camera for the first time. If nobody sees the app then, the question comes when it is seen again. */
    private var askedAt = 0L
    private var blocked: AlertDialog? = null

    private fun askForCamera() {
        if (!session.camera.asking || asks || !resumed) return
        asks = true
        askedAt = SystemClock.uptimeMillis()
        requestPermissions(arrayOf(Manifest.permission.CAMERA), CAMERA)
    }

    /** The user looks at the Wi-Fi networks in Windows. Android asks for the location then, so it is said first what for. */
    private fun askForNames() {
        if (!session.wifi.asking || asks || !resumed) return
        asks = true
        AlertDialog.Builder(this)
            .setTitle(R.string.wifi_title)
            .setMessage(R.string.wifi_why)
            .setPositiveButton(R.string.wifi_go_on) { _, _ ->
                askedAt = SystemClock.uptimeMillis()
                requestPermissions(arrayOf(Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.ACCESS_COARSE_LOCATION), NAMES)
            }
            .setNegativeButton(R.string.wifi_no) { _, _ -> named(false) }
            .setOnCancelListener { named(false) }
            .show()
    }

    private fun named(yes: Boolean) {
        asks = false
        session.wifi.answered(yes)
        askForCamera()
    }

    override fun onRequestPermissionsResult(code: Int, permissions: Array<String>, results: IntArray) {
        super.onRequestPermissionsResult(code, permissions, results)
        when (code) {
            CAMERA -> {
                asks = false
                // Without a result Android has not shown the question, as another one was there.
                if (results.isEmpty()) return
                val yes = results[0] == PackageManager.PERMISSION_GRANTED
                session.camera.answered(yes)
                if (!yes && unasked(Manifest.permission.CAMERA)) onlySettingsHelp(R.string.camera_blocked, R.string.camera_blocked_how)
                askForNames()
            }
            // The user may allow the rough location only; that gives no names.
            NAMES -> {
                if (results.isEmpty()) {
                    asks = false
                    return
                }
                val yes = results.getOrNull(permissions.indexOf(Manifest.permission.ACCESS_FINE_LOCATION)) == PackageManager.PERMISSION_GRANTED
                named(yes)
                if (!yes && unasked(Manifest.permission.ACCESS_FINE_LOCATION)) onlySettingsHelp(R.string.wifi_blocked, R.string.wifi_blocked_how)
            }
            else -> {
                askForCamera()
                askForNames()
            }
        }
    }

    /** After two refusals Android answers "no" by itself, at once and without a question. Then only its settings help. */
    private fun unasked(permission: String) = SystemClock.uptimeMillis() - askedAt < 400 && !shouldShowRequestPermissionRationale(permission)

    private fun onlySettingsHelp(title: Int, how: Int) {
        if (isFinishing || blocked?.isShowing == true) return
        blocked = AlertDialog.Builder(this).setTitle(title).setMessage(how)
            .setPositiveButton(R.string.camera_blocked_open) { _, _ ->
                startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", packageName, null)))
            }.setNegativeButton(android.R.string.cancel, null).show()
    }

    /** Android has no type for a pack, so every file can be chosen. */
    private fun pick() {
        try {
            startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), PACK)
        } catch (e: ActivityNotFoundException) {
            Toast.makeText(this, "$e", Toast.LENGTH_LONG).show()
        }
    }

    override fun onActivityResult(code: Int, result: Int, data: Intent?) {
        super.onActivityResult(code, result, data)
        val pack = (if (code == PACK) data?.data else null) ?: return
        session.check(pack, wrong = { why ->
            if (!isFinishing && !isDestroyed) AlertDialog.Builder(this).setMessage(why).setPositiveButton(android.R.string.ok, null).show()
        }) { session.take(pack) }
    }

    override fun onDestroy() {
        super.onDestroy()
        cancelAutoPanel()
        session.onState = {}
        session.onSoundHint = {}
        session.camera.onAsk = {}
        session.wifi.onAsk = {}
        session.onScreenStart = {}
        session.subscribeScreen { _, _ -> }
        screen.release()
    }

    private fun show(s: Session.State) {
        val windows = s == Session.State.Running
        if (windows) queueViewport() else cancelAutoPanel()
        guide.show(s == Session.State.Limited)
        panel.animate().cancel()
        if (!windows) {
            panel.alpha = 1f
            panel.visibility = View.VISIBLE
            panel.show(s)
        } else if (panel.visibility == View.VISIBLE) {
            panel.animate().alpha(0f).setDuration(300).withEndAction { panel.visibility = View.GONE }
        }
        // Windows has the whole screen; the time and the battery stay to be seen for who waits for a download.
        window.insetsController?.apply { if (windows) hide(WindowInsets.Type.systemBars()) else show(WindowInsets.Type.systemBars()) }
        dressMenu(windows)
        if (s is Session.State.Unpacking) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }

    /** Keys of a keyboard. */
    override fun dispatchKeyEvent(e: KeyEvent): Boolean {
        val volume = when (e.keyCode) {
            KeyEvent.KEYCODE_VOLUME_UP -> 0xAF
            KeyEvent.KEYCODE_VOLUME_DOWN -> 0xAE
            KeyEvent.KEYCODE_VOLUME_MUTE -> 0xAD
            else -> 0
        }
        if (volume != 0) {
            val windows = session.state == Session.State.Running
            return windows && session.volume(volume, e.action == KeyEvent.ACTION_DOWN) || super.dispatchKeyEvent(e)
        }
        val code = when (e.keyCode) {
            KeyEvent.KEYCODE_ENTER -> 0x0D
            KeyEvent.KEYCODE_DEL -> 0x08
            KeyEvent.KEYCODE_TAB -> 0x09
            KeyEvent.KEYCODE_SPACE -> 0x20
            KeyEvent.KEYCODE_ESCAPE -> 0x1B
            KeyEvent.KEYCODE_META_LEFT -> 0x5B
            KeyEvent.KEYCODE_DPAD_LEFT -> 0x25
            KeyEvent.KEYCODE_DPAD_UP -> 0x26
            KeyEvent.KEYCODE_DPAD_RIGHT -> 0x27
            KeyEvent.KEYCODE_DPAD_DOWN -> 0x28
            KeyEvent.KEYCODE_NUMPAD_ENTER -> 0x0D
            KeyEvent.KEYCODE_FORWARD_DEL -> 0x2E
            KeyEvent.KEYCODE_MOVE_HOME -> 0x24
            KeyEvent.KEYCODE_MOVE_END -> 0x23
            KeyEvent.KEYCODE_PAGE_UP -> 0x21
            KeyEvent.KEYCODE_PAGE_DOWN -> 0x22
            KeyEvent.KEYCODE_CAPS_LOCK -> 0x14
            KeyEvent.KEYCODE_SHIFT_LEFT -> 0xA0
            KeyEvent.KEYCODE_SHIFT_RIGHT -> 0xA1
            KeyEvent.KEYCODE_CTRL_LEFT -> 0xA2
            KeyEvent.KEYCODE_CTRL_RIGHT -> 0xA3
            KeyEvent.KEYCODE_ALT_LEFT -> 0xA4
            KeyEvent.KEYCODE_ALT_RIGHT -> 0xA5
            KeyEvent.KEYCODE_SEMICOLON -> 0xBA
            KeyEvent.KEYCODE_EQUALS -> 0xBB
            KeyEvent.KEYCODE_COMMA -> 0xBC
            KeyEvent.KEYCODE_MINUS -> 0xBD
            KeyEvent.KEYCODE_PERIOD -> 0xBE
            KeyEvent.KEYCODE_SLASH -> 0xBF
            KeyEvent.KEYCODE_GRAVE -> 0xC0
            KeyEvent.KEYCODE_LEFT_BRACKET -> 0xDB
            KeyEvent.KEYCODE_BACKSLASH -> 0xDC
            KeyEvent.KEYCODE_RIGHT_BRACKET -> 0xDD
            KeyEvent.KEYCODE_APOSTROPHE -> 0xDE
            in KeyEvent.KEYCODE_0..KeyEvent.KEYCODE_9 -> 0x30 + e.keyCode - KeyEvent.KEYCODE_0
            in KeyEvent.KEYCODE_A..KeyEvent.KEYCODE_Z -> 0x41 + e.keyCode - KeyEvent.KEYCODE_A
            else -> return super.dispatchKeyEvent(e)
        }
        val link = session.link
        if (link == null || session.state != Session.State.Running) return super.dispatchKeyEvent(e)
        if (e.action == KeyEvent.ACTION_DOWN || e.action == KeyEvent.ACTION_UP) link.key(code, e.action == KeyEvent.ACTION_DOWN)
        return true
    }

    /** Android's Back is Windows' Back button too. */
    private fun back() {
        val link = session.link
        if (link != null && session.state == Session.State.Running) {
            link.key(0xA6, true) // VK_BROWSER_BACK
            link.key(0xA6, false)
        } else {
            moveTaskToBack(true)
        }
    }

    @Deprecated("Only called before Android 13")
    override fun onBackPressed() = back()

    private companion object {
        /** The number of the question for the camera; 1 is the one for notifications. */
        const val CAMERA = 2

        /** The one for the names of Wi-Fi networks. */
        const val NAMES = 3

        /** The one for a file. */
        const val PACK = 4
    }
}
