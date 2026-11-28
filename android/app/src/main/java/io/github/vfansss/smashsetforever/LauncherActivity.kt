package io.github.vfansss.smashsetforever

import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.Intent
import android.content.pm.ShortcutInfo
import android.content.pm.ShortcutManager
import android.graphics.drawable.Icon
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.OpenableColumns
import android.util.TypedValue
import android.view.View
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.TextView
import android.widget.Toast
import org.json.JSONObject
import java.util.concurrent.Executors

/**
 * Entry point. When the game archive is already imported it starts the game right away; otherwise (or when
 * opened from the "Change game files" shortcut) it shows the first-run screen: pick the original .zip with the
 * system file picker (no storage permission needed) and open the download links from config/project_info.json.
 */
class LauncherActivity : Activity() {

    private val io = Executors.newSingleThreadExecutor()
    private val main = Handler(Looper.getMainLooper())

    private lateinit var status: TextView
    private lateinit var progress: ProgressBar
    private lateinit var pickButton: Button
    private lateinit var playButton: Button

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        publishShortcut()

        val changeRequested = intent?.action == ACTION_CHANGE_GAME_FILES
        if (changeRequested) {
            getSystemService(ShortcutManager::class.java)?.reportShortcutUsed(SHORTCUT_ID)
        }
        if (savedInstanceState == null && !changeRequested && GameFiles.isReady(this)) {
            startGame()
            return
        }

        setContentView(R.layout.activity_launcher)
        status = findViewById(R.id.status)
        progress = findViewById(R.id.progress)
        pickButton = findViewById(R.id.pick)
        playButton = findViewById(R.id.play)

