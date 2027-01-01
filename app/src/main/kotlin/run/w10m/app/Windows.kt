package run.w10m.app

import android.app.ActivityManager
import android.content.Context
import android.net.Uri
import android.os.Build
import android.os.ParcelFileDescriptor
import android.os.SystemClock
import android.provider.OpenableColumns
import android.system.Os
import android.system.OsConstants
import android.text.format.Formatter
import android.util.Log
import java.io.File
import java.io.FileInputStream
import java.io.FileNotFoundException
import java.io.IOException
import java.io.RandomAccessFile
import java.net.HttpURLConnection
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.channels.FileChannel
import java.security.MessageDigest
import java.util.concurrent.TimeUnit

/** Where the parts of Windows are, and the processes that work on them. */
class Windows(private val context: Context) {
    data class DownloadProgress(val fraction: Float?, val doneBytes: Long, val totalBytes: Long?, val bytesPerSec: Long?, val host: String?)
    /** What is done with the drive: downloads and copies by the app, other work by the unpacker. */
    enum class Work(val title: Int, val hint: Int) {
        DOWNLOAD(R.string.downloading, R.string.downloading_hint),
        COPY(R.string.copying, R.string.copying_hint),
        UNPACK(R.string.unpacking, R.string.unpacking_hint),
        REPAIR(R.string.repairing, R.string.repairing_hint),
        UPDATE(R.string.updating, R.string.updating_hint),
    }

    /** What the user is asked for a pack of Windows' files for, where the app has none in it. */
    enum class Ask(val title: Int, val text: Int) {
        INSTALL(R.string.ask_install, R.string.ask_install_text),
        REPAIR(R.string.ask_repair, R.string.ask_repair_text),
        UPDATE(R.string.ask_update, R.string.ask_update_text),
    }

    /** Windows' first start on a drive, in which it sets itself up. */
    enum class FirstStart { AHEAD, BEGUN, DONE }

    private val choices = context.getSharedPreferences("choices", Context.MODE_PRIVATE)

    /** Whether Start is drawn by the phone's GPU and not by the processor. Counts from the next start of Windows. */
    var gpu: Boolean
        get() = choices.getBoolean("gpu", false)
        set(on) = choices.edit().putBoolean("gpu", on).apply()

    // Preferences apply to the next guest only. Arming and scale are never persisted.
    var displaySamples: Boolean
        get() = choices.getBoolean("displaySamples", false)
        set(on) = choices.edit().putBoolean("displaySamples", on).apply()

    // Opt-in native layout switching uses a normal shutdown, never a live
    // graphics trial or an automatic restart from the stock recovery boot.
    var autoFoldLayout: Boolean
        get() = choices.getBoolean("autoFoldLayout", false)
        set(on) = choices.edit().putBoolean("autoFoldLayout", on).apply()

    var readScaleRange: Boolean
        get() = choices.getBoolean("readScaleRange", false)
        set(on) = choices.edit().putBoolean("readScaleRange", on).apply()

    private val reserve: Long get() = if (displaySamples || readScaleRange) 1L shl 30 else 100L shl 20

    /** Whether there is a choice: the driver is a file of ours on Windows' drive, and not every image has it. */
    fun gpuDriver(): Boolean = File(drive, "Windows/System32/pntd3d.dll").isFile

    private val libraries = File(context.applicationInfo.nativeLibraryDir)
    private val unpacker = File(libraries, "libw10mpack.so").path

    /** What the pack holds: the drive in `c`, and beside it security.bin and signed.tsv. Made by the unpacker, and complete if it is there. */
    val files = File(context.filesDir, "windows")
    val drive = File(files, "c")

    /** Where the unpacker works: a drive that is not complete yet, or the files of an update before they are put in place. */
    private val part = File(context.filesDir, "windows.part")

    /** Whether Windows' files are in the APK. They are not in one that is built without them, as those for everybody are. */
    val packed: Boolean by lazy {
        try {
            context.assets.openFd(PACK).close()
            true
        } catch (_: FileNotFoundException) {
            false
        }
    }

