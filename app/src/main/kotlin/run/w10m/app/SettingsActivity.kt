package run.w10m.app

import android.app.Activity
import android.app.AlertDialog
import android.content.ActivityNotFoundException
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.content.res.ColorStateList
import android.graphics.Typeface
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.OpenableColumns
import android.text.format.Formatter
import android.view.Gravity
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.widget.Button
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import android.window.OnBackInvokedDispatcher
import java.io.File

/**
 * The app's settings, opened from the launcher icon's long-press shortcut (`res/xml/shortcuts.xml`, patterned after
 * `tiann/iDroid`) or by the menu button over Windows: how Windows is, its image, the app's own updates, drawing by the GPU,
 * and the logs on a page of their own.
 */
class SettingsActivity : Activity() {
    private enum class LogSource { KERNEL, UNPACK, PREVIOUS }

    private lateinit var session: Session
    private lateinit var look: Look
    private val main = Handler(Looper.getMainLooper())

    private var logs = false
    private var logSource = LogSource.KERNEL
    private var detailed = false

    private lateinit var title: TextView
    private lateinit var copy: View
    private lateinit var settingsPage: ScrollView
    private lateinit var logsPage: LinearLayout

    // How Windows is
    private lateinit var stateDot: View
    private lateinit var stateText: TextView
    private lateinit var power: Button

    // Its image
    private lateinit var imageVersion: TextView
    private lateinit var imageChip: TextView
    private lateinit var imageHint: TextView
    private lateinit var imageBar: ProgressBar
    private lateinit var imageDownload: Button
    private lateinit var imagePick: Button
    private lateinit var imageDetails: LinearLayout
    private lateinit var imageDetailsArrow: ImageView

    // The rest
    private lateinit var gpuRow: View
    private lateinit var packagePick: Button
    private lateinit var catalogPick: Button
    private var selection: LocalCatalog.Entry? = null
    private var importingPackage = false
    private var review: PackageImport.Staged? = null

    override fun onDestroy() {
        runCatching { review?.close() }
        review = null
        super.onDestroy()
    }
    private lateinit var logsAbout: TextView
    private var panelButton: Button? = null
    private var continuumButton: Button? = null
    private var liveButton: Button? = null
    private var checkpoint: Button? = null
    private var guestStartButton: Button? = null
    private var trialControls: View? = null
    private var trialHelp: TextView? = null

    // The page of the logs
    private lateinit var tabs: Map<LogSource, TextView>
    private lateinit var logScroll: ScrollView
    private lateinit var logText: TextView

    private val onSession: (Session.State) -> Unit = { if (!isDestroyed) showWindows() }
    private val refreshLog = object : Runnable {
        override fun run() {
            showLog()
            main.postDelayed(this, 1000)
        }
    }

    private fun dp(n: Int) = look.dp(n)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        session = Session.get(this)
        look = Look(this)

