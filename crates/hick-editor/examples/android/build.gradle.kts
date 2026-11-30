plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

layout.buildDirectory.set(file(providers.gradleProperty("editorBuildDir").get()))
val editorJniDir = rootProject.file(providers.gradleProperty("editorJniDir").get())
val richMathDir = layout.buildDirectory.dir("generated/rich-math").get().asFile
val richMathSources = tasks.register<Sync>("prepareRichMathRenderer") {
    from(rootProject.file("../../../../apps/android-simple/app/src/main/java/com/hickorydocs/simple/InlineMath.kt"))
    into(richMathDir)
}


android {
    namespace = "org.hickorydocs.editor.fixture"
    compileSdk { version = release(37) { minorApiLevel = 0 } }
    defaultConfig {
        applicationId = "org.hickorydocs.editor"
        minSdk = 26
        targetSdk = 36
        versionCode = 1
        versionName = "0.1.0"
        ndk {
            abiFilters.addAll(listOf("arm64-v8a", "x86_64").filter {
                editorJniDir.resolve("$it/libhick_editor_jni.so").isFile
            })
        }
    }
    sourceSets["main"].kotlin.directories.add(richMathDir.absolutePath)
    sourceSets["main"].assets.srcDir(rootProject.file("../../../../apps/apple-simple/Sources/Resources"))
    buildFeatures { compose = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

kotlin { compilerOptions { jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17) } }

dependencies {
    implementation(project(":editor"))
    implementation(platform("androidx.compose:compose-bom:2025.10.01"))
    implementation("androidx.activity:activity-compose:1.11.0")
    implementation("androidx.compose.foundation:foundation")
    implementation("androidx.compose.ui:ui")
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-android:1.10.2")
}

tasks.matching { it.name == "preBuild" }.configureEach { dependsOn(richMathSources) }
