// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Compiler/VeroScriptDiskIncrementalCache.h"
#include "ExecutionSupport/VeroScriptSha256.h"
#include "VeroScriptCompileArena.h"
#include "VeroScriptJitBuild.h"
#include "VeroScriptPath.h"
#include "VeroScriptTemplate.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <unordered_map>
#include <unordered_set>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace VeroScript::DiskIncrementalCache
{
	namespace
	{
		std::atomic<std::uint64_t> TempFileSequence{1};

		std::uint64_t CurrentProcessId() noexcept
		{
#ifdef _WIN32
			return static_cast<std::uint64_t>(::GetCurrentProcessId());
#else
			return static_cast<std::uint64_t>(::getpid());
#endif
		}

		class FWriter
		{
		public:
			std::vector<std::uint8_t> Data;

			void WriteBytes(const void* Ptr, const std::size_t Size)
			{
				if (Size == 0) return;
				const std::size_t Pos = Data.size();
				Data.resize(Pos + Size);
				std::memcpy(Data.data() + Pos, Ptr, Size);
			}
			void WriteU8(const std::uint8_t V) { Data.push_back(V); }
			void WriteBool(const bool V) { Data.push_back(V ? 1u : 0u); }
			void WriteU16(const std::uint16_t V)
			{
				Data.push_back(static_cast<std::uint8_t>(V & 0xFFu));
				Data.push_back(static_cast<std::uint8_t>((V >> 8) & 0xFFu));
			}
			void WriteU32(const std::uint32_t V)
			{
				for (int Shift = 0; Shift < 32; Shift += 8)
				{
					Data.push_back(static_cast<std::uint8_t>((V >> Shift) & 0xFFu));
				}
			}
			void WriteU64(const std::uint64_t V)
			{
				for (int Shift = 0; Shift < 64; Shift += 8)
				{
					Data.push_back(static_cast<std::uint8_t>((V >> Shift) & 0xFFu));
				}
			}
			void WriteI64(const std::int64_t V)
			{
				std::uint64_t U = 0;
				std::memcpy(&U, &V, sizeof(U));
				WriteU64(U);
			}
			void WriteF64(const double V)
			{
				std::uint64_t U = 0;
				std::memcpy(&U, &V, sizeof(U));
				WriteU64(U);
			}
			void WriteStr(const std::string_view S)
			{
				WriteU32(static_cast<std::uint32_t>(S.size()));
				WriteBytes(S.data(), S.size());
			}
			void WriteWStr(const std::u16string& S)
			{
				WriteU32(static_cast<std::uint32_t>(S.size()));
				for (const char16_t Ch : S) WriteU16(static_cast<std::uint16_t>(Ch));
			}
		};

		class FReader
		{
		public:
			FReader(const std::uint8_t* InData, const std::size_t InSize)
			    : Data(InData), Size(InSize)
			{
			}

			bool Remaining(const std::size_t Need) const noexcept
			{
				return Offset <= Size && Need <= Size - Offset;
			}
			bool ReadBytes(void* Out, const std::size_t Need)
			{
				if (!Remaining(Need)) return false;
				if (Need > 0) std::memcpy(Out, Data + Offset, Need);
				Offset += Need;
				return true;
			}
			bool ReadU8(std::uint8_t& Out)
			{
				if (!Remaining(1)) return false;
				Out = Data[Offset++];
				return true;
			}
			bool ReadBool(bool& Out)
			{
				std::uint8_t V = 0;
				if (!ReadU8(V) || V > 1u) return false;
				Out = (V != 0);
				return true;
			}
			bool ReadU16(std::uint16_t& Out)
			{
				if (!Remaining(2)) return false;
				Out = static_cast<std::uint16_t>(Data[Offset]) |
				    (static_cast<std::uint16_t>(Data[Offset + 1]) << 8);
				Offset += 2;
				return true;
			}
			bool ReadU32(std::uint32_t& Out)
			{
				if (!Remaining(4)) return false;
				Out = static_cast<std::uint32_t>(Data[Offset]) |
				    (static_cast<std::uint32_t>(Data[Offset + 1]) << 8) |
				    (static_cast<std::uint32_t>(Data[Offset + 2]) << 16) |
				    (static_cast<std::uint32_t>(Data[Offset + 3]) << 24);
				Offset += 4;
				return true;
			}
			bool ReadU64(std::uint64_t& Out)
			{
				if (!Remaining(8)) return false;
				Out = 0;
				for (int I = 0; I < 8; ++I)
				{
					Out |= static_cast<std::uint64_t>(Data[Offset + I]) << (I * 8);
				}
				Offset += 8;
				return true;
			}
			bool ReadI64(std::int64_t& Out)
			{
				std::uint64_t U = 0;
				if (!ReadU64(U)) return false;
				std::memcpy(&Out, &U, sizeof(Out));
				return true;
			}
			bool ReadF64(double& Out)
			{
				std::uint64_t U = 0;
				if (!ReadU64(U)) return false;
				std::memcpy(&Out, &U, sizeof(Out));
				return true;
			}
			bool ReadStr(std::string& Out, const std::size_t MaxLen = 16u * 1024u * 1024u)
			{
				std::uint32_t Len = 0;
				if (!ReadU32(Len) || Len > MaxLen || !Remaining(Len)) return false;
				Out.assign(reinterpret_cast<const char*>(Data + Offset), Len);
				Offset += Len;
				return true;
			}
			bool ReadWStr(std::u16string& Out, const std::size_t MaxLen = 8u * 1024u * 1024u)
			{
				std::uint32_t Len = 0;
				if (!ReadU32(Len) || Len > MaxLen || !Remaining(static_cast<std::size_t>(Len) * 2u)) return false;
				Out.resize(Len);
				for (std::uint32_t I = 0; I < Len; ++I)
				{
					std::uint16_t Ch = 0;
					if (!ReadU16(Ch)) return false;
					Out[I] = static_cast<char16_t>(Ch);
				}
				return true;
			}

			std::size_t GetOffset() const noexcept { return Offset; }

		private:
			const std::uint8_t* Data = nullptr;
			std::size_t Size = 0;
			std::size_t Offset = 0;
		};

		void WriteBytecodeConstant(FWriter& W, const FBytecodeConstant& C)
		{
			W.WriteU8(static_cast<std::uint8_t>(C.Kind));
			W.WriteU8(static_cast<std::uint8_t>(C.I8));
			W.WriteU8(C.U8);
			W.WriteU16(static_cast<std::uint16_t>(C.I16));
			W.WriteU16(C.U16);
			W.WriteU32(static_cast<std::uint32_t>(C.I32));
			W.WriteU32(C.U32);
			W.WriteI64(C.I64);
			W.WriteU64(C.U64);
			std::uint32_t F32Bits = 0;
			std::memcpy(&F32Bits, &C.F32, sizeof(F32Bits));
			W.WriteU32(F32Bits);
			W.WriteF64(C.F64);
			W.WriteBool(C.Bool);
			W.WriteBool(C.bIsLinkageString);
			W.WriteU16(C.StringIndex);
		}

		bool ReadBytecodeConstant(FReader& R, FBytecodeConstant& C)
		{
			std::uint8_t Kind = 0, I8Raw = 0;
			std::uint16_t I16Raw = 0;
			std::uint32_t I32Raw = 0, F32Bits = 0;
			if (!R.ReadU8(Kind) || !R.ReadU8(I8Raw) || !R.ReadU8(C.U8) ||
			    !R.ReadU16(I16Raw) || !R.ReadU16(C.U16) ||
			    !R.ReadU32(I32Raw) || !R.ReadU32(C.U32) ||
			    !R.ReadI64(C.I64) || !R.ReadU64(C.U64) ||
			    !R.ReadU32(F32Bits) || !R.ReadF64(C.F64) ||
			    !R.ReadBool(C.Bool) || !R.ReadBool(C.bIsLinkageString) ||
			    !R.ReadU16(C.StringIndex))
			{
				return false;
			}
			C.Kind = static_cast<EConstantKind>(Kind);
			C.I8 = static_cast<std::int8_t>(I8Raw);
			C.I16 = static_cast<std::int16_t>(I16Raw);
			C.I32 = static_cast<std::int32_t>(I32Raw);
			std::memcpy(&C.F32, &F32Bits, sizeof(C.F32));
			return true;
		}

		void WriteBytecodeFunction(FWriter& W, const FBytecodeFunction& Fn)
		{
			W.WriteU8(static_cast<std::uint8_t>(Fn.SpecialMemberKind));
			W.WriteBool(Fn.bDefaulted);
			W.WriteBool(Fn.bExplicitCopy);
			W.WriteStr(Fn.UnavailableReason);
			W.WriteStr(Fn.Name);
			W.WriteStr(Fn.ModulePath);
			W.WriteBool(Fn.bReturnsVoid);
			W.WriteBool(Fn.bReturnsRef);
			W.WriteBool(Fn.bIsMethod);
			W.WriteBool(Fn.bIsVirtual);
			W.WriteBool(Fn.bIsAbstract);
			W.WriteBool(Fn.bDeleted);
			W.WriteBool(Fn.bIsConstMethod);
			W.WriteBool(Fn.bIsStaticMethod);
			W.WriteBool(Fn.bUsesLocalStaticStorage);
			W.WriteU8(static_cast<std::uint8_t>(Fn.Access));
			W.WriteBool(Fn.bPackageExported);
			W.WriteU16(Fn.OwnerTypeIndex);
			W.WriteU8(Fn.ParamCount);
			W.WriteU16(Fn.LocalCount);
			W.WriteU32(static_cast<std::uint32_t>(Fn.Code.size()));
			W.WriteBytes(Fn.Code.data(), Fn.Code.size());
			W.WriteU32(static_cast<std::uint32_t>(Fn.LocalNames.size()));
			for (const auto& N : Fn.LocalNames) W.WriteStr(N);
			W.WriteU32(static_cast<std::uint32_t>(Fn.LocalDebugInfos.size()));
			for (const auto& Info : Fn.LocalDebugInfos)
			{
				W.WriteU16(Info.Slot);
				W.WriteU32(Info.StartOffset);
				W.WriteU32(Info.EndOffset);
				W.WriteStr(Info.Name);
				W.WriteStr(Info.TypeName);
				W.WriteBool(Info.bSlotConst);
				W.WriteBool(Info.bTargetConst);
			}
			W.WriteU32(static_cast<std::uint32_t>(Fn.DebugLines.size()));
			for (const auto& D : Fn.DebugLines)
			{
				W.WriteU32(D.Line);
				W.WriteU32(D.Column);
				W.WriteU16(D.FileIndex);
			}
			W.WriteU32(static_cast<std::uint32_t>(Fn.PauseMarkerOffsets.size()));
			for (const auto P : Fn.PauseMarkerOffsets) W.WriteU32(P);
			W.WriteU32(static_cast<std::uint32_t>(Fn.ExceptionRegions.size()));
			for (const auto& Reg : Fn.ExceptionRegions)
			{
				W.WriteU32(Reg.BeginOffset);
				W.WriteU32(Reg.EndOffset);
				W.WriteU32(static_cast<std::uint32_t>(Reg.Catches.size()));
				for (const auto& C : Reg.Catches)
				{
					W.WriteStr(C.TypeName);
					W.WriteU16(C.LocalSlot);
					W.WriteU16(C.RethrowSlot);
					W.WriteU32(C.HandlerOffset);
				}
				W.WriteU32(Reg.FinallyOffset);
				W.WriteU32(Reg.FinallyEndOffset);
			}
			W.WriteStr(Fn.Location.FileLabel);
			W.WriteU32(Fn.Location.Line);
			W.WriteU32(Fn.Location.Column);
			W.WriteStr(Fn.ClosureTypeName);
			W.WriteU32(static_cast<std::uint32_t>(Fn.Captures.size()));
			for (const auto& Cap : Fn.Captures)
			{
				W.WriteStr(Cap.Name);
				W.WriteStr(Cap.TypeName);
				W.WriteU8(static_cast<std::uint8_t>(Cap.Mode));
				W.WriteBool(Cap.bWritable);
				W.WriteBool(Cap.bStableStorage);
			}
			W.WriteU32(static_cast<std::uint32_t>(Fn.LocalStaticInitializers.size()));
			for (const auto& Init : Fn.LocalStaticInitializers)
			{
				W.WriteU16(Init.GlobalSlot);
				W.WriteU32(Init.BeginOffset);
				W.WriteU32(Init.CommitOffset);
				W.WriteU32(Init.EndOffset);
				W.WriteU32(Init.ScopeEndOffset);
				W.WriteStr(Init.Name);
			}
			W.WriteU64(Fn.LocalStaticSemanticIdentity);
			W.WriteU32(static_cast<std::uint32_t>(Fn.ParamFlags.size()));
			W.WriteBytes(Fn.ParamFlags.data(), Fn.ParamFlags.size());
			W.WriteBool(Fn.bConstexpr);
		}

		bool ReadBytecodeFunction(FReader& R, FBytecodeFunction& Fn, std::string& OutOwnedFileLabel)
		{
			std::uint8_t SpecialKind = 0;
			std::uint8_t Access = 0;
			if (!R.ReadU8(SpecialKind) || !R.ReadBool(Fn.bDefaulted) || !R.ReadBool(Fn.bExplicitCopy) ||
			    !R.ReadStr(Fn.UnavailableReason) || !R.ReadStr(Fn.Name) || !R.ReadStr(Fn.ModulePath) ||
			    !R.ReadBool(Fn.bReturnsVoid) || !R.ReadBool(Fn.bReturnsRef) || !R.ReadBool(Fn.bIsMethod) ||
			    !R.ReadBool(Fn.bIsVirtual) || !R.ReadBool(Fn.bIsAbstract) || !R.ReadBool(Fn.bDeleted) ||
			    !R.ReadBool(Fn.bIsConstMethod) || !R.ReadBool(Fn.bIsStaticMethod) ||
			    !R.ReadBool(Fn.bUsesLocalStaticStorage) || !R.ReadU8(Access) ||
			    !R.ReadBool(Fn.bPackageExported) || !R.ReadU16(Fn.OwnerTypeIndex) ||
			    !R.ReadU8(Fn.ParamCount) || !R.ReadU16(Fn.LocalCount))
			{
				return false;
			}
			Fn.SpecialMemberKind = static_cast<ESpecialMemberKind>(SpecialKind);
			Fn.Access = static_cast<EMemberAccess>(Access);

			std::uint32_t CodeLen = 0;
			if (!R.ReadU32(CodeLen) || CodeLen > 16u * 1024u * 1024u || !R.Remaining(CodeLen)) return false;
			Fn.Code.resize(CodeLen);
			if (!R.ReadBytes(Fn.Code.data(), CodeLen)) return false;

			std::uint32_t LocalNamesLen = 0;
			if (!R.ReadU32(LocalNamesLen) || LocalNamesLen > 65536u) return false;
			Fn.LocalNames.resize(LocalNamesLen);
			for (auto& N : Fn.LocalNames) if (!R.ReadStr(N)) return false;

			std::uint32_t LocalDbgLen = 0;
			if (!R.ReadU32(LocalDbgLen) || LocalDbgLen > 65536u) return false;
			Fn.LocalDebugInfos.resize(LocalDbgLen);
			for (auto& Info : Fn.LocalDebugInfos)
			{
				if (!R.ReadU16(Info.Slot) || !R.ReadU32(Info.StartOffset) || !R.ReadU32(Info.EndOffset) ||
				    !R.ReadStr(Info.Name) || !R.ReadStr(Info.TypeName) ||
				    !R.ReadBool(Info.bSlotConst) || !R.ReadBool(Info.bTargetConst))
				{
					return false;
				}
			}

			std::uint32_t DbgLinesLen = 0;
			if (!R.ReadU32(DbgLinesLen) || DbgLinesLen > 1024u * 1024u) return false;
			Fn.DebugLines.resize(DbgLinesLen);
			for (auto& D : Fn.DebugLines)
			{
				if (!R.ReadU32(D.Line) || !R.ReadU32(D.Column) || !R.ReadU16(D.FileIndex)) return false;
			}

			std::uint32_t PauseLen = 0;
			if (!R.ReadU32(PauseLen) || PauseLen > 1024u * 1024u) return false;
			Fn.PauseMarkerOffsets.resize(PauseLen);
			for (auto& P : Fn.PauseMarkerOffsets) if (!R.ReadU32(P)) return false;

			std::uint32_t ExcLen = 0;
			if (!R.ReadU32(ExcLen) || ExcLen > 65536u) return false;
			Fn.ExceptionRegions.resize(ExcLen);
			for (auto& Reg : Fn.ExceptionRegions)
			{
				std::uint32_t CatchLen = 0;
				if (!R.ReadU32(Reg.BeginOffset) || !R.ReadU32(Reg.EndOffset) ||
				    !R.ReadU32(CatchLen) || CatchLen > 4096u)
				{
					return false;
				}
				Reg.Catches.resize(CatchLen);
				for (auto& C : Reg.Catches)
				{
					if (!R.ReadStr(C.TypeName) || !R.ReadU16(C.LocalSlot) ||
					    !R.ReadU16(C.RethrowSlot) || !R.ReadU32(C.HandlerOffset))
					{
						return false;
					}
				}
				if (!R.ReadU32(Reg.FinallyOffset) || !R.ReadU32(Reg.FinallyEndOffset)) return false;
			}

			if (!R.ReadStr(OutOwnedFileLabel) || !R.ReadU32(Fn.Location.Line) || !R.ReadU32(Fn.Location.Column) ||
			    !R.ReadStr(Fn.ClosureTypeName))
			{
				return false;
			}
			Fn.Location.FileLabel = OutOwnedFileLabel;

			std::uint32_t CapLen = 0;
			if (!R.ReadU32(CapLen) || CapLen > 4096u) return false;
			Fn.Captures.resize(CapLen);
			for (auto& Cap : Fn.Captures)
			{
				std::uint8_t Mode = 0;
				if (!R.ReadStr(Cap.Name) || !R.ReadStr(Cap.TypeName) || !R.ReadU8(Mode) ||
				    !R.ReadBool(Cap.bWritable) || !R.ReadBool(Cap.bStableStorage))
				{
					return false;
				}
				Cap.Mode = static_cast<EClosureCaptureMode>(Mode);
			}

			std::uint32_t InitLen = 0;
			if (!R.ReadU32(InitLen) || InitLen > 4096u) return false;
			Fn.LocalStaticInitializers.resize(InitLen);
			for (auto& Init : Fn.LocalStaticInitializers)
			{
				if (!R.ReadU16(Init.GlobalSlot) || !R.ReadU32(Init.BeginOffset) || !R.ReadU32(Init.CommitOffset) ||
				    !R.ReadU32(Init.EndOffset) || !R.ReadU32(Init.ScopeEndOffset) || !R.ReadStr(Init.Name))
				{
					return false;
				}
			}

			std::uint32_t ParamFlagsLen = 0;
			if (!R.ReadU64(Fn.LocalStaticSemanticIdentity) || !R.ReadU32(ParamFlagsLen) ||
			    ParamFlagsLen > 4096u || !R.Remaining(ParamFlagsLen))
			{
				return false;
			}
			Fn.ParamFlags.resize(ParamFlagsLen);
			if (!R.ReadBytes(Fn.ParamFlags.data(), ParamFlagsLen) || !R.ReadBool(Fn.bConstexpr)) return false;
			return true;
		}

		void WriteAnnotationArg(FWriter& W, const FAnnotationArgument& Arg)
		{
			W.WriteStr(Arg.Name);
			W.WriteU8(static_cast<std::uint8_t>(Arg.Kind));
			W.WriteU8(static_cast<std::uint8_t>(Arg.ScalarKind));
			W.WriteStr(Arg.RawText);
			W.WriteStr(Arg.Value);
			W.WriteU32(static_cast<std::uint32_t>(Arg.Children.size()));
			for (const auto& Child : Arg.Children)
			{
				WriteAnnotationArg(W, Child);
			}
		}

		bool ReadAnnotationArg(FReader& R, FAnnotationArgument& Arg, const unsigned Depth = 0)
		{
			if (Depth > 32) return false;
			std::uint8_t Kind = 0, ScalarKind = 0;
			std::uint32_t ChildCount = 0;
			if (!R.ReadStr(Arg.Name) || !R.ReadU8(Kind) || !R.ReadU8(ScalarKind) ||
			    !R.ReadStr(Arg.RawText) || !R.ReadStr(Arg.Value) ||
			    !R.ReadU32(ChildCount) || ChildCount > 4096u)
			{
				return false;
			}
			Arg.Kind = static_cast<EAnnotationArgumentKind>(Kind);
			Arg.ScalarKind = static_cast<EAnnotationScalarKind>(ScalarKind);
			Arg.Children.resize(ChildCount);
			for (auto& Child : Arg.Children)
			{
				if (!ReadAnnotationArg(R, Child, Depth + 1)) return false;
			}
			return true;
		}

		void WriteDeclMeta(FWriter& W, const FDeclMeta& Meta)
		{
			W.WriteU32(static_cast<std::uint32_t>(Meta.size()));
			for (const auto& [K, V] : Meta)
			{
				W.WriteStr(K);
				W.WriteStr(V);
			}
			W.WriteU32(static_cast<std::uint32_t>(Meta.Annotations.size()));
			for (const auto& Ann : Meta.Annotations)
			{
				W.WriteStr(Ann.Name);
				W.WriteStr(Ann.RawText);
				W.WriteStr(Ann.DefinitionId);
				W.WriteU32(static_cast<std::uint32_t>(Ann.Arguments.size()));
				for (const auto& Arg : Ann.Arguments)
				{
					WriteAnnotationArg(W, Arg);
				}
			}
		}

		bool ReadDeclMeta(FReader& R, FDeclMeta& Meta)
		{
			std::uint32_t EntryCount = 0;
			if (!R.ReadU32(EntryCount) || EntryCount > 4096u) return false;
			for (std::uint32_t I = 0; I < EntryCount; ++I)
			{
				std::string K, V;
				if (!R.ReadStr(K) || !R.ReadStr(V)) return false;
				Meta.emplace_back(std::move(K), std::move(V));
			}
			std::uint32_t AnnCount = 0;
			if (!R.ReadU32(AnnCount) || AnnCount > 4096u) return false;
			Meta.Annotations.resize(AnnCount);
			for (auto& Ann : Meta.Annotations)
			{
				std::uint32_t ArgCount = 0;
				if (!R.ReadStr(Ann.Name) || !R.ReadStr(Ann.RawText) || !R.ReadStr(Ann.DefinitionId) ||
				    !R.ReadU32(ArgCount) || ArgCount > 4096u)
				{
					return false;
				}
				Ann.Arguments.resize(ArgCount);
				for (auto& Arg : Ann.Arguments)
				{
					if (!ReadAnnotationArg(R, Arg)) return false;
				}
			}
			return true;
		}

		void WriteRecord(FWriter& W, const FRelocatableFunctionRecord& Rec)
		{
			W.WriteU32(Rec.ProofFormatVersion);
			W.WriteU64(Rec.ProgramSurfaceDigest);
			W.WriteU64(Rec.ParameterScopeDigest);
			W.WriteStr(Rec.LinkageName);
			W.WriteStr(Rec.ModulePath);
			W.WriteStr(Rec.ClosureTypeName);
			W.WriteStr(Rec.OwnerTypeName);
			W.WriteStr(Rec.Location.FileLabel);
			W.WriteU32(Rec.Location.Line);
			W.WriteU32(Rec.Location.Column);
			W.WriteU64(Rec.BodySemanticHash);
			W.WriteU64(Rec.HostFingerprint);
			W.WriteU64(Rec.SymbolProofDigest);
			W.WriteU64(Rec.OwnerLayoutFingerprint);
			W.WriteU64(Rec.RelativeLocationDigest);
			W.WriteU64(Rec.ConstexprWorkConsumed);
			W.WriteBool(Rec.bAllowLocationShift);
			W.WriteBool(Rec.bIsMethod);
			W.WriteBool(Rec.bIsVirtual);
			W.WriteBool(Rec.bIsConstMethod);
			W.WriteBool(Rec.bConstexpr);
			W.WriteBool(Rec.bReturnsVoid);
			W.WriteBool(Rec.bReturnsRef);
			W.WriteBool(Rec.bAllowImplicitZeroReturn);
			WriteBytecodeFunction(W, Rec.Function);

			W.WriteU32(static_cast<std::uint32_t>(Rec.Strings.size()));
			for (const auto& [Idx, Val] : Rec.Strings) { W.WriteU16(Idx); W.WriteStr(Val); }
			W.WriteU32(static_cast<std::uint32_t>(Rec.WStrings.size()));
			for (const auto& [Idx, Val] : Rec.WStrings) { W.WriteU16(Idx); W.WriteWStr(Val); }
			W.WriteU32(static_cast<std::uint32_t>(Rec.Constants.size()));
			for (const auto& C : Rec.Constants)
			{
				W.WriteU16(C.OldIndex);
				WriteBytecodeConstant(W, C.Constant);
				W.WriteStr(C.StrValue);
				W.WriteWStr(C.WStrValue);
			}
			W.WriteU32(static_cast<std::uint32_t>(Rec.Types.size()));
			for (const auto& T : Rec.Types)
			{
				W.WriteU16(T.OldIndex);
				W.WriteStr(T.TypeName);
				W.WriteU64(T.LayoutFingerprint);
			}
			W.WriteU32(static_cast<std::uint32_t>(Rec.Functions.size()));
			for (const auto& F : Rec.Functions)
			{
				W.WriteU16(F.OldIndex);
				W.WriteStr(F.LinkageName);
				W.WriteStr(F.ClosureTypeName);
				W.WriteU32(static_cast<std::uint32_t>(F.ParamFlags.size()));
				W.WriteBytes(F.ParamFlags.data(), F.ParamFlags.size());
				W.WriteBool(F.bIsMethod);
				W.WriteBool(F.bIsVirtual);
				W.WriteBool(F.bIsConstMethod);
				W.WriteBool(F.bIsNestedClosure);
			}
			W.WriteU32(static_cast<std::uint32_t>(Rec.Globals.size()));
			for (const auto& G : Rec.Globals)
			{
				W.WriteU16(G.OldIndex);
				W.WriteStr(G.GlobalName);
				W.WriteStr(G.TypeName);
				W.WriteBool(G.bConst);
				W.WriteBool(G.bLocalStatic);
			}
			W.WriteU32(static_cast<std::uint32_t>(Rec.Natives.size()));
			for (const auto& N : Rec.Natives)
			{
				W.WriteU16(N.OldIndex);
				W.WriteStr(N.Reference.Name);
				W.WriteStr(N.Reference.Signature);
				W.WriteStr(N.Reference.ProviderId);
				W.WriteU16(N.Reference.ArgumentCount);
			}
			W.WriteU32(static_cast<std::uint32_t>(Rec.DebugFiles.size()));
			for (const auto& [Idx, Path] : Rec.DebugFiles) { W.WriteU16(Idx); W.WriteStr(Path); }
			W.WriteU32(static_cast<std::uint32_t>(Rec.RequiredExternalDependencies.size()));
			for (const auto& Dep : Rec.RequiredExternalDependencies)
			{
				W.WriteStr(Dep.Id);
				W.WriteStr(Dep.Version);
				W.WriteStr(Dep.Abi);
				W.WriteStr(Dep.BuildIdentity);
				W.WriteStr(Dep.ContentIdentity);
			}
			W.WriteU32(static_cast<std::uint32_t>(Rec.LocalStatics.size()));
			for (const auto& LS : Rec.LocalStatics)
			{
				W.WriteU16(LS.OldSlot);
				W.WriteStr(LS.GlobalName);
				W.WriteStr(LS.TypeName);
				W.WriteStr(LS.Metadata.ModulePath);
				W.WriteStr(LS.Metadata.DeclaredTypeName);
				W.WriteBool(LS.Metadata.bConst);
				W.WriteBool(LS.Metadata.bExported);
				W.WriteBool(LS.Metadata.bStaticMember);
				W.WriteBool(LS.Metadata.bLocalStatic);
				W.WriteBool(LS.Metadata.bConstexpr);
				WriteDeclMeta(W, LS.Metadata.DeclMeta);
				const bool bHasConstVal = LS.Metadata.ConstantValue.has_value();
				W.WriteBool(bHasConstVal);
				if (bHasConstVal)
				{
					const auto& CV = *LS.Metadata.ConstantValue;
					W.WriteStr(CV.Type.Name);
					W.WriteU8(CV.Type.Width);
					W.WriteBool(CV.Type.bUnsigned);
					W.WriteBool(CV.Type.bBoolean);
					W.WriteBool(CV.Type.bEnum);
					W.WriteBool(CV.Type.bScopedEnum);
					W.WriteU64(CV.Bits);
				}
			}
			W.WriteU32(static_cast<std::uint32_t>(Rec.NestedClosures.size()));
			for (const auto& Closure : Rec.NestedClosures)
			{
				W.WriteU16(Closure.OldIndex);
				WriteBytecodeFunction(W, Closure.Function);
			}
			W.WriteU64(static_cast<std::uint64_t>(Rec.Weight));
		}

		std::shared_ptr<FRelocatableFunctionRecord> ReadRecord(FReader& R)
		{
			auto Rec = std::make_shared<FRelocatableFunctionRecord>();
			if (!R.ReadU32(Rec->ProofFormatVersion) ||
			    Rec->ProofFormatVersion != EmissionProofFormatVersion ||
			    !R.ReadU64(Rec->ProgramSurfaceDigest) ||
			    !R.ReadU64(Rec->ParameterScopeDigest) ||
			    Rec->ParameterScopeDigest == 0u ||
			    !R.ReadStr(Rec->LinkageName) || !R.ReadStr(Rec->ModulePath) ||
			    !R.ReadStr(Rec->ClosureTypeName) || !R.ReadStr(Rec->OwnerTypeName) ||
			    !R.ReadStr(Rec->OwnedLocationFileLabel) ||
			    !R.ReadU32(Rec->Location.Line) || !R.ReadU32(Rec->Location.Column) ||
			    !R.ReadU64(Rec->BodySemanticHash) || !R.ReadU64(Rec->HostFingerprint) ||
			    !R.ReadU64(Rec->SymbolProofDigest) || !R.ReadU64(Rec->OwnerLayoutFingerprint) ||
			    !R.ReadU64(Rec->RelativeLocationDigest) || !R.ReadU64(Rec->ConstexprWorkConsumed) ||
			    !R.ReadBool(Rec->bAllowLocationShift) ||
			    !R.ReadBool(Rec->bIsMethod) || !R.ReadBool(Rec->bIsVirtual) ||
			    !R.ReadBool(Rec->bIsConstMethod) || !R.ReadBool(Rec->bConstexpr) ||
			    !R.ReadBool(Rec->bReturnsVoid) || !R.ReadBool(Rec->bReturnsRef) ||
			    !R.ReadBool(Rec->bAllowImplicitZeroReturn))
			{
				return nullptr;
			}
			Rec->Location.FileLabel = Rec->OwnedLocationFileLabel;
			if (Rec->SymbolProofDigest == 0u)
			{
				return nullptr;
			}
			if (!ReadBytecodeFunction(R, Rec->Function, Rec->OwnedFunctionLocationFileLabel)) return nullptr;
			Rec->Function.Location.FileLabel = Rec->OwnedFunctionLocationFileLabel;

			std::uint32_t Count = 0;
			if (!R.ReadU32(Count) || Count > 65536u) return nullptr;
			Rec->Strings.resize(Count);
			for (auto& [Idx, Val] : Rec->Strings) if (!R.ReadU16(Idx) || !R.ReadStr(Val)) return nullptr;

			if (!R.ReadU32(Count) || Count > 65536u) return nullptr;
			Rec->WStrings.resize(Count);
			for (auto& [Idx, Val] : Rec->WStrings) if (!R.ReadU16(Idx) || !R.ReadWStr(Val)) return nullptr;

			if (!R.ReadU32(Count) || Count > 65536u) return nullptr;
			Rec->Constants.resize(Count);
			for (auto& C : Rec->Constants)
			{
				if (!R.ReadU16(C.OldIndex) || !ReadBytecodeConstant(R, C.Constant) ||
				    !R.ReadStr(C.StrValue) || !R.ReadWStr(C.WStrValue))
				{
					return nullptr;
				}
			}

			if (!R.ReadU32(Count) || Count > 65536u) return nullptr;
			Rec->Types.resize(Count);
			for (auto& T : Rec->Types)
			{
				if (!R.ReadU16(T.OldIndex) || !R.ReadStr(T.TypeName) || !R.ReadU64(T.LayoutFingerprint)) return nullptr;
			}

			if (!R.ReadU32(Count) || Count > 65536u) return nullptr;
			Rec->Functions.resize(Count);
			for (auto& F : Rec->Functions)
			{
				std::uint32_t PfLen = 0;
				if (!R.ReadU16(F.OldIndex) || !R.ReadStr(F.LinkageName) || !R.ReadStr(F.ClosureTypeName) ||
				    !R.ReadU32(PfLen) || PfLen > 4096u || !R.Remaining(PfLen))
				{
					return nullptr;
				}
				F.ParamFlags.resize(PfLen);
				if (!R.ReadBytes(F.ParamFlags.data(), PfLen) || !R.ReadBool(F.bIsMethod) ||
				    !R.ReadBool(F.bIsVirtual) || !R.ReadBool(F.bIsConstMethod) || !R.ReadBool(F.bIsNestedClosure))
				{
					return nullptr;
				}
			}

			if (!R.ReadU32(Count) || Count > 65536u) return nullptr;
			Rec->Globals.resize(Count);
			for (auto& G : Rec->Globals)
			{
				if (!R.ReadU16(G.OldIndex) || !R.ReadStr(G.GlobalName) || !R.ReadStr(G.TypeName) ||
				    !R.ReadBool(G.bConst) || !R.ReadBool(G.bLocalStatic))
				{
					return nullptr;
				}
			}

			if (!R.ReadU32(Count) || Count > 65536u) return nullptr;
			Rec->Natives.resize(Count);
			for (auto& N : Rec->Natives)
			{
				if (!R.ReadU16(N.OldIndex) || !R.ReadStr(N.Reference.Name) ||
				    !R.ReadStr(N.Reference.Signature) || !R.ReadStr(N.Reference.ProviderId) ||
				    !R.ReadU16(N.Reference.ArgumentCount))
				{
					return nullptr;
				}
			}

			if (!R.ReadU32(Count) || Count > 65536u) return nullptr;
			Rec->DebugFiles.resize(Count);
			for (auto& [Idx, Path] : Rec->DebugFiles) if (!R.ReadU16(Idx) || !R.ReadStr(Path)) return nullptr;

			if (!R.ReadU32(Count) || Count > 4096u) return nullptr;
			Rec->RequiredExternalDependencies.resize(Count);
			for (auto& Dep : Rec->RequiredExternalDependencies)
			{
				if (!R.ReadStr(Dep.Id) || !R.ReadStr(Dep.Version) || !R.ReadStr(Dep.Abi) ||
				    !R.ReadStr(Dep.BuildIdentity) || !R.ReadStr(Dep.ContentIdentity))
				{
					return nullptr;
				}
			}

			if (!R.ReadU32(Count) || Count > 4096u) return nullptr;
			Rec->LocalStatics.resize(Count);
			for (auto& LS : Rec->LocalStatics)
			{
				bool bHasConstVal = false;
				if (!R.ReadU16(LS.OldSlot) || !R.ReadStr(LS.GlobalName) || !R.ReadStr(LS.TypeName) ||
				    !R.ReadStr(LS.Metadata.ModulePath) || !R.ReadStr(LS.Metadata.DeclaredTypeName) ||
				    !R.ReadBool(LS.Metadata.bConst) || !R.ReadBool(LS.Metadata.bExported) ||
				    !R.ReadBool(LS.Metadata.bStaticMember) || !R.ReadBool(LS.Metadata.bLocalStatic) ||
				    !R.ReadBool(LS.Metadata.bConstexpr) || !ReadDeclMeta(R, LS.Metadata.DeclMeta) ||
				    !R.ReadBool(bHasConstVal))
				{
					return nullptr;
				}
				if (LS.Metadata.bConstexpr != bHasConstVal)
				{
					return nullptr;
				}
				if (bHasConstVal)
				{
					if (!LS.Metadata.bConst)
					{
						return nullptr;
					}
					FTemplateConstant CV;
					if (!R.ReadStr(CV.Type.Name) || !R.ReadU8(CV.Type.Width) ||
					    !R.ReadBool(CV.Type.bUnsigned) || !R.ReadBool(CV.Type.bBoolean) ||
					    !R.ReadBool(CV.Type.bEnum) || !R.ReadBool(CV.Type.bScopedEnum) ||
					    !R.ReadU64(CV.Bits))
					{
						return nullptr;
					}
					if (CV.Type.Name.empty() ||
					    EncodeTemplateArgument({ETemplateParameterKind::Value, {}, CV}).empty())
					{
						return nullptr;
					}
					LS.Metadata.ConstantValue = std::move(CV);
				}
			}

			if (!R.ReadU32(Count) || Count > 4096u) return nullptr;
			Rec->NestedClosures.resize(Count);
			for (auto& Closure : Rec->NestedClosures)
			{
				if (!R.ReadU16(Closure.OldIndex) ||
				    !ReadBytecodeFunction(R, Closure.Function, Closure.OwnedLocationFileLabel))
				{
					return nullptr;
				}
			}

			std::uint64_t Weight = 0;
			if (!R.ReadU64(Weight) || Weight > (std::numeric_limits<std::size_t>::max)()) return nullptr;
			const std::size_t FloorWeight = EstimateRelocatableFunctionRecordWeight(*Rec);
			Rec->Weight = (std::max)(static_cast<std::size_t>(Weight), FloorWeight);
			return Rec;
		}

		bool AtomicRenameFile(const std::filesystem::path& TempPath, const std::filesystem::path& FinalPath) noexcept
		{
#ifdef _WIN32
			return MoveFileExW(TempPath.c_str(), FinalPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
			std::error_code Ec;
			std::filesystem::rename(TempPath, FinalPath, Ec);
			return !Ec;
#endif
		}

		void EvictIfNeeded(const std::filesystem::path& Dir, const std::size_t MaxCacheBytes) noexcept
		{
			try
			{
				const std::size_t Limit = MaxCacheBytes ? MaxCacheBytes : DefaultMaxCacheBytes;
				struct FFileEntry
				{
					std::filesystem::path Path;
					std::uintmax_t Size = 0;
					std::filesystem::file_time_type Mtime{};
				};
				std::vector<FFileEntry> Files;
				std::uintmax_t Total = 0;
				std::error_code Ec;
				for (const auto& Entry : std::filesystem::directory_iterator(Dir, Ec))
				{
					if (Ec) break;
					if (!Entry.is_regular_file(Ec)) continue;
					if (Entry.path().extension() != ".vsic") continue;
					const auto Sz = Entry.file_size(Ec);
					if (Ec) continue;
					const auto Mt = Entry.last_write_time(Ec);
					if (Ec) continue;
					Total += Sz;
					Files.push_back({Entry.path(), Sz, Mt});
				}
				if (Total <= Limit) return;
				std::sort(Files.begin(), Files.end(),
				    [](const FFileEntry& A, const FFileEntry& B) { return A.Mtime < B.Mtime; });
				for (const auto& F : Files)
				{
					if (Total <= Limit) break;
					std::error_code RmEc;
					if (std::filesystem::remove(F.Path, RmEc) && !RmEc)
					{
						Total = Total >= F.Size ? (Total - F.Size) : 0;
					}
				}
			}
			catch (...)
			{
			}
		}
	} // namespace

	std::string MakeModuleCacheFileName(const std::string& ModulePath)
	{
		const std::string Normalized = PathUtil::IdentityKey(ModulePath);
		std::string Digest;
		ExecutionSupport::Sha256(
		    reinterpret_cast<const std::uint8_t*>(Normalized.data()), Normalized.size(), Digest);
		return "mod_" + Digest.substr(0, 24) + ".vsic";
	}

	void LoadModulesIntoCache(
	    const std::string& CacheDirectory,
	    const std::vector<std::string>& ModulePaths,
	    FCompileEmissionCache& Cache,
	    const std::size_t MaxThreads,
	    FDiskCacheStats& OutStats) noexcept
	{
		if (CacheDirectory.empty() || ModulePaths.empty())
		{
			return;
		}
		try
		{
			const auto Dir = PathUtil::FromUtf8(CacheDirectory);
			std::error_code Ec;
			if (!std::filesystem::is_directory(Dir, Ec) || Ec)
			{
				OutStats.Misses += ModulePaths.size();
				return;
			}

			std::vector<std::string> UniquePaths;
			UniquePaths.reserve(ModulePaths.size());
			std::unordered_set<std::string> Seen;
			for (const auto& P : ModulePaths)
			{
				if (P.empty()) continue;
				const std::string Id = PathUtil::IdentityKey(P);
				if (Seen.insert(Id).second) UniquePaths.push_back(P);
			}
			if (UniquePaths.empty()) return;

			struct FLoadOutcome
			{
				std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> Records;
				bool bHit = false;
				bool bInvalidated = false;
			};
			std::vector<FLoadOutcome> Outcomes(UniquePaths.size());

			const std::string ExpectedContract = VEROSCRIPT_CORE_IMPLEMENTATION_ID;
			CompileConcurrency::ParallelForBounded(UniquePaths.size(), MaxThreads,
			    [&](const std::size_t Index)
			{
				FLoadOutcome& Out = Outcomes[Index];
				const auto FilePath = Dir / MakeModuleCacheFileName(UniquePaths[Index]);
				std::error_code FileEc;
				if (!std::filesystem::is_regular_file(FilePath, FileEc) || FileEc)
				{
					return;
				}
				const auto FileSize = std::filesystem::file_size(FilePath, FileEc);
				if (FileEc || FileSize < 16u || FileSize > 32u * 1024u * 1024u)
				{
					Out.bInvalidated = true;
					std::filesystem::remove(FilePath, FileEc);
					return;
				}
				std::ifstream Stream(FilePath, std::ios::binary);
				if (!Stream.is_open())
				{
					return;
				}
				std::vector<std::uint8_t> Bytes(static_cast<std::size_t>(FileSize));
				if (!Stream.read(reinterpret_cast<char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size())))
				{
					Out.bInvalidated = true;
					Stream.close();
					std::filesystem::remove(FilePath, FileEc);
					return;
				}
				Stream.close();

				FReader R(Bytes.data(), Bytes.size());
				char FileMagic[4]{};
				std::uint32_t Version = 0;
				std::string Contract;
				std::string StoredSha256;
				std::uint32_t PayloadSize = 0;
				if (!R.ReadBytes(FileMagic, 4) ||
				    std::memcmp(FileMagic, Magic, 4) != 0 ||
				    !R.ReadU32(Version) || Version != FormatVersion ||
				    !R.ReadStr(Contract, 512u) || Contract != ExpectedContract ||
				    !R.ReadStr(StoredSha256, 128u) || StoredSha256.size() != 64u ||
				    !R.ReadU32(PayloadSize) ||
				    !R.Remaining(PayloadSize) ||
				    R.GetOffset() + PayloadSize != Bytes.size())
				{
					Out.bInvalidated = true;
					std::filesystem::remove(FilePath, FileEc);
					return;
				}
				std::string ComputedSha256;
				if (!ExecutionSupport::Sha256(Bytes.data() + R.GetOffset(), PayloadSize, ComputedSha256) ||
				    ComputedSha256 != StoredSha256)
				{
					Out.bInvalidated = true;
					std::filesystem::remove(FilePath, FileEc);
					return;
				}

				std::uint32_t RecordCount = 0;
				if (!R.ReadU32(RecordCount) || RecordCount > 65536u)
				{
					Out.bInvalidated = true;
					std::filesystem::remove(FilePath, FileEc);
					return;
				}
				Out.Records.reserve(RecordCount);
				for (std::uint32_t I = 0; I < RecordCount; ++I)
				{
					auto Rec = ReadRecord(R);
					if (!Rec)
					{
						Out.Records.clear();
						Out.bInvalidated = true;
						std::filesystem::remove(FilePath, FileEc);
						return;
					}
					Out.Records.push_back(std::move(Rec));
				}
				if (R.GetOffset() != Bytes.size())
				{
					Out.Records.clear();
					Out.bInvalidated = true;
					std::filesystem::remove(FilePath, FileEc);
					return;
				}
				Out.bHit = true;
			});

			std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> AllLoaded;
			for (auto& Out : Outcomes)
			{
				if (Out.bHit)
				{
					++OutStats.Hits;
					for (auto& Rec : Out.Records)
					{
						AllLoaded.push_back(std::move(Rec));
					}
				}
				else if (Out.bInvalidated)
				{
					++OutStats.Invalidations;
				}
				else
				{
					++OutStats.Misses;
				}
			}
			if (!AllLoaded.empty())
			{
				Cache.CommitBatch(std::move(AllLoaded));
			}
		}
		catch (...)
		{
			// Never fail or disrupt compilation on disk cache load error.
		}
	}

	void SaveRecordsToDisk(
	    const std::string& CacheDirectory,
	    const std::vector<std::shared_ptr<const FRelocatableFunctionRecord>>& NewRecords,
	    const FCompileEmissionCache& Cache,
	    const std::size_t MaxCacheBytes,
	    FDiskCacheStats& OutStats) noexcept
	{
		if (CacheDirectory.empty() || NewRecords.empty())
		{
			return;
		}
		try
		{
			const auto Dir = PathUtil::FromUtf8(CacheDirectory);
			std::error_code Ec;
			std::filesystem::create_directories(Dir, Ec);
			if (Ec || !std::filesystem::is_directory(Dir, Ec) || Ec)
			{
				return;
			}

			// Group newly captured records by module path.
			std::map<std::string, std::unordered_map<std::string, std::shared_ptr<const FRelocatableFunctionRecord>>> ByModule;
			for (const auto& Rec : NewRecords)
			{
				if (!Rec || Rec->ModulePath.empty() || Rec->bUsesMemoryOnlySharedInstances) continue;
				ByModule[Rec->ModulePath][Rec->LinkageName] = Rec;
			}

			const std::string Contract = VEROSCRIPT_CORE_IMPLEMENTATION_ID;
			for (auto& [ModulePath, NewMap] : ByModule)
			{
				// Merge with existing in-memory cache records for this module so untouched functions remain cached.
				for (const auto& Existing : Cache.GetRecordsForModule(ModulePath))
				{
					if (Existing && NewMap.count(Existing->LinkageName) == 0)
					{
						NewMap.emplace(Existing->LinkageName, Existing);
					}
				}
				std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> Ordered;
				Ordered.reserve(NewMap.size());
				for (const auto& [_, Rec] : NewMap) Ordered.push_back(Rec);
				std::sort(Ordered.begin(), Ordered.end(),
				    [](const auto& A, const auto& B) { return A->LinkageName < B->LinkageName; });

				FWriter Payload;
				Payload.WriteU32(static_cast<std::uint32_t>(Ordered.size()));
				for (const auto& Rec : Ordered)
				{
					WriteRecord(Payload, *Rec);
				}

				std::string Sha256;
				if (!ExecutionSupport::Sha256(Payload.Data.data(), Payload.Data.size(), Sha256))
				{
					continue;
				}

				FWriter Header;
				Header.WriteBytes(Magic, 4);
				Header.WriteU32(FormatVersion);
				Header.WriteStr(Contract);
				Header.WriteStr(Sha256);
				Header.WriteU32(static_cast<std::uint32_t>(Payload.Data.size()));

				const std::size_t BudgetLimit = MaxCacheBytes ? MaxCacheBytes : DefaultMaxCacheBytes;
				constexpr std::size_t MaxSingleShardBytes = 32u * 1024u * 1024u;
				if (Header.Data.size() + Payload.Data.size() > BudgetLimit ||
				    Header.Data.size() + Payload.Data.size() > MaxSingleShardBytes)
				{
					continue;
				}

				const std::string FileName = MakeModuleCacheFileName(ModulePath);
				const auto FinalPath = Dir / FileName;
				const auto Seq = TempFileSequence.fetch_add(1u, std::memory_order_relaxed);
				const auto TempPath = Dir / (FileName + ".tmp." + std::to_string(CurrentProcessId()) + "." + std::to_string(Seq));

				std::ofstream Out(TempPath, std::ios::binary | std::ios::trunc);
				if (!Out.is_open())
				{
					continue;
				}
				Out.write(reinterpret_cast<const char*>(Header.Data.data()), static_cast<std::streamsize>(Header.Data.size()));
				Out.write(reinterpret_cast<const char*>(Payload.Data.data()), static_cast<std::streamsize>(Payload.Data.size()));
				Out.flush();
				const bool bWriteOk = Out.good();
				Out.close();
				if (!bWriteOk)
				{
					std::filesystem::remove(TempPath, Ec);
					continue;
				}
				if (!AtomicRenameFile(TempPath, FinalPath))
				{
					std::filesystem::remove(TempPath, Ec);
					continue;
				}
				++OutStats.Writes;
			}

			EvictIfNeeded(Dir, MaxCacheBytes);
		}
		catch (...)
		{
			// Never fail compilation on read-only / unwritable / full disk cache.
		}
	}
}
