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
import android.text.TextUtils
import android.text.format.DateUtils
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
    private lateinit var updater: AppUpdater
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

    // The app's updates
    private lateinit var updateText: TextView
    private lateinit var updateCheck: Button
    private lateinit var updateMore: LinearLayout
    private lateinit var updateBar: ProgressBar
    private lateinit var updateNotes: TextView
    private lateinit var updateGo: Button

    // The rest
    private lateinit var gpuRow: View
    private lateinit var packagePick: Button
    private var importingPackage = false
    private lateinit var logsAbout: TextView

    // The page of the logs
    private lateinit var tabs: Map<LogSource, TextView>
    private lateinit var logScroll: ScrollView
    private lateinit var logText: TextView

    private val onUpdate: (AppUpdater.State) -> Unit = { if (!isDestroyed) showUpdate(it) }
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
        updater = AppUpdater.get(this)
        updater.onAppStart()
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
        updater.settingsInFront = true
        updater.onActivityResumed(this)
        updater.addListener(onUpdate)
        session.watch(onSession)
        if (logs) main.post(refreshLog)
    }

    override fun onPause() {
        session.unwatch(onSession)
        updater.removeListener(onUpdate)
        updater.settingsInFront = false
        updater.onActivityPaused(this)
        main.removeCallbacks(refreshLog)
        if (intent.getBooleanExtra(FROM_WINDOWS, false) && (session.state == Session.State.Off || session.state == Session.State.Closing)) session.stayOff = true
        super.onPause()
    }

    override fun onDestroy() {
        updater.onActivityDestroyed(this)
        super.onDestroy()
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
            heading(R.string.settings_section_image)
            addView(imageCard())
            heading(R.string.packages_title)
            addView(look.card().apply {
                addView(look.text(13f, R.color.text_soft).apply { setText(R.string.packages_hint) })
                packagePick = look.button(Look.Kind.TONAL).apply {
                    setText(R.string.packages_pick)
                    setOnClickListener { pickPackage() }
                }
                addView(packagePick, full(12))
            })
            heading(R.string.settings_section_update)
            addView(updateCard())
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
            addView(imageDownload, full(16))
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

    private fun updateCard() = look.card().apply {
        updateCheck = look.button(Look.Kind.TONAL, small = true).apply { setOnClickListener { updater.checkNow() } }
        val name = "${updater.installedVersionName} (${updater.installedVersionCode})${if (BuildConfig.DEBUG) " · debug" else ""}"
        val (row, about) = look.entry(R.drawable.ic_update, R.string.app_name, "", updateCheck, null)
        ((about.parent as LinearLayout).getChildAt(0) as TextView).text = getString(R.string.settings_version, name)
        updateText = about
        addView(row)

        updateBar = look.bar()
        updateNotes = look.text(13f, R.color.text_soft).apply {
            background = look.shape(look.color(R.color.page_bottom), 14)
            setPadding(dp(14), dp(12), dp(14), dp(12))
            setLineSpacing(0f, 1.2f)
            // The button below is to be seen without moving the page. A tap shows the rest.
            maxLines = NOTES
            ellipsize = TextUtils.TruncateAt.END
            setOnClickListener { maxLines = if (maxLines == NOTES) Int.MAX_VALUE else NOTES }
        }
        updateGo = look.button(Look.Kind.MAIN)
        updateMore = look.column().apply {
            setPadding(dp(16), 0, dp(16), dp(16))
            addView(updateBar, full(0))
            addView(updateNotes, full(6))
            addView(updateGo, full(12))
        }
        addView(updateMore)
        line(start = 68)
        addView(look.switchRow(R.drawable.ic_auto, R.string.settings_auto_update, R.string.settings_auto_update_about, updater.autoUpdateEnabled) { on ->
            updater.autoUpdateEnabled = on
            if (on) updater.checkIfDue()
        }.first)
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

    private fun showWindows() {
        val s = session.state
        val w = session.windows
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
        power.visibility = if (s == Session.State.Running || off && !w.lacksPack()) View.VISIBLE else View.GONE
        if (off) {
            look.dress(power, Look.Kind.MAIN).setText(R.string.start)
            power.setOnClickListener {
                // The card below says that there is a new image; who starts Windows here does not want it now.
                if (w.hasImageUpdate()) session.skipImageUpdate() else session.start()
                openWindows()
            }
        } else {
            look.dress(power, Look.Kind.BAD).setText(R.string.turn_off)
            power.setOnClickListener { askTurnOff() }
        }
        showImage(s)
        look.enable(packagePick, canImportPackage() && !importingPackage)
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
        val newer = w.hasImageUpdate(evenSkipped = true)
        val coming = s as? Session.State.Unpacking
        when {
            coming != null -> look.chip(imageChip, Look.Kind.TONAL, R.string.image_status_busy)
            !there -> imageChip.visibility = View.GONE
            newer -> look.chip(imageChip, Look.Kind.WARN, R.string.image_status_update)
            else -> look.chip(imageChip, Look.Kind.GOOD, R.string.image_status_ok)
        }
        val begun = w.downloaded()
        imageHint.text = when {
            coming != null -> listOfNotNull(getString(coming.work.title), coming.done?.let { "${(it * 100).toInt()}%" }, coming.pace).joinToString(" · ")
            w.packed -> getString(R.string.image_hint_packed)
            begun > 0 -> getString(R.string.image_hint_begun, w.imageTag, Formatter.formatShortFileSize(this, begun))
            !there -> getString(R.string.image_hint_none, w.imageTag)
            newer -> getString(R.string.image_hint_update, w.imageTag)
            else -> getString(R.string.image_hint_ok)
        }
        imageBar.visibility = if (coming != null) View.VISIBLE else View.GONE
        imageBar.isIndeterminate = coming?.done == null
        imageBar.progress = ((coming?.done ?: 0f) * 1000).toInt()

        // With Windows' files in the app a newer app brings them.
        val may = !w.packed && w.unfit() == null
        imageDownload.visibility = if (may && coming == null) View.VISIBLE else View.GONE
        imageDownload.setText(if (there) R.string.download_update else R.string.download_image)
        imagePick.visibility = if (may) View.VISIBLE else View.GONE
        look.enable(imageDownload, session.canChangeImage)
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

    private fun showUpdate(s: AppUpdater.State) {
        fun size(bytes: Long) = Formatter.formatShortFileSize(this, bytes)
        var update: UpdateManifest? = null
        var done: Float? = null
        var waits = false
        var go: Pair<Int, () -> Unit>? = null
        var check: Int? = null
        updateText.text = when (s) {
            AppUpdater.State.Idle -> {
                update = updater.pendingUpdate
                if (update != null) {
                    go = R.string.update_action_download to updater::checkNow
                    getString(R.string.update_status_available, update.versionName, size(update.size))
                } else {
                    check = R.string.update_action_check
                    checkedAt() ?: getString(R.string.update_status_never_checked)
                }
            }
            AppUpdater.State.Checking -> {
                waits = true
                getString(R.string.update_status_checking)
            }
            AppUpdater.State.UpToDate -> {
                check = R.string.update_action_check
                listOfNotNull(getString(R.string.update_status_up_to_date), checkedAt()).joinToString(" · ")
            }
            is AppUpdater.State.Downloading -> {
                update = s.update
                waits = true
                done = if (s.update.size > 0) (s.bytes.toFloat() / s.update.size).coerceIn(0f, 1f) else null
                getString(R.string.update_status_downloading, s.update.versionName, size(s.bytes), size(s.update.size))
            }
            is AppUpdater.State.Ready -> {
                update = s.update
                go = R.string.update_action_install to { updater.install(this) }
                getString(R.string.update_status_ready, s.update.versionName, size(s.update.size))
            }
            is AppUpdater.State.Installing -> {
                update = s.update
                waits = true
                getString(R.string.update_status_installing)
            }
            is AppUpdater.State.Failed -> {
                check = R.string.update_action_retry
                getString(R.string.update_status_failed, AppUpdater.describe(this, s.reason))
            }
        }
        updateCheck.visibility = if (check != null) View.VISIBLE else View.GONE
        check?.let(updateCheck::setText)
        updateBar.visibility = if (waits) View.VISIBLE else View.GONE
        updateBar.isIndeterminate = done == null
        updateBar.progress = ((done ?: 0f) * 1000).toInt()
        val notes = update?.let(::notes).orEmpty()
        updateNotes.text = notes
        updateNotes.visibility = if (notes.isEmpty()) View.GONE else View.VISIBLE
        updateGo.visibility = if (go != null) View.VISIBLE else View.GONE
        go?.let { (what, tap) ->
            updateGo.setText(what)
            updateGo.setOnClickListener { tap() }
        }
        updateMore.visibility = if (waits || notes.isNotEmpty() || go != null) View.VISIBLE else View.GONE
    }

    private fun notes(update: UpdateManifest): String {
        val w = session.windows
        val installed = w.installedImageTag()?.removePrefix(Windows.LOCAL_TAG_PREFIX)
        val image = if (!w.packed && update.imageTag.isNotEmpty() && installed != null && installed != update.imageTag) getString(R.string.update_prompt_image_note, update.imageTag) else null
        return listOfNotNull(update.notes.trim().ifEmpty { null }, image).joinToString("\n\n")
    }

    private fun checkedAt(): String? {
        val at = updater.lastCheckedAt.takeIf { it > 0L } ?: return null
        val now = System.currentTimeMillis()
        val ago = if (now - at in 0 until DateUtils.MINUTE_IN_MILLIS) getString(R.string.update_just_now) else DateUtils.getRelativeTimeSpanString(at, now, DateUtils.MINUTE_IN_MILLIS).toString()
        return getString(R.string.update_last_checked, ago)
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
        val w = session.windows
        val go = {
            session.download()
            openWindows()
        }
        val again = if (w.isImageInstalled() && !w.hasImageUpdate(evenSkipped = true)) getString(R.string.image_ask_again, w.imageTag) else null
        val stops = if (session.on) warning() else null
        val text = listOfNotNull(again, stops)
        if (text.isEmpty()) go() else ask(R.string.download_update, text.joinToString("\n\n"), if (again != null) R.string.image_again else R.string.image_update, go)
    }

    /** Android has no type for a pack, so every file can be chosen. */
    private fun pick() {
        try {
            startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), PACK)
        } catch (e: ActivityNotFoundException) {
            Toast.makeText(this, "$e", Toast.LENGTH_LONG).show()
        }
    }

    private fun canImportPackage() = session.state == Session.State.Off &&
        session.windows.firstStart() == Windows.FirstStart.DONE

    private fun pickPackage() {
        if (!canImportPackage() || importingPackage) return
        try {
            startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), IMPORT_PACKAGE)
        } catch (e: ActivityNotFoundException) {
            Toast.makeText(this, "$e", Toast.LENGTH_LONG).show()
        }
    }

    /** Read from the Android picker first, then move an intact package into Windows while the guest is off. */
    private fun importPackage(uri: Uri) {
        if (!canImportPackage() || importingPackage) return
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
                stream.use { PackageImport.stage(it, name, staging) }
            }
            main.post {
                if (isDestroyed || isFinishing) {
                    result.getOrNull()?.let { runCatching { it.close() } }
                    return@post
                }
                val placed = result.mapCatching { staged ->
                    staged.use {
                        if (!session.canPlacePackage()) throw java.io.IOException(getString(R.string.packages_stopped))
                        Triple(PackageImport.place(it, session.windows.drive.toPath()).fileName.toString(), it.sha256(), it.summary())
                    }
                }
                importingPackage = false
                packagePick.setText(R.string.packages_pick)
                showWindows()
                val message = placed.fold(
                    onSuccess = { (name, sha, summary) -> getString(R.string.packages_ready, name, sha) + "\n\n" + summary },
                    onFailure = { getString(R.string.packages_failed, it.message.orEmpty()) }
                )
                AlertDialog.Builder(this).setTitle(R.string.packages_title).setMessage(message)
                    .setPositiveButton(android.R.string.ok, null).show()
            }
        }.start()
    }

    override fun onActivityResult(code: Int, result: Int, data: Intent?) {
        super.onActivityResult(code, result, data)
        if (code == IMPORT_PACKAGE) {
            if (result == RESULT_OK) data?.data?.let(::importPackage)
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

    private fun copyLog() = copied(getString(R.string.log), Windows.tail(logFile(logSource), 200_000))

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

        /** So many lines of what is new are shown at first. */
        private const val NOTES = 5

        /** The number of the question for a file. */
        private const val PACK = 1
        private const val IMPORT_PACKAGE = 2
    }
}
