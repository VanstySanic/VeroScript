// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptAnalysisControl.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <limits>
#include <memory>
#include <new>
#if !defined(__EMSCRIPTEN__) && !defined(__wasm__)
#include <mutex>
#include <thread>
#endif
#include <vector>

namespace VeroScript::CompileConcurrency
{
	inline std::size_t ResolveEffectiveCompileThreads(const std::size_t Requested) noexcept
	{
#if defined(__EMSCRIPTEN__) || defined(__wasm__)
		(void)Requested;
		return 1;
#else
		if (Requested == 1)
		{
			return 1;
		}
		const std::size_t Hardware = std::max<std::size_t>(1, std::thread::hardware_concurrency());
		if (Requested == 0)
		{
			// Conservative auto cap: <= 75% of hardware threads and <= 8 to obey host CPU budget.
			const std::size_t SeventyFivePercent = std::max<std::size_t>(1, (Hardware * 3u) / 4u);
			return std::min<std::size_t>(SeventyFivePercent, 8u);
		}
		return std::min<std::size_t>(Requested, std::max<std::size_t>(1u, Hardware));
#endif
	}

	// Lock-free thread-local bump-pointer Arena for temporary compilation allocations
	// (lexing scratch, AST/parse temporaries, bytecode emission buffers).
	class FCompileThreadArena final
	{
	public:
		static constexpr std::size_t DefaultSlabBytes = 64u * 1024u;
		static constexpr std::size_t MaxRetainedBytes = 2u * 1024u * 1024u;

		FCompileThreadArena() = default;
		~FCompileThreadArena()
		{
			ReleaseAll();
		}
		FCompileThreadArena(const FCompileThreadArena&) = delete;
		FCompileThreadArena& operator=(const FCompileThreadArena&) = delete;

		void* Allocate(const std::size_t Bytes, const std::size_t Alignment = alignof(std::max_align_t))
		{
			const std::size_t EffectiveAlign = NormalizeAlignment(Alignment);
			if (CurrentSlab < Slabs.size())
			{
				FSlab& Slab = Slabs[CurrentSlab];
				std::size_t AlignedOffset = 0;
				if (Slab.Alignment >= EffectiveAlign &&
				    TryAlignUp(Slab.Offset, EffectiveAlign, AlignedOffset) &&
				    AlignedOffset <= Slab.Capacity &&
				    Bytes <= Slab.Capacity - AlignedOffset)
				{
					Slab.Offset = AlignedOffset + Bytes;
					TotalAllocatedBytes += Bytes;
					return Slab.Data + AlignedOffset;
				}
				// Try next retained slab if available.
				for (std::size_t Next = CurrentSlab + 1; Next < Slabs.size(); ++Next)
				{
					FSlab& Candidate = Slabs[Next];
					if (Candidate.Alignment >= EffectiveAlign && Bytes <= Candidate.Capacity)
					{
						CurrentSlab = Next;
						Candidate.Offset = Bytes;
						TotalAllocatedBytes += Bytes;
						return Candidate.Data;
					}
				}
			}

			constexpr std::size_t MaxSize = (std::numeric_limits<std::size_t>::max)();
			if (Bytes > MaxSize - EffectiveAlign)
			{
				throw std::bad_alloc();
			}
			const std::size_t MinRequired = Bytes + EffectiveAlign;
			std::size_t GrowthSize = DefaultSlabBytes;
			if (!Slabs.empty())
			{
				const std::size_t PrevCapacity = Slabs.back().Capacity;
				const std::size_t Doubled = PrevCapacity > (MaxSize / 2u) ? MaxSize : (PrevCapacity * 2u);
				GrowthSize = std::min<std::size_t>(Doubled, 512u * 1024u);
			}
			const std::size_t SlabSize = std::max(MinRequired, GrowthSize);
			const std::size_t SlabAlign = std::max<std::size_t>(EffectiveAlign, DefaultNewAlignment());
			Slabs.reserve(Slabs.size() + 1u);
			std::uint8_t* Raw = nullptr;
			if (SlabAlign > DefaultNewAlignment())
			{
				Raw = static_cast<std::uint8_t*>(::operator new(SlabSize, std::align_val_t{SlabAlign}, std::nothrow));
			}
			else
			{
				Raw = static_cast<std::uint8_t*>(::operator new(SlabSize, std::nothrow));
			}
			if (!Raw)
			{
				throw std::bad_alloc();
			}
			Slabs.push_back(FSlab{Raw, SlabSize, Bytes, SlabAlign});
			CurrentSlab = Slabs.size() - 1;
			TotalCapacityBytes += SlabSize;
			TotalAllocatedBytes += Bytes;
			return Raw;
		}