    /**
     * For an app without them: the pack that the user has chosen or downloaded. A copy, as it is needed again if the
     * unpacking or Windows' first start is cut off, and the file may be on a stick that is gone by then. If it is there, it is whole.
     */
    private val chosen = File(context.filesDir, PACK)
    private val chosenTag = File(context.filesDir, "$PACK.tag")
    private val chosenSha256 = File(context.filesDir, "$PACK.sha256")
    private val coming = File(context.filesDir, "$PACK.part")
    private val downloading = File(context.filesDir, "$PACK.$RECOMMENDED_TAG.dl")
    private val imageConnection = GitHubMirrors(context, RECOMMENDED_REPO)
    private val installedTagFile = File(files, ".w10m-tag")
    private val installedSha256File = File(files, ".w10m-sha256")
    private val overlayStampFile = File(files, ".w10m-overlay")

    /** Summary of small Windows overlay files bundled inside this APK. */
    data class OverlayInfo(val fileCount: Int, val totalBytes: Long)

    val overlayInfo: OverlayInfo by lazy {
        runCatching {
            var count = 0
            var bytes = 0L
            context.assets.open(OVERLAY_MANIFEST).bufferedReader().useLines { lines ->
                for (line in lines) {
                    if (line.isBlank()) continue
                    val cols = line.split('\t')
                    if (cols.size >= 3) {
                        count++
                        bytes += cols[2].toLongOrNull() ?: 0L
                    }
                }
            }
            OverlayInfo(count, bytes)
        }.getOrDefault(OverlayInfo(0, 0L))
    }

    /** Whether a Windows drive image is currently unpacked on disk. */
    fun isImageInstalled(): Boolean = File(files, ".w10m-image").isFile

    /** Release tag and relative asset path on GitHub Releases for this APK build. */
    val imageTag: String = RECOMMENDED_TAG
    val imageAsset: String = PACK

    val kernelLog = File(context.filesDir, "kernel.log")
    val unpackLog = File(context.filesDir, "unpack.log")

    /**
     * Programs to start as well once the kernel's screen is there, one to a line, `program<TAB>argument...`. For development:
     * `adb shell run-as io.github.janbures.windroid sh -c 'echo cmd.exe > files/start'`.
     */
    fun toStart(): List<String> = File(context.filesDir, "start").let { if (it.isFile) it.readLines().filter(String::isNotBlank) else emptyList() }

    /**
     * How far the first start is. What tells it is written down here and nowhere else. One that was cut off while it had
     * only BEGUN is not taken up again by Windows, and the drive has to become as it was; see [unpack].
     */
    fun firstStart(): FirstStart {
        val config = File(drive, "Windows/System32/config")
        return when {
            // The changes of the registry: Windows was started.
            !File(config, "POCKETNT.JOURNAL").exists() -> FirstStart.AHEAD
            // Made by the kernel when PhoneProvisioner is done.
            !File(config, "POCKETNT.SETUP").exists() -> FirstStart.BEGUN
            else -> FirstStart.DONE
        }
    }

    /**
     * Whether Windows does what it does only once: the first start, and the installing of the apps that come with it,
     * which goes on after that and is taken up again by the next start if it was cut off. The kernel marks the end of
     * both. The apps are installed only after the first pages that the user answers, and the second mark comes when Start is
     * there. If it does not come, something has gone wrong, and the device is kept awake for that no longer.
     */
    fun settingUp(): Boolean {
        val config = File(drive, "Windows/System32/config")
        if (firstStart() != FirstStart.DONE) return true
        if (File(config, "POCKETNT.APPS").isFile) return false
        val since = maxOf(File(config, "POCKETNT.SETUP").lastModified(), started)
        return System.currentTimeMillis() - since in 0..INSTALLING
    }

    fun setupComplete() = firstStart() == FirstStart.DONE && File(drive, "Windows/System32/config/POCKETNT.APPS").isFile

    /** The kernel announces the sound device at a start of Windows, and only when all apps are there: not in the first one. */
    fun soundComesLater() = File(drive, "Windows/System32/pntspeaker.dll").isFile && File(drive, "Windows/System32/config/POCKETNT.APPS").isFile

    /** When the kernel was started last. */
    @Volatile private var started = 0L

    /** What a pack would be good for, as the drive is now. */
    fun ask(): Ask = when (GuestDrive.inspect(files, part, firstStart() == FirstStart.BEGUN)) {
        GuestDrive.State.MISSING -> Ask.INSTALL
        GuestDrive.State.INTERRUPTED -> Ask.REPAIR
        GuestDrive.State.INSTALLED -> Ask.UPDATE
    }

    /** Whether Windows cannot start before a pack is downloaded or imported. */
    fun lacksPack() = !packed && !chosen.isFile && ask() != Ask.UPDATE

