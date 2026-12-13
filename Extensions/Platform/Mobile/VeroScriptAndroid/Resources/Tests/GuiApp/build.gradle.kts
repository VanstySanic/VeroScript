// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

plugins { id("com.android.application") version "8.9.2" }

val sdl3SdkDir = providers.gradleProperty("veroscriptSdl3Sdk").orNull?.let { file(it) }
val rmluiSdkDir = providers.gradleProperty("veroscriptRmlUiSdk").orNull?.let { file(it) }
val fontBackendSdkDir = providers.gradleProperty("veroscriptFontBackendSdk").orNull?.let { file(it) }
val stbSdkDir = providers.gradleProperty("veroscriptStbSdk").orNull?.let { file(it) }
val repoRoot = file("../../../../../../..").canonicalFile
val sdlJavaDir = sdl3SdkDir?.resolve("android/java")
	?: repoRoot.resolve("Modules/Multimedia/Backend/VeroScriptSdl3/ThirdParty/SDL3/android-project/app/src/main/java")

android {
	namespace = "com.vanstysanic.veroscript.guiapp"
	compileSdk = 35
	ndkVersion = "28.2.13676358"
	defaultConfig {
		applicationId = "com.vanstysanic.veroscript.guiapp"
		minSdk = 26
		targetSdk = 35
		versionCode = 1
		versionName = "0.7.1"
		ndk { abiFilters += listOf("arm64-v8a", "x86_64") }
		externalNativeBuild {
			cmake {
				arguments += listOf(
					"-DANDROID_STL=c++_shared",
					"-DCMAKE_SHARED_LINKER_FLAGS=-Wl,-z,max-page-size=16384",
					"-DVEROSCRIPT_REPO_ROOT=${repoRoot.invariantSeparatorsPath}"
				)
				val prefixes = listOfNotNull(sdl3SdkDir, rmluiSdkDir, fontBackendSdkDir, stbSdkDir)
					.map { it.canonicalFile.invariantSeparatorsPath }
				if (prefixes.isNotEmpty()) {
					arguments += "-DVEROSCRIPT_MOBILE_SDK_PREFIXES=${prefixes.joinToString(";")}"
				}
			}
		}
	}
	sourceSets.getByName("main").java.srcDir(sdlJavaDir)
	if (sdl3SdkDir != null) {
		val jniStage = layout.buildDirectory.dir("generated/sdl3JniLibs")
		sourceSets.getByName("main").jniLibs.srcDir(jniStage)
	}
	buildTypes {
		getByName("release") {
			isMinifyEnabled = false
			signingConfig = signingConfigs.getByName("debug")
		}
	}
	compileOptions {
		sourceCompatibility = JavaVersion.VERSION_17
		targetCompatibility = JavaVersion.VERSION_17
	}
	externalNativeBuild { cmake { path = file("CMakeLists.txt"); version = "3.31.6" } }
	packaging { jniLibs.useLegacyPackaging = false }
}

if (sdl3SdkDir != null) {
	val stageSdl3JniLibs by tasks.registering(Sync::class) {
		from(sdl3SdkDir.resolve("slices/android-arm64-v8a/lib/libVeroScriptSdl3.so")) { into("arm64-v8a") }
		from(sdl3SdkDir.resolve("slices/android-x86_64/lib/libVeroScriptSdl3.so")) { into("x86_64") }
		into(layout.buildDirectory.dir("generated/sdl3JniLibs"))
	}
	tasks.named("preBuild") { dependsOn(stageSdl3JniLibs) }
}

tasks.withType<JavaCompile>().configureEach { options.encoding = "UTF-8" }
