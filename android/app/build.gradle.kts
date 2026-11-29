import groovy.json.JsonSlurper

plugins {
    id("com.android.application")
}

// Single source of truth for the version and links: config/project_info.json (see `py build.py sync`).
val repoRoot: File = rootDir.parentFile
val projectInfoFile = rootProject.layout.projectDirectory.file("../config/project_info.json")

@Suppress("UNCHECKED_CAST")
val projectInfo = JsonSlurper().parseText(providers.fileContents(projectInfoFile).asText.get()) as Map<String, Any>
val appVersion = projectInfo["version"] as String
val (versionMajor, versionMinor, versionPatch) = appVersion.split(".").map { it.toInt() }

val smashsetAbis: List<String> =
    (findProperty("smashset.abis") as String? ?: "arm64-v8a,armeabi-v7a,x86_64")
        .split(",").map { it.trim() }.filter { it.isNotEmpty() }

// Release signing comes from the environment (CI secrets) or ~/.gradle/gradle.properties; never from Git.
fun signingValue(name: String): String? =
    (findProperty(name) as String?) ?: System.getenv(name.uppercase().replace('.', '_'))

val releaseKeystore = signingValue("smashset.android.keystore.path")

android {
    namespace = "io.github.vfansss.smashsetforever"
    compileSdk = 37
    ndkVersion = "29.0.14206865"

    defaultConfig {
        applicationId = "io.github.vfansss.smashsetforever"
        minSdk = 29
        targetSdk = 37
        versionCode = versionMajor * 10000 + versionMinor * 100 + versionPatch
        versionName = appVersion

        ndk {
            abiFilters += smashsetAbis
        }
        externalNativeBuild {
            cmake {
                arguments += listOf(
                    "-DSMASHSET_BUILD_TESTS=OFF",
                    "-DANDROID_STL=c++_static",
                )
                targets += "smashset"
            }
        }
    }

    signingConfigs {
        if (releaseKeystore != null) {
            create("release") {
                storeFile = file(releaseKeystore)
                storePassword = signingValue("smashset.android.keystore.password")
                keyAlias = signingValue("smashset.android.key.alias")
                keyPassword = signingValue("smashset.android.key.password")
            }
        }
    }

    buildTypes {
        getByName("debug") {
            applicationIdSuffix = ".debug"
            versionNameSuffix = "-debug"
        }
        getByName("release") {
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            signingConfig = signingConfigs.findByName("release")
        }
    }

    externalNativeBuild {
        cmake {
            path = repoRoot.resolve("CMakeLists.txt")
            version = "4.1.2"
        }
    }

    packaging {
        jniLibs {
            // Keep .so files uncompressed and page-aligned (required for 16 KB page devices).
            useLegacyPackaging = false
        }
    }

    buildFeatures {
        buildConfig = true
    }

    lint {
        // The vendored SDL3 Java glue targets many API levels; keep lint focused on real errors.
        abortOnError = true
        checkReleaseBuilds = true
        disable += listOf("GradleDependency", "OldTargetApi", "NewerVersionAvailable")
    }
}

// Ship config/project_info.json inside the APK so the first-run screen shows the same download links.
abstract class CopyProjectInfoAsset : DefaultTask() {
    @get:InputFile
    @get:PathSensitive(PathSensitivity.NONE)
    abstract val projectInfo: RegularFileProperty

    @get:OutputDirectory
    abstract val outputDir: DirectoryProperty

    @TaskAction
    fun copy() {
        val out = outputDir.get().asFile
        out.deleteRecursively()
        out.mkdirs()
        projectInfo.get().asFile.copyTo(out.resolve("project_info.json"), overwrite = true)
    }
}

val generateProjectInfoAsset = tasks.register<CopyProjectInfoAsset>("generateProjectInfoAsset") {
    projectInfo.set(projectInfoFile)
}

androidComponents {
    onVariants { variant ->
        variant.sources.assets?.addGeneratedSourceDirectory(generateProjectInfoAsset, CopyProjectInfoAsset::outputDir)
    }
}