        settingsPage = settingsPage()
        logsPage = logsPage()
        val header = header()
        val root = look.column().apply {
            background = look.page()
            addView(header, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
            addView(settingsPage, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f))
            addView(logsPage, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f))
            setOnApplyWindowInsetsListener { _, insets ->
                val bars = insets.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout())
                header.setPadding(bars.left + dp(8), bars.top + dp(6), bars.right + dp(8), dp(6))
                settingsPage.setPadding(bars.left, 0, bars.right, bars.bottom)
                logsPage.setPadding(bars.left, 0, bars.right, bars.bottom)
                insets
            }
        }
        // Window metrics can settle after onResume when Android changes the
        // display size. Refresh just the panel action, not the whole settings UI.
        root.addOnLayoutChangeListener { _, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom ->
            if (right - left != oldRight - oldLeft || bottom - top != oldBottom - oldTop)
                root.post { if (!isDestroyed) updatePanelAction() }
        }
        setContentView(root)
        Look.bars(this)
        if (Build.VERSION.SDK_INT >= 33) onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, ::back)
        show(logs = if (savedInstanceState != null) savedInstanceState.getBoolean(LOGS) else intent.getStringExtra(PAGE) == LOGS)
    }

    override fun onSaveInstanceState(out: Bundle) {
        super.onSaveInstanceState(out)
        out.putBoolean(LOGS, logs)
    }

    override fun onResume() {
        super.onResume()
        session.watch(onSession)
        if (logs) main.post(refreshLog)
    }

    override fun onPause() {
        session.unwatch(onSession)
        main.removeCallbacks(refreshLog)
        if (intent.getBooleanExtra(FROM_WINDOWS, false) && (session.state == Session.State.Off || session.state == Session.State.Closing)) session.stayOff = true
        super.onPause()
    }

    /** The logs are a page behind the settings, unless they were asked for from elsewhere. */
    private fun back() = if (logs && intent.getStringExtra(PAGE) != LOGS) show(logs = false) else finish()

    @Deprecated("Only called before Android 13")
    override fun onBackPressed() = back()

    private fun show(logs: Boolean) {
        this.logs = logs
        settingsPage.visibility = if (logs) View.GONE else View.VISIBLE
        logsPage.visibility = if (logs) View.VISIBLE else View.GONE
        copy.visibility = if (logs) View.VISIBLE else View.INVISIBLE
        title.setText(if (logs) R.string.log else R.string.settings_title)
        main.removeCallbacks(refreshLog)
        if (logs) {
            chooseLog()
            main.postDelayed(refreshLog, 1000)
        } else {
            showLogSizes()
        }
    }

    /** To the page that shows how far Windows is, or Windows. */
    private fun openWindows() {
        session.stayOff = false
        startActivity(Intent(this, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_REORDER_TO_FRONT))
        finish()
    }

    // ── What the page is made of ────────────────────────────────────────────

    private fun header() = look.row().apply {
        addView(look.iconButton(R.drawable.ic_back, R.string.back, ::back))
        title = look.text(20f, medium = true)
        addView(title, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f).apply { marginStart = dp(4) })
        copy = look.iconButton(R.drawable.ic_copy, R.string.copy, ::copyLog)
        addView(copy)
    }

    private fun settingsPage(): ScrollView {
        val body = look.column().apply {
            setPadding(dp(16), dp(6), dp(16), dp(28))
            addView(windowsCard())
            addView(look.switchRow(R.drawable.ic_log, R.string.display_samples,
                R.string.display_samples_about, session.windows.displaySamples) { session.windows.displaySamples = it; showWindows() }.first)
            addView(look.switchRow(R.drawable.ic_shortcut_settings, R.string.auto_fold_layout,
                R.string.auto_fold_about, session.windows.autoFoldLayout) { on ->
                    session.windows.autoFoldLayout = on
                    showWindows()
                }.first)
            addView(look.column().apply {
                addView(look.switchRow(R.drawable.ic_shortcut_settings, R.string.scale_range,
                    R.string.scale_range_about, session.windows.readScaleRange) { on ->
                    session.windows.readScaleRange = on
                    if (!on) session.link?.armScale(false)
                    showWindows()
                }.first)
                addView(look.text(14f).apply {
                    trialHelp = this
                    setText(R.string.scale_instructions)
                }, full(12))
                addView(look.column().apply {
                    trialControls = this
                    addView(look.button(Look.Kind.TONAL).apply {
                        setText(R.string.scale_arm)
                        setOnClickListener { confirmTrial() }
                    }, full(10))
                    addView(look.button(Look.Kind.PLAIN).apply {
                        setText(R.string.scale_disarm)
                        setOnClickListener {
                            session.link?.armScale(false)
                            Toast.makeText(this@SettingsActivity, R.string.scale_sent, Toast.LENGTH_LONG).show()
                        }
                    }, full(4))
                })
                addView(look.button(Look.Kind.TONAL).apply {
                    panelButton = this
                    setText(R.string.panel_boot)
                    setOnClickListener { confirmPanel() }
                }, full(10))
                addView(look.button(Look.Kind.TONAL).apply {
                    continuumButton = this
                    setText(R.string.continuum_boot)
                    setOnClickListener { confirmContinuum() }
                }, full(10))
                addView(look.button(Look.Kind.TONAL).apply {
                    liveButton = this
                    setText(R.string.live_arm)
                    setOnClickListener { confirmLive() }
                }, full(10))
                addView(look.button(Look.Kind.TONAL).apply {
                    guestStartButton = this
                    visibility = View.GONE
                    setText(R.string.guest_start_test)
                    setOnClickListener { if (session.sendGuestShortcut(DisplaySession.GuestShortcut.START)) openWindows() }
                }, full(10))
                addView(look.button(Look.Kind.TONAL).apply {
                    checkpoint = this
                    isEnabled = false
                    setText(R.string.scale_mark)
                    setOnClickListener {
                        if (session.state != Session.State.Running || session.settingUp) return@setOnClickListener
                        val link = session.link ?: return@setOnClickListener
                        link.checkpoint()
                        Toast.makeText(this@SettingsActivity, R.string.scale_sent, Toast.LENGTH_LONG).show()
                    }
                }, full(10))
            })
            heading(R.string.settings_section_image)
            addView(imageCard())
            heading(R.string.packages_title)
            addView(look.card().apply {
                setPadding(dp(16), dp(16), dp(16), dp(16))
                addView(look.text(13f, R.color.text_soft).apply { setText(R.string.packages_hint) })
                packagePick = look.button(Look.Kind.TONAL).apply {
                    setText(R.string.packages_pick)
                    setOnClickListener { pickPackage() }
                }
                addView(packagePick, full(12))
                catalogPick = look.button(Look.Kind.TONAL).apply {
                    setText(R.string.catalog_pick)
                    setOnClickListener { pickPackage(OPEN_CATALOG) }
                }
                addView(catalogPick, full(10))
            })
            heading(R.string.settings_section_update)
            addView(look.card().apply {
                addView(look.text(14f).apply {
                    setPadding(dp(16), dp(16), dp(16), dp(16))
                    text = getString(R.string.settings_version, BuildConfig.VERSION_NAME)
                })
            })
            heading(R.string.settings_section_tools)
            addView(toolsCard())
        }
        return ScrollView(this).apply {
            isVerticalScrollBarEnabled = false
            addView(body)
        }
    }

    private fun LinearLayout.heading(what: Int) = addView(
        look.text(13f, R.color.text_soft, medium = true).apply {
            setText(what)
            isAccessibilityHeading = true
            setPadding(dp(6), dp(22), dp(6), dp(8))
        },
    )

    private fun LinearLayout.line(start: Int = 16) = addView(
        View(context).apply { setBackgroundColor(look.color(R.color.line)) },
        LinearLayout.LayoutParams(MATCH_PARENT, maxOf(1, dp(1) / 2)).apply {
            marginStart = dp(start)
            marginEnd = dp(16)
        },
    )

    private fun full(above: Int) = LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = dp(above) }

    private fun windowsCard() = look.row().apply {
        background = look.gradient(R.color.hero_start, R.color.hero_end, Look.CARD, across = true)
        setPadding(dp(16), dp(18), dp(16), dp(18))
        addView(look.icon(R.drawable.ic_tiles, R.color.accent).apply {
            background = look.shape(look.color(R.color.card), 16)
            setPadding(dp(12), dp(12), dp(12), dp(12))
        }, LinearLayout.LayoutParams(dp(52), dp(52)))
        stateDot = View(context)
        stateText = look.text(13.5f, R.color.text_soft)
        addView(look.column().apply {
            addView(look.text(18f, medium = true).apply { setText(R.string.app_name) })
            addView(look.row().apply {
                addView(stateDot, LinearLayout.LayoutParams(dp(8), dp(8)))
                addView(stateText, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f).apply { marginStart = dp(6) })
            }, full(3))
        }, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f).apply { marginStart = dp(14) })
        power = look.button(Look.Kind.MAIN, small = true)
        addView(power, LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply { marginStart = dp(10) })
    }

    private fun imageCard() = look.card().apply {
        imageVersion = look.text(16f, medium = true)
        imageChip = look.chip()
        imageHint = look.text(13f, R.color.text_soft).apply { setLineSpacing(0f, 1.15f) }
        imageBar = look.bar()
        imageDownload = look.button(Look.Kind.MAIN).apply { setOnClickListener { askDownload() } }
        imagePick = look.button(Look.Kind.TONAL).apply {
            setText(R.string.pick)
            setOnClickListener { pick() }
        }
        addView(look.column().apply {
            setPadding(dp(16), dp(16), dp(16), dp(16))
            addView(look.row().apply {
                addView(imageVersion, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
                addView(imageChip, LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply { marginStart = dp(10) })
            })
            addView(imageHint, full(6))
            addView(imageBar, full(8))
            addView(imageDownload, full(10))
            addView(imagePick, full(10))
        })
        line()
        imageDetailsArrow = look.icon(R.drawable.ic_down, R.color.text_soft)
        addView(look.row().apply {
            setPadding(dp(16), dp(12), dp(16), dp(12))
            background = look.ripple(null, 0)
            addView(look.text(14f, R.color.text_soft).apply { setText(R.string.image_details) }, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
            addView(imageDetailsArrow, LinearLayout.LayoutParams(dp(20), dp(20)))
            setOnClickListener {
                detailed = !detailed
                imageDetailsArrow.animate().rotation(if (detailed) 180f else 0f).setDuration(180)
                showDetails()
            }
        })
        imageDetails = look.column().apply { setPadding(dp(16), 0, dp(16), dp(14)) }
        addView(imageDetails)
    }

    private fun toolsCard() = look.card().apply {
        gpuRow = look.column().apply {
            addView(look.switchRow(R.drawable.ic_gpu, R.string.gpu, R.string.gpu_about, session.windows.gpu) { session.windows.gpu = it }.first)
            line(start = 68)
        }
        addView(gpuRow)
        val (row, about) = look.entry(R.drawable.ic_log, R.string.settings_view_logs, "", look.icon(R.drawable.ic_next, R.color.text_soft).apply {
            minimumWidth = dp(20)
            minimumHeight = dp(20)
        }) { show(logs = true) }
        logsAbout = about
        addView(row)
    }

    // ── How it is ───────────────────────────────────────────────────────────

    private fun confirmPanel() {
        // MainActivity is immersive. Use the whole current window, excluding
        // split-screen and floating windows, never the last fitted child.
        val bounds = windowManager.currentWindowMetrics.bounds
        val w = bounds.width()
        val h = bounds.height()
        val restart = session.state == Session.State.Running
        val eligible = if (restart) session.canRestartPanel(w, h) else session.canBootPanel()
        if (isInMultiWindowMode || !eligible || !(if (restart) DisplaySession.panel(w, h) else DisplaySession.bootPanel(w, h))) {
            Toast.makeText(this, R.string.panel_refused, Toast.LENGTH_LONG).show()
            return
        }
        val action = if (restart) R.string.panel_restart else if (DisplaySession.controlPanel(w, h)) R.string.panel_control else R.string.panel_boot
        AlertDialog.Builder(this).setTitle(action)
            .setMessage(getString(if (restart) R.string.panel_restart_warning else R.string.panel_warning, w, h))
            .setNegativeButton(android.R.string.cancel, null)
            .setPositiveButton(action) { _, _ ->
                if (!isInMultiWindowMode && windowManager.currentWindowMetrics.bounds == bounds &&
                    (if (restart) session.restartPanel(w, h) else session.bootPanel(w, h))) openWindows()
                else Toast.makeText(this, R.string.panel_refused, Toast.LENGTH_LONG).show()
            }.show()
    }

    private fun confirmContinuum() {
        if (session.canSwapOutput()) {
            if (session.swapOutput()) openWindows()
            return
        }
        val bounds = windowManager.currentWindowMetrics.bounds
        if (!isInMultiWindowMode && !isInPictureInPictureMode && session.canAttachContinuum(bounds.width(), bounds.height())) {
            if (session.attachContinuum(bounds.width(), bounds.height())) openWindows()
            return
        }
        if (isInMultiWindowMode || !session.canBootContinuum(bounds.width(), bounds.height())) return
        AlertDialog.Builder(this).setTitle(R.string.continuum_boot).setMessage(R.string.continuum_warning)
            .setNegativeButton(android.R.string.cancel, null)
            .setNeutralButton(R.string.continuum_cold_boot) { _, _ ->
                if (!isInMultiWindowMode && !isInPictureInPictureMode && windowManager.currentWindowMetrics.bounds == bounds &&
                    session.bootContinuum(bounds.width(), bounds.height(), true)) openWindows()
            }
            .setPositiveButton(R.string.continuum_boot) { _, _ ->
                if (!isInMultiWindowMode && windowManager.currentWindowMetrics.bounds == bounds &&
                    session.bootContinuum(bounds.width(), bounds.height())) openWindows()
            }.show()
    }

    private fun confirmLive() {
        val current = session.link ?: return
        if (current.display.usedViewport()) {
            current.restoreStock()
            Toast.makeText(this, R.string.live_recover, Toast.LENGTH_LONG).show()
            return
        }
        val native = current.display.nativeViewport
        val bounds = windowManager.currentWindowMetrics.bounds
        val w = bounds.width()
        val h = bounds.height()
        if (native && (isInMultiWindowMode || !session.canRestartPanel(w, h))) return
        val label = if (native) R.string.live_native_arm else R.string.live_arm
        val warning = if (native) getString(R.string.live_native_warning, w, h) else getString(R.string.live_warning)
        AlertDialog.Builder(this).setTitle(label).setMessage(warning)
            .setNegativeButton(android.R.string.cancel, null)
            .setPositiveButton(label) { _, _ ->
                if (current === session.link && session.state == Session.State.Running && !session.settingUp &&
                    session.windows.displaySamples && !session.windows.readScaleRange && session.windows.setupComplete() &&
                    (!native || (!isInMultiWindowMode && windowManager.currentWindowMetrics.bounds == bounds &&
                        session.canRestartPanel(w, h))) &&
                    current.display.armViewport(android.os.SystemClock.elapsedRealtime())) finish()
            }.show()
    }

    private fun confirmTrial() {
        val current = session.link ?: return
        AlertDialog.Builder(this).setTitle(R.string.scale_arm).setMessage(R.string.scale_warning)
            .setNegativeButton(android.R.string.cancel, null)
            .setPositiveButton(R.string.scale_arm) { _, _ ->
                if (current === session.link && current.display.canArm() && session.state == Session.State.Running &&
                    session.windows.readScaleRange && !session.settingUp && session.windows.setupComplete()) {
                    current.armScale(true)
                    Toast.makeText(this, R.string.scale_sent, Toast.LENGTH_LONG).show()
                }
            }.show()
    }

    private fun updatePanelAction() {
        val bounds = windowManager.currentWindowMetrics.bounds
        val w = bounds.width()
        val h = bounds.height()
        val restart = !isInMultiWindowMode && session.canRestartPanel(w, h)
        val boot = !isInMultiWindowMode && session.canBootPanel() && DisplaySession.bootPanel(w, h)
        panelButton?.let { button ->
            val desired = if (restart || boot) View.VISIBLE else View.GONE
            if (button.visibility != desired) button.visibility = desired
            val label = getText(if (restart) R.string.panel_restart else if (DisplaySession.controlPanel(w, h)) R.string.panel_control else R.string.panel_boot)
            if (button.text != label) button.text = label
        }
        continuumButton?.let { button ->
            val swap = session.canSwapOutput()
            val attach = !isInMultiWindowMode && !isInPictureInPictureMode && session.canAttachContinuum(w, h)
            button.visibility = if (swap || attach || (!isInMultiWindowMode && session.canBootContinuum(w, h))) View.VISIBLE else View.GONE
            button.setText(if (attach) R.string.continuum_attach else if (!swap) R.string.continuum_boot else if (session.frame?.source == 1)
                R.string.continuum_phone else R.string.continuum_desktop)
        }
        val display = session.link?.display
        val used = display?.usedViewport() == true
        val info = session.windows
        val live = display != null && session.state == Session.State.Running && !session.settingUp &&
            (display.viewport || display.nativeViewport) &&
            (used || (info.displaySamples && !info.readScaleRange && info.setupComplete() &&
                (!display.nativeViewport || restart)))
        liveButton?.let { button ->
            val desired = if (live) View.VISIBLE else View.GONE
            if (button.visibility != desired) button.visibility = desired
            val label = getText(if (used) R.string.live_restore else if (display?.nativeViewport == true)
                R.string.live_native_arm else R.string.live_arm)
            if (button.text != label) button.text = label
        }
    }

    private fun showWindows() {
        val s = session.state
        val display = session.link?.display
        checkpoint?.visibility = if (display?.samples == true) View.VISIBLE else View.GONE
        checkpoint?.isEnabled = s == Session.State.Running && !session.settingUp
        val guestShortcutVisibility = if (session.canSendGuestShortcut()) View.VISIBLE else View.GONE
        guestStartButton?.visibility = guestShortcutVisibility
        val w = session.windows
        updatePanelAction()
        val trial = display?.trial == true
        trialHelp?.visibility = if (trial || w.readScaleRange) View.VISIBLE else View.GONE
        trialHelp?.setText(if (trial) R.string.scale_active else R.string.scale_instructions)
        trialControls?.visibility = if (display?.canArm() == true && s == Session.State.Running && !session.settingUp &&
            w.readScaleRange && w.setupComplete()) View.VISIBLE else View.GONE
        val (says, dot) = when (s) {
            Session.State.Running -> (if (session.settingUp) R.string.setting_up else R.string.running) to R.color.accent_mint
            Session.State.Starting -> R.string.starting to R.color.accent
            Session.State.Closing -> R.string.closing to R.color.warn
            is Session.State.Unpacking -> s.work.title to R.color.accent
            is Session.State.Failed -> R.string.failed to R.color.bad
            is Session.State.Choose -> s.ask.title to R.color.warn
            Session.State.Off, Session.State.Limited -> (if (w.lacksPack()) R.string.ask_install else R.string.off) to R.color.text_soft
        }
        stateText.setText(says)
        stateDot.background = look.shape(look.color(dot), 4)
        val off = s == Session.State.Off || s == Session.State.Limited || s is Session.State.Failed || s is Session.State.Choose
        val startingPanel = s == Session.State.Starting && display != null && (display.continuum || DisplaySession.bootPanel(display.width, display.height))
        power.visibility = if (s == Session.State.Running || startingPanel || off && !w.lacksPack()) View.VISIBLE else View.GONE
        if (off) {
            look.dress(power, Look.Kind.MAIN).setText(R.string.start)
            power.setOnClickListener {
                session.start()
                openWindows()
            }
        } else {
            look.dress(power, Look.Kind.BAD).setText(R.string.turn_off)
            power.setOnClickListener { askTurnOff() }
        }
        showImage(s)
        val available = !importingPackage && review == null
        look.enable(packagePick, available)
        look.enable(catalogPick, available)
        gpuRow.visibility = if (w.gpuDriver()) View.VISIBLE else View.GONE
    }

    private fun showImage(s: Session.State) {
        val w = session.windows
        val there = w.packed || w.isImageInstalled()
        val tag = w.installedImageTag()
        imageVersion.text = when {
            w.packed -> getString(R.string.image_installed_builtin)
            !there -> getString(R.string.image_installed_none)
            tag == null -> getString(R.string.image_installed_unknown)
            tag.startsWith(Windows.LOCAL_TAG_PREFIX) -> getString(R.string.image_installed_local)
            else -> getString(R.string.image_installed, tag)
        }
        val coming = s as? Session.State.Unpacking
        when {
            coming != null -> look.chip(imageChip, Look.Kind.TONAL, R.string.image_status_busy)
            !there -> imageChip.visibility = View.GONE
            else -> look.chip(imageChip, Look.Kind.GOOD, R.string.image_status_ok)
        }
        imageHint.text = when {
            coming != null -> listOfNotNull(getString(coming.work.title), coming.done?.let { "${(it * 100).toInt()}%" }, coming.pace).joinToString(" · ")
            w.packed -> getString(R.string.image_hint_packed)
            !there -> getString(R.string.image_hint_none)
            else -> getString(R.string.image_hint_ok)
        }
        imageBar.visibility = if (coming != null) View.VISIBLE else View.GONE
        imageBar.isIndeterminate = coming?.done == null
        imageBar.progress = ((coming?.done ?: 0f) * 1000).toInt()

        // With Windows' files in the app a newer app brings them.
        val may = !w.packed && w.unfit() == null
        imageDownload.visibility = if (may && coming == null) View.VISIBLE else View.GONE
        imageDownload.setText(if (w.downloaded() > 0) R.string.download_go_on else if (there) R.string.download_update else R.string.download_image)
        look.enable(imageDownload, session.canChangeImage)
        imagePick.visibility = if (may) View.VISIBLE else View.GONE
        look.enable(imagePick, session.canChangeImage)
        showDetails()
    }

    private fun showDetails() {
        imageDetails.visibility = if (detailed) View.VISIBLE else View.GONE
        imageDetails.removeAllViews()
        if (!detailed) return
        val w = session.windows
        fun detail(what: Int, value: String, tap: (() -> Unit)? = null) = imageDetails.addView(look.row().apply {
            setPadding(0, dp(5), 0, dp(5))
            addView(look.text(13f, R.color.text_soft).apply { setText(what) })
            addView(look.text(13f).apply {
                text = value
                gravity = Gravity.END
            }, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f).apply { marginStart = dp(12) })
            if (tap != null) {
                addView(look.icon(R.drawable.ic_copy, R.color.on_tonal), LinearLayout.LayoutParams(dp(16), dp(16)).apply { marginStart = dp(6) })
                setOnClickListener { tap() }
            }
        })
        detail(R.string.image_target_label, "${w.imageTag} · ${w.imageAsset}")
        w.installedImageSha256()?.let { sha -> detail(R.string.image_sha_label, "${sha.take(12)}…") { copied("SHA-256", sha) } }
        val overlay = w.overlayInfo
        detail(
            R.string.image_overlay_label,
            if (overlay.fileCount > 0) getString(R.string.image_overlay_summary, overlay.fileCount, Formatter.formatShortFileSize(this, overlay.totalBytes)) else getString(R.string.image_overlay_none),
        )
    }

    // ── What the user is asked ──────────────────────────────────────────────

    private fun ask(title: Int, text: String, yes: Int, act: () -> Unit) {
        AlertDialog.Builder(this).setTitle(title).setMessage(text)
            .setPositiveButton(yes) { _, _ -> act() }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    /** What it means to stop Windows now. */
    private fun warning() = getString(if (session.settingUp) R.string.image_ask_setting_up else R.string.image_ask_running)

    private fun askTurnOff() = ask(R.string.turn_off, getString(if (session.settingUp) R.string.image_ask_setting_up else R.string.settings_turn_off_confirm), R.string.turn_off) { session.turnOff() }

    private fun askDownload() {
        val go = { session.download() }
        if (session.on) ask(R.string.download_update, warning(), R.string.download_update, go) else go()
    }

    /** Android has no type for a pack, so every file can be chosen. */
    private fun pick() {
        try {
            startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), PACK)
        } catch (e: ActivityNotFoundException) {
            Toast.makeText(this, "$e", Toast.LENGTH_LONG).show()
        }
    }

    private fun pickPackage(request: Int = IMPORT_PACKAGE, entry: LocalCatalog.Entry? = null) {
        if (importingPackage || review != null) return
        try {
            val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("*/*").putExtra(Intent.EXTRA_LOCAL_ONLY, true)
            startActivityForResult(intent, request)
            selection = entry
        } catch (e: ActivityNotFoundException) {
            Toast.makeText(this, "$e", Toast.LENGTH_LONG).show()
        }
    }

    private fun catalogError() = Toast.makeText(this, R.string.catalog_error, Toast.LENGTH_LONG).show()

    private fun openCatalog(uri: Uri) {
        if (importingPackage || review != null) return
        importingPackage = true
        showWindows()
        val resolver = applicationContext.contentResolver
        Thread {
            val result = runCatching {
                requireNotNull(resolver.openInputStream(uri)).use { LocalCatalog.read(it) }
            }
            main.post {
                if (isDestroyed || isFinishing) return@post
                importingPackage = false
                showWindows()
                val entries = result.getOrNull()
                if (entries == null) {
                    catalogError()
                    return@post
                }
                val labels = entries.map { "${it.title} · ${it.version}\n${it.architecture} · ${it.id}" }.toTypedArray()
                AlertDialog.Builder(this).setTitle(R.string.catalog_pick)
                    .setItems(labels) { _, index ->
                        val entry = entries[index]
                        val plan = LocalCatalog.prerequisites(entries, entry)
                        val order = plan.take(30).joinToString(" → ").ifEmpty { "—" } +
                            if (plan.size > 30) " … (${plan.size})" else ""
                        val description = getString(R.string.catalog_confirm, labels[index],
                            Formatter.formatFileSize(this, entry.size), order, entry.sha256)
                        ask(R.string.catalog_pick, description, R.string.packages_pick) {
                            pickPackage(IMPORT_SELECTED, entry)
                        }
                    }
                    .setNegativeButton(android.R.string.cancel, null).show()
            }
        }.start()
    }

    /** Read from the Android picker first, then move an intact package into Windows while the guest is off. */
    private fun importPackage(uri: Uri, entry: LocalCatalog.Entry?) {
        if (importingPackage || review != null) return
        importingPackage = true
        packagePick.setText(R.string.packages_copying)
        showWindows()
        val resolver = applicationContext.contentResolver
        val staging = cacheDir.toPath()
        Thread {
            val result = runCatching {
                val name = resolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use {
                    if (it.moveToFirst()) it.getString(0) else null
                } ?: throw java.io.IOException("Missing package name")
                val stream = resolver.openInputStream(uri) ?: throw java.io.IOException("Cannot read package")
                stream.use { entry?.stage(it, name, staging) ?: PackageImport.stage(it, name, staging) }
            }
            main.post {
                if (isDestroyed || isFinishing) {
                    result.getOrNull()?.let { runCatching { it.close() } }
                    return@post
                }
                importingPackage = false
                packagePick.setText(R.string.packages_pick)
                result.fold(
                    onSuccess = { showReview(it, entry != null) },
                    onFailure = {
                        showWindows()
                        val message = when ((it as? PackageImport.Rejected)?.issue) {
                            PackageImport.Issue.SIZE -> R.string.package_size_error
                            PackageImport.Issue.DIGEST -> R.string.package_digest_error
                            PackageImport.Issue.SPACE -> R.string.package_space_error
                            PackageImport.Issue.AMBIGUOUS -> R.string.package_metadata_error
                            null -> R.string.package_read_error
                        }
                        // A retry must keep the original catalog constraints.
                        ask(R.string.packages_title, getString(message), R.string.package_retry) {
                            if (entry == null) pickPackage() else pickPackage(IMPORT_SELECTED, entry)
                        }
                    }
                )
            }
        }.start()
    }

    private fun packageMessage(message: String) {
        AlertDialog.Builder(this).setTitle(R.string.packages_title).setMessage(message)
            .setPositiveButton(android.R.string.ok, null).show()
    }

    /** Reviewing a cached package never requires a drive. Only explicit confirmation can move it. */
    private fun showReview(staged: PackageImport.Staged, pinned: Boolean) {
        review = staged
        showWindows()
        val canCopy = session.canPlacePackage()
        val notice = getString(if (canCopy) R.string.review_ready else R.string.review_only)
        val verified = if (pinned) getString(R.string.review_matched) + "\n" else ""
        val cautions = staged.warnings().joinToString("") {
            getString(when (it) {
                PackageImport.Warning.X86_ONLY -> R.string.review_x86
                PackageImport.Warning.OTHER_DEVICE_FAMILY -> R.string.review_family
                PackageImport.Warning.NEWER_BUILD -> R.string.review_newer
                PackageImport.Warning.BUNDLE -> R.string.review_bundle
            }) + "\n\n"
        }
        val dialog = AlertDialog.Builder(this).setTitle(R.string.packages_pick)
            .setMessage("$notice\n\n$cautions$verified${staged.summary()}\n\nSHA-256: ${staged.sha256()}")
            .setNegativeButton(if (canCopy) android.R.string.cancel else android.R.string.ok, null)
            .setOnDismissListener {
                if (review === staged) {
                    review = null
                    runCatching { staged.close() }
                    if (!isDestroyed && !isFinishing) showWindows()
                }
            }
        if (canCopy) dialog.setPositiveButton(R.string.review_copy) { _, _ ->
            if (review !== staged || !session.canPlacePackage()) {
                packageMessage(getString(R.string.packages_stopped))
            } else {
                val result = runCatching { PackageImport.place(staged, session.windows.drive.toPath()) }
                packageMessage(result.fold(
                    onSuccess = { getString(R.string.packages_ready, it.fileName.toString(), staged.sha256()) },
                    onFailure = { getString(R.string.packages_failed, it.message.orEmpty()) }
                ))
            }
        }
        dialog.show()
    }

    override fun onActivityResult(code: Int, result: Int, data: Intent?) {
        super.onActivityResult(code, result, data)
        if (code == IMPORT_PACKAGE || code == OPEN_CATALOG || code == IMPORT_SELECTED) {
            val entry = selection
            selection = null
            val uri = data?.data ?: return
            if (result != RESULT_OK || uri.scheme != "content") return
            when (code) {
                OPEN_CATALOG -> openCatalog(uri)
                // If Android recreated the activity during selection, require a fresh pin.
                IMPORT_SELECTED -> if (entry == null) catalogError() else importPackage(uri, entry)
                IMPORT_PACKAGE -> importPackage(uri, null)
            }
            return
        }
        val pack = (if (code == PACK) data?.data else null) ?: return
        session.check(pack, wrong = { why ->
            if (!isFinishing && !isDestroyed) AlertDialog.Builder(this).setTitle(R.string.pick).setMessage(why).setPositiveButton(android.R.string.ok, null).show()
        }) { name -> if (!isFinishing && !isDestroyed) askTake(pack, name) }
    }

    private fun askTake(pack: Uri, name: String) {
        val go = {
            session.take(pack)
            openWindows()
        }
        if (session.on) ask(R.string.pick, "$name\n\n${warning()}", R.string.image_import, go) else go()
    }

    // ── Logs ────────────────────────────────────────────────────────────────

    private fun logsPage() = look.column().apply {
        val names = mapOf(LogSource.KERNEL to R.string.settings_logs_kernel, LogSource.UNPACK to R.string.settings_logs_unpack, LogSource.PREVIOUS to R.string.settings_logs_previous)
        tabs = names.mapValues { (source, name) ->
            look.text(14f, medium = true).apply {
                setText(name)
                gravity = Gravity.CENTER
                setPadding(dp(8), dp(9), dp(8), dp(9))
                setOnClickListener {
                    logSource = source
                    showTabs()
                    showLog(end = true)
                }
            }
        }
        addView(look.row().apply {
            background = look.shape(look.color(R.color.tonal), 22)
            setPadding(dp(4), dp(4), dp(4), dp(4))
            tabs.values.forEach { addView(it, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f)) }
        }, full(6).apply {
            marginStart = dp(16)
            marginEnd = dp(16)
        })
        addView(look.button(Look.Kind.TONAL).apply {
            setText(R.string.display_report)
            setOnClickListener { previewDisplayReport() }
        }, full(6))
        addView(look.button(Look.Kind.TONAL).apply {
            setText(R.string.docking_report)
            setOnClickListener { previewDockingReport() }
        }, full(6))
        logText = look.text(10.5f).apply {
            typeface = Typeface.MONOSPACE
            setTextIsSelectable(true)
            setPadding(dp(14), dp(14), dp(14), dp(14))
        }
        logScroll = ScrollView(context).apply {
            background = look.shape(look.color(R.color.card), Look.CARD)
            clipToOutline = true
            addView(logText)
        }
        addView(logScroll, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f).apply { setMargins(dp(16), dp(12), dp(16), dp(12)) })
    }

    private fun logFile(source: LogSource): File = when (source) {
        LogSource.KERNEL -> session.windows.kernelLog
        LogSource.UNPACK -> session.windows.unpackLog
        LogSource.PREVIOUS -> File(filesDir, "kernel.last.log")
    }

    private fun showLogSizes() {
        val sizes = listOf(LogSource.KERNEL to R.string.settings_logs_kernel, LogSource.UNPACK to R.string.settings_logs_unpack)
            .filter { logFile(it.first).length() > 0 }
            .map { (source, name) -> "${getString(name)} ${Formatter.formatShortFileSize(this, logFile(source).length())}" }
        logsAbout.text = sizes.joinToString(" · ").ifEmpty { getString(R.string.settings_logs_empty) }
    }

    /** The log of what is happening, or has happened last. */
    private fun chooseLog() {
        val unpacks = session.state is Session.State.Unpacking || logFile(LogSource.KERNEL).length() == 0L
        logSource = if (unpacks && logFile(LogSource.UNPACK).length() > 0) LogSource.UNPACK else LogSource.KERNEL
        tabs.getValue(LogSource.PREVIOUS).visibility = if (logFile(LogSource.PREVIOUS).length() > 0) View.VISIBLE else View.GONE
        showTabs()
        showLog(end = true)
    }

    private fun showTabs() = tabs.forEach { (source, tab) ->
        val on = source == logSource
        tab.isSelected = on
        tab.setTextColor(look.color(if (on) R.color.on_tonal else R.color.text_soft))
        tab.background = if (on) look.shape(look.color(R.color.card), 18) else look.ripple(null, 18)
    }

    /** Who reads at its end sees what comes; who has moved up, or marked something, is left where they are. */
    private fun showLog(end: Boolean = false) {
        if (!end && logText.hasSelection()) return
        val text = Windows.tail(logFile(logSource), 32_000).ifEmpty { getString(R.string.settings_logs_empty) }
        if (!end && text == logText.text.toString()) return
        val follow = end || logScroll.scrollY + logScroll.height >= logText.height - dp(24)
        logText.text = text
        if (follow) logScroll.post { logScroll.scrollTo(0, logText.height) }
    }

    private fun copyLog() {
        copied(getString(R.string.log), Windows.tail(logFile(logSource), 200_000))
    }

    private fun previewDisplayReport() {
        val file = logFile(logSource)
        val geometry = if (logSource == LogSource.KERNEL) session.link?.takeIf { it.display.samples }?.let { link ->
            val posts = session.frame?.let { "android ${it.boot} ${it.width} ${it.height} ${it.generation} ${it.posts.get()}\n" }
            posts.orEmpty() + link.viewports.report()
        }.orEmpty() else ""
        // The regular log can contain user information. Preview only the numerical
        // display samples before allowing any of the diagnostic report to be copied.
        Thread({
            val report = geometry + DisplayReport.samples(file)
            main.post {
                if (isFinishing || isDestroyed) return@post
                val dialog = AlertDialog.Builder(this).setTitle(R.string.display_report)
                    .setMessage(report.ifEmpty { getString(R.string.settings_logs_empty) })
                    .setNegativeButton(android.R.string.cancel, null)
                if (report.isNotEmpty()) dialog.setPositiveButton(R.string.copy) { _, _ ->
                    copied(getString(R.string.app_name), report)
                }
                dialog.show()
            }
        }, "display-report").start()
    }

    // Only the stopped guest's own package metadata. No user identifiers, files,
    // arbitrary queries, raw database output, or registration changes.
    private fun previewDockingReport() {
        if (!session.canPlacePackage()) {
            AlertDialog.Builder(this).setTitle(R.string.docking_report)
                .setMessage(R.string.docking_report_off).setPositiveButton(android.R.string.ok, null).show()
            return
        }
        Thread({
            val report = DockingReport.inspect(session.windows.drive, cacheDir) + "\n\n" +
                DeploymentEvidence.inspect(session.windows.drive, logFile(LogSource.KERNEL), logFile(LogSource.PREVIOUS))
            main.post {
                if (isFinishing || isDestroyed) return@post
                AlertDialog.Builder(this).setTitle(R.string.docking_report)
                    .setMessage(if (session.canPlacePackage()) report else getString(R.string.docking_report_off))
                    .setPositiveButton(android.R.string.ok, null).show()
            }
        }, "docking-report").start()
    }

    /** From Android 13 on Android says itself that something was copied. */
    private fun copied(what: String, text: String) {
        getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText(what, text))
        if (Build.VERSION.SDK_INT < 33) Toast.makeText(this, R.string.copied, Toast.LENGTH_SHORT).show()
    }

    companion object {
        /** Extra: which page to open; [LOGS] or none. */
        const val PAGE = "page"
        const val LOGS = "logs"

        /** Extra: opened over Windows, which is seen again after it, and not from the launcher. */
        const val FROM_WINDOWS = "from_windows"

        /** The number of the question for a file. */
        private const val PACK = 1
        private const val IMPORT_PACKAGE = 2
        private const val OPEN_CATALOG = 3
        private const val IMPORT_SELECTED = 4
    }
}
