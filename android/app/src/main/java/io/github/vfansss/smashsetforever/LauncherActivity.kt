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
import io.github.vfansss.smashsetforever.ui.BrickRowView
import io.github.vfansss.smashsetforever.ui.DottedGroundDrawable
import io.github.vfansss.smashsetforever.ui.StageDrawable
import io.github.vfansss.smashsetforever.ui.StepMarkDrawable
import org.json.JSONObject
import java.util.concurrent.Executors

/**
 * The app menu, styled like the web portal. When the game archive is already imported, opening the app goes
 * straight to the game; this screen shows up on the first run (three steps: get the zip, choose it, play),
 * after leaving the game with EXIT ("Thanks for playing" + PLAY), and from the "Change game files" shortcut
 * (which opens the system file picker right away; no storage permission is needed).
 */
class LauncherActivity : Activity() {

    private val io = Executors.newSingleThreadExecutor()
    private val main = Handler(Looper.getMainLooper())

    private lateinit var status: TextView
    private lateinit var progress: ProgressBar
    private lateinit var setupGroup: View
    private lateinit var readyGroup: View
    private val busyButtons = mutableListOf<Button>()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        publishShortcut()

        val action = intent?.action
        val changeRequested = action == ACTION_CHANGE_GAME_FILES
        val backFromGame = action == ACTION_GAME_EXITED
        if (changeRequested) {
            getSystemService(ShortcutManager::class.java)?.reportShortcutUsed(SHORTCUT_ID)
        }
        if (savedInstanceState == null && !changeRequested && !backFromGame && GameFiles.isReady(this)) {
            startGame()
            return
        }

