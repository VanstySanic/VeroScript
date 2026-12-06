// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.gui.jetbrains.rider

import com.intellij.codeInsight.completion.CompletionParameters
import com.jetbrains.rider.completion.RiderFrontendLanguagesPreselectionStrategy
import com.vanstysanic.veroscript.gui.jetbrains.language.GuiMarkupFileType
import com.vanstysanic.veroscript.gui.jetbrains.language.GuiStyleFileType

class GuiCompletionPreselection : RiderFrontendLanguagesPreselectionStrategy {
	override fun shouldPreselectFirstSuggestion(parameters: CompletionParameters) =
		parameters.originalFile.fileType == GuiMarkupFileType || parameters.originalFile.fileType == GuiStyleFileType
}
