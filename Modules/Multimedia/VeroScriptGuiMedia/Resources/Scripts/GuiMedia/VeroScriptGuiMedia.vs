// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export import "VeroScriptGui.vs";

namespace VS::Gui::Media
{
	export enum class AspectRatioMode
	{
		Contain,
		Cover,
		Stretch
	};

	export class MediaPlayer : VS::Gui::Widget
	{
	public:
		string Source = "";
		bool Playing = false;
		bool ShowControls = true;
		AspectRatioMode AspectRatio = VS::Gui::Media::AspectRatioMode::Contain;
		int64 PositionNanoseconds = 0;
		int64 DurationNanoseconds = -1;
		string ProviderId = "";
		string Diagnostic = "";
	};
}