        setContentView(R.layout.activity_launcher)
        window.decorView.background = DottedGroundDrawable(this)
        bindViews()
        render(backFromGame)
        if (changeRequested && savedInstanceState == null) {
            openPicker()
        }
    }

    override fun onDestroy() {
        io.shutdownNow()
        super.onDestroy()
    }

    private fun bindViews() {
        // Keep the column readable on wide screens (tablets, landscape handhelds): at most ~760 dp.
        val column = findViewById<LinearLayout>(R.id.column)
        val extra = ((resources.configuration.screenWidthDp - 760).coerceAtLeast(0) / 2)
        column.setPaddingRelative(dp(16 + extra), column.paddingTop, dp(16 + extra), column.paddingBottom)

        findViewById<View>(R.id.stage).background = StageDrawable(this)
        findViewById<BrickRowView>(R.id.bricks_b).offset = 2
        findViewById<View>(R.id.mark_1).background = StepMarkDrawable.pink(this)
        findViewById<View>(R.id.mark_2).background = StepMarkDrawable.green(this)
        findViewById<View>(R.id.mark_3).background = StepMarkDrawable.blue(this)

        status = findViewById(R.id.status)
        progress = findViewById(R.id.progress)
        setupGroup = findViewById(R.id.setup_group)
        readyGroup = findViewById(R.id.ready_group)

        val pick = findViewById<Button>(R.id.pick)
        val change = findViewById<Button>(R.id.change)
        val play = findViewById<Button>(R.id.play)
        pick.setOnClickListener { openPicker() }
        change.setOnClickListener { openPicker() }
        play.setOnClickListener { startGame() }
        busyButtons += listOf(pick, change, play)

        findViewById<TextView>(R.id.version).text = getString(R.string.version, BuildConfig.VERSION_NAME)
        populateLinks()
    }

    /** First run: the three steps. Archive ready: one large PLAY (plus "Thanks for playing" after EXIT). */
    private fun render(backFromGame: Boolean) {
        val ready = GameFiles.isReady(this)
        setupGroup.visibility = if (ready) View.GONE else View.VISIBLE
        readyGroup.visibility = if (ready) View.VISIBLE else View.GONE
        if (!ready) return
        findViewById<View>(R.id.exit_title).visibility = if (backFromGame) View.VISIBLE else View.GONE
        findViewById<View>(R.id.exit_body).visibility = if (backFromGame) View.VISIBLE else View.GONE
        findViewById<Button>(R.id.play).setText(if (backFromGame) R.string.play_again else R.string.play)
        findViewById<TextView>(R.id.ready_archive).text =
            getString(R.string.ready_archive, GameFiles.sourceName(this) ?: "SmashSet.zip")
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
            showStatus(getString(R.string.read_error, "no file picker"), ok = false)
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
        showStatus(getString(R.string.copying), ok = true)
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
            GameFiles.ImportResult.NotSmashSet -> showStatus(getString(R.string.invalid_zip), ok = false)
            is GameFiles.ImportResult.Failed -> showStatus(getString(R.string.read_error, result.reason), ok = false)
        }
    }

    private fun displayName(uri: Uri): String? =
        contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
            if (c.moveToFirst() && !c.isNull(0)) c.getString(0) else null
        }

    private fun setBusy(busy: Boolean) {
        progress.visibility = if (busy) View.VISIBLE else View.GONE
        busyButtons.forEach { it.isEnabled = !busy }
    }

    private fun showStatus(text: String, ok: Boolean) {
        status.visibility = View.VISIBLE
        status.text = text
        status.setTextColor(getColor(if (ok) R.color.ok_ink else R.color.warn_ink))
        status.setBackgroundResource(if (ok) R.drawable.notice_ok else R.drawable.notice_warn)
    }

    /**
     * Fills every link from project_info.json, split like the web page: download links in step 1, the
     * repository behind the GitHub button and the About link, and everything else (historical official pages,
     * donations, credits) in the footer.
     */
    private fun populateLinks() {
        val links = try {
            val json = assets.open("project_info.json").bufferedReader().use { it.readText() }
            val array = JSONObject(json).getJSONArray("links")
            (0 until array.length()).map { array.getJSONObject(it) }
        } catch (_: Exception) {
            emptyList()
        }
        val downloads = links.filter { it.optString("type") == "download" }
        val repository = links.firstOrNull { it.optString("type") == "repository" }?.optString("url")
        val others = links.filter { it.optString("type") != "download" && it.optString("type") != "repository" }

        val stepLinks = findViewById<LinearLayout>(R.id.links)
        downloads.forEach { stepLinks.addView(linkRow(it, R.drawable.link_underline, 15f)) }

        val github = findViewById<Button>(R.id.github)
        val aboutCode = findViewById<TextView>(R.id.about_code)
        if (repository.isNullOrEmpty()) {
            github.visibility = View.GONE
            aboutCode.visibility = View.GONE
        } else {
            github.setOnClickListener { openUrl(repository) }
            aboutCode.setOnClickListener { openUrl(repository) }
        }

        val footer = findViewById<LinearLayout>(R.id.footer_links)
        others.forEach { footer.addView(linkRow(it, R.drawable.link_underline_quiet, 14f)) }
    }

    /** A link: its name over an underline, then its note in small tertiary ink; tapping opens the browser. */
    private fun linkRow(link: JSONObject, underline: Int, textSp: Float): View {
        val url = link.optString("url")
        val row = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(0, dp(8), 0, dp(4))
            isClickable = true
            isFocusable = true
            contentDescription = link.optString("name")
            setOnClickListener { openUrl(url) }
        }
        row.addView(TextView(this).apply {
            text = link.optString("name")
            setTextColor(getColor(R.color.ink))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, textSp)
            typeface = android.graphics.Typeface.create("sans-serif-medium", android.graphics.Typeface.NORMAL)
            setBackgroundResource(underline)
            setPadding(0, 0, 0, dp(3))
        }, LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT))
        val note = link.optString("note")
        if (note.isNotEmpty()) {
            row.addView(TextView(this).apply {
                text = note
                setTextColor(getColor(R.color.ink_3))
                setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
                setPadding(0, dp(3), 0, 0)
            })
        }
        return row
    }

    private fun openUrl(url: String) {
        try {
            startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)).addCategory(Intent.CATEGORY_BROWSABLE))
        } catch (_: ActivityNotFoundException) {
            Toast.makeText(this, R.string.no_browser, Toast.LENGTH_SHORT).show()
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

    /** Long-press launcher shortcut that opens the file picker to choose another archive. */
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

    companion object {
        /** Sent by [GameActivity] when the player leaves the game with EXIT. */
        const val ACTION_GAME_EXITED = "io.github.vfansss.smashsetforever.action.GAME_EXITED"
        private const val ACTION_CHANGE_GAME_FILES = "io.github.vfansss.smashsetforever.action.CHANGE_GAME_FILES"
        private const val REQUEST_PICK_ZIP = 1
        private const val SHORTCUT_ID = "change-game-files"
        private val ZIP_MIME_TYPES = arrayOf("application/zip", "application/x-zip-compressed", "application/octet-stream")
    }
}