    /** Tag of the currently unpacked image, or null if installed by an older app before tag tracking existed. */
    fun installedImageTag(): String? =
        installedTagFile.takeIf { it.isFile }?.let { runCatching { it.readText().trim() }.getOrNull() }?.ifEmpty { null }

    /** SHA-256 of the currently unpacked image (when installed from a release that published `.sha256`). */
    fun installedImageSha256(): String? =
        installedSha256File.takeIf { it.isFile }?.let { runCatching { it.readText().trim() }.getOrNull() }?.ifEmpty { null }

    /** A local partial download can resume, but only the exact pinned image can be promoted. */
    fun downloaded(): Long = downloading.length().coerceIn(0L, RECOMMENDED_SIZE)

    fun cancelDownload() = imageConnection.cancel()

    // Download the upstream release directly, never a public mirror. A fixed expected
    // length and SHA-256 are necessary before either a fresh or a resumed pack is used.
    fun download(cancelled: () -> Boolean, progress: (DownloadProgress) -> Unit) {
        if (downloading.length() > RECOMMENDED_SIZE) downloading.delete()
        var offset = downloaded()
        if (context.filesDir.usableSpace < RECOMMENDED_SIZE - offset + reserve) {
            throw IOException(tooFull(context.filesDir.usableSpace, RECOMMENDED_SIZE - offset + reserve))
        }
        progress(DownloadProgress(null, offset, RECOMMENDED_SIZE, null, null))
        if (offset < RECOMMENDED_SIZE) {
            val url = "${imageConnection.official}/releases/download/$imageTag/$imageAsset"
            val conn = imageConnection.open(url, rangeHeader = if (offset > 0) "bytes=$offset-" else null, cancelled = cancelled)
            try {
                when (conn.responseCode) {
                    HttpURLConnection.HTTP_OK -> offset = 0L // Server ignored the Range. Restart.
                    HttpURLConnection.HTTP_PARTIAL -> {
                        val expected = "bytes $offset-${RECOMMENDED_SIZE - 1}/$RECOMMENDED_SIZE"
                        if (offset == 0L || conn.getHeaderField("Content-Range") != expected) {
                            downloading.delete()
                            throw IOException("Unexpected HTTP Content-Range; retry the download")
                        }
                    }
                    else -> throw IOException(context.getString(R.string.download_http, conn.responseCode))
                }
                val remaining = RECOMMENDED_SIZE - offset
                if (conn.contentLengthLong >= 0L && conn.contentLengthLong != remaining) {
                    downloading.delete()
                    throw IOException(context.getString(R.string.download_checksum))
                }
                if (context.filesDir.usableSpace < remaining + reserve) {
                    throw IOException(tooFull(context.filesDir.usableSpace, remaining + reserve))
                }
                RandomAccessFile(downloading, "rw").use { out ->
                    if (offset == 0L) out.setLength(0)
                    out.seek(offset)
                    val buffer = ByteArray(1 shl 18)
                    val began = SystemClock.elapsedRealtime()
                    var done = offset
                    var last = began - 200L
                    conn.inputStream.use { input ->
                        while (true) {
                            if (cancelled()) throw IOException("cancelled")
                            val n = input.read(buffer)
                            if (n < 0) break
                            if (n.toLong() > RECOMMENDED_SIZE - done) {
                                out.setLength(0)
                                throw IOException(context.getString(R.string.download_checksum))
                            }
                            if (context.filesDir.usableSpace < n + reserve) throw IOException(tooFull(context.filesDir.usableSpace, n + reserve))
                            out.write(buffer, 0, n)
                            done += n
                            val now = SystemClock.elapsedRealtime()
                            if (now - last >= 200L || done == RECOMMENDED_SIZE) {
                                val rate = (done - offset) * 1000L / (now - began).coerceAtLeast(1L)
                                progress(DownloadProgress(done.toFloat() / RECOMMENDED_SIZE, done, RECOMMENDED_SIZE, rate, "github.com"))
                                last = now
                            }
                        }
                    }
                    out.fd.sync()
                    if (done != RECOMMENDED_SIZE) throw IOException(context.getString(R.string.pack_cut_off))
                }
            } finally { conn.disconnect() }
        }
        if (cancelled()) throw IOException("cancelled")
        progress(DownloadProgress(1f, RECOMMENDED_SIZE, RECOMMENDED_SIZE, null, "github.com"))
        if (downloading.length() != RECOMMENDED_SIZE || sha256Of(downloading, cancelled) != RECOMMENDED_SHA256) {
            downloading.delete()
            throw IOException(context.getString(R.string.download_checksum))
        }
        RandomAccessFile(downloading, "r").channel.use { ch -> endOf(ch, ch.size()) }
        val unpacked = look(downloading)
        val need = reserve + if (ask() == Ask.INSTALL && !part.exists()) unpacked else 0L
        if (context.filesDir.usableSpace < need) throw IOException(tooFull(context.filesDir.usableSpace, need))
        if (cancelled()) throw IOException("cancelled")
        Os.rename(downloading.path, chosen.path)
        chosenTag.writeText(imageTag)
        chosenSha256.writeText(RECOMMENDED_SHA256)
    }

