// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains

import com.intellij.codeInsight.CodeInsightSettings
import com.intellij.ide.impl.OpenProjectTask
import com.intellij.openapi.application.ApplicationManager
import com.intellij.openapi.project.Project
import com.intellij.openapi.util.io.FileUtil
import com.intellij.testFramework.LightProjectDescriptor
import com.intellij.testFramework.PlatformTestUtil
import com.intellij.testFramework.UsefulTestCase
import com.intellij.testFramework.fixtures.IdeaTestFixtureFactory
import com.jetbrains.rd.ide.model.RdOpenSolution
import com.jetbrains.rider.projectView.SolutionDescriptionFactory
import com.jetbrains.rider.projectView.SolutionInitializerService
import java.nio.file.Files
import java.nio.file.Path

internal fun withRiderFolderProject(prefix: String, test: (Project, Path) -> Unit) {
	val directory = Files.createTempDirectory(prefix).toRealPath()
	try {
		val descriptor = object : LightProjectDescriptor() {
			override fun generateProjectPath() = directory.resolve("light_temp.ipr")

			override fun getOpenProjectOptions(): OpenProjectTask = super.getOpenProjectOptions().copy(beforeInit = { project ->
				val solution = SolutionDescriptionFactory.virtual(directory.fileName.toString(), directory.toString(), emptyList())
				ApplicationManager.getApplication().getService(SolutionInitializerService::class.java)
					.initSolution(project, RdOpenSolution(solution, false))
			})
		}
		val fixture = IdeaTestFixtureFactory.getFixtureFactory().createLightFixtureBuilder(descriptor, "VeroScript").fixture
		val application = ApplicationManager.getApplication()
		application.invokeAndWait { fixture.setUp() }
		try {
			application.invokeAndWait {
				PlatformTestUtil.waitForAllBackgroundActivityToCalmDown()
				RiderCodeInsightDefaults().capture()
			}
			test(fixture.project, directory)
		}
		finally
		{
			application.invokeAndWait { fixture.tearDown() }
		}
	}
	finally
	{
		check(FileUtil.delete(directory.toFile())) { "Cannot delete the Rider test directory: $directory" }
	}
}

private class RiderCodeInsightDefaults {
	fun capture() {
		SettingsBaseline()
	}

	// Gradle skips non-static inner classes when discovering JUnit tests.
	private inner class SettingsBaseline : UsefulTestCase() {
		init {
			setDefaultCodeInsightSettings(CodeInsightSettings.getInstance().clone())
		}
	}
}
