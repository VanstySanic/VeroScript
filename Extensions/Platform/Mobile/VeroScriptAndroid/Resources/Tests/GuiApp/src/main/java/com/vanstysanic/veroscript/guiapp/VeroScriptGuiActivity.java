// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.guiapp;

import org.libsdl.app.SDLActivity;

public class VeroScriptGuiActivity extends SDLActivity {
	@Override
	protected String[] getLibraries() {
		return new String[] {
			"VeroScriptSdl3",
			"main"
		};
	}

	@Override
	protected String getMainFunction() {
		return "SDL_main";
	}
}
