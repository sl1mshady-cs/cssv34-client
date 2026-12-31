
import com.android.build.api.artifact.SingleArtifact
import org.gradle.api.tasks.Copy

plugins {
    alias(libs.plugins.android.application)
}

android {
    namespace = "com.entityname.cssv34"

    compileSdk {
        version = release(37)
    }

    defaultConfig {
        applicationId = "com.entityname.cssv34"
        minSdk = 30
        targetSdk = 37
        versionCode = 1
        versionName = "1.3"

        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"

        ndk {
            abiFilters.add("arm64-v8a")
        }
    }

    buildTypes {
        release {
            optimization {
                enable = false
            }
        }
    }

    compileOptions {
        isCoreLibraryDesugaringEnabled = true
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }

    buildFeatures {
        prefab = true
    }

    packaging {
        jniLibs {
            useLegacyPackaging = true
        }
    }
}

androidComponents {
    onVariants { variant ->
        // Extract variant information before configuring the task.
        val variantName = variant.name
            .replaceFirstChar { it.uppercase() }

        val buildType = variant.buildType ?: variant.name
        val apkFileName = "cssv34client-${buildType}.apk"

        // Keep artifact and output locations as providers.
        val apkDirectory = variant.artifacts.get(SingleArtifact.APK)

        val outputDirectory = layout.buildDirectory.dir(
            "outputs/renamed-apk/${variant.name}"
        )

        val copyApkTask = tasks.register<Copy>(
            "copy${variantName}RenamedApk"
        ) {
            from(apkDirectory)
            include("*.apk")
            into(outputDirectory)

            // Capture only the immutable filename string.
            rename {
                apkFileName
            }
        }

        tasks.matching {
            it.name == "assemble${variantName}"
        }.configureEach {
            finalizedBy(copyApkTask)
        }
    }
}

dependencies {
    coreLibraryDesugaring(
        "com.android.tools:desugar_jdk_libs:2.1.4"
    )

    implementation(files("libs/eossdk-StaticSTDC-release.aar"))
    implementation("androidx.browser:browser:1.8.0")
    implementation("androidx.security:security-crypto:1.1.0-alpha06")

    implementation(libs.appcompat)
    implementation(libs.constraintlayout)
    implementation(libs.games.activity)
    implementation(libs.material)

    testImplementation(libs.junit)

    androidTestImplementation(libs.espresso.core)
    androidTestImplementation(libs.ext.junit)
}