        pickButton.setOnClickListener { openPicker() }
        playButton.setOnClickListener { startGame() }
        findViewById<TextView>(R.id.version).text = getString(R.string.onboarding_version, BuildConfig.VERSION_NAME)
        populateLinks(findViewById(R.id.links))
        refreshReadyState()
    }

    override fun onDestroy() {
        io.shutdownNow()
        super.onDestroy()
    }

    private fun refreshReadyState() {
        val ready = GameFiles.isReady(this)
        playButton.visibility = if (ready) View.VISIBLE else View.GONE
        if (ready) {
            showStatus(getString(R.string.onboarding_current, GameFiles.sourceName(this) ?: "SmashSet.zip"), ok = true)
        }
    }

    private fun openPicker() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "*/*"
            putExtra(Intent.EXTRA_MIME_TYPES, ZIP_MIME_TYPES)
        }
        try {
            @Suppress("DEPRECATION") // Platform Activity API; no AndroidX dependency on purpose.
            startActivityForResult(intent, REQUEST_PICK_ZIP)
        } catch (_: ActivityNotFoundException) {
            showStatus(getString(R.string.onboarding_error, "no file picker"), ok = false)
        }
    }

    @Deprecated("Platform Activity API")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        @Suppress("DEPRECATION")
        super.onActivityResult(requestCode, resultCode, data)
        val uri = data?.data
        if (requestCode != REQUEST_PICK_ZIP || resultCode != RESULT_OK || uri == null) {
            return
        }
        importZip(uri)
    }

    private fun importZip(uri: Uri) {
        setBusy(true)
        showStatus(getString(R.string.onboarding_copying), ok = true)
        val app = applicationContext
        io.execute {
            val result = try {
                val name = displayName(uri)
                val input = contentResolver.openInputStream(uri)
                if (input == null) {
                    GameFiles.ImportResult.Failed("empty file")
                } else {
                    GameFiles.import(app, input, name)
                }
            } catch (e: SecurityException) {
                GameFiles.ImportResult.Failed(e.message ?: "access denied")
            } catch (e: java.io.FileNotFoundException) {
                GameFiles.ImportResult.Failed(e.message ?: "file not found")
            }
            main.post { onImportFinished(result) }
        }
    }

    private fun onImportFinished(result: GameFiles.ImportResult) {
        if (isFinishing || isDestroyed) return
        setBusy(false)
        when (result) {
            GameFiles.ImportResult.Ok -> startGame(restart = true)
            GameFiles.ImportResult.NotSmashSet -> showStatus(getString(R.string.onboarding_invalid), ok = false)
            is GameFiles.ImportResult.Failed ->
                showStatus(getString(R.string.onboarding_error, result.reason), ok = false)
        }
        if (result != GameFiles.ImportResult.Ok) {
            playButton.visibility = if (GameFiles.isReady(this)) View.VISIBLE else View.GONE
        }
    }

    private fun displayName(uri: Uri): String? =
        contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
            if (c.moveToFirst() && !c.isNull(0)) c.getString(0) else null
        }

    private fun setBusy(busy: Boolean) {
        progress.visibility = if (busy) View.VISIBLE else View.GONE
        pickButton.isEnabled = !busy
        playButton.isEnabled = !busy
    }

    private fun showStatus(text: String, ok: Boolean) {
        status.visibility = View.VISIBLE
        status.text = text
        status.setTextColor(getColor(if (ok) R.color.ok_ink else R.color.warn_ink))
        status.setBackgroundColor(getColor(if (ok) R.color.ok_tint else R.color.warn_tint))
    }

    /** Download links first, then the historical official pages, as listed in project_info.json. */
    private fun populateLinks(container: LinearLayout) {
        val links = try {
            val json = assets.open("project_info.json").bufferedReader().use { it.readText() }
            val array = JSONObject(json).getJSONArray("links")
            (0 until array.length()).map { array.getJSONObject(it) }
                .filter { it.optString("type") == "download" || it.optString("type") == "official" }
                .sortedBy { if (it.optString("type") == "download") 0 else 1 }
        } catch (_: Exception) {
            emptyList()
        }
        val margin = dp(8)
        for (link in links) {
            val url = link.optString("url")
            val row = LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL
                setPadding(dp(12), dp(10), dp(12), dp(10))
                setBackgroundResource(R.drawable.link_row)
                isClickable = true
                isFocusable = true
                contentDescription = link.optString("name")
                setOnClickListener { openUrl(url) }
            }
            row.addView(TextView(this).apply {
                text = link.optString("name")
                setTextColor(getColor(R.color.action))
                setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f)
                paint.isUnderlineText = true
            })
            row.addView(TextView(this).apply {
                text = link.optString("note")
                setTextColor(getColor(R.color.ink_3))
                setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
            })
            container.addView(row, LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT,
            ).apply { topMargin = margin })
        }
    }

    private fun openUrl(url: String) {
        try {
            startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)).addCategory(Intent.CATEGORY_BROWSABLE))
        } catch (_: ActivityNotFoundException) {
            Toast.makeText(this, R.string.onboarding_no_browser, Toast.LENGTH_SHORT).show()
        }
    }

    /**
     * Opens the game. After a new archive was imported, [restart] replaces a game that may still be running
     * on the previous archive (SDL quits it cleanly, saving progress, before the new one starts).
     */
    private fun startGame(restart: Boolean = false) {
        val intent = Intent(this, GameActivity::class.java)
        if (restart) {
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK)
        }
        startActivity(intent)
        finish()
    }

    /** Long-press launcher shortcut that reopens this screen to pick another archive. */
    private fun publishShortcut() {
        val manager = getSystemService(ShortcutManager::class.java) ?: return
        val shortcut = ShortcutInfo.Builder(this, SHORTCUT_ID)
            .setShortLabel(getString(R.string.shortcut_change_files_short))
            .setLongLabel(getString(R.string.shortcut_change_files_long))
            .setIcon(Icon.createWithResource(this, R.mipmap.ic_launcher))
            .setIntent(Intent(this, LauncherActivity::class.java).setAction(ACTION_CHANGE_GAME_FILES))
            .build()
        try {
            manager.dynamicShortcuts = listOf(shortcut)
        } catch (_: IllegalStateException) {
            // Rate-limited or unsupported launcher: the shortcut is a convenience only.
        }
    }

    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()

    private companion object {
        const val REQUEST_PICK_ZIP = 1
        const val SHORTCUT_ID = "change-game-files"
        const val ACTION_CHANGE_GAME_FILES = "io.github.vfansss.smashsetforever.action.CHANGE_GAME_FILES"
        val ZIP_MIME_TYPES = arrayOf("application/zip", "application/x-zip-compressed", "application/octet-stream")
    }
}
