// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompiler.h"
#include "VeroScriptBytecodeRemap.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace VeroScript
{
	namespace
	{
		inline void LayoutHashU64(std::uint64_t& H, const std::uint64_t V)
		{
			H ^= V;
			H *= 1099511628211ull;
		}

		inline void LayoutHashStr(std::uint64_t& H, const std::string_view S)
		{
			LayoutHashU64(H, S.size());
			for (const unsigned char C : S)
			{
				H ^= C;
				H *= 1099511628211ull;
			}
		}

		inline void LayoutHashConst(std::uint64_t& H, const FBytecodeConstant& C)
		{
			LayoutHashU64(H, static_cast<std::uint64_t>(C.Kind));
			LayoutHashU64(H, static_cast<std::uint64_t>(C.I64));
			LayoutHashU64(H, C.U64);
			std::uint64_t Bits = 0;
			std::memcpy(&Bits, &C.F64, sizeof(Bits));
			LayoutHashU64(H, Bits);
			LayoutHashU64(H, C.Bool ? 1u : 0u);
		}

		inline void LayoutHashField(std::uint64_t& H, const FBytecodeFieldDesc& Field)
		{
			LayoutHashStr(H, Field.Name);
			LayoutHashStr(H, Field.TypeName);
			LayoutHashU64(H, Field.bIsConst ? 1u : 0u);
			LayoutHashU64(H, Field.bHasDefault ? 1u : 0u);
			if (Field.bHasDefault)
			{
				LayoutHashConst(H, Field.DefaultValue);
			}
		}

		std::uint64_t ComputeInterfaceLayoutHash(
		    const FBytecodeModule& Module,
		    const std::uint16_t InterfaceIndex,
		    std::vector<std::uint8_t>& VisitState)
		{
			std::uint64_t H = 14695981039346656037ull;
			if (InterfaceIndex >= Module.Interfaces.size())
			{
				LayoutHashStr(H, "missing_iface");
				LayoutHashU64(H, InterfaceIndex);
				return H;
			}
			if (VisitState[InterfaceIndex] == 1)
			{
				LayoutHashStr(H, "cycle_iface");
				LayoutHashU64(H, InterfaceIndex);
				return H;
			}
			VisitState[InterfaceIndex] = 1;
			const auto& Iface = Module.Interfaces[InterfaceIndex];
			LayoutHashStr(H, Iface.Name);
			LayoutHashU64(H, Iface.Fields.size());
			for (const auto& Field : Iface.Fields)
			{
				LayoutHashField(H, Field);
			}
			LayoutHashU64(H, Iface.BaseInterfaceIndices.size());
			for (const std::uint16_t BaseIfaceIdx : Iface.BaseInterfaceIndices)
			{
				LayoutHashU64(H, ComputeInterfaceLayoutHash(Module, BaseIfaceIdx, VisitState));
			}
			VisitState[InterfaceIndex] = 0;
			return H;
		}

		std::uint64_t ComputeTypeOwnLayoutHash(
		    const FBytecodeModule& Module,
		    const std::uint16_t TypeIndex,
		    const std::vector<std::size_t>* const KnownVirtualMethodIndices)
		{
			const auto& Type = Module.Types[TypeIndex];
			std::uint64_t H = 14695981039346656037ull;
			LayoutHashStr(H, Type.Name);
			LayoutHashU64(H, static_cast<std::uint64_t>(Type.Kind));
			LayoutHashU64(H, Type.bIsStatic ? 1u : 0u);
			LayoutHashU64(H, Type.bIsAbstract ? 1u : 0u);
			LayoutHashStr(H, Type.HostBaseTypeName);
			LayoutHashU64(H, Type.OwnFieldStartIndex);
			LayoutHashU64(H, Type.Fields.size());
			for (const auto& Field : Type.Fields)
			{
				LayoutHashField(H, Field);
			}
			LayoutHashU64(H, Type.BaseTypeIndices.size());
			for (const std::uint16_t BaseIdx : Type.BaseTypeIndices)
			{
				if (BaseIdx < Module.Types.size())
				{
					LayoutHashStr(H, Module.Types[BaseIdx].Name);
				}
				else
				{
					LayoutHashStr(H, "");
				}
			}
			LayoutHashU64(H, Type.ImplementedInterfaceIndices.size());
			if (!Type.ImplementedInterfaceIndices.empty())
			{
				std::vector<std::uint8_t> IfaceVisit(Module.Interfaces.size(), 0u);
				for (const std::uint16_t IfaceIdx : Type.ImplementedInterfaceIndices)
				{
					LayoutHashU64(H, ComputeInterfaceLayoutHash(Module, IfaceIdx, IfaceVisit));
				}
			}
			// Virtual methods define vtable layout in declaration/emission order;
			// non-virtual methods and closures do NOT affect type layout.
			if (KnownVirtualMethodIndices != nullptr)
			{
				for (const std::size_t Fi : *KnownVirtualMethodIndices)
				{
					if (Fi >= Module.Functions.size())
					{
						continue;
					}
					const auto& Fn = Module.Functions[Fi];
					if (!Fn.bIsMethod || !Fn.bIsVirtual || Fn.OwnerTypeIndex != TypeIndex)
					{
						continue;
					}
					LayoutHashStr(H, "vm");
					LayoutHashStr(H, Fn.Name);
					LayoutHashStr(H, Fn.ClosureTypeName);
					LayoutHashU64(H, Fn.bIsConstMethod ? 1u : 0u);
				}
			}
			else
			{
				for (const auto& Fn : Module.Functions)
				{
					if (!Fn.bIsMethod || !Fn.bIsVirtual || Fn.OwnerTypeIndex != TypeIndex)
					{
						continue;
					}
					LayoutHashStr(H, "vm");
					LayoutHashStr(H, Fn.Name);
					LayoutHashStr(H, Fn.ClosureTypeName);
					LayoutHashU64(H, Fn.bIsConstMethod ? 1u : 0u);
				}
			}
			return H;
		}

		std::uint64_t ComputeEffectiveTypeHashUncached(
		    const FBytecodeModule& Module,
		    const std::uint16_t TypeIndex,
		    std::vector<std::uint8_t>& VisitState,
		    std::unordered_map<std::uint16_t, std::uint64_t>& Memo)
		{
			if (const auto It = Memo.find(TypeIndex); It != Memo.end())
			{
				return It->second;
			}
			std::uint64_t H = ComputeTypeOwnLayoutHash(Module, TypeIndex, nullptr);
			const auto& Type = Module.Types[TypeIndex];
			LayoutHashStr(H, "bases");
			LayoutHashU64(H, Type.BaseTypeIndices.size());
			VisitState[TypeIndex] = 1;
			for (const std::uint16_t BaseIdx : Type.BaseTypeIndices)
			{
				if (BaseIdx < Module.Types.size())
				{
					if (VisitState[BaseIdx] == 1)
					{
						LayoutHashStr(H, "cycle_base");
						LayoutHashU64(H, BaseIdx);
					}
					else
					{
						LayoutHashU64(H, ComputeEffectiveTypeHashUncached(Module, BaseIdx, VisitState, Memo));
					}
				}
				else
				{
					LayoutHashStr(H, "missing_base");
					LayoutHashU64(H, BaseIdx);
				}
			}
			VisitState[TypeIndex] = 0;
			Memo.emplace(TypeIndex, H);
			return H;
		}

		void RemoveEdge(std::vector<std::uint16_t>& List, const std::uint16_t Value)
		{
			List.erase(std::remove(List.begin(), List.end(), Value), List.end());
		}

		void AddUniqueEdge(std::vector<std::uint16_t>& List, const std::uint16_t Value)
		{
			if (std::find(List.begin(), List.end(), Value) == List.end())
			{
				List.push_back(Value);
			}
		}
	} // namespace

	struct VeroScriptCompiler::FLayoutFingerprintIndex
	{
		mutable std::mutex Mutex;
		const FBytecodeModule* IndexedModule = nullptr;
		std::size_t IndexedTypeCount = 0;
		std::size_t IndexedFunctionCount = 0;
		std::size_t IndexedInterfaceCount = 0;
		std::uint64_t IndexedLayoutGeneration = 0;
		bool bForceFullRebuild = true;
		std::atomic<bool> bSyncedSnapshotReady{false};
		std::atomic<std::size_t> AtomicCacheHits{0};

		std::unordered_map<std::string, std::uint16_t> ExactTypeIndexByName;
		std::vector<std::vector<std::size_t>> VirtualMethodsByOwner;
		std::vector<std::vector<std::uint16_t>> DerivedTypesByBase;
		std::vector<std::vector<std::uint16_t>> TypesByInterface;
		std::vector<std::vector<std::uint16_t>> DerivedInterfacesByBase;
		std::vector<std::vector<std::uint16_t>> CachedBaseTypeIndices;
		std::vector<std::vector<std::uint16_t>> CachedImplementedInterfaces;
		std::vector<std::uint64_t> TypeOwnLayoutFingerprints;
		std::vector<std::uint64_t> TypeLayoutFingerprints;

		std::vector<std::uint16_t> PendingDirtyTypes;
		std::vector<std::uint16_t> PendingDirtyInterfaces;

		void RebuildAllLocked(
		    const FBytecodeModule& Mod,
		    const std::uint64_t CurrentGen,
		    FLayoutAndMethodIndexStats& Stats)
		{
			++Stats.LayoutFullRebuilds;
			const std::size_t TypeCount = Mod.Types.size();
			const std::size_t IfaceCount = Mod.Interfaces.size();

			ExactTypeIndexByName.clear();
			ExactTypeIndexByName.reserve(TypeCount);
			VirtualMethodsByOwner.assign(TypeCount, {});
			DerivedTypesByBase.assign(TypeCount, {});
			TypesByInterface.assign(IfaceCount, {});
			DerivedInterfacesByBase.assign(IfaceCount, {});
			CachedBaseTypeIndices.resize(TypeCount);
			CachedImplementedInterfaces.resize(TypeCount);
			TypeOwnLayoutFingerprints.assign(TypeCount, 0u);
			TypeLayoutFingerprints.assign(TypeCount, 0u);
			PendingDirtyTypes.clear();
			PendingDirtyInterfaces.clear();

			for (std::size_t IfaceIdx = 0; IfaceIdx < IfaceCount; ++IfaceIdx)
			{
				for (const std::uint16_t BaseIfaceIdx : Mod.Interfaces[IfaceIdx].BaseInterfaceIndices)
				{
					if (BaseIfaceIdx < IfaceCount)
					{
						AddUniqueEdge(DerivedInterfacesByBase[BaseIfaceIdx], static_cast<std::uint16_t>(IfaceIdx));
					}
				}
			}

			for (std::size_t TypeIdx = 0; TypeIdx < TypeCount; ++TypeIdx)
			{
				const auto& Type = Mod.Types[TypeIdx];
				ExactTypeIndexByName.emplace(Type.Name, static_cast<std::uint16_t>(TypeIdx));
				CachedBaseTypeIndices[TypeIdx] = Type.BaseTypeIndices;
				CachedImplementedInterfaces[TypeIdx] = Type.ImplementedInterfaceIndices;
				for (const std::uint16_t BaseIdx : Type.BaseTypeIndices)
				{
					if (BaseIdx < TypeCount)
					{
						AddUniqueEdge(DerivedTypesByBase[BaseIdx], static_cast<std::uint16_t>(TypeIdx));
					}
				}
				for (const std::uint16_t IfaceIdx : Type.ImplementedInterfaceIndices)
				{
					if (IfaceIdx < IfaceCount)
					{
						AddUniqueEdge(TypesByInterface[IfaceIdx], static_cast<std::uint16_t>(TypeIdx));
					}
				}
			}

			for (std::size_t Fi = 0; Fi < Mod.Functions.size(); ++Fi)
			{
				const auto& Fn = Mod.Functions[Fi];
				if (Fn.bIsMethod && Fn.bIsVirtual && Fn.OwnerTypeIndex < TypeCount)
				{
					VirtualMethodsByOwner[Fn.OwnerTypeIndex].push_back(Fi);
				}
			}

			for (std::size_t TypeIdx = 0; TypeIdx < TypeCount; ++TypeIdx)
			{
				TypeOwnLayoutFingerprints[TypeIdx] =
				    ComputeTypeOwnLayoutHash(Mod, static_cast<std::uint16_t>(TypeIdx), &VirtualMethodsByOwner[TypeIdx]);
			}

			std::vector<std::uint8_t> State(TypeCount, 0u); // 0=unvisited, 1=visiting, 2=done
			const auto ResolveEffective = [&](auto&& Self, const std::uint16_t TypeIdx) -> std::uint64_t
			{
				if (State[TypeIdx] == 2)
				{
					return TypeLayoutFingerprints[TypeIdx];
				}
				std::uint64_t H = TypeOwnLayoutFingerprints[TypeIdx];
				const auto& Type = Mod.Types[TypeIdx];
				LayoutHashStr(H, "bases");
				LayoutHashU64(H, Type.BaseTypeIndices.size());
				State[TypeIdx] = 1;
				for (const std::uint16_t BaseIdx : Type.BaseTypeIndices)
				{
					if (BaseIdx < TypeCount)
					{
						if (State[BaseIdx] == 1)
						{
							LayoutHashStr(H, "cycle_base");
							LayoutHashU64(H, BaseIdx);
						}
						else
						{
							LayoutHashU64(H, Self(Self, BaseIdx));
						}
					}
					else
					{
						LayoutHashStr(H, "missing_base");
						LayoutHashU64(H, BaseIdx);
					}
				}
				State[TypeIdx] = 2;
				TypeLayoutFingerprints[TypeIdx] = H;
				return H;
			};

			for (std::size_t TypeIdx = 0; TypeIdx < TypeCount; ++TypeIdx)
			{
				if (State[TypeIdx] == 0)
				{
					ResolveEffective(ResolveEffective, static_cast<std::uint16_t>(TypeIdx));
				}
			}

			IndexedModule = &Mod;
			IndexedTypeCount = TypeCount;
			IndexedFunctionCount = Mod.Functions.size();
			IndexedInterfaceCount = IfaceCount;
			IndexedLayoutGeneration = CurrentGen;
			bForceFullRebuild = false;
			bSyncedSnapshotReady.store(true, std::memory_order_release);
		}

		void SyncLocked(
		    const FBytecodeModule& Mod,
		    const std::uint64_t CurrentGen,
		    FLayoutAndMethodIndexStats& Stats)
		{
			const bool bModuleChanged = (IndexedModule != &Mod);
			const bool bShrank = !bModuleChanged &&
			    (Mod.Types.size() < IndexedTypeCount ||
			     Mod.Functions.size() < IndexedFunctionCount ||
			     Mod.Interfaces.size() < IndexedInterfaceCount);
			const bool bUntrackedGenBump = !bModuleChanged &&
			    (IndexedLayoutGeneration != CurrentGen) &&
			    PendingDirtyTypes.empty() &&
			    PendingDirtyInterfaces.empty();

			if (bModuleChanged || bForceFullRebuild || bShrank || bUntrackedGenBump)
			{
				if (bShrank)
				{
					++Stats.LayoutShrinkRebuilds;
				}
				if (bUntrackedGenBump || (bForceFullRebuild && !bModuleChanged && !bShrank))
				{
					++Stats.LayoutGenerationInvalidations;
				}
				RebuildAllLocked(Mod, CurrentGen, Stats);
				return;
			}

			const bool bHasAppendedTypes = Mod.Types.size() > IndexedTypeCount;
			const bool bHasAppendedFunctions = Mod.Functions.size() > IndexedFunctionCount;
			const bool bHasAppendedInterfaces = Mod.Interfaces.size() > IndexedInterfaceCount;
			const bool bHasDirty = !PendingDirtyTypes.empty() || !PendingDirtyInterfaces.empty();

			if (!bHasAppendedTypes && !bHasAppendedFunctions && !bHasAppendedInterfaces && !bHasDirty)
			{
				bSyncedSnapshotReady.store(true, std::memory_order_release);
				return;
			}

			++Stats.LayoutIncrementalSyncs;

			std::unordered_set<std::uint16_t> OwnDirtySet;
			std::vector<std::uint16_t> OwnDirtyList;
			const auto MarkOwnDirty = [&](const std::uint16_t TypeIdx)
			{
				if (TypeIdx < Mod.Types.size() && OwnDirtySet.insert(TypeIdx).second)
				{
					OwnDirtyList.push_back(TypeIdx);
				}
			};

			// 1. Tail-appended interfaces.
			if (bHasAppendedInterfaces)
			{
				const std::size_t NewIfaceCount = Mod.Interfaces.size();
				TypesByInterface.resize(NewIfaceCount);
				DerivedInterfacesByBase.resize(NewIfaceCount);
				for (std::size_t IfaceIdx = IndexedInterfaceCount; IfaceIdx < NewIfaceCount; ++IfaceIdx)
				{
					++Stats.LayoutIncrementalInterfaceSlotsScanned;
					for (const std::uint16_t BaseIfaceIdx : Mod.Interfaces[IfaceIdx].BaseInterfaceIndices)
					{
						if (BaseIfaceIdx < NewIfaceCount)
						{
							AddUniqueEdge(DerivedInterfacesByBase[BaseIfaceIdx], static_cast<std::uint16_t>(IfaceIdx));
						}
					}
				}
				IndexedInterfaceCount = NewIfaceCount;
			}

			// 2. Tail-appended types.
			if (bHasAppendedTypes)
			{
				const std::size_t NewTypeCount = Mod.Types.size();
				VirtualMethodsByOwner.resize(NewTypeCount);
				DerivedTypesByBase.resize(NewTypeCount);
				CachedBaseTypeIndices.resize(NewTypeCount);
				CachedImplementedInterfaces.resize(NewTypeCount);
				TypeOwnLayoutFingerprints.resize(NewTypeCount, 0u);
				TypeLayoutFingerprints.resize(NewTypeCount, 0u);
				for (std::size_t TypeIdx = IndexedTypeCount; TypeIdx < NewTypeCount; ++TypeIdx)
				{
					++Stats.LayoutIncrementalTypeSlotsScanned;
					const auto& Type = Mod.Types[TypeIdx];
					ExactTypeIndexByName.emplace(Type.Name, static_cast<std::uint16_t>(TypeIdx));
					CachedBaseTypeIndices[TypeIdx] = Type.BaseTypeIndices;
					CachedImplementedInterfaces[TypeIdx] = Type.ImplementedInterfaceIndices;
					for (const std::uint16_t BaseIdx : Type.BaseTypeIndices)
					{
						if (BaseIdx < NewTypeCount)
						{
							AddUniqueEdge(DerivedTypesByBase[BaseIdx], static_cast<std::uint16_t>(TypeIdx));
						}
					}
					for (const std::uint16_t IfaceIdx : Type.ImplementedInterfaceIndices)
					{
						if (IfaceIdx < TypesByInterface.size())
						{
							AddUniqueEdge(TypesByInterface[IfaceIdx], static_cast<std::uint16_t>(TypeIdx));
						}
					}
					MarkOwnDirty(static_cast<std::uint16_t>(TypeIdx));
				}
				IndexedTypeCount = NewTypeCount;
			}

			// 3. Tail-appended functions: scan ONLY [IndexedFunctionCount, Mod.Functions.size()).
			// Ordinary non-virtual methods and closures do not invalidate any type layout.
			if (bHasAppendedFunctions)
			{
				for (std::size_t Fi = IndexedFunctionCount; Fi < Mod.Functions.size(); ++Fi)
				{
					++Stats.LayoutIncrementalFunctionSlotsScanned;
					const auto& Fn = Mod.Functions[Fi];
					if (Fn.bIsMethod && Fn.bIsVirtual && Fn.OwnerTypeIndex < Mod.Types.size())
					{
						VirtualMethodsByOwner[Fn.OwnerTypeIndex].push_back(Fi);
						MarkOwnDirty(Fn.OwnerTypeIndex);
					}
				}
				IndexedFunctionCount = Mod.Functions.size();
			}

			// 4. Tracked interface layout mutations (fields / base interfaces / order).
			if (!PendingDirtyInterfaces.empty())
			{
				const std::size_t IfaceCount = Mod.Interfaces.size();
				DerivedInterfacesByBase.assign(IfaceCount, {});
				for (std::size_t IfaceIdx = 0; IfaceIdx < IfaceCount; ++IfaceIdx)
				{
					for (const std::uint16_t BaseIfaceIdx : Mod.Interfaces[IfaceIdx].BaseInterfaceIndices)
					{
						if (BaseIfaceIdx < IfaceCount)
						{
							AddUniqueEdge(DerivedInterfacesByBase[BaseIfaceIdx], static_cast<std::uint16_t>(IfaceIdx));
						}
					}
				}
				std::unordered_set<std::uint16_t> AffectedIfaces;
				std::deque<std::uint16_t> Queue;
				for (const std::uint16_t IfaceIdx : PendingDirtyInterfaces)
				{
					if (IfaceIdx < IfaceCount && AffectedIfaces.insert(IfaceIdx).second)
					{
						Queue.push_back(IfaceIdx);
					}
				}
				while (!Queue.empty())
				{
					const std::uint16_t Cur = Queue.front();
					Queue.pop_front();
					for (const std::uint16_t SubIface : DerivedInterfacesByBase[Cur])
					{
						if (AffectedIfaces.insert(SubIface).second)
						{
							Queue.push_back(SubIface);
						}
					}
				}
				for (const std::uint16_t IfaceIdx : AffectedIfaces)
				{
					if (IfaceIdx < TypesByInterface.size())
					{
						for (const std::uint16_t ImplType : TypesByInterface[IfaceIdx])
						{
							MarkOwnDirty(ImplType);
						}
					}
				}
				PendingDirtyInterfaces.clear();
			}

			// 5. Tracked type layout mutations (fields, base list, interfaces, order, equal-length replacement).
			if (!PendingDirtyTypes.empty())
			{
				for (const std::uint16_t TypeIdx : PendingDirtyTypes)
				{
					if (TypeIdx >= Mod.Types.size())
					{
						continue;
					}
					const auto& Type = Mod.Types[TypeIdx];
					if (Type.BaseTypeIndices != CachedBaseTypeIndices[TypeIdx])
					{
						for (const std::uint16_t OldBase : CachedBaseTypeIndices[TypeIdx])
						{
							if (OldBase < DerivedTypesByBase.size())
							{
								RemoveEdge(DerivedTypesByBase[OldBase], TypeIdx);
							}
						}
						CachedBaseTypeIndices[TypeIdx] = Type.BaseTypeIndices;
						for (const std::uint16_t NewBase : Type.BaseTypeIndices)
						{
							if (NewBase < DerivedTypesByBase.size())
							{
								AddUniqueEdge(DerivedTypesByBase[NewBase], TypeIdx);
							}
						}
					}
					if (Type.ImplementedInterfaceIndices != CachedImplementedInterfaces[TypeIdx])
					{
						for (const std::uint16_t OldIface : CachedImplementedInterfaces[TypeIdx])
						{
							if (OldIface < TypesByInterface.size())
							{
								RemoveEdge(TypesByInterface[OldIface], TypeIdx);
							}
						}
						CachedImplementedInterfaces[TypeIdx] = Type.ImplementedInterfaceIndices;
						for (const std::uint16_t NewIface : Type.ImplementedInterfaceIndices)
						{
							if (NewIface < TypesByInterface.size())
							{
								AddUniqueEdge(TypesByInterface[NewIface], TypeIdx);
							}
						}
					}
					MarkOwnDirty(TypeIdx);
				}
				PendingDirtyTypes.clear();
			}

			// 6. Recompute own hashes for dirty owners and propagate to all affected derived types.
			if (!OwnDirtyList.empty())
			{
				for (const std::uint16_t TypeIdx : OwnDirtyList)
				{
					TypeOwnLayoutFingerprints[TypeIdx] =
					    ComputeTypeOwnLayoutHash(Mod, TypeIdx, &VirtualMethodsByOwner[TypeIdx]);
					++Stats.LayoutDirtyTypesRecomputed;
				}

				std::unordered_set<std::uint16_t> AffectedTypes(OwnDirtySet.begin(), OwnDirtySet.end());
				std::deque<std::uint16_t> Queue(OwnDirtyList.begin(), OwnDirtyList.end());
				while (!Queue.empty())
				{
					const std::uint16_t Cur = Queue.front();
					Queue.pop_front();
					for (const std::uint16_t DerivedIdx : DerivedTypesByBase[Cur])
					{
						if (DerivedIdx < Mod.Types.size() && AffectedTypes.insert(DerivedIdx).second)
						{
							++Stats.LayoutDerivedTypesPropagated;
							Queue.push_back(DerivedIdx);
						}
					}
				}

				std::unordered_map<std::uint16_t, std::uint8_t> VisitState;
				VisitState.reserve(AffectedTypes.size());
				const auto ResolveAffected = [&](auto&& Self, const std::uint16_t TypeIdx) -> std::uint64_t
				{
					if (AffectedTypes.find(TypeIdx) == AffectedTypes.end())
					{
						return TypeLayoutFingerprints[TypeIdx];
					}
					auto& St = VisitState[TypeIdx];
					if (St == 2)
					{
						return TypeLayoutFingerprints[TypeIdx];
					}
					std::uint64_t H = TypeOwnLayoutFingerprints[TypeIdx];
					const auto& Type = Mod.Types[TypeIdx];
					LayoutHashStr(H, "bases");
					LayoutHashU64(H, Type.BaseTypeIndices.size());
					St = 1;
					for (const std::uint16_t BaseIdx : Type.BaseTypeIndices)
					{
						if (BaseIdx < Mod.Types.size())
						{
							const auto BaseIt = VisitState.find(BaseIdx);
							if (BaseIt != VisitState.end() && BaseIt->second == 1)
							{
								LayoutHashStr(H, "cycle_base");
								LayoutHashU64(H, BaseIdx);
							}
							else
							{
								LayoutHashU64(H, Self(Self, BaseIdx));
							}
						}
						else
						{
							LayoutHashStr(H, "missing_base");
							LayoutHashU64(H, BaseIdx);
						}
					}
					St = 2;
					TypeLayoutFingerprints[TypeIdx] = H;
					return H;
				};

				for (const std::uint16_t TypeIdx : AffectedTypes)
				{
					ResolveAffected(ResolveAffected, TypeIdx);
				}
			}

			IndexedLayoutGeneration = CurrentGen;
			bSyncedSnapshotReady.store(true, std::memory_order_release);
		}
	};

	std::uint64_t VeroScriptCompiler::ComputeTypeLayoutFingerprintUncached(const std::uint16_t TypeIndex) const
	{
		if (!Module || TypeIndex >= Module->Types.size())
		{
			return 0;
		}
		std::vector<std::uint8_t> VisitState(Module->Types.size(), 0u);
		std::unordered_map<std::uint16_t, std::uint64_t> Memo;
		return ComputeEffectiveTypeHashUncached(*Module, TypeIndex, VisitState, Memo);
	}

	void VeroScriptCompiler::EnsureLayoutFingerprintIndex() const
	{
		if (!bEnableIncrementalLayoutIndex || !Module)
		{
			return;
		}
		if (!LayoutFingerprintIndex)
		{
			LayoutFingerprintIndex = std::make_shared<FLayoutFingerprintIndex>();
		}
		std::lock_guard<std::mutex> Lock(LayoutFingerprintIndex->Mutex);
		LayoutFingerprintIndex->SyncLocked(*Module, LayoutMutationGeneration, LayoutAndMethodIndexStats);
	}

	std::uint64_t VeroScriptCompiler::ComputeTypeLayoutFingerprint(const std::uint16_t TypeIndex) const
	{
		if (!Module || TypeIndex >= Module->Types.size())
		{
			return 0;
		}
		if (!bEnableIncrementalLayoutIndex)
		{
			++LayoutAndMethodIndexStats.LayoutUncachedComputations;
			return ComputeTypeLayoutFingerprintUncached(TypeIndex);
		}
		if (LayoutFingerprintIndex &&
		    LayoutFingerprintIndex->bSyncedSnapshotReady.load(std::memory_order_acquire) &&
		    LayoutFingerprintIndex->IndexedModule == Module.get() &&
		    LayoutFingerprintIndex->IndexedTypeCount == Module->Types.size() &&
		    LayoutFingerprintIndex->IndexedFunctionCount == Module->Functions.size() &&
		    LayoutFingerprintIndex->IndexedInterfaceCount == Module->Interfaces.size() &&
		    LayoutFingerprintIndex->IndexedLayoutGeneration == LayoutMutationGeneration &&
		    TypeIndex < LayoutFingerprintIndex->TypeLayoutFingerprints.size())
		{
			LayoutFingerprintIndex->AtomicCacheHits.fetch_add(1, std::memory_order_relaxed);
			return LayoutFingerprintIndex->TypeLayoutFingerprints[TypeIndex];
		}

		if (!LayoutFingerprintIndex)
		{
			LayoutFingerprintIndex = std::make_shared<FLayoutFingerprintIndex>();
		}
		std::lock_guard<std::mutex> Lock(LayoutFingerprintIndex->Mutex);
		LayoutFingerprintIndex->SyncLocked(*Module, LayoutMutationGeneration, LayoutAndMethodIndexStats);
		if (TypeIndex < LayoutFingerprintIndex->TypeLayoutFingerprints.size())
		{
			LayoutFingerprintIndex->AtomicCacheHits.fetch_add(1, std::memory_order_relaxed);
			return LayoutFingerprintIndex->TypeLayoutFingerprints[TypeIndex];
		}
		++LayoutAndMethodIndexStats.LayoutUncachedComputations;
		return ComputeTypeLayoutFingerprintUncached(TypeIndex);
	}

	std::uint16_t VeroScriptCompiler::FindIndexedTypeIndexByName(const std::string& TypeName) const
	{
		if (!Module)
		{
			return BytecodeRemap::InvalidIndex;
		}
		if (bEnableIncrementalLayoutIndex)
		{
			if (!LayoutFingerprintIndex)
			{
				LayoutFingerprintIndex = std::make_shared<FLayoutFingerprintIndex>();
			}
			std::lock_guard<std::mutex> Lock(LayoutFingerprintIndex->Mutex);
			LayoutFingerprintIndex->SyncLocked(*Module, LayoutMutationGeneration, LayoutAndMethodIndexStats);
			if (const auto It = LayoutFingerprintIndex->ExactTypeIndexByName.find(TypeName);
			    It != LayoutFingerprintIndex->ExactTypeIndexByName.end())
			{
				return It->second;
			}
			return BytecodeRemap::InvalidIndex;
		}
		for (std::size_t I = 0; I < Module->Types.size(); ++I)
		{
			if (Module->Types[I].Name == TypeName)
			{
				return static_cast<std::uint16_t>(I);
			}
		}
		return BytecodeRemap::InvalidIndex;
	}

	void VeroScriptCompiler::NotifyTypeLayoutMutated(const std::uint16_t TypeIndex)
	{
		++LayoutMutationGeneration;
		if (LayoutFingerprintIndex)
		{
			LayoutFingerprintIndex->bSyncedSnapshotReady.store(false, std::memory_order_release);
			std::lock_guard<std::mutex> Lock(LayoutFingerprintIndex->Mutex);
			LayoutFingerprintIndex->PendingDirtyTypes.push_back(TypeIndex);
		}
	}

	void VeroScriptCompiler::NotifyInterfaceLayoutMutated(const std::uint16_t InterfaceIndex)
	{
		++LayoutMutationGeneration;
		if (LayoutFingerprintIndex)
		{
			LayoutFingerprintIndex->bSyncedSnapshotReady.store(false, std::memory_order_release);
			std::lock_guard<std::mutex> Lock(LayoutFingerprintIndex->Mutex);
			LayoutFingerprintIndex->PendingDirtyInterfaces.push_back(InterfaceIndex);
		}
	}

	void VeroScriptCompiler::NotifyFunctionLayoutMutated(const std::size_t)
	{
		InvalidateLayoutIndex();
	}

	void VeroScriptCompiler::InvalidateLayoutIndex()
	{
		++LayoutMutationGeneration;
		if (LayoutFingerprintIndex)
		{
			LayoutFingerprintIndex->bSyncedSnapshotReady.store(false, std::memory_order_release);
			std::lock_guard<std::mutex> Lock(LayoutFingerprintIndex->Mutex);
			LayoutFingerprintIndex->bForceFullRebuild = true;
			LayoutFingerprintIndex->PendingDirtyTypes.clear();
			LayoutFingerprintIndex->PendingDirtyInterfaces.clear();
		}
	}

	VeroScriptCompiler::FLayoutAndMethodIndexStats VeroScriptCompiler::GetLayoutAndMethodIndexStats() const
	{
		FLayoutAndMethodIndexStats Out = LayoutAndMethodIndexStats;
		if (LayoutFingerprintIndex)
		{
			Out.LayoutCacheHits += LayoutFingerprintIndex->AtomicCacheHits.load(std::memory_order_relaxed);
		}
		return Out;
	}

	void VeroScriptCompiler::RecordValidatedMethodMetadata(
	    const FMethodDecl& Method,
	    const std::string& OwnerTypeLinkage,
	    const std::string& ModulePath,
	    const std::string& LinkageName,
	    const std::vector<std::string>& CanonicalParamTypes,
	    const bool bIsVirtual)
	{
		if (!bEnableMethodMetadataCache)
		{
			return;
		}
		if (!ActiveTypeSubst.empty() || !LocalTypeAliasScopes.empty())
		{
			++LayoutAndMethodIndexStats.MethodMetadataNonEmptyBindingBypasses;
			return;
		}
		if (MethodSpecializationKeys.find(&Method) != MethodSpecializationKeys.end())
		{
			return;
		}
		FValidatedMethodMetadata Entry;
		Entry.OwnerTypeLinkage = OwnerTypeLinkage;
		Entry.ModulePath = ModulePath;
		Entry.LinkageName = LinkageName;
		Entry.CanonicalParamTypes = CanonicalParamTypes;
		Entry.bIsVirtual = bIsVirtual;
		ValidatedMethodMetadataCache[&Method] = std::move(Entry);
		++LayoutAndMethodIndexStats.MethodMetadataStubRecords;
	}

	bool VeroScriptCompiler::TryGetValidatedMethodMetadata(
	    const FMethodDecl& Method,
	    const std::string& OwnerTypeLinkage,
	    const std::string& ModulePath,
	    std::string& OutLinkageName,
	    bool& OutIsVirtual) const
	{
		if (!ActiveTypeSubst.empty())
		{
			++LayoutAndMethodIndexStats.MethodMetadataNonEmptyBindingBypasses;
			return false;
		}
		if (!bEnableMethodMetadataCache || !LocalTypeAliasScopes.empty() ||
		    MethodSpecializationKeys.find(&Method) != MethodSpecializationKeys.end())
		{
			++LayoutAndMethodIndexStats.MethodMetadataLinkageMisses;
			return false;
		}
		const auto It = ValidatedMethodMetadataCache.find(&Method);
		if (It != ValidatedMethodMetadataCache.end() &&
		    It->second.OwnerTypeLinkage == OwnerTypeLinkage &&
		    It->second.ModulePath == ModulePath)
		{
			OutLinkageName = It->second.LinkageName;
			OutIsVirtual = It->second.bIsVirtual;
			++LayoutAndMethodIndexStats.MethodMetadataLinkageHits;
			return true;
		}
		++LayoutAndMethodIndexStats.MethodMetadataLinkageMisses;
		return false;
	}
} // namespace VeroScript
