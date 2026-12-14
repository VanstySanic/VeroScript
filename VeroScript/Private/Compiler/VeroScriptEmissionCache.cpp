// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Compiler/VeroScriptEmissionCache.h"

#include <algorithm>

namespace VeroScript
{
	thread_local FCompileEmissionScope* FCompileEmissionScope::Current = nullptr;
	thread_local std::size_t FCompileEmissionFaultScope::ActiveFailAtReplayOrdinal = 0;

	std::size_t EstimateRelocatableFunctionRecordWeight(const FRelocatableFunctionRecord& Rec) noexcept
	{
		std::size_t Weight = sizeof(FRelocatableFunctionRecord) +
		    Rec.LinkageName.size() + Rec.ModulePath.size() + Rec.ClosureTypeName.size() +
		    Rec.OwnerTypeName.size() + Rec.OwnedLocationFileLabel.size() +
		    Rec.OwnedFunctionLocationFileLabel.size() +
		    Rec.Function.Code.size() +
		    Rec.Function.DebugLines.size() * sizeof(FDebugLine) +
		    Rec.Function.LocalDebugInfos.size() * sizeof(FBytecodeFunction::FLocalDebugInfo) +
		    Rec.Function.ParamFlags.size() +
		    Rec.Strings.size() * 64u +
		    Rec.WStrings.size() * 64u +
		    Rec.Constants.size() * 48u +
		    Rec.Types.size() * 48u +
		    Rec.Functions.size() * 64u +
		    Rec.Globals.size() * 48u +
		    Rec.Natives.size() * 64u +
		    Rec.DebugFiles.size() * 48u +
		    Rec.RequiredExternalDependencies.size() * 80u +
		    Rec.LocalStatics.size() * 96u +
		    Rec.NestedClosures.size() * 256u;
		for (const auto& [_, Str] : Rec.Strings)
		{
			Weight += Str.size();
		}
		for (const auto& [_, WStr] : Rec.WStrings)
		{
			Weight += WStr.size() * sizeof(char16_t);
		}
		for (const auto& Closure : Rec.NestedClosures)
		{
			Weight += Closure.Function.Code.size() +
			    Closure.Function.DebugLines.size() * sizeof(FDebugLine) +
			    Closure.OwnedLocationFileLabel.size();
		}
		for (const auto& Edge : Rec.SharedInstanceDependencies)
		{
			Weight += sizeof(FSharedInstanceDependencyEdge) + Edge.CanonicalKey.size() + Edge.LinkageName.size();
		}
		return Weight;
	}

	std::size_t EstimateSharedPureInstanceNodeWeight(const FSharedPureInstanceNode& Node) noexcept
	{
		std::size_t Weight = sizeof(FSharedPureInstanceNode) +
		    Node.CanonicalKey.size() + Node.LinkageName.size() + Node.OwnerModulePath.size() +
		    Node.BaseTemplateLinkageName.size() + Node.RawReturnType.size() + Node.RequiresConditionSource.size() +
		    Node.OwnedLocationFileLabel.size() + Node.OwnedFunctionLocationFileLabel.size() +
		    Node.Function.Code.size() +
		    Node.Function.DebugLines.size() * sizeof(FDebugLine) +
		    Node.Function.LocalDebugInfos.size() * sizeof(FBytecodeFunction::FLocalDebugInfo) +
		    Node.Function.ParamFlags.size() +
		    Node.Strings.size() * 64u +
		    Node.WStrings.size() * 64u +
		    Node.Constants.size() * 48u +
		    Node.Types.size() * 48u +
		    Node.Functions.size() * 64u +
		    Node.Globals.size() * 48u +
		    Node.Natives.size() * 64u +
		    Node.DebugFiles.size() * 48u +
		    Node.RequiredExternalDependencies.size() * 80u;
		for (const auto& [_, Str] : Node.Strings)
		{
			Weight += Str.size();
		}
		for (const auto& [_, WStr] : Node.WStrings)
		{
			Weight += WStr.size() * sizeof(char16_t);
		}
		for (const auto& Edge : Node.SharedInstanceDependencies)
		{
			Weight += sizeof(FSharedInstanceDependencyEdge) + Edge.CanonicalKey.size() + Edge.LinkageName.size();
		}
		return Weight;
	}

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

	void FCompileEmissionCache::FindBatch(
	    const std::vector<std::string>& LinkageNames,
	    std::vector<FBatchLookupResult>& OutResults)
	{
		OutResults.clear();
		OutResults.resize(LinkageNames.size());
		if (LinkageNames.empty())
		{
			return;
		}
		const std::lock_guard<std::mutex> Lock(Mutex);
		for (std::size_t I = 0; I < LinkageNames.size(); ++I)
		{
			const auto& Key = LinkageNames[I];
			const auto It = Index.find(Key);
			if (It == Index.end())
			{
				OutResults[I].bWasEvicted = (EvictedKeys.find(Key) != EvictedKeys.end());
				continue;
			}
			Lru.splice(Lru.begin(), Lru, It->second);
			OutResults[I].Record = *It->second;
			OutResults[I].bWasEvicted = false;
		}
	}

