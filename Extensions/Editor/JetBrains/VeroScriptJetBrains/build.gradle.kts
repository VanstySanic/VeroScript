// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import org.gradle.jvm.tasks.Jar
import groovy.json.JsonSlurper
import org.jetbrains.intellij.platform.gradle.TestFrameworkType
import org.jetbrains.kotlin.gradle.dsl.KotlinVersion

plugins {
	kotlin("jvm") version "2.4.0"
	id("org.jetbrains.intellij.platform") version "2.19.0"
}

group = "com.vanstysanic.veroscript"
version = providers.gradleProperty("pluginVersion").get()
val requiredRuntimeVersion = providers.fileContents(
	layout.projectDirectory.file("../../../../Resources/Tools/Packaging/ReleaseVersions.json")
).asText.map { text ->
	val versions = (JsonSlurper().parseText(text) as Map<*, *>)["businesses"] as Map<*, *>
	requireNotNull(versions["Runtime"] as? String)
}

repositories {
	mavenCentral()
	intellijPlatform { defaultRepositories() }
}

dependencies {
	intellijPlatform {
		val localIde = providers.gradleProperty("localIdePath").orNull
		if (localIde != null) local(localIde)
		// Compile the optional Rider integration against the bundled Rider APIs.
		else rider(providers.gradleProperty("platformVersion").get()) { useInstaller = false }
		bundledModule("intellij.platform.lsp")
		bundledModule("intellij.platform.debugger")
		testFramework(TestFrameworkType.Platform)
		testBundledModule("intellij.rider.rdclient.dotnet")
	}
	testImplementation("junit:junit:4.13.2")
}

kotlin {
	jvmToolchain(21)
	compilerOptions.apiVersion.set(KotlinVersion.KOTLIN_2_3)
}
sourceSets {
	main {
		resources.setSrcDirs(listOf("Resources", "Resources/Assets"))
		resources.include("META-INF/**", "Localization/**", "Icons/**", "Runtime/**")
		resources.exclude("META-INF/plugin.xml", "Icons/pluginIcon*.svg")
	}
	test { resources.setSrcDirs(listOf("Resources/Tests/Fixtures")) }
}
tasks.processResources {
	inputs.property("requiredRuntimeVersion", requiredRuntimeVersion)
	filesMatching("Runtime/version.properties") {
		expand("version" to requiredRuntimeVersion.get())
	}
}
tasks.jar {
	from("Resources/Assets/Icons") {
		include("pluginIcon*.svg")
		into("META-INF")
	}
	from(rootDir.resolve("../../../../LICENSE")) {
		into("META-INF")
		rename { "LICENSE" }
	}
}
intellijPlatform {
	pluginConfiguration {
		name = "VeroScript"
		version = project.version.toString()
		ideaVersion {
			sinceBuild = "261.24374.151"
			untilBuild = "262.*"
		}
	}
	pluginVerification { ides { current() } }
}
val distributionName = "VeroScriptJetBrains"
// Keep the release layout when the GUI build includes this project as :veroscript.
tasks.named<Jar>("composedJar") { archiveBaseName.set(distributionName) }
tasks.named<Jar>("jarSearchableOptions") { archiveBaseName.set(distributionName) }
tasks.buildPlugin { archiveBaseName.set(distributionName) }
tasks.test {
	systemProperty("rider.disable.resharper.backend", "true")
	inputs.property("veroScriptTestEvidenceDirectory", providers.environmentVariable("VEROSCRIPT_TEST_EVIDENCE_DIR").orElse(""))
	inputs.property("veroScriptTestRuntime", providers.environmentVariable("VEROSCRIPT_TEST_RUNTIME").orElse(""))
	inputs.property("veroScriptTestJitBackend", providers.environmentVariable("VEROSCRIPT_TEST_JIT_BACKEND").orElse(""))
	for (variable in listOf("VEROSCRIPT_TEST_RUNTIME", "VEROSCRIPT_TEST_JIT_BACKEND")) {
		inputs.files(providers.environmentVariable(variable).map { value ->
			if (value.isBlank()) emptyList()
			else listOf(file(value))
		}.orElse(emptyList())).withPropertyName("${variable}Files")
	}
}
