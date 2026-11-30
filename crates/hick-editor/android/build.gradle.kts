import java.nio.ByteBuffer
import java.nio.ByteOrder

plugins {
    id("com.android.library")
    id("org.jetbrains.kotlin.plugin.compose")
}

providers.gradleProperty("editorBuildDir").orNull?.let {
    layout.buildDirectory.set(file(it).resolveSibling("editor"))
}
val editorJniDir = rootProject.file(providers.gradleProperty("editorJniDir").get())

android {
    namespace = "org.hickorydocs.editor"
    compileSdk { version = release(37) { minorApiLevel = 0 } }
    defaultConfig {
        minSdk = 26
        consumerProguardFiles("consumer-rules.pro")
    }
    buildFeatures { compose = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    sourceSets["main"].jniLibs.srcDir(editorJniDir)
}

val verifyEditorJni by tasks.registering {
    val binaries = fileTree(editorJniDir) { include("*/libhick_editor_jni.so") }
    inputs.files(binaries)
    doLast {
        check(!binaries.isEmpty) {
            "No libhick_editor_jni.so found below $editorJniDir. Run build-jni.sh and pass its jni directory."
        }
        binaries.forEach { binary ->
            val machine = mapOf("arm64-v8a" to 183, "x86_64" to 62)[binary.parentFile.name]
            val elf = ByteBuffer.wrap(binary.readBytes()).order(ByteOrder.LITTLE_ENDIAN)
            check(machine != null && elf.capacity() >= 64 && elf.getInt(0) == 0x464c457f &&
                elf.get(4).toInt() == 2 && elf.get(5).toInt() == 1 &&
                elf.getShort(16).toInt() == 3 && elf.getShort(18).toInt() == machine
            ) { "Expected an Android ELF64 shared library for ${binary.parentFile.name}: $binary" }

            // The fixed-width ELF64 header points to a table of program headers.
            val start = elf.getLong(32)
            val stride = elf.getShort(54).toInt() and 0xffff
            val size = elf.getShort(56).toInt() and 0xffff
            check(start in 64L..elf.capacity().toLong() && stride >= 56 && size > 0 &&
                start + stride.toLong() * size <= elf.capacity()
            ) { "Invalid ELF program header table: $binary" }
            val loads = (0 until size).map { start.toInt() + it * stride }.filter { elf.getInt(it) == 1 }
            val page = 16_384L
            check(loads.isNotEmpty() && loads.all { offset ->
                val alignment = elf.getLong(offset + 48)
                alignment >= page && (alignment and (alignment - 1)) == 0L &&
                    ((elf.getLong(offset + 8) xor elf.getLong(offset + 16)) and (page - 1)) == 0L
            }) { "ELF load segments in $binary must be 16 KB aligned. Rebuild with build-jni.sh." }
        }
    }
}
tasks.named("preBuild").configure { dependsOn(verifyEditorJni) }

kotlin { compilerOptions { jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17) } }

dependencies {
    api(platform("androidx.compose:compose-bom:2025.10.01"))
    api("androidx.compose.ui:ui")
    implementation("com.squareup.okhttp3:okhttp:4.12.0")
}
