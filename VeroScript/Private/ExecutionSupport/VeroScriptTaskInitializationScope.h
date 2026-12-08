// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

namespace VeroScript
{
	class VeroScriptVm;

	namespace VmDetail
	{
		// Initialization can call script or host functions, so the restriction
		// applies to the active initialization, rather than only the init frame.
		class FTaskInitializationScope
		{
		public:
			explicit FTaskInitializationScope(const VeroScriptVm* Target)
				: Vm(Target), Previous(Target ? Current : nullptr)
			{
				if (Vm) Current = this;
			}

			~FTaskInitializationScope()
			{
				if (Vm) Current = Previous;
			}

			FTaskInitializationScope(const FTaskInitializationScope&) = delete;
			FTaskInitializationScope& operator=(const FTaskInitializationScope&) = delete;

			static bool BlocksSpawn(const VeroScriptVm& Vm)
			{
				for (auto* Scope = Current; Scope; Scope = Scope->Previous)
				{
					if (Scope->Vm == &Vm) return true;
				}
				return false;
			}

		private:
			static inline thread_local const FTaskInitializationScope* Current = nullptr;
			const VeroScriptVm* Vm;
			const FTaskInitializationScope* Previous;
		};
	}
}
