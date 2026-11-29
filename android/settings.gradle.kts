// SmashSet Forever — Android application (ROADMAP Phase A-3).
// The native code is the shared repository CMake project (../CMakeLists.txt); this Gradle build only adds the
// Android shell (SDL3 Java glue, first-run game-data import) around it.

pluginManagement {
    repositories {
        google()
        mavenCentral()
        gradlePluginPortal()
    }
}

dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories {
        google()
        mavenCentral()
    }
}

rootProject.name = "smashset-forever"
include(":app")
