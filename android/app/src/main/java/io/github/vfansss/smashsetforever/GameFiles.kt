package io.github.vfansss.smashsetforever

import android.content.Context
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.nio.charset.StandardCharsets
import java.util.zip.ZipException
import java.util.zip.ZipFile

/**
 * The user-supplied original game archive, kept in app-private storage (`files/game/SmashSet.zip`).
 *
 * The native engine reads it directly through its in-memory ZIP reader (`--data-dir <zip>`), exactly like the
 * desktop and web builds; nothing is extracted. Saves live next to it in SDL's pref path, outside `game/`.
 */
object GameFiles {
    private const val DIR_NAME = "game"
    private const val ZIP_NAME = "SmashSet.zip"
    private const val SOURCE_NAME_FILE = "source-name.txt"

    /** Marker every SmashSet archive contains (same check as the desktop and web builds). */
    private const val MARKER = "data/bmp/palette"

    fun zipFile(context: Context): File = File(File(context.filesDir, DIR_NAME), ZIP_NAME)

    fun isReady(context: Context): Boolean = zipFile(context).let { it.isFile && it.length() > 0L }

    /** Display name of the .zip the user picked, if known. */
    fun sourceName(context: Context): String? =
        File(File(context.filesDir, DIR_NAME), SOURCE_NAME_FILE).takeIf { it.isFile }?.readText()?.trim()

    sealed interface ImportResult {
        data object Ok : ImportResult
        data object NotSmashSet : ImportResult
        data class Failed(val reason: String) : ImportResult
    }

    /**
     * Copies [input] into app storage, validates it and only then replaces the current archive, so a bad pick
     * never breaks an already working installation. Blocking: call it off the main thread.
     */
    fun import(context: Context, input: InputStream, displayName: String?): ImportResult {
        val dir = File(context.filesDir, DIR_NAME)
        if (!dir.isDirectory && !dir.mkdirs()) {
            return ImportResult.Failed("cannot create ${dir.path}")
        }
        val tmp = File(dir, "$ZIP_NAME.part")
        return try {
            input.use { src -> tmp.outputStream().use { dst -> src.copyTo(dst) } }
            if (!looksLikeSmashSet(tmp)) {
                tmp.delete()
                return ImportResult.NotSmashSet
            }
            val target = File(dir, ZIP_NAME)
            if (!tmp.renameTo(target)) {
                tmp.copyTo(target, overwrite = true)
                tmp.delete()
            }
            File(dir, SOURCE_NAME_FILE).writeText(displayName ?: ZIP_NAME)
            ImportResult.Ok
        } catch (e: IOException) {
            tmp.delete()
            ImportResult.Failed(e.message ?: e.javaClass.simpleName)
        }
    }

    /** True when the archive holds `Data/BMP/Palette` at its root or inside one top-level folder. */
    fun looksLikeSmashSet(file: File): Boolean = try {
        // Entry names may be Shift-JIS: ISO-8859-1 never fails to decode, and the marker is plain ASCII.
        ZipFile(file, StandardCharsets.ISO_8859_1).use { zip ->
            zip.entries().asSequence().any { entry ->
                val name = entry.name.replace('\\', '/').trimStart('/').lowercase()
                name == MARKER || (name.endsWith("/$MARKER") && name.count { it == '/' } == 3)
            }
        }
    } catch (_: ZipException) {
        false
    } catch (_: IOException) {
        false
    } catch (_: IllegalArgumentException) {
        false
    }
}