    private fun sha256Of(file: File, cancelled: () -> Boolean): String {
        val md = MessageDigest.getInstance("SHA-256")
        val buf = ByteArray(1 shl 18)
        FileInputStream(file).use { input ->
            while (true) {
                if (cancelled()) throw IOException("cancelled")
                val n = input.read(buf)
                if (n < 0) break
                md.update(buf, 0, n)
            }
        }
        return md.digest().joinToString("") { "%02x".format(it) }
    }

    /** The name of a file that the user has chosen, and whether it can be a pack at all. Blocks; throws what the user is to be told. */
    fun check(pack: Uri): String {
        val source = context.contentResolver.openFileDescriptor(pack, "r") ?: throw FileNotFoundException("$pack")
        ParcelFileDescriptor.AutoCloseInputStream(source).channel.use { if (source.statSize >= 0) endOf(it, source.statSize) }
        return context.contentResolver.query(pack, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } ?: PACK
    }

    /** Whether the app ended while it copied a pack. Asked once: what there is of the copy goes. */
    fun copyCutOff(): Boolean = coming.delete()

    /**
     * Copies the pack that the user has chosen into the app. Blocks until it is there. How much is done is null as long
     * as that cannot be said.
     */
    fun take(pack: Uri, progress: (Float?) -> Unit) {
        coming.delete()
        val source = context.contentResolver.openFileDescriptor(pack, "r") ?: throw FileNotFoundException("$pack")
        try {
            val size = source.statSize // less than 0: it comes through a pipe
            ParcelFileDescriptor.AutoCloseInputStream(source).channel.use { from ->
                RandomAccessFile(coming, "rw").channel.use { to ->
                    if (size >= 0) {
                        // The end first: it says whether this is a pack, and how much is in it. So nobody waits for half a
                        // gigabyte only to hear that it is the wrong file, or that there is no space.
                        val end = endOf(from, size)
                        from.position(end)
                        to.position(end)
                        copy(from, to, size - end) {}
                        val unpacked = look(coming)
                        chosen.delete()
                        // How much an update needs only the unpacker can say, and the same goes for what was begun already.
                        val need = end + reserve + if (ask() == Ask.INSTALL && !part.exists()) unpacked else 0
                        if (context.filesDir.usableSpace < need) throw IOException(tooFull(context.filesDir.usableSpace, need))
                        from.position(0)
                        to.position(0)
                        copy(from, to, end) { progress(it.toFloat() / end) }
                    } else {
                        copy(from, to, Long.MAX_VALUE) {}
                        look(coming)
                    }
                    to.force(true)
                }
            }
            if (!coming.renameTo(chosen)) throw IOException("$chosen")
            chosenTag.writeText("$LOCAL_TAG_PREFIX$imageTag")
            chosenSha256.delete()
        } finally {
            coming.delete()
        }
    }

    /** Where the index begins, which is all but the last 56 bytes of the rest; see crates/w10m-pack/src/index.rs. */
    private fun endOf(pack: FileChannel, size: Long): Long {
        val tail = ByteBuffer.allocate(56).order(ByteOrder.LITTLE_ENDIAN)
        while (size >= 56 && tail.hasRemaining() && pack.read(tail, size - tail.remaining()) > 0) Unit
        if (tail.hasRemaining() || String(tail.array(), 48, 8, Charsets.ISO_8859_1) != "W10MPAK1") throw IOException(context.getString(R.string.pack_wrong))
        return tail.getLong(0).takeIf { it in 0..size - 56 } ?: throw IOException(context.getString(R.string.pack_wrong))
    }

