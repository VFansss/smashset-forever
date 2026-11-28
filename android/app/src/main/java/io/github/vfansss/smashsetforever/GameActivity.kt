package io.github.vfansss.smashsetforever

import android.content.Intent
import android.os.Bundle
import org.libsdl.app.SDLActivity

/**
 * Hosts the native engine (`libmain.so`: the shared C++20 core + SDL3, linked statically).
 *
 * The engine receives the imported archive through the same `--data-dir` option as the desktop build. If the
 * archive is missing (for example after the app data was cleared), it sends the player back to the first-run
 * screen instead of starting the engine without data.
 */
class GameActivity : SDLActivity() {

    override fun onCreate(savedInstanceState: Bundle?) {
        if (!GameFiles.isReady(this)) {
            super.onCreate(savedInstanceState)
            startActivity(Intent(this, LauncherActivity::class.java))
            finish()
            return
        }
        super.onCreate(savedInstanceState)
    }

    /** SDL3 is linked statically into libmain.so, so there is no separate libSDL3.so to load. */
    override fun getLibraries(): Array<String> = arrayOf("main")

    override fun getArguments(): Array<String> = arrayOf("--data-dir", GameFiles.zipFile(this).absolutePath)
}