		void Reset() noexcept
		{
			// Keep up to MaxRetainedBytes of slabs for reuse; free excess to keep memory bounded.
			std::size_t KeptBytes = 0;
			std::size_t KeepCount = 0;
			for (std::size_t I = 0; I < Slabs.size(); ++I)
			{
				if (KeptBytes <= MaxRetainedBytes && Slabs[I].Capacity <= MaxRetainedBytes - KeptBytes)
				{
					Slabs[I].Offset = 0;
					if (KeepCount != I)
					{
						Slabs[KeepCount] = Slabs[I];
					}
					KeptBytes += Slabs[I].Capacity;
					++KeepCount;
				}
				else
				{
					FreeSlab(Slabs[I]);
				}
			}
			Slabs.resize(KeepCount);
			CurrentSlab = 0;
			TotalCapacityBytes = KeptBytes;
			TotalAllocatedBytes = 0;
		}

		void ReleaseAll() noexcept
		{
			for (const FSlab& Slab : Slabs)
			{
				FreeSlab(Slab);
			}
			Slabs.clear();
			CurrentSlab = 0;
			TotalCapacityBytes = 0;
			TotalAllocatedBytes = 0;
		}

		std::size_t GetAllocatedBytes() const noexcept { return TotalAllocatedBytes; }
		std::size_t GetCapacityBytes() const noexcept { return TotalCapacityBytes; }

	private:
		struct FSlab
		{
			std::uint8_t* Data = nullptr;
			std::size_t Capacity = 0;
			std::size_t Offset = 0;
			std::size_t Alignment = DefaultNewAlignment();
		};

		static constexpr std::size_t DefaultNewAlignment() noexcept
		{
#if defined(__STDCPP_DEFAULT_NEW_ALIGNMENT__)
			return __STDCPP_DEFAULT_NEW_ALIGNMENT__;
#else
			return alignof(std::max_align_t);
#endif
		}

		static std::size_t NormalizeAlignment(const std::size_t Alignment) noexcept
		{
			std::size_t Value = Alignment < alignof(void*) ? alignof(void*) : Alignment;
			if ((Value & (Value - 1u)) != 0u)
			{
				std::size_t Pow2 = alignof(void*);
				constexpr std::size_t MaxHalf = (std::numeric_limits<std::size_t>::max)() / 2u + 1u;
				while (Pow2 < Value && Pow2 < MaxHalf)
				{
					Pow2 <<= 1u;
				}
				Value = Pow2;
			}
			return Value;
		}

		static bool TryAlignUp(const std::size_t Value, const std::size_t Alignment, std::size_t& OutAligned) noexcept
		{
			const std::size_t Mask = Alignment - 1u;
			if (Value > (std::numeric_limits<std::size_t>::max)() - Mask)
			{
				return false;
			}
			OutAligned = (Value + Mask) & ~Mask;
			return true;
		}

		static void FreeSlab(const FSlab& Slab) noexcept
		{
			if (!Slab.Data)
			{
				return;
			}
			if (Slab.Alignment > DefaultNewAlignment())
			{
				::operator delete(Slab.Data, std::align_val_t{Slab.Alignment});
			}
			else
			{
				::operator delete(Slab.Data);
			}
		}

		std::vector<FSlab> Slabs;
		std::size_t CurrentSlab = 0;
		std::size_t TotalCapacityBytes = 0;
		std::size_t TotalAllocatedBytes = 0;
	};

	inline FCompileThreadArena& GetThreadLocalCompileArena() noexcept
	{
		thread_local FCompileThreadArena Arena;
		return Arena;
	}