    private fun copy(from: FileChannel, to: FileChannel, size: Long, told: (Long) -> Unit) {
        val b = ByteBuffer.allocateDirect(1 shl 20)
        var done = 0L
        while (done < size) {
            b.clear().limit(minOf(size - done, b.capacity().toLong()).toInt())
            if (from.read(b) < 0) break
            b.flip()
            done += b.remaining()
            while (b.hasRemaining()) to.write(b)
            told(done)
        }
        // A stick was pulled out.
        if (done < size && size != Long.MAX_VALUE) throw IOException(context.getString(R.string.pack_cut_off))
    }

    /** Has the unpacker look at a pack, of which only the end has to be there. Gives how many bytes are in it. */
    private fun look(pack: File): Long {
        val process = ProcessBuilder(unpacker, "info", pack.path).redirectError(unpackLog).start()
        // A line for each block: number, codec, size -> size in the pack.
        val block = Regex("(\\d+) +->")
        val size = process.inputStream.bufferedReader().useLines { lines -> lines.sumOf { block.find(it)?.groupValues?.get(1)?.toLong() ?: 0L } }
        if (process.waitFor() != 0) throw IOException(context.getString(R.string.pack_wrong))
        return size
    }

    private fun tooFull(free: Long, need: Long) =
        context.getString(R.string.pack_space, Formatter.formatFileSize(context, free), Formatter.formatFileSize(context, need))

    /** The copy of the pack goes as soon as nothing can need it again. */
    fun tidy() {
        if (firstStart() == FirstStart.DONE) {
            chosen.delete()
            chosenTag.delete()
            chosenSha256.delete()
        }
    }

    /** Why this device cannot run Windows at all, null if nothing is known against it. */
    fun unfit(): String? {
        // Images and views of Windows are placed and protected in units of 4 KB.
        val page = Os.sysconf(OsConstants._SC_PAGESIZE)
        if (displaySamples || readScaleRange) {
            val need = when {
                isImageInstalled() || part.exists() -> reserve
                chosen.isFile -> 4L shl 30
                else -> (5L shl 30) - downloaded()
            }
            val free = context.filesDir.usableSpace
            if (free < need) return tooFull(free, need)
        }
        return if (page == 4096L) null else context.getString(R.string.unfit_pages, page / 1024)
    }

    /**
     * Makes the drive ready to start: unpacks it if it is not there yet; brings it to the version that the app has now,
     * and leaves what Windows and the user have made or changed; and puts it back to how it was unpacked if the first start
     * was cut off. What was interrupted goes on where it was. Blocks until it is done. How much is done is null as long
     * as that cannot be said.
     */
    fun unpack(started: (Process) -> Unit, progress: (Work, Float?) -> Unit) {
        val (pack, at, size) = if (packed) {
            // From a build without them, which this one has taken the place of.
            chosen.delete()
            coming.delete()
            // Stored in the APK as it is: the unpacker reads it from there.
            context.assets.openFd(PACK).use { Triple(Os.readlink("/proc/self/fd/${it.parcelFileDescriptor.fd}"), it.startOffset, it.length) }
        } else if (chosen.isFile) {
            Triple(chosen.path, 0L, chosen.length())
        } else {
            // Windows is there and stays as it is. An update that was cut off before it changed anything cannot go on.
            part.deleteRecursively()
            return
        }
        val how = if (firstStart() == FirstStart.BEGUN) listOf("--update", "--repair") else listOf("--update")
        val process = ProcessBuilder(
            listOf(unpacker, "unpack", pack, files.path, "--at", "$at", "--size", "$size", "--progress") + how,
        ).redirectError(unpackLog).start()
        started(process)
        var error: String? = null
        process.inputStream.bufferedReader().forEachLine { line ->
            val f = line.split(" ", limit = 5)
            when (f[0]) {
                // How much there is to unpack shows only after everything was looked at.
                "p" -> progress(Work.valueOf(f[3].uppercase()), if (f[4] == "checking") null else f[1].toFloat() / f[2].toFloat().coerceAtLeast(1f))
                "d" -> unpackLog.appendText("$line\n")
                "e" -> error = line.substring(2)
            }
        }
        val pendingTag = if (packed) imageTag else chosenTag.takeIf { it.isFile }?.let { runCatching { it.readText().trim() }.getOrNull() }
        val pendingSha = if (packed) null else chosenSha256.takeIf { it.isFile }?.let { runCatching { it.readText().trim() }.getOrNull() }
        val code = process.waitFor()
        if (code != 0) throw IOException(error?.let(::plainly) ?: context.getString(R.string.unpack_ended, code))
        if (files.isDirectory) {
            if (!pendingTag.isNullOrEmpty()) runCatching { installedTagFile.writeText(pendingTag) }
            if (!pendingSha.isNullOrEmpty()) runCatching { installedSha256File.writeText(pendingSha) }
            else if (pendingTag != null) runCatching { installedSha256File.delete() }
        }
        tidy()
    }

