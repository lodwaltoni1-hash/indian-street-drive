plugins {
    id("com.android.application")
}

android {
    namespace = "com.indianstreetdrive.game"
    compileSdk = 35
    ndkVersion = "27.2.12479018"

    defaultConfig {
        applicationId = "com.indianstreetdrive.game"
        minSdk = 24
        targetSdk = 35
        versionCode = 3
        versionName = "3.0.0"

        ndk {
            abiFilters += listOf("arm64-v8a", "x86_64")
        }
        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=c++_static")
                cppFlags += listOf("-std=c++20", "-O3")
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            isShrinkResources = false
            signingConfig = signingConfigs.getByName("debug")
        }
        debug {
            isDebuggable = true
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    androidResources {
        noCompress += listOf("isdt")
    }

    packaging {
        jniLibs {
            useLegacyPackaging = false
        }
    }
}

// Compile Vulkan GLSL 450 shaders into SPIR-V assets during Gradle builds
val compileVulkanShaders by tasks.registering {
    val shaderSrc = file("src/main/shaders")
    val spvOut = file("src/main/assets/shaders")
    val glslc = file("${android.sdkDirectory}/ndk/27.2.12479018/shader-tools/linux-x86_64/glslc")
    inputs.dir(shaderSrc)
    outputs.dir(spvOut)
    doLast {
        spvOut.mkdirs()
        shaderSrc.listFiles()?.filter { it.extension in listOf("vert", "frag") }?.forEach { src ->
            val dst = File(spvOut, "${src.name}.spv")
            exec {
                commandLine(glslc.absolutePath, "--target-env=vulkan1.1", "-O", src.absolutePath, "-o", dst.absolutePath)
            }
        }
    }
}

tasks.named("preBuild").configure {
    dependsOn(compileVulkanShaders)
}
