package io.github.vfansss.smashsetforever

import android.content.Intent
import android.os.Bundle
import org.libsdl.app.SDLActivity

/**
 * Hosts the native engine (`libmain.so`: the shared C++20 core + SDL3, linked statically).
 *
 * The engine receives the imported archive through the same `--data-dir` option as the desktop build. If the
 * archive is missing (for example after the app data was cleared), it sends the player back to the first-run
 * screen instead of starting the engine without data. Leaving the game with its own EXIT returns to the app
 * menu ("Thanks for playing" + PLAY) instead of closing the app.
 */
class GameActivity : SDLActivity() {

    private var leavingToMenu = false

    override fun onCreate(savedInstanceState: Bundle?) {
        if (!GameFiles.isReady(this)) {
            super.onCreate(savedInstanceState)
            leavingToMenu = true
            startActivity(Intent(this, LauncherActivity::class.java))
            finish()
            return
        }
        super.onCreate(savedInstanceState)
    }

    /** SDL3 is linked statically into libmain.so, so there is no separate libSDL3.so to load. */
    override fun getLibraries(): Array<String> = arrayOf("main")

    override fun getArguments(): Array<String> = arrayOf("--data-dir", GameFiles.zipFile(this).absolutePath)

    /**
     * SDL finishes the activity itself when the engine's main loop ends, i.e. the player chose EXIT. Show the
     * app menu then. When the system or a new game archive closes the activity, SDL does not call this.
     */
    override fun finish() {
        if (!leavingToMenu && isNativeMainFinished()) {
            leavingToMenu = true
            startActivity(
                Intent(this, LauncherActivity::class.java).setAction(LauncherActivity.ACTION_GAME_EXITED),
            )
        }
        super.finish()
    }

    private fun isNativeMainFinished(): Boolean = mSDLMainFinished
}