    /** What the unpacker says, in the user's words where the user can do something about it. A damaged copy is of no more use. */
    private fun plainly(error: String): String {
        SPACE.matchEntire(error)?.destructured?.let { (free, need) -> return tooFull(free.toLong() shl 20, need.toLong() shl 20) }
        if (packed || !DAMAGED.containsMatchIn(error)) return error
        chosen.delete()
        chosenTag.delete()
        chosenSha256.delete()
        return context.getString(R.string.pack_damaged)
    }

    // Android restricts Files.getFileStore on app-private paths. Preserve
    // the existing file's permission bits using Android's supported own-file
    // operations, without changing permissions outside this local trial.
    private fun prepareUixTrial(nativeTrial: Boolean, tabletQuickActions: Boolean = false): Int {
        val permissions = UiXQualifierTrial.PermissionCopy { source, destination ->
            try {
                Os.chmod(destination.toString(), Os.stat(source.toString()).st_mode and 0x1ff)
            } catch (e: android.system.ErrnoException) {
                throw IOException("Could not preserve local UIX file mode", e)
            }
        }
        // Restore both independent exact-image trials before a normal boot,
        // even if recovery of the other file fails. Keep any retained backup.
        if (!nativeTrial) {
            val quick = runCatching { UiXQualifierTrial.prepareQuickActions(drive, context.filesDir, false, permissions) }
            val qualifier = runCatching { UiXQualifierTrial.prepare(drive, context.filesDir, false, permissions) }
            quick.getOrThrow(); qualifier.getOrThrow()
            return 0
        }
        UiXQualifierTrial.prepareQuickActions(drive, context.filesDir, false, permissions)
        val qualifier = UiXQualifierTrial.prepare(drive, context.filesDir, true, permissions)
        val quick = tabletQuickActions && qualifier && UiXQualifierTrial.prepareQuickActions(drive, context.filesDir, true, permissions)
        return (if (qualifier) 1 else 0) or (if (quick) 2 else 0)
    }

    /** Boots the phone. The kernel serves its screen on the abstract socket `socket`; see [Link]. */
    fun startKernel(socket: String, width: Int, height: Int, display: DisplaySession): Process {
        syncOverlay()
        // Local one-boot display qualifier experiment, only after the
        // preceding kernel has stopped. Always restore an interrupted
        // trial before a normal boot. No guest loader checks are changed.
        val qualifierTrial = try {
            prepareUixTrial(display.nativeViewport, width == 1968 && height == 2184)
        } catch (e: IOException) {
            runCatching { prepareUixTrial(false) }
                .onFailure { Log.w(Session.TAG, "UIX trial restoration deferred to next boot", it) }
            throw e
        }
        kernelLog.renameTo(File(context.filesDir, "kernel.last.log")) // what a restart was for
        started = System.currentTimeMillis()
        val limited = !limit.lifted()
        spare = if (limited) List(SPARE) { ProcessBuilder("/system/bin/cat").start() } else emptyList()
        return try { ProcessBuilder(
            File(libraries, "libpocketnt.so").path,
            "--root", drive.path, "--log", kernelLog.path, "-v", "--no-console", "--session", socket, "--boot",
        ).directory(context.filesDir).redirectErrorStream(true).redirectOutput(ProcessBuilder.Redirect.appendTo(kernelLog)).apply {
            display.configure(environment())
            if ((qualifierTrial and 1) != 0) environment()["POCKETNT_UIX_QUALIFIER_TRIAL"] = "1"
            if ((qualifierTrial and 2) != 0) environment()["POCKETNT_QUICK_ACTION_TRIAL"] = "1"
            environment()["TMPDIR"] = context.cacheDir.path
            environment()["POCKETNT_SCREEN_SIZE"] = "${width}x$height"
            // Android's native ARM64 emulator has been observed to terminate in HVF on a guest
            // PMCCNTR read before Android can deliver the SIGILL that PocketNT already emulates.
            if (Build.HARDWARE == "ranchu" && Build.DEVICE == "emu64a" && Build.SUPPORTED_ABIS.firstOrNull() == "arm64-v8a")
                environment()["POCKETNT_EMULATOR_CLOCK"] = "1"
            environment()["POCKETNT_LOG_LIMIT"] = "4000000"
            // Said in either case: a kernel that is older than the driver takes it for every program if nothing is said.
            environment()["POCKETNT_GPU"] = if (gpu && gpuDriver()) "1" else "0"
            // How many processes Windows may have. The kernel ends suspended apps before it goes over, as Windows does
            // when memory is short.
            environment()["POCKETNT_PROCESSES"] = if (limited) "$PROCESSES" else "0"
            environment()["POCKETNT_SUSPENDED"] = "${suspendedApps()}"
            if (limited) environment()["POCKETNT_CANARY"] = spare.mapNotNull(::pidOf).joinToString(",")
            environment()["POCKETNT_LOGTIME"] = "1"  // seconds before each line, to see what waits for what
        }.start() } catch (e: IOException) {
            runCatching { prepareUixTrial(false) }
                .onFailure { Log.w(Session.TAG, "UIX trial restoration deferred to next boot", it) }
            throw e
        }
    }

