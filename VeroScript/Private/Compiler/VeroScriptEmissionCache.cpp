// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Compiler/VeroScriptEmissionCache.h"

namespace VeroScript
{
	thread_local FCompileEmissionScope* FCompileEmissionScope::Current = nullptr;
	thread_local std::size_t FCompileEmissionFaultScope::ActiveFailAtReplayOrdinal = 0;

	FCompileEmissionCache::FCompileEmissionCache(
	    const std::size_t InMaxEntries,
	    const std::size_t InMaxBytes,
	    const std::size_t InMaxSingleEntryBytes)
	    : MaxEntries(InMaxEntries ? InMaxEntries : 1),
	      MaxBytes(InMaxBytes ? InMaxBytes : 1024u),
	      MaxSingleEntryBytes(InMaxSingleEntryBytes)
	{
	}

	std::shared_ptr<const FRelocatableFunctionRecord> FCompileEmissionCache::Find(
	    const std::string& LinkageName,
	    bool* OutWasEvicted)
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		const auto It = Index.find(LinkageName);
		if (It == Index.end())
		{
			if (OutWasEvicted)
			{
				*OutWasEvicted = (EvictedKeys.find(LinkageName) != EvictedKeys.end());
			}
			return nullptr;
		}
		if (OutWasEvicted)
		{
			*OutWasEvicted = false;
		}
		Lru.splice(Lru.begin(), Lru, It->second);
		return *It->second;
	}

	std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> FCompileEmissionCache::GetRecordsForModule(
	    const std::string& ModulePath) const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> Out;
		for (const auto& Entry : Lru)
		{
			if (Entry && Entry->ModulePath == ModulePath)
			{
				Out.push_back(Entry);
			}
		}
		return Out;
	}

	FEmissionCommitStats FCompileEmissionCache::CommitBatch(std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> Records)
	{
		FEmissionCommitStats CommitStats;
		if (Records.empty())
		{
			return CommitStats;
		}
		const std::size_t EffectiveSingleCap =
		    (MaxSingleEntryBytes > 0 && MaxSingleEntryBytes < MaxBytes) ? MaxSingleEntryBytes : MaxBytes;
		const std::lock_guard<std::mutex> Lock(Mutex);
		for (auto& Record : Records)
		{
			if (!Record)
			{
				continue;
			}
			if (Record->Weight > EffectiveSingleCap || Record->Weight > MaxBytes)
			{
				++NotWrittenTooLarge;
				++CommitStats.NotWrittenTooLarge;
				continue;
			}
			if (const auto Existing = Index.find(Record->LinkageName); Existing != Index.end())
			{
				CurrentBytes -= (*Existing->second)->Weight;
				Lru.erase(Existing->second);
				Index.erase(Existing);
			}
			while (!Lru.empty() && (Lru.size() >= MaxEntries || CurrentBytes + Record->Weight > MaxBytes))
			{
				CurrentBytes -= Lru.back()->Weight;
				if (EvictedKeys.size() < 65536u)
				{
					EvictedKeys.emplace(Lru.back()->LinkageName, static_cast<std::uint8_t>(1u));
				}
				Index.erase(Lru.back()->LinkageName);
				Lru.pop_back();
				++Evictions;
				++CommitStats.Evictions;
			}
			CurrentBytes += Record->Weight;
			if (CurrentBytes > PeakBytes)
			{
				PeakBytes = CurrentBytes;
			}
			const std::string Key = Record->LinkageName;
			EvictedKeys.erase(Key);
			Lru.push_front(std::move(Record));
			Index.emplace(Key, Lru.begin());
		}
		return CommitStats;
	}

	void FCompileEmissionCache::Clear()
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		Lru.clear();
		Index.clear();
		EvictedKeys.clear();
		CurrentBytes = 0;
	}

	std::size_t FCompileEmissionCache::GetMemoryBytes() const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		return CurrentBytes;
	}

	std::size_t FCompileEmissionCache::GetPeakMemoryBytes() const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		return PeakBytes;
	}

	std::size_t FCompileEmissionCache::GetEvictions() const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		return Evictions;
	}

	std::size_t FCompileEmissionCache::GetNotWrittenTooLarge() const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		return NotWrittenTooLarge;
	}

	FCompileEmissionScope::FCompileEmissionScope(
	    std::shared_ptr<FCompileEmissionCache> InCache,
	    const bool bInRecordIdentities)
	    : Cache(std::move(InCache)),
	      bRecordIdentities(bInRecordIdentities),
	      Previous(Current)
	{
		Current = this;
	}

	FCompileEmissionScope::~FCompileEmissionScope()
	{
		Current = Previous;
	}

	FCompileEmissionFaultScope::FCompileEmissionFaultScope(const std::size_t InFailAtReplayOrdinal)
	    : Previous(ActiveFailAtReplayOrdinal)
	{
		ActiveFailAtReplayOrdinal = InFailAtReplayOrdinal;
	}

	FCompileEmissionFaultScope::~FCompileEmissionFaultScope()
	{
		ActiveFailAtReplayOrdinal = Previous;
	}
}
