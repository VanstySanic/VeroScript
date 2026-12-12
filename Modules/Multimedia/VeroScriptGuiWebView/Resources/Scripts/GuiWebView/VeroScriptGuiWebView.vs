// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export import "VeroScriptGui.vs";

namespace VS::Gui::WebView
{
	export class WebView : VS::Gui::Widget
	{
	public:
		string Url = "";
		bool Visible = true;
		bool ModalOccluded = false;
		string ProviderId = "";
		string Diagnostic = "";
	};
}