    /**
     * Syncs small Windows drivers, ARM32 forwarders, built-in apps, and patch DLLs bundled inside the APK
     * (`assets/overlay/`) onto the unpacked Windows drive. Missing or outdated files are updated atomically
     * before the kernel boots, so users receive fixes through APK updates without re-downloading `windows.w10p`.
     */
    private fun syncOverlay() {
        val imageMarker = File(files, ".w10m-image")
        if (!imageMarker.isFile || !drive.isDirectory) return
        val manifestHash = runCatching {
            context.assets.open(OVERLAY_MANIFEST_SHA256).bufferedReader().use { it.readText().trim() }
        }.getOrNull()?.takeIf { it.isNotEmpty() } ?: return

        val stamp = "$manifestHash|${imageMarker.lastModified()}|${imageMarker.length()}"
        val currentStamp = overlayStampFile.takeIf { it.isFile }?.let { runCatching { it.readText().trim() }.getOrNull() }
        if (currentStamp == stamp) return

        val entries = runCatching {
            context.assets.open(OVERLAY_MANIFEST).bufferedReader().useLines { lines ->
                lines.mapNotNull { line ->
                    val cols = line.split('\t')
                    if (cols.size >= 3) Triple(cols[0], cols[1], cols[2].toLongOrNull() ?: -1L) else null
                }.toList()
            }
        }.getOrNull() ?: return

        val hasW10MPrograms = File(drive, "Programs/W10M").isDirectory
        val hasSysArm32 = File(drive, "Windows/SysArm32").isDirectory
        val hasSystem32 = File(drive, "Windows/System32").isDirectory
        var updated = 0
        var unchanged = 0
        var skipped = 0
        var failed = false
        val part = File(files, "overlay.part")

        for ((rel, expectedSha, expectedSize) in entries) {
            if (rel.isEmpty() || rel.startsWith("/") || rel.contains("..")) continue
            val applicable = when {
                rel.startsWith("Programs/W10M/") -> hasW10MPrograms
                rel.startsWith("Windows/SysArm32/") -> hasSysArm32
                rel.startsWith("Windows/System32/") -> hasSystem32
                else -> true
            }
            if (!applicable) {
                skipped++
                continue
            }
            val to = File(drive, rel)
            val matches = to.isFile &&
                (expectedSize < 0L || to.length() == expectedSize) &&
                runCatching { sha256Of(to) { false }.equals(expectedSha, ignoreCase = true) }.getOrDefault(false)
            if (matches) {
                unchanged++
                continue
            }
            try {
                to.parentFile?.mkdirs()
                context.assets.open("$OVERLAY_DIR/$rel").use { from ->
                    part.outputStream().use { out ->
                        from.copyTo(out)
                        out.fd.sync()
                    }
                }
                if (part.renameTo(to)) {
                    updated++
                } else {
                    part.delete()
                    failed = true
                }
            } catch (e: IOException) {
                part.delete()
                failed = true
                Log.w(Session.TAG, "overlay failed for $rel: ${e.message}")
            }
        }

        Log.i(Session.TAG, "overlay synced: updated=$updated, unchanged=$unchanged, skipped=$skipped")
        if (!failed) runCatching { overlayStampFile.writeText(stamp) }
    }

