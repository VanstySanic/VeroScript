// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include <cstdio>
#include <cstdlib>

namespace
{
	struct FLoadMarker
	{
		FLoadMarker()
		{
#if defined(_WIN32)
			const auto* Path = _wgetenv(L"VEROSCRIPT_GUI_TEST_LOAD_MARKER");
			auto* File = Path ? _wfopen(Path, L"wb") : nullptr;
#else
			const auto* Path = std::getenv("VEROSCRIPT_GUI_TEST_LOAD_MARKER");
			auto* File = Path ? std::fopen(Path, "wb") : nullptr;
#endif
			if (File)
			{
				std::fputs("initialized\n", File);
				std::fclose(File);
			}
		}
	};
	const FLoadMarker Marker;
}

#if defined(_WIN32)
#define VEROSCRIPT_PROBE_EXPORT __declspec(dllexport)
#else
#define VEROSCRIPT_PROBE_EXPORT __attribute__((visibility("default")))
#endif
extern "C" VEROSCRIPT_PROBE_EXPORT int veroscript_gui_analysis_load_probe()
{
	return 1;
}