	std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> FCompileEmissionCache::GetRecordsForModule(
	    const std::string& ModulePath) const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> Out;
		for (const auto& Entry : Lru)
		{
			if (Entry && !Entry->bUsesMemoryOnlySharedInstances && Entry->ModulePath == ModulePath)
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
		SharedPureInstancesByKey.clear();
		SharedPureInstanceKeyByLinkage.clear();
		SharedPureInstanceCallers.clear();
		CallerSharedDependencies.clear();
		CurrentBytes = 0;
	}

	std::shared_ptr<const FSharedPureInstanceNode> FCompileEmissionCache::FindSharedPureInstance(
	    const std::string& CanonicalKey) const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		const auto It = SharedPureInstancesByKey.find(CanonicalKey);
		return It == SharedPureInstancesByKey.end() ? nullptr : It->second;
	}

	std::shared_ptr<const FSharedPureInstanceNode> FCompileEmissionCache::FindSharedPureInstanceByLinkage(
	    const std::string& LinkageName) const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		const auto KeyIt = SharedPureInstanceKeyByLinkage.find(LinkageName);
		if (KeyIt == SharedPureInstanceKeyByLinkage.end())
		{
			return nullptr;
		}
		const auto NodeIt = SharedPureInstancesByKey.find(KeyIt->second);
		return NodeIt == SharedPureInstancesByKey.end() ? nullptr : NodeIt->second;
	}

	void FCompileEmissionCache::CommitSharedPureInstances(
	    std::vector<std::shared_ptr<const FSharedPureInstanceNode>> Nodes,
	    const std::vector<std::shared_ptr<const FRelocatableFunctionRecord>>& CallerRecords)
	{
		if (Nodes.empty() && CallerRecords.empty())
		{
			return;
		}
		const std::lock_guard<std::mutex> Lock(Mutex);
		for (auto& Node : Nodes)
		{
			if (!Node || Node->CanonicalKey.empty() || Node->LinkageName.empty())
			{
				continue;
			}
			// If an older canonical key was bound to this linkage name, replace the linkage mapping.
			if (const auto PrevKeyIt = SharedPureInstanceKeyByLinkage.find(Node->LinkageName);
			    PrevKeyIt != SharedPureInstanceKeyByLinkage.end() && PrevKeyIt->second != Node->CanonicalKey)
			{
				SharedPureInstancesByKey.erase(PrevKeyIt->second);
				SharedPureInstanceCallers.erase(PrevKeyIt->second);
			}
			SharedPureInstanceKeyByLinkage[Node->LinkageName] = Node->CanonicalKey;
			SharedPureInstancesByKey[Node->CanonicalKey] = std::move(Node);
		}
		for (const auto& Rec : CallerRecords)
		{
			if (!Rec || Rec->LinkageName.empty())
			{
				continue;
			}
			// Update reverse caller index for this caller.
			if (const auto OldDepIt = CallerSharedDependencies.find(Rec->LinkageName);
			    OldDepIt != CallerSharedDependencies.end())
			{
				for (const auto& OldKey : OldDepIt->second)
				{
					if (const auto CallerIt = SharedPureInstanceCallers.find(OldKey);
					    CallerIt != SharedPureInstanceCallers.end())
					{
						auto& Vec = CallerIt->second;
						Vec.erase(std::remove(Vec.begin(), Vec.end(), Rec->LinkageName), Vec.end());
					}
				}
				CallerSharedDependencies.erase(OldDepIt);
			}
			if (!Rec->SharedInstanceDependencies.empty())
			{
				std::vector<std::string> NewDeps;
				NewDeps.reserve(Rec->SharedInstanceDependencies.size());
				for (const auto& Edge : Rec->SharedInstanceDependencies)
				{
					if (std::find(NewDeps.begin(), NewDeps.end(), Edge.CanonicalKey) == NewDeps.end())
					{
						NewDeps.push_back(Edge.CanonicalKey);
					}
					auto& Callers = SharedPureInstanceCallers[Edge.CanonicalKey];
					if (std::find(Callers.begin(), Callers.end(), Rec->LinkageName) == Callers.end())
					{
						Callers.push_back(Rec->LinkageName);
					}
				}
				CallerSharedDependencies.emplace(Rec->LinkageName, std::move(NewDeps));
			}
		}
	}

	std::vector<std::string> FCompileEmissionCache::GetSharedPureInstanceCallers(
	    const std::string& CanonicalKey) const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		const auto It = SharedPureInstanceCallers.find(CanonicalKey);
		return It == SharedPureInstanceCallers.end() ? std::vector<std::string>{} : It->second;
	}

	std::size_t FCompileEmissionCache::GetSharedPureInstanceCount() const
	{
		const std::lock_guard<std::mutex> Lock(Mutex);
		return SharedPureInstancesByKey.size();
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
	    const bool bInRecordIdentities,
	    const bool bInEnableSharedPureInstancePrototype)
	    : Cache(std::move(InCache)),
	      bRecordIdentities(bInRecordIdentities),
	      bEnableSharedPureInstancePrototype(bInEnableSharedPureInstancePrototype),
	      Previous(Current)
	{
		Current = this;
	}

	void FCompileEmissionScope::RecordSideEffectRegistration(
	    const FSideEffectRegistration::EKind Kind,
	    const ECaptureSideEffectCategory Category,
	    std::string CanonicalKey,
	    const std::uint16_t SlotIndex)
	{
		if (!ActiveTransaction.bActive)
		{
			return;
		}
		ActiveTransaction.Registrations.push_back({Kind, Category, std::move(CanonicalKey), SlotIndex});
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