    /**
     * Started just before the kernel, only to be there. When all apps together have more than 32 child processes, Android
     * ends those first that it has known longest. That would be the kernel's host, and with it all of Windows; so it is
     * one of these, and the kernel, which looks after them, then makes do with fewer processes. They wait for input that
     * never comes, and end with the app.
     */
    private var spare = emptyList<Process>()

    /** How many apps that are not in front may stay in memory. Each has 30 to 200 MB; Windows does not hear that Android has little left. */
    private fun suspendedApps(): Int {
        val info = ActivityManager.MemoryInfo().also { context.getSystemService(ActivityManager::class.java).getMemoryInfo(it) }
        val gigabytes = info.totalMem / 1e9 // a phone sold with 6 GB says 5.4 to 5.9
        return if (gigabytes < 4.5) 3 else if (gigabytes < 7) 5 else 8
    }

    private fun pidOf(p: Process): Int? = Regex("pid=(\\d+)").find("$p")?.groupValues?.get(1)?.toInt()

    val limit = ChildLimit(context)

    /** Why the kernel ended. */
    fun why(code: Int): String = when (code) {
        128 + OsConstants.SIGKILL -> context.getString(if (limit.lifted()) R.string.ended_killed else R.string.ended_limit)
        128 + OsConstants.SIGSYS -> context.getString(R.string.ended_forbidden)
        128 + OsConstants.SIGSEGV -> context.getString(R.string.ended_segv, code)
        else -> context.getString(R.string.ended_code, code)
    } + "\n\n" + tail(kernelLog, 600)

    fun end(process: Process, byItself: Boolean) {
        val old = spare
        spare = emptyList()
        if (!byItself || !process.waitFor(2, TimeUnit.SECONDS)) process.destroy()
        if (!process.waitFor(2, TimeUnit.SECONDS)) process.destroyForcibly()
        old.forEach(Process::destroy)
        endStrays()
        if (!process.isAlive) runCatching { prepareUixTrial(false) }
            .onFailure { Log.w(Session.TAG, "UIX trial restoration deferred to next boot", it) }
    }

    /** Ends processes of ours that a killed app left behind, and the kernel's that outlive their session. */
    fun endStrays() {
        val self = android.os.Process.myPid()
        for (p in File("/proc").listFiles().orEmpty()) {
            val pid = p.name.toIntOrNull() ?: continue
            if (pid == self) continue
            // Other users' processes cannot be read.
            val program = runCatching { Os.readlink("$p/exe") }.getOrNull() ?: continue
            if (File(program).parentFile == libraries) android.os.Process.killProcess(pid)
        }
    }

    companion object {
        /** The asset, and the copy. */
        private const val PACK = "windows.w10p"
        // Pin the compatible, separately hosted upstream asset. The fork contains no Windows files.
        private const val RECOMMENDED_REPO = "WindySha/WinDroid"
        private const val RECOMMENDED_TAG = "v0.7.6"
        private const val RECOMMENDED_SIZE = 672366957L
        private const val RECOMMENDED_SHA256 = "699642fe3120616318868dd790d2729b856e0faeaf6e6513431a5ec1a80624f9"
        private const val OVERLAY_DIR = "overlay"
        private const val OVERLAY_MANIFEST = "overlay-manifest.tsv"
        private const val OVERLAY_MANIFEST_SHA256 = "overlay-manifest.sha256"

        const val LOCAL_TAG_PREFIX = "local:"

        /** From crates/w10m-pack: unpack.rs; index.rs, lzma.rs and cm.rs. */
        private val SPACE = Regex("not enough space: (\\d+) MB are free, (\\d+) MB are needed")
        private val DAMAGED = Regex("damaged|an? (empty )?block |than expected|beyond the block")

        private const val INSTALLING = 20 * 60 * 1000L

        /** Of the 32 child processes that Android leaves to all apps: these, two for other apps, and Windows' own. */
        private const val SPARE = 2
        private const val PROCESSES = 28

        /** The end of a log, whole lines. */
        fun tail(file: File, bytes: Int): String = try {
            RandomAccessFile(file, "r").use {
                val from = (it.length() - bytes).coerceAtLeast(0)
                val b = ByteArray((it.length() - from).toInt())
                it.seek(from)
                it.readFully(b)
                String(b).let { s -> if (from > 0) s.substringAfter('\n') else s }
            }
        } catch (_: IOException) {
            ""
        }
    }
}
