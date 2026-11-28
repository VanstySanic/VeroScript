// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptCompileInputs.h"

#include <optional>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

namespace VeroScript::CompileInputs
{
	class FInputChanged final : public std::runtime_error
	{
	public:
		using std::runtime_error::runtime_error;
	};

	// A compile request includes its synchronous compiler-extension bootstrap.
	// This scope never retains an input buffer or an application's compiler options.
	class FTrackingScope
	{
	public:
		explicit FTrackingScope(bool Enabled);
		~FTrackingScope();
		FTrackingScope(const FTrackingScope&) = delete;
		FTrackingScope& operator=(const FTrackingScope&) = delete;

		static FTrackingScope* Current();
		std::optional<FCompileInputSnapshot> Finish(bool Success, std::uint64_t ResolutionFingerprint);

		void Incomplete(std::string Reason);
		const std::string* Resolve(std::string_view Path, bool Found);
		void Read(std::string_view Path, std::string_view Bytes);
		void Supplied(std::string_view Path, std::string_view Bytes);

	private:
		bool OwnsRequest;
		FCompileInputSnapshot Snapshot;
		std::unordered_map<std::string, std::size_t> Files;
		std::unordered_map<std::string, std::size_t> Resolutions;
	};
}
