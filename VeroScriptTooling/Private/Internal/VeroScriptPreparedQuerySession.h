// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptProgramPreparation.h"
#include "VeroScriptPreprocessor.h"
#include <memory>
#include <optional>

namespace VeroScript::Tooling::Detail
{
	class FPreparedQuerySession
	{
	public:
		FPreparedQuerySession();
		~FPreparedQuerySession();
		FPreparedQuerySession(const FPreparedQuerySession&) = delete;
		FPreparedQuerySession& operator=(const FPreparedQuerySession&) = delete;
		void Retire();

	private:
		friend class FPreparedQueryScope;
		struct FImpl;
		std::unique_ptr<FImpl> Impl;
	};

	class FPreparedQueryScope
	{
	public:
		explicit FPreparedQueryScope(std::shared_ptr<FPreparedQuerySession> Session);
		~FPreparedQueryScope();
		FPreparedQueryScope(const FPreparedQueryScope&) = delete;
		FPreparedQueryScope& operator=(const FPreparedQueryScope&) = delete;

		// Takes ownership of Program only when it can safely share preparation.
		static std::optional<FProgramPreparationResult> TryPrepare(
			std::unique_ptr<FProgram>& Program,
			const FAnnotationProcessingOptions& Annotation,
			const FCompileProcessingOptions& Processing,
			const std::vector<std::string_view>& Defines,
			const std::vector<FPredefinedMacro>& PredefinedMacros,
			const IHostBindingCatalog* Bindings);
		static void CheckCurrent();

	private:
		static thread_local const FPreparedQueryScope* Current;
		std::shared_ptr<FPreparedQuerySession> Session;
		const FPreparedQueryScope* Previous;
	};
}
