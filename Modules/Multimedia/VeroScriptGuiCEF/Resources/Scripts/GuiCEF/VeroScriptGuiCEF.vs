// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export import "VeroScriptGui.vs";

namespace VS::Gui::Cef
{
	export class CefView : VS::Gui::Widget
	{
	public:
		string Url = "about:blank";
		bool Hidden = false;
		int32 FrameRate = 30;
		bool PremultipliedAlpha = false;
		string Diagnostic = "";
	};
}
