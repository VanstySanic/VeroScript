// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptVm.h"
#include "VeroScriptEnumValueIdentity.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptVmInternal.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace VeroScript
{
	namespace
	{
		struct FStructKeyReentrancyGuard
		{
			std::uint32_t& Depth;
			explicit FStructKeyReentrancyGuard(std::uint32_t& InDepth) : Depth(InDepth) { ++Depth; }
			~FStructKeyReentrancyGuard() { --Depth; }
			FStructKeyReentrancyGuard(const FStructKeyReentrancyGuard&) = delete;
			FStructKeyReentrancyGuard& operator=(const FStructKeyReentrancyGuard&) = delete;
		};

		FValue MakeReadonlyStructBorrowCell(const FObjectHandle& Object)
		{
			auto Cell = std::make_shared<FDynamicArray>();
			Cell->TypeName = std::string(ClosureReadonlyCellTypeName);
			Cell->Elements.push_back(FValue{Object});
			return FValue{std::move(Cell)};
		}

		// U3: Shared key validation, hash evaluation, bucket lookup, and equality scan
		// for StructMapFind and StructOrderedMapFind. Each caller retains its own
		// storage lifetime, reentrancy guard, and container-specific diagnostics.
		template <
		    typename TStorageSlot,
		    typename TValidateKey,
		    typename TReportInvalidKey,
		    typename TReportReentrant,
		    typename TEvalHash,
		    typename TEvalEquals>
		bool FindStructKeyEntryShared(
		    TStorageSlot& StorageSlot,
		    const FObjectHandle& InKey,
		    std::shared_ptr<FScriptStructMapEntry>& OutEntry,
		    TValidateKey&& ValidateKey,
		    TReportInvalidKey&& ReportInvalidKey,
		    TReportReentrant&& ReportReentrant,
		    TEvalHash&& EvalHash,
		    TEvalEquals&& EvalEquals)
		{
			const FObjectHandle Key = InKey;
			OutEntry.reset();
			std::uint16_t TypeIndex = 0;
			if (!ValidateKey(Key, TypeIndex))
			{
				ReportInvalidKey();
				return false;
			}
			auto& Storage = StorageSlot.emplace();
			if (Storage.ActiveKeyProtocolDepth > 0)
			{
				ReportReentrant();
				return false;
			}
			FStructKeyReentrancyGuard Guard(Storage.ActiveKeyProtocolDepth);
			std::uint64_t Hash = 0;
			if (!EvalHash(Key, TypeIndex, Hash))
			{
				return false;
			}
			const auto BucketIt = Storage.Buckets.find(Hash);
			if (BucketIt == Storage.Buckets.end())
			{
				return true;
			}
			// Copy bucket vector pointers so iterator is never invalidated across script calls.
			const auto Candidates = BucketIt->second;
			for (const auto& Entry : Candidates)
			{
				if (!Entry || !Entry->Key)
				{
					continue;
				}
				bool bEqual = false;
				if (!EvalEquals(Entry->Key, Key, TypeIndex, bEqual))
				{
					return false;
				}
				if (bEqual)
				{
					OutEntry = Entry;
					return true;
				}
			}
			return true;
		}
	} // namespace

	bool VeroScriptVm::IsScriptStructKeyType(const std::string& Type, std::uint16_t* const OutTypeIndex) const
	{
		if (!ActiveModule || ActiveModule->Types.empty() || Runtime::IsAllowedMapOrSetKeyType(Type))
		{
			return false;
		}
		const auto Index = FindTypeIndex(Type);
		if (Index >= ActiveModule->Types.size())
		{
			return false;
		}
		const auto& Desc = ActiveModule->Types[Index];
		if (Desc.Kind != EScriptObjectKind::Struct ||
		    Desc.KeyHashFunctionIndex == ~0u ||
		    Desc.KeyEqualsFunctionIndex == ~0u)
		{
			return false;
		}
		if (OutTypeIndex)
		{
			*OutTypeIndex = Index;
		}
		return true;
	}

	bool VeroScriptVm::ScriptStructKeyMatchesType(
	    const FObjectHandle& Key,
	    const std::string& Type,
	    std::uint16_t& OutTypeIndex) const
	{
		if (!Key || Key->Kind != EScriptObjectKind::Struct || Key->bDestroyed || Key->ProgramOwner != ProgramOwner)
		{
			return false;
		}
		if (!IsScriptStructKeyType(Type, &OutTypeIndex))
		{
			return false;
		}
		return Key->GetTypeName() == Type;
	}

	bool VeroScriptVm::EvaluateStructKeyHash(
	    const FObjectHandle& Key,
	    const std::uint16_t TypeIndex,
	    std::uint64_t& OutHash,
	    const FSourceLocation& Location)
	{
		if (!ActiveModule || TypeIndex >= ActiveModule->Types.size())
		{
			ReportError("invalid struct key type metadata", Location);
			return false;
		}
		const auto& Desc = ActiveModule->Types[TypeIndex];
		if (Desc.KeyHashFunctionIndex == ~0u || Desc.KeyHashFunctionIndex >= ActiveModule->Functions.size())
		{
			ReportError("missing struct key hash function", Location);
			return false;
		}
		if (!InvokeResolvedInstanceMethod(
		        static_cast<std::uint16_t>(Desc.KeyHashFunctionIndex),
		        Key,
		        nullptr,
		        0,
		        Location,
		        /*bRunNestedToCompletion=*/true))
		{
			return false;
		}
		if (bHasError || bHasPendingScriptException || bExitRequested)
		{
			return false;
		}
		FValue Result = Pop();
		if (const auto* HashVal = std::get_if<std::uint64_t>(&Result))
		{
			OutHash = *HashVal;
			return true;
		}
		ReportError("struct key hash() must return uint64", Location);
		return false;
	}

	bool VeroScriptVm::EvaluateStructKeyEquals(
	    const FObjectHandle& Left,
	    const FObjectHandle& Right,
	    const std::uint16_t TypeIndex,
	    bool& OutEqual,
	    const FSourceLocation& Location)
	{
		if (!ActiveModule || TypeIndex >= ActiveModule->Types.size())
		{
			ReportError("invalid struct key type metadata", Location);
			return false;
		}
		const auto& Desc = ActiveModule->Types[TypeIndex];
		if (Desc.KeyEqualsFunctionIndex == ~0u || Desc.KeyEqualsFunctionIndex >= ActiveModule->Functions.size())
		{
			ReportError("missing struct key operator== function", Location);
			return false;
		}
		// Borrow `Right` through a readonly cell so `operator==` cannot mutate it
		// through reference escape or const_cast.
		FValue Arg = MakeReadonlyStructBorrowCell(Right);
		if (!InvokeResolvedInstanceMethod(
		        static_cast<std::uint16_t>(Desc.KeyEqualsFunctionIndex),
		        Left,
		        &Arg,
		        1,
		        Location,
		        /*bRunNestedToCompletion=*/true))
		{
			return false;
		}
		if (bHasError || bHasPendingScriptException || bExitRequested)
		{
			return false;
		}
		FValue Result = Pop();
		if (const auto* EqVal = std::get_if<bool>(&Result))
		{
			OutEqual = *EqVal;
			return true;
		}
		ReportError("struct key operator== must return bool", Location);
		return false;
	}

	bool VeroScriptVm::ExecuteStdHash(
	    const FValue& KeyValue,
	    const std::string& KeyTypeName,
	    std::uint64_t& OutHash,
	    const FSourceLocation& Location)
	{
		std::int32_t Signed32 = 0;
		if (VmDetail::TryGetSigned32Key(KeyValue, KeyTypeName, Signed32))
		{
			OutHash = static_cast<std::uint64_t>(std::hash<std::int32_t>{}(Signed32));
			return true;
		}
		if (KeyTypeName == "unsigned int")
		{
			if (const auto* V = std::get_if<std::uint32_t>(&KeyValue))
			{
				OutHash = static_cast<std::uint64_t>(std::hash<std::uint32_t>{}(*V));
				return true;
			}
			ReportError("std::hash key type mismatch", Location);
			return false;
		}
		if (KeyTypeName == "int64")
		{
			if (const auto* V = std::get_if<std::int64_t>(&KeyValue))
			{
				OutHash = static_cast<std::uint64_t>(std::hash<std::int64_t>{}(*V));
				return true;
			}
			ReportError("std::hash key type mismatch", Location);
			return false;
		}
		if (KeyTypeName == "uint64")
		{
			if (const auto* V = std::get_if<std::uint64_t>(&KeyValue))
			{
				OutHash = static_cast<std::uint64_t>(std::hash<std::uint64_t>{}(*V));
				return true;
			}
			ReportError("std::hash key type mismatch", Location);
			return false;
		}
		if (KeyTypeName == "string")
		{
			if (const auto* V = std::get_if<std::string>(&KeyValue))
			{
				OutHash = static_cast<std::uint64_t>(std::hash<std::string>{}(*V));
				return true;
			}
			ReportError("std::hash key type mismatch", Location);
			return false;
		}
		if (KeyTypeName == "wstring")
		{
			if (const auto* V = std::get_if<std::u16string>(&KeyValue))
			{
				OutHash = static_cast<std::uint64_t>(std::hash<std::u16string>{}(*V));
				return true;
			}
			ReportError("std::hash key type mismatch", Location);
			return false;
		}
		if (const auto* EnumKey = std::get_if<FEnumValue>(&KeyValue);
		    EnumKey && ActiveModule && EnumKey->TypeName == Runtime::EnumValueTypeName(*ActiveModule, KeyTypeName))
		{
			OutHash = static_cast<std::uint64_t>(FEnumValueHash{}(*EnumKey));
			return true;
		}
		if (const auto* ObjKey = std::get_if<FObjectHandle>(&KeyValue))
		{
			std::uint16_t StructTypeIndex = 0;
			if (ScriptStructKeyMatchesType(*ObjKey, KeyTypeName, StructTypeIndex))
			{
				// Return the raw uint64 from Key::hash() without truncation or folding.
				return EvaluateStructKeyHash(*ObjKey, StructTypeIndex, OutHash, Location);
			}
			if (ScriptKeyMatchesType(*ObjKey, KeyTypeName))
			{
				OutHash = static_cast<std::uint64_t>(std::hash<FObjectHandle>{}(*ObjKey));
				return true;
			}
			ReportError("invalid script object key", Location);
			return false;
		}
		if (const auto* HostKey = std::get_if<FHostObjectHandle>(&KeyValue))
		{
			if (!HostKeyMatchesType(*HostKey, KeyTypeName))
			{
				ReportError("invalid host object key", Location);
				return false;
			}
			StampHostValueCallbacks(*HostKey);
			OutHash = static_cast<std::uint64_t>(FHostObjectKeyHash{}(*HostKey));
			return true;
		}
		ReportError("invalid key type for std::hash", Location);
		return false;
	}

	bool VeroScriptVm::ExecuteStdKeyEqual(
	    const FValue& LeftValue,
	    const FValue& RightValue,
	    const std::string& KeyTypeName,
	    bool& OutEqual,
	    const FSourceLocation& Location)
	{
		std::int32_t Left32 = 0, Right32 = 0;
		if (VmDetail::TryGetSigned32Key(LeftValue, KeyTypeName, Left32) &&
		    VmDetail::TryGetSigned32Key(RightValue, KeyTypeName, Right32))
		{
			OutEqual = (Left32 == Right32);
			return true;
		}
		if (KeyTypeName == "unsigned int")
		{
			const auto* L = std::get_if<std::uint32_t>(&LeftValue);
			const auto* R = std::get_if<std::uint32_t>(&RightValue);
			if (!L || !R) { ReportError("std::key_equal key type mismatch", Location); return false; }
			OutEqual = (*L == *R);
			return true;
		}
		if (KeyTypeName == "int64")
		{
			const auto* L = std::get_if<std::int64_t>(&LeftValue);
			const auto* R = std::get_if<std::int64_t>(&RightValue);
			if (!L || !R) { ReportError("std::key_equal key type mismatch", Location); return false; }
			OutEqual = (*L == *R);
			return true;
		}
		if (KeyTypeName == "uint64")
		{
			const auto* L = std::get_if<std::uint64_t>(&LeftValue);
			const auto* R = std::get_if<std::uint64_t>(&RightValue);
			if (!L || !R) { ReportError("std::key_equal key type mismatch", Location); return false; }
			OutEqual = (*L == *R);
			return true;
		}
		if (KeyTypeName == "string")
		{
			const auto* L = std::get_if<std::string>(&LeftValue);
			const auto* R = std::get_if<std::string>(&RightValue);
			if (!L || !R) { ReportError("std::key_equal key type mismatch", Location); return false; }
			OutEqual = (*L == *R);
			return true;
		}
		if (KeyTypeName == "wstring")
		{
			const auto* L = std::get_if<std::u16string>(&LeftValue);
			const auto* R = std::get_if<std::u16string>(&RightValue);
			if (!L || !R) { ReportError("std::key_equal key type mismatch", Location); return false; }
			OutEqual = (*L == *R);
			return true;
		}
		if (const auto* L = std::get_if<FEnumValue>(&LeftValue), *R = std::get_if<FEnumValue>(&RightValue);
		    L && R && ActiveModule &&
		    L->TypeName == Runtime::EnumValueTypeName(*ActiveModule, KeyTypeName) &&
		    R->TypeName == L->TypeName)
		{
			OutEqual = (*L == *R);
			return true;
		}
		if (const auto* L = std::get_if<FObjectHandle>(&LeftValue), *R = std::get_if<FObjectHandle>(&RightValue);
		    L && R)
		{
			std::uint16_t LeftTypeIdx = 0, RightTypeIdx = 0;
			if (ScriptStructKeyMatchesType(*L, KeyTypeName, LeftTypeIdx) &&
			    ScriptStructKeyMatchesType(*R, KeyTypeName, RightTypeIdx))
			{
				return EvaluateStructKeyEquals(*L, *R, LeftTypeIdx, OutEqual, Location);
			}
			if (ScriptKeyMatchesType(*L, KeyTypeName) && ScriptKeyMatchesType(*R, KeyTypeName))
			{
				OutEqual = (*L == *R);
				return true;
			}
			ReportError("invalid script object key", Location);
			return false;
		}
		if (const auto* L = std::get_if<FHostObjectHandle>(&LeftValue), *R = std::get_if<FHostObjectHandle>(&RightValue);
		    L && R)
		{
			if (!HostKeyMatchesType(*L, KeyTypeName) || !HostKeyMatchesType(*R, KeyTypeName))
			{
				ReportError("invalid host object key", Location);
				return false;
			}
			StampHostValueCallbacks(*L);
			StampHostValueCallbacks(*R);
			OutEqual = FHostObjectKeyEqual{}(*L, *R);
			return true;
		}
		ReportError("invalid key type for std::key_equal", Location);
		return false;
	}

	bool VeroScriptVm::StructMapFind(
	    FMap& Map,
	    const FObjectHandle& InKey,
	    std::shared_ptr<FScriptStructMapEntry>& OutEntry,
	    const FSourceLocation& Location)
	{
		return FindStructKeyEntryShared(
		    Map.StructEntries,
		    InKey,
		    OutEntry,
		    [&](const FObjectHandle& Key, std::uint16_t& TypeIndex) {
			    return ScriptStructKeyMatchesType(Key, Map.KeyTypeName, TypeIndex);
		    },
		    [&]() { ReportError("invalid struct key for map", Location); },
		    [&]() {
			    ReportError("reentrant access to struct-keyed map during key hash/equality evaluation", Location);
		    },
		    [&](const FObjectHandle& Key, const std::uint16_t TypeIndex, std::uint64_t& OutHash) {
			    return EvaluateStructKeyHash(Key, TypeIndex, OutHash, Location);
		    },
		    [&](const FObjectHandle& Left, const FObjectHandle& Right, const std::uint16_t TypeIndex, bool& bEqual) {
			    return EvaluateStructKeyEquals(Left, Right, TypeIndex, bEqual, Location);
		    });
	}

	bool VeroScriptVm::StructMapSet(
	    FMap& Map,
	    const FObjectHandle& InKey,
	    const FValue& InValue,
	    const bool bCloneValue,
	    const FSourceLocation& Location)
	{
		const FObjectHandle Key = InKey;
		const FValue Value = InValue;
		std::uint16_t TypeIndex = 0;
		if (!ScriptStructKeyMatchesType(Key, Map.KeyTypeName, TypeIndex))
		{
			ReportError("invalid struct key for map", Location);
			return false;
		}
		auto& Storage = Map.StructEntries.emplace();
		if (Storage.ActiveKeyProtocolDepth > 0)
		{
			ReportError("reentrant access to struct-keyed map during key hash/equality evaluation", Location);
			return false;
		}
		std::shared_ptr<FScriptStructMapEntry> Existing;
		std::uint64_t Hash = 0;
		std::optional<FStructKeyReentrancyGuard> Guard;
		Guard.emplace(Storage.ActiveKeyProtocolDepth);
		if (!EvaluateStructKeyHash(Key, TypeIndex, Hash, Location))
		{
			return false;
		}
		if (const auto BucketIt = Storage.Buckets.find(Hash); BucketIt != Storage.Buckets.end())
		{
			const auto Candidates = BucketIt->second;
			for (const auto& Entry : Candidates)
			{
				if (!Entry || !Entry->Key) continue;
				bool bEqual = false;
				if (!EvaluateStructKeyEquals(Entry->Key, Key, TypeIndex, bEqual, Location))
				{
					return false;
				}
				if (bEqual)
				{
					Existing = Entry;
					break;
				}
			}
		}

		// Prepare value copy before committing any mutation.
		FValue PreparedValue;
		if (bCloneValue)
		{
			if (!CopyLanguageValue(Value, PreparedValue, Location, false, Map.ValueTypeName))
			{
				return false;
			}
		}
		else
		{
			PreparedValue = Value;
		}

		if (Existing && Existing->ValueCell)
		{
			// Update existing entry in-place: retain the FIRST key snapshot and stable cell!
			FValue Previous = std::move(Existing->ValueCell->Value);
			Existing->ValueCell->Value = std::move(PreparedValue);
			Guard.reset();
			return ReleaseValue(Previous, Location);
		}

		// New entry: take an independent snapshot copy of Key BEFORE committing.
		FValue KeySnapshotVal;
		if (!CopyLanguageValue(FValue{Key}, KeySnapshotVal, Location, false, Map.KeyTypeName))
		{
			Guard.reset();
			(void)ReleaseValue(PreparedValue, Location);
			return false;
		}
		auto* SnapshotHandle = std::get_if<FObjectHandle>(&KeySnapshotVal);
		if (!SnapshotHandle || !*SnapshotHandle)
		{
			Guard.reset();
			(void)ReleaseValue(PreparedValue, Location);
			ReportError("failed to snapshot struct key", Location);
			return false;
		}
		auto Entry = std::make_shared<FScriptStructMapEntry>();
		Entry->Key = std::move(*SnapshotHandle);
		Entry->Hash = Hash;
		Entry->ValueCell = std::make_shared<FStructMapValueCell>();
		Entry->ValueCell->Value = std::move(PreparedValue);
		Storage.Buckets[Hash].push_back(std::move(Entry));
		++Storage.Count;
		return true;
	}

	bool VeroScriptVm::StructMapRemove(
	    FMap& Map,
	    const FObjectHandle& InKey,
	    bool& OutRemoved,
	    const FSourceLocation& Location)
	{
		const FObjectHandle Key = InKey;
		OutRemoved = false;
		std::uint16_t TypeIndex = 0;
		if (!ScriptStructKeyMatchesType(Key, Map.KeyTypeName, TypeIndex))
		{
			ReportError("invalid struct key for map", Location);
			return false;
		}
		auto& Storage = Map.StructEntries.emplace();
		if (Storage.ActiveKeyProtocolDepth > 0)
		{
			ReportError("reentrant access to struct-keyed map during key hash/equality evaluation", Location);
			return false;
		}
		std::uint64_t Hash = 0;
		std::shared_ptr<FScriptStructMapEntry> Match;
		{
			FStructKeyReentrancyGuard Guard(Storage.ActiveKeyProtocolDepth);
			if (!EvaluateStructKeyHash(Key, TypeIndex, Hash, Location))
			{
				return false;
			}
			const auto BucketIt = Storage.Buckets.find(Hash);
			if (BucketIt == Storage.Buckets.end())
			{
				return true;
			}
			const auto Candidates = BucketIt->second;
			for (const auto& Entry : Candidates)
			{
				if (!Entry || !Entry->Key) continue;
				bool bEqual = false;
				if (!EvaluateStructKeyEquals(Entry->Key, Key, TypeIndex, bEqual, Location))
				{
					return false;
				}
				if (bEqual)
				{
					Match = Entry;
					break;
				}
			}
		}
		if (!Match)
		{
			return true;
		}
		auto BucketIt = Storage.Buckets.find(Hash);
		if (BucketIt != Storage.Buckets.end())
		{
			auto& Vec = BucketIt->second;
			Vec.erase(std::remove(Vec.begin(), Vec.end(), Match), Vec.end());
			if (Vec.empty())
			{
				Storage.Buckets.erase(BucketIt);
			}
		}
		--Storage.Count;
		FValue RemovedVal = std::int32_t{0};
		if (Match->ValueCell)
		{
			RemovedVal = std::move(Match->ValueCell->Value);
			Match->ValueCell.reset(); // Immediately expires any weak_ptr element refs!
		}
		OutRemoved = true;
		return ReleaseValue(RemovedVal, Location);
	}

	bool VeroScriptVm::StructMapAddMulti(
	    FMap& Map,
	    const FObjectHandle& InKey,
	    const FValue& InElementValue,
	    const bool bMultiSet,
	    const FSourceLocation& Location)
	{
		const FObjectHandle Key = InKey;
		const FValue ElementValue = InElementValue;
		std::uint16_t TypeIndex = 0;
		if (!ScriptStructKeyMatchesType(Key, Map.KeyTypeName, TypeIndex))
		{
			ReportError(bMultiSet ? "multiset element type mismatch" : "invalid struct key for multimap", Location);
			return false;
		}
		auto& Storage = Map.StructEntries.emplace();
		if (Storage.ActiveKeyProtocolDepth > 0)
		{
			ReportError("reentrant access to struct-keyed container during key hash/equality evaluation", Location);
			return false;
		}
		std::uint64_t Hash = 0;
		std::shared_ptr<FScriptStructMapEntry> Match;
		FStructKeyReentrancyGuard Guard(Storage.ActiveKeyProtocolDepth);
		if (!EvaluateStructKeyHash(Key, TypeIndex, Hash, Location))
		{
			return false;
		}
		if (const auto BucketIt = Storage.Buckets.find(Hash); BucketIt != Storage.Buckets.end())
		{
			const auto Candidates = BucketIt->second;
			for (const auto& Entry : Candidates)
			{
				if (!Entry || !Entry->Key) continue;
				bool bEqual = false;
				if (!EvaluateStructKeyEquals(Entry->Key, Key, TypeIndex, bEqual, Location))
				{
					return false;
				}
				if (bEqual)
				{
					Match = Entry;
					break;
				}
			}
		}
		if (Match && Match->ValueCell)
		{
			auto* Arr = std::get_if<FDynamicArrayHandle>(&Match->ValueCell->Value);
			if (!Arr || !*Arr)
			{
				ReportError("invalid multi-container value storage", Location);
				return false;
			}
			return AppendDynamicArrayValue(**Arr, ElementValue, Location);
		}
		FValue KeySnapshotVal;
		if (!CopyLanguageValue(FValue{Key}, KeySnapshotVal, Location, false, Map.KeyTypeName))
		{
			return false;
		}
		auto* SnapshotHandle = std::get_if<FObjectHandle>(&KeySnapshotVal);
		if (!SnapshotHandle || !*SnapshotHandle)
		{
			ReportError("failed to snapshot struct key", Location);
			return false;
		}
		FDynamicArrayHandle Arr = CreateDynamicArray(bMultiSet ? "array<bool>" : Map.ValueTypeName, Location);
		if (!Arr || !AppendDynamicArrayValue(*Arr, ElementValue, Location))
		{
			return false;
		}
		auto Entry = std::make_shared<FScriptStructMapEntry>();
		Entry->Key = std::move(*SnapshotHandle);
		Entry->Hash = Hash;
		Entry->ValueCell = std::make_shared<FStructMapValueCell>();
		Entry->ValueCell->Value = FValue(std::move(Arr));
		Storage.Buckets[Hash].push_back(std::move(Entry));
		++Storage.Count;
		return true;
	}

	bool VeroScriptVm::StructMapRemoveMultiSetOne(
	    FMap& Map,
	    const FObjectHandle& Key,
	    bool& OutRemoved,
	    const FSourceLocation& Location)
	{
		OutRemoved = false;
		std::shared_ptr<FScriptStructMapEntry> Match;
		if (!StructMapFind(Map, Key, Match, Location))
		{
			return false;
		}
		if (!Match || !Match->ValueCell)
		{
			return true;
		}
		auto* Occ = std::get_if<FDynamicArrayHandle>(&Match->ValueCell->Value);
		const std::size_t Count = Occ && *Occ ? (*Occ)->ElementCount() : 0u;
		if (Count == 0u)
		{
			ReportError("invalid multiset occurrence storage", Location);
			return false;
		}
		if (Count > 1u)
		{
			if ((*Occ)->HasScalarElements())
			{
				(void)(*Occ)->EraseScalarAt(Count - 1u);
			}
			else
			{
				(*Occ)->Elements.pop_back();
			}
			OutRemoved = true;
			return true;
		}
		auto& Storage = *Map.StructEntries;
		if (auto BucketIt = Storage.Buckets.find(Match->Hash); BucketIt != Storage.Buckets.end())
		{
			auto& Vec = BucketIt->second;
			Vec.erase(std::remove(Vec.begin(), Vec.end(), Match), Vec.end());
			if (Vec.empty()) Storage.Buckets.erase(BucketIt);
		}
		--Storage.Count;
		FValue RemovedVal = std::move(Match->ValueCell->Value);
		Match->ValueCell.reset();
		OutRemoved = true;
		return ReleaseValue(RemovedVal, Location);
	}

	bool VeroScriptVm::StructOrderedMapFind(
	    FOrderedMap& Map,
	    const FObjectHandle& InKey,
	    std::shared_ptr<FScriptStructMapEntry>& OutEntry,
	    const FSourceLocation& Location)
	{
		return FindStructKeyEntryShared(
		    Map.StructEntries,
		    InKey,
		    OutEntry,
		    [&](const FObjectHandle& Key, std::uint16_t& TypeIndex) {
			    return ScriptStructKeyMatchesType(Key, Map.KeyTypeName, TypeIndex);
		    },
		    [&]() { ReportError("invalid struct key for ordered_map", Location); },
		    [&]() {
			    ReportError("reentrant access to struct-keyed ordered_map during key hash/equality evaluation", Location);
		    },
		    [&](const FObjectHandle& Key, const std::uint16_t TypeIndex, std::uint64_t& OutHash) {
			    return EvaluateStructKeyHash(Key, TypeIndex, OutHash, Location);
		    },
		    [&](const FObjectHandle& Left, const FObjectHandle& Right, const std::uint16_t TypeIndex, bool& bEqual) {
			    return EvaluateStructKeyEquals(Left, Right, TypeIndex, bEqual, Location);
		    });
	}

	bool VeroScriptVm::StructOrderedMapSet(
	    FOrderedMap& Map,
	    const FObjectHandle& InKey,
	    const FValue& InValue,
	    const bool bCloneValue,
	    const FSourceLocation& Location)
	{
		const FObjectHandle Key = InKey;
		const FValue Value = InValue;
		std::uint16_t TypeIndex = 0;
		if (!ScriptStructKeyMatchesType(Key, Map.KeyTypeName, TypeIndex))
		{
			ReportError("invalid struct key for ordered_map", Location);
			return false;
		}
		auto& Storage = Map.StructEntries.emplace();
		if (Storage.ActiveKeyProtocolDepth > 0)
		{
			ReportError("reentrant access to struct-keyed ordered_map during key hash/equality evaluation", Location);
			return false;
		}
		std::shared_ptr<FScriptStructMapEntry> Existing;
		std::uint64_t Hash = 0;
		std::optional<FStructKeyReentrancyGuard> Guard;
		Guard.emplace(Storage.ActiveKeyProtocolDepth);
		if (!EvaluateStructKeyHash(Key, TypeIndex, Hash, Location))
		{
			return false;
		}
		if (const auto BucketIt = Storage.Buckets.find(Hash); BucketIt != Storage.Buckets.end())
		{
			const auto Candidates = BucketIt->second;
			for (const auto& Entry : Candidates)
			{
				if (!Entry || !Entry->Key) continue;
				bool bEqual = false;
				if (!EvaluateStructKeyEquals(Entry->Key, Key, TypeIndex, bEqual, Location))
				{
					return false;
				}
				if (bEqual)
				{
					Existing = Entry;
					break;
				}
			}
		}

		FValue PreparedValue;
		if (bCloneValue)
		{
			if (!CopyLanguageValue(Value, PreparedValue, Location, false, Map.ValueTypeName))
			{
				return false;
			}
		}
		else
		{
			PreparedValue = Value;
		}

		if (Existing && Existing->ValueCell)
		{
			FValue Previous = std::move(Existing->ValueCell->Value);
			Existing->ValueCell->Value = std::move(PreparedValue);
			Guard.reset();
			return ReleaseValue(Previous, Location);
		}

		FValue KeySnapshotVal;
		if (!CopyLanguageValue(FValue{Key}, KeySnapshotVal, Location, false, Map.KeyTypeName))
		{
			Guard.reset();
			(void)ReleaseValue(PreparedValue, Location);
			return false;
		}
		auto* SnapshotHandle = std::get_if<FObjectHandle>(&KeySnapshotVal);
		if (!SnapshotHandle || !*SnapshotHandle)
		{
			Guard.reset();
			(void)ReleaseValue(PreparedValue, Location);
			ReportError("failed to snapshot struct key", Location);
			return false;
		}
		auto Entry = std::make_shared<FScriptStructMapEntry>();
		Entry->Key = std::move(*SnapshotHandle);
		Entry->Hash = Hash;
		Entry->ValueCell = std::make_shared<FStructMapValueCell>();
		Entry->ValueCell->Value = std::move(PreparedValue);
		Storage.Buckets[Hash].push_back(Entry);
		Storage.Order.push_back(std::move(Entry));
		++Storage.Count;
		return true;
	}

	bool VeroScriptVm::StructOrderedMapRemove(
	    FOrderedMap& Map,
	    const FObjectHandle& InKey,
	    bool& OutRemoved,
	    const FSourceLocation& Location)
	{
		const FObjectHandle Key = InKey;
		OutRemoved = false;
		std::uint16_t TypeIndex = 0;
		if (!ScriptStructKeyMatchesType(Key, Map.KeyTypeName, TypeIndex))
		{
			ReportError("invalid struct key for ordered_map", Location);
			return false;
		}
		auto& Storage = Map.StructEntries.emplace();
		if (Storage.ActiveKeyProtocolDepth > 0)
		{
			ReportError("reentrant access to struct-keyed ordered_map during key hash/equality evaluation", Location);
			return false;
		}
		std::uint64_t Hash = 0;
		std::shared_ptr<FScriptStructMapEntry> Match;
		{
			FStructKeyReentrancyGuard Guard(Storage.ActiveKeyProtocolDepth);
			if (!EvaluateStructKeyHash(Key, TypeIndex, Hash, Location))
			{
				return false;
			}
			const auto BucketIt = Storage.Buckets.find(Hash);
			if (BucketIt == Storage.Buckets.end())
			{
				return true;
			}
			const auto Candidates = BucketIt->second;
			for (const auto& Entry : Candidates)
			{
				if (!Entry || !Entry->Key) continue;
				bool bEqual = false;
				if (!EvaluateStructKeyEquals(Entry->Key, Key, TypeIndex, bEqual, Location))
				{
					return false;
				}
				if (bEqual)
				{
					Match = Entry;
					break;
				}
			}
		}
		if (!Match)
		{
			return true;
		}
		if (auto BucketIt = Storage.Buckets.find(Hash); BucketIt != Storage.Buckets.end())
		{
			auto& Vec = BucketIt->second;
			Vec.erase(std::remove(Vec.begin(), Vec.end(), Match), Vec.end());
			if (Vec.empty()) Storage.Buckets.erase(BucketIt);
		}
		Storage.Order.erase(std::remove(Storage.Order.begin(), Storage.Order.end(), Match), Storage.Order.end());
		--Storage.Count;
		FValue RemovedVal = std::int32_t{0};
		if (Match->ValueCell)
		{
			RemovedVal = std::move(Match->ValueCell->Value);
			Match->ValueCell.reset();
		}
		OutRemoved = true;
		return ReleaseValue(RemovedVal, Location);
	}

	bool VeroScriptVm::StructOrderedMapAddMulti(
	    FOrderedMap& Map,
	    const FObjectHandle& InKey,
	    const FValue& InElementValue,
	    const bool bMultiSet,
	    const FSourceLocation& Location)
	{
		const FObjectHandle Key = InKey;
		const FValue ElementValue = InElementValue;
		std::uint16_t TypeIndex = 0;
		if (!ScriptStructKeyMatchesType(Key, Map.KeyTypeName, TypeIndex))
		{
			ReportError(bMultiSet ? "ordered_multiset element type mismatch" : "invalid struct key for ordered_multimap", Location);
			return false;
		}
		auto& Storage = Map.StructEntries.emplace();
		if (Storage.ActiveKeyProtocolDepth > 0)
		{
			ReportError("reentrant access to struct-keyed container during key hash/equality evaluation", Location);
			return false;
		}
		std::uint64_t Hash = 0;
		std::shared_ptr<FScriptStructMapEntry> Match;
		FStructKeyReentrancyGuard Guard(Storage.ActiveKeyProtocolDepth);
		if (!EvaluateStructKeyHash(Key, TypeIndex, Hash, Location))
		{
			return false;
		}
		if (const auto BucketIt = Storage.Buckets.find(Hash); BucketIt != Storage.Buckets.end())
		{
			const auto Candidates = BucketIt->second;
			for (const auto& Entry : Candidates)
			{
				if (!Entry || !Entry->Key) continue;
				bool bEqual = false;
				if (!EvaluateStructKeyEquals(Entry->Key, Key, TypeIndex, bEqual, Location))
				{
					return false;
				}
				if (bEqual)
				{
					Match = Entry;
					break;
				}
			}
		}
		if (Match && Match->ValueCell)
		{
			auto* Arr = std::get_if<FDynamicArrayHandle>(&Match->ValueCell->Value);
			if (!Arr || !*Arr)
			{
				ReportError("invalid ordered multi-container value storage", Location);
				return false;
			}
			return AppendDynamicArrayValue(**Arr, ElementValue, Location);
		}
		FValue KeySnapshotVal;
		if (!CopyLanguageValue(FValue{Key}, KeySnapshotVal, Location, false, Map.KeyTypeName))
		{
			return false;
		}
		auto* SnapshotHandle = std::get_if<FObjectHandle>(&KeySnapshotVal);
		if (!SnapshotHandle || !*SnapshotHandle)
		{
			ReportError("failed to snapshot struct key", Location);
			return false;
		}
		FDynamicArrayHandle Arr = CreateDynamicArray(bMultiSet ? "array<bool>" : Map.ValueTypeName, Location);
		if (!Arr || !AppendDynamicArrayValue(*Arr, ElementValue, Location))
		{
			return false;
		}
		auto Entry = std::make_shared<FScriptStructMapEntry>();
		Entry->Key = std::move(*SnapshotHandle);
		Entry->Hash = Hash;
		Entry->ValueCell = std::make_shared<FStructMapValueCell>();
		Entry->ValueCell->Value = FValue(std::move(Arr));
		Storage.Buckets[Hash].push_back(Entry);
		Storage.Order.push_back(std::move(Entry));
		++Storage.Count;
		return true;
	}

	bool VeroScriptVm::StructOrderedMapRemoveMultiSetOne(
	    FOrderedMap& Map,
	    const FObjectHandle& Key,
	    bool& OutRemoved,
	    const FSourceLocation& Location)
	{
		OutRemoved = false;
		std::shared_ptr<FScriptStructMapEntry> Match;
		if (!StructOrderedMapFind(Map, Key, Match, Location))
		{
			return false;
		}
		if (!Match || !Match->ValueCell)
		{
			return true;
		}
		auto* Occ = std::get_if<FDynamicArrayHandle>(&Match->ValueCell->Value);
		const std::size_t Count = Occ && *Occ ? (*Occ)->ElementCount() : 0u;
		if (Count == 0u)
		{
			ReportError("invalid ordered_multiset occurrence storage", Location);
			return false;
		}
		if (Count > 1u)
		{
			if ((*Occ)->HasScalarElements())
			{
				(void)(*Occ)->EraseScalarAt(Count - 1u);
			}
			else
			{
				(*Occ)->Elements.pop_back();
			}
			OutRemoved = true;
			return true;
		}
		auto& Storage = *Map.StructEntries;
		if (auto BucketIt = Storage.Buckets.find(Match->Hash); BucketIt != Storage.Buckets.end())
		{
			auto& Vec = BucketIt->second;
			Vec.erase(std::remove(Vec.begin(), Vec.end(), Match), Vec.end());
			if (Vec.empty()) Storage.Buckets.erase(BucketIt);
		}
		Storage.Order.erase(std::remove(Storage.Order.begin(), Storage.Order.end(), Match), Storage.Order.end());
		--Storage.Count;
		FValue RemovedVal = std::move(Match->ValueCell->Value);
		Match->ValueCell.reset();
		OutRemoved = true;
		return ReleaseValue(RemovedVal, Location);
	}

	bool VeroScriptVm::StructSetHas(
	    FSet& Set,
	    const FObjectHandle& InKey,
	    bool& OutHas,
	    const FSourceLocation& Location)
	{
		const FObjectHandle Key = InKey;
		OutHas = false;
		std::uint16_t TypeIndex = 0;
		if (!ScriptStructKeyMatchesType(Key, Set.ElementTypeName, TypeIndex))
		{
			ReportError("invalid struct element for set", Location);
			return false;
		}
		auto& Storage = Set.StructElements.emplace();
		if (Storage.ActiveKeyProtocolDepth > 0)
		{
			ReportError("reentrant access to struct-keyed set during key hash/equality evaluation", Location);
			return false;
		}
		FStructKeyReentrancyGuard Guard(Storage.ActiveKeyProtocolDepth);
		std::uint64_t Hash = 0;
		if (!EvaluateStructKeyHash(Key, TypeIndex, Hash, Location))
		{
			return false;
		}
		const auto BucketIt = Storage.Buckets.find(Hash);
		if (BucketIt == Storage.Buckets.end())
		{
			return true;
		}
		const auto Candidates = BucketIt->second;
		for (const auto& StoredKey : Candidates)
		{
			if (!StoredKey) continue;
			bool bEqual = false;
			if (!EvaluateStructKeyEquals(StoredKey, Key, TypeIndex, bEqual, Location))
			{
				return false;
			}
			if (bEqual)
			{
				OutHas = true;
				return true;
			}
		}
		return true;
	}

	bool VeroScriptVm::StructSetAdd(
	    FSet& Set,
	    const FObjectHandle& InKey,
	    const FSourceLocation& Location)
	{
		const FObjectHandle Key = InKey;
		std::uint16_t TypeIndex = 0;
		if (!ScriptStructKeyMatchesType(Key, Set.ElementTypeName, TypeIndex))
		{
			ReportError("invalid struct element for set", Location);
			return false;
		}
		auto& Storage = Set.StructElements.emplace();
		if (Storage.ActiveKeyProtocolDepth > 0)
		{
			ReportError("reentrant access to struct-keyed set during key hash/equality evaluation", Location);
			return false;
		}
		std::uint64_t Hash = 0;
		bool bFound = false;
		{
			FStructKeyReentrancyGuard Guard(Storage.ActiveKeyProtocolDepth);
			if (!EvaluateStructKeyHash(Key, TypeIndex, Hash, Location))
			{
				return false;
			}
			if (const auto BucketIt = Storage.Buckets.find(Hash); BucketIt != Storage.Buckets.end())
			{
				const auto Candidates = BucketIt->second;
				for (const auto& StoredKey : Candidates)
				{
					if (!StoredKey) continue;
					bool bEqual = false;
					if (!EvaluateStructKeyEquals(StoredKey, Key, TypeIndex, bEqual, Location))
					{
						return false;
					}
					if (bEqual)
					{
						bFound = true;
						break;
					}
				}
			}
		}
		if (bFound)
		{
			return true;
		}
		FValue KeySnapshotVal;
		if (!CopyLanguageValue(FValue{Key}, KeySnapshotVal, Location, false, Set.ElementTypeName))
		{
			return false;
		}
		auto* SnapshotHandle = std::get_if<FObjectHandle>(&KeySnapshotVal);
		if (!SnapshotHandle || !*SnapshotHandle)
		{
			ReportError("failed to snapshot struct set element", Location);
			return false;
		}
		Storage.Buckets[Hash].push_back(std::move(*SnapshotHandle));
		++Storage.Count;
		return true;
	}

	bool VeroScriptVm::StructSetRemove(
	    FSet& Set,
	    const FObjectHandle& InKey,
	    bool& OutRemoved,
	    const FSourceLocation& Location)
	{
		const FObjectHandle Key = InKey;
		OutRemoved = false;
		std::uint16_t TypeIndex = 0;
		if (!ScriptStructKeyMatchesType(Key, Set.ElementTypeName, TypeIndex))
		{
			ReportError("invalid struct element for set", Location);
			return false;
		}
		auto& Storage = Set.StructElements.emplace();
		if (Storage.ActiveKeyProtocolDepth > 0)
		{
			ReportError("reentrant access to struct-keyed set during key hash/equality evaluation", Location);
			return false;
		}
		std::uint64_t Hash = 0;
		FObjectHandle Match;
		{
			FStructKeyReentrancyGuard Guard(Storage.ActiveKeyProtocolDepth);
			if (!EvaluateStructKeyHash(Key, TypeIndex, Hash, Location))
			{
				return false;
			}
			const auto BucketIt = Storage.Buckets.find(Hash);
			if (BucketIt == Storage.Buckets.end())
			{
				return true;
			}
			const auto Candidates = BucketIt->second;
			for (const auto& StoredKey : Candidates)
			{
				if (!StoredKey) continue;
				bool bEqual = false;
				if (!EvaluateStructKeyEquals(StoredKey, Key, TypeIndex, bEqual, Location))
				{
					return false;
				}
				if (bEqual)
				{
					Match = StoredKey;
					break;
				}
			}
		}
		if (!Match)
		{
			return true;
		}
		if (auto BucketIt = Storage.Buckets.find(Hash); BucketIt != Storage.Buckets.end())
		{
			auto& Vec = BucketIt->second;
			const auto It = std::find(Vec.begin(), Vec.end(), Match);
			if (It != Vec.end())
			{
				Vec.erase(It);
			}
			if (Vec.empty()) Storage.Buckets.erase(BucketIt);
		}
		--Storage.Count;
		OutRemoved = true;
		return true;
	}
} // namespace VeroScript