	class FCompileArenaScope final
	{
	public:
		FCompileArenaScope() noexcept
		    : bRoot(Depth == 0)
		{
			++Depth;
		}
		~FCompileArenaScope()
		{
			if (--Depth == 0 && bRoot)
			{
				GetThreadLocalCompileArena().Reset();
			}
		}
		FCompileArenaScope(const FCompileArenaScope&) = delete;
		FCompileArenaScope& operator=(const FCompileArenaScope&) = delete;

	private:
		static inline thread_local std::size_t Depth = 0;
		bool bRoot = false;
	};

	// Bounded deterministic parallel-for with lock-free thread-local arena setup,
	// atomic work claiming, race-free ShouldCancel propagation, and clean exception propagation.
	template<typename FWorkerFn>
	void ParallelForBounded(
	    const std::size_t ItemCount,
	    const std::size_t MaxThreads,
	    FWorkerFn&& WorkerFn)
	{
		if (ItemCount == 0)
		{
			return;
		}
		const std::size_t EffectiveThreads = std::min(ItemCount, ResolveEffectiveCompileThreads(MaxThreads));
		if (EffectiveThreads <= 1)
		{
			FCompileArenaScope ArenaScope;
			for (std::size_t Index = 0; Index < ItemCount; ++Index)
			{
				CheckAnalysisCancellation();
				WorkerFn(Index);
			}
			return;
		}

#if !defined(__EMSCRIPTEN__) && !defined(__wasm__)
		const FAnalysisControlScope* ParentControl = ActiveAnalysisControl;
		std::atomic<std::size_t> NextIndex{0};
		std::atomic<bool> bStop{false};
		std::atomic<bool> bCancelled{false};
		std::mutex ExceptionMutex;
		std::exception_ptr FirstException;

		auto RunWorker = [&](const bool bIsHelperThread)
		{
			FCompileArenaScope ArenaScope;
			// Helper threads install a cancellation-forwarding scope (no stage recording from worker threads).
			std::unique_ptr<FAnalysisControlScope> WorkerControl;
			if (bIsHelperThread && ParentControl && ParentControl->ShouldCancel)
			{
				auto CancelFn = [&bStop, &bCancelled, ParentControl]() -> bool
				{
					if (bStop.load(std::memory_order_acquire))
					{
						return true;
					}
					if (ParentControl->ShouldCancel())
					{
						bCancelled.store(true, std::memory_order_release);
						bStop.store(true, std::memory_order_release);
						return true;
					}
					return false;
				};
				WorkerControl = std::make_unique<FAnalysisControlScope>(std::move(CancelFn));
			}

			try
			{
				while (!bStop.load(std::memory_order_acquire))
				{
					const std::size_t Index = NextIndex.fetch_add(1u, std::memory_order_relaxed);
					if (Index >= ItemCount)
					{
						break;
					}
					if (ParentControl && ParentControl->ShouldCancel && ParentControl->ShouldCancel())
					{
						bCancelled.store(true, std::memory_order_release);
						bStop.store(true, std::memory_order_release);
						throw FAnalysisCancelled();
					}
					WorkerFn(Index);
				}
			}
			catch (const FAnalysisCancelled&)
			{
				bCancelled.store(true, std::memory_order_release);
				bStop.store(true, std::memory_order_release);
			}
			catch (...)
			{
				bStop.store(true, std::memory_order_release);
				std::lock_guard<std::mutex> Lock(ExceptionMutex);
				if (!FirstException)
				{
					FirstException = std::current_exception();
				}
			}
		};

		const std::size_t HelperCount = EffectiveThreads - 1u;
		std::vector<std::thread> Helpers;
		Helpers.reserve(HelperCount);
		try
		{
			for (std::size_t I = 0; I < HelperCount; ++I)
			{
				Helpers.emplace_back([&]() { RunWorker(true); });
			}
		}
		catch (...)
		{
			bStop.store(true, std::memory_order_release);
			for (auto& T : Helpers)
			{
				if (T.joinable()) T.join();
			}
			throw;
		}

		// Calling thread participates as worker 0.
		RunWorker(false);

		for (auto& T : Helpers)
		{
			if (T.joinable()) T.join();
		}

		if (bCancelled.load(std::memory_order_acquire))
		{
			throw FAnalysisCancelled();
		}
		if (FirstException)
		{
			std::rethrow_exception(FirstException);
		}
#endif
	}
}
