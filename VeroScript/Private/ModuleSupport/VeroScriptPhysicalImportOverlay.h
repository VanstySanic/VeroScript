// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <functional>
#include <string>

namespace VeroScript
{
	struct FSourceOverlay;
	class FModuleEnvironment;

	// Tooling may supply different contents for an already resolved physical
	// import. The lookup compares physical identities, never path suffixes.
	// It owns or borrows its result for the lifetime of the enclosing scope.
	class FPhysicalImportOverlayScope
	{
	public:
		using FLookup = std::function<const FSourceOverlay*(const std::string&)>;

		explicit FPhysicalImportOverlayScope(FLookup Lookup);
		~FPhysicalImportOverlayScope();
		FPhysicalImportOverlayScope(const FPhysicalImportOverlayScope&) = delete;
		FPhysicalImportOverlayScope& operator=(const FPhysicalImportOverlayScope&) = delete;

		static const FSourceOverlay* Find(const std::string& Path, const FModuleEnvironment* Environment);

	private:
		static thread_local const FPhysicalImportOverlayScope* Current;
		FLookup Lookup;
		const FPhysicalImportOverlayScope* Previous;
	};
}
