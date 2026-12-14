// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptPreparedQuerySession.h"
#include "ConstantEvaluation/VeroScriptConstantRequest.h"
#include "Processing/VeroScriptProcessingSession.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptPath.h"
#include "VeroScriptScriptCompileExtensions.h"
#include "VeroScriptStandardLibrary.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <system_error>
#include <thread>
#include <vector>

namespace VeroScript::Tooling::Detail
{
	namespace
	{
		constexpr std::size_t HashChunkBytes = 64u * 1024u;
		constexpr std::size_t MaxMetadataRecursionDepth = 64u;
		constexpr std::size_t MaxThreadBoundCacheEntries = 8u;
		constexpr std::size_t DefaultMaxCandidateEntries = 8u;
		constexpr std::size_t DefaultMaxCandidateEstimatedBytes = 64u * 1024u * 1024u;

		// Incremental FIPS 180-4 SHA-256 with 64 KiB cooperative cancellation chunks.
		class FStreamingSha256
		{
		public:
			void Update(const void* Data, const std::size_t Size)
			{
				if (!Size)
				{
					return;
				}
				const auto* Bytes = static_cast<const std::uint8_t*>(Data);
				std::size_t Offset = 0;
				while (Offset < Size)
				{
					const std::size_t Chunk = std::min(Size - Offset, HashChunkBytes);
					if (Offset > 0 || Chunk >= HashChunkBytes)
					{
						CheckAnalysisCancellation();
					}
					UpdateChunk(Bytes + Offset, Chunk);
					Offset += Chunk;
				}
			}

			void WriteTag(const std::uint8_t Tag)
			{
				UpdateChunk(&Tag, 1);
			}

			void WriteBool(const bool Value)
			{
				const std::uint8_t Byte = Value ? 1u : 0u;
				UpdateChunk(&Byte, 1);
			}

			void WriteU32(const std::uint32_t Value)
			{
				const std::uint8_t Bytes[4] = {
					static_cast<std::uint8_t>(Value & 0xffu),
					static_cast<std::uint8_t>((Value >> 8u) & 0xffu),
					static_cast<std::uint8_t>((Value >> 16u) & 0xffu),
					static_cast<std::uint8_t>((Value >> 24u) & 0xffu),
				};
				UpdateChunk(Bytes, 4);
			}

			void WriteU64(const std::uint64_t Value)
			{
				const std::uint8_t Bytes[8] = {
					static_cast<std::uint8_t>(Value & 0xffu),
					static_cast<std::uint8_t>((Value >> 8u) & 0xffu),
					static_cast<std::uint8_t>((Value >> 16u) & 0xffu),
					static_cast<std::uint8_t>((Value >> 24u) & 0xffu),
					static_cast<std::uint8_t>((Value >> 32u) & 0xffu),
					static_cast<std::uint8_t>((Value >> 40u) & 0xffu),
					static_cast<std::uint8_t>((Value >> 48u) & 0xffu),
					static_cast<std::uint8_t>((Value >> 56u) & 0xffu),
				};
				UpdateChunk(Bytes, 8);
			}

			void WriteDomain(const std::string_view Domain)
			{
				WriteTag(0x01u);
				WriteU64(static_cast<std::uint64_t>(Domain.size()));
				Update(Domain.data(), Domain.size());
			}

			void WriteCount(const std::size_t Count)
			{
				WriteTag(0x12u);
				WriteU64(static_cast<std::uint64_t>(Count));
			}

			void WriteString(const std::string_view Value)
			{
				WriteTag(0x10u);
				WriteU64(static_cast<std::uint64_t>(Value.size()));
				Update(Value.data(), Value.size());
			}

			void WriteOptionalString(const bool bPresent, const std::string_view Value)
			{
				WriteTag(0x11u);
				WriteBool(bPresent);
				if (bPresent)
				{
					WriteU64(static_cast<std::uint64_t>(Value.size()));
					Update(Value.data(), Value.size());
				}
			}

			std::array<std::uint8_t, 32> Finalize()
			{
				const std::uint64_t BitLength = TotalBytes * 8u;
				const std::uint8_t Pad = 0x80u;
				UpdateChunk(&Pad, 1);
				const std::uint8_t Zero = 0u;
				while (BufferSize != 56u)
				{
					UpdateChunk(&Zero, 1);
				}
				std::uint8_t LengthBytes[8]{};
				for (std::size_t Index = 0; Index < 8; ++Index)
				{
					LengthBytes[Index] = static_cast<std::uint8_t>((BitLength >> ((7u - Index) * 8u)) & 0xffu);
				}
				UpdateChunk(LengthBytes, 8);
				std::array<std::uint8_t, 32> Digest{};
				for (std::size_t WordIndex = 0; WordIndex < 8; ++WordIndex)
				{
					const std::uint32_t Word = State[WordIndex];
					Digest[WordIndex * 4u + 0u] = static_cast<std::uint8_t>((Word >> 24u) & 0xffu);
					Digest[WordIndex * 4u + 1u] = static_cast<std::uint8_t>((Word >> 16u) & 0xffu);
					Digest[WordIndex * 4u + 2u] = static_cast<std::uint8_t>((Word >> 8u) & 0xffu);
					Digest[WordIndex * 4u + 3u] = static_cast<std::uint8_t>(Word & 0xffu);
				}
				return Digest;
			}

		private:
			void UpdateChunk(const std::uint8_t* Bytes, std::size_t Size)
			{
				TotalBytes += Size;
				std::size_t Offset = 0;
				if (BufferSize > 0)
				{
					const std::size_t Fill = std::min(Size, 64u - BufferSize);
					std::memcpy(Buffer.data() + BufferSize, Bytes, Fill);
					BufferSize += Fill;
					Offset += Fill;
					if (BufferSize == 64u)
					{
						ProcessBlock(Buffer.data());
						BufferSize = 0;
					}
				}
				while (Size - Offset >= 64u)
				{
					ProcessBlock(Bytes + Offset);
					Offset += 64u;
				}
				if (Offset < Size)
				{
					BufferSize = Size - Offset;
					std::memcpy(Buffer.data(), Bytes + Offset, BufferSize);
				}
			}

			void ProcessBlock(const std::uint8_t* Block)
			{
				static constexpr std::uint32_t K[64] = {
					0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
					0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
					0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
					0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
					0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
					0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
					0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
					0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
				};
				const auto Rotate = [](const std::uint32_t Value, const unsigned Shift)
				{
					return (Value >> Shift) | (Value << (32u - Shift));
				};
				std::uint32_t W[64]{};
				for (std::size_t Index = 0; Index < 16; ++Index)
				{
					W[Index] = (static_cast<std::uint32_t>(Block[Index * 4u + 0u]) << 24u) |
						(static_cast<std::uint32_t>(Block[Index * 4u + 1u]) << 16u) |
						(static_cast<std::uint32_t>(Block[Index * 4u + 2u]) << 8u) |
						static_cast<std::uint32_t>(Block[Index * 4u + 3u]);
				}
				for (std::size_t Index = 16; Index < 64; ++Index)
				{
					const std::uint32_t S0 = Rotate(W[Index - 15], 7) ^ Rotate(W[Index - 15], 18) ^ (W[Index - 15] >> 3u);
					const std::uint32_t S1 = Rotate(W[Index - 2], 17) ^ Rotate(W[Index - 2], 19) ^ (W[Index - 2] >> 10u);
					W[Index] = W[Index - 16] + S0 + W[Index - 7] + S1;
				}
				std::uint32_t A = State[0], B = State[1], C = State[2], D = State[3];
				std::uint32_t E = State[4], F = State[5], G = State[6], H = State[7];
				for (std::size_t Index = 0; Index < 64; ++Index)
				{
					const std::uint32_t S1 = Rotate(E, 6) ^ Rotate(E, 11) ^ Rotate(E, 25);
					const std::uint32_t Ch = (E & F) ^ (~E & G);
					const std::uint32_t Temp1 = H + S1 + Ch + K[Index] + W[Index];
					const std::uint32_t S0 = Rotate(A, 2) ^ Rotate(A, 13) ^ Rotate(A, 22);
					const std::uint32_t Maj = (A & B) ^ (A & C) ^ (B & C);
					const std::uint32_t Temp2 = S0 + Maj;
					H = G;
					G = F;
					F = E;
					E = D + Temp1;
					D = C;
					C = B;
					B = A;
					A = Temp1 + Temp2;
				}
				State[0] += A;
				State[1] += B;
				State[2] += C;
				State[3] += D;
				State[4] += E;
				State[5] += F;
				State[6] += G;
				State[7] += H;
			}

			std::array<std::uint32_t, 8> State{
				0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
				0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
			};
			std::array<std::uint8_t, 64> Buffer{};
			std::size_t BufferSize = 0;
			std::uint64_t TotalBytes = 0;
		};

		struct FPreparedQueryKey
		{
			std::array<std::uint8_t, 32> Digest{};
			std::array<std::uint8_t, 32> FamilyDigest{};
			std::string EntryModulePath;
			const IHostBindingCatalog* Bindings = nullptr;
			std::uint64_t BindingRevision = 0;
			bool bThreadBound = false;

			bool operator==(const FPreparedQueryKey& Other) const
			{
				return Bindings == Other.Bindings && BindingRevision == Other.BindingRevision &&
				    bThreadBound == Other.bThreadBound && Digest == Other.Digest;
			}
		};

		bool HasProcessors(const std::shared_ptr<const FCompileProcessorRegistry>& Registry)
		{
			return Registry && (!Registry->IsFrozen() || !Registry->GetProcessors().empty());
		}

		void HashPosition(FStreamingSha256& Hasher, const FAnnotationSourcePosition& Position)
		{
			Hasher.WriteTag(0x20u);
			Hasher.WriteString(Position.FileLabel);
			Hasher.WriteU32(Position.Line);
			Hasher.WriteU32(Position.Column);
		}

		void HashRange(FStreamingSha256& Hasher, const FSourceRange& Range)
		{
			Hasher.WriteTag(0x21u);
			Hasher.WriteString(Range.SourceId);
			Hasher.WriteU64(static_cast<std::uint64_t>(Range.Begin));
			Hasher.WriteU64(static_cast<std::uint64_t>(Range.End));
			HashPosition(Hasher, Range.Position.Begin);
			HashPosition(Hasher, Range.Position.End);
		}

		void HashOrigin(FStreamingSha256& Hasher, const FSourceOrigin& Origin)
		{
			Hasher.WriteTag(0x22u);
			HashRange(Hasher, Origin.Range);
			Hasher.WriteString(Origin.ProcessorId);
			Hasher.WriteString(Origin.GenerationId);
		}

		bool HashArguments(FStreamingSha256& Hasher, const std::vector<FAnnotationArgument>& Arguments,
			const std::size_t Depth = 0)
		{
			if (Depth > MaxMetadataRecursionDepth)
			{
				return false;
			}
			Hasher.WriteTag(0x23u);
			Hasher.WriteCount(Arguments.size());
			for (std::size_t Index = 0; Index < Arguments.size(); ++Index)
			{
				if ((Index & 1023u) == 0u)
				{
					CheckAnalysisCancellation();
				}
				const auto& Arg = Arguments[Index];
				Hasher.WriteString(Arg.Name);
				Hasher.WriteU32(static_cast<std::uint32_t>(Arg.Kind));
				Hasher.WriteU32(static_cast<std::uint32_t>(Arg.ScalarKind));
				Hasher.WriteString(Arg.RawText);
				Hasher.WriteString(Arg.Value);
				HashPosition(Hasher, Arg.Range.Begin);
				HashPosition(Hasher, Arg.Range.End);
				if (!HashArguments(Hasher, Arg.Children, Depth + 1))
				{
					return false;
				}
			}
			return true;
		}

		bool HashAnnotations(FStreamingSha256& Hasher, const std::vector<FDeclarationAnnotation>& Annotations)
		{
			Hasher.WriteTag(0x24u);
			Hasher.WriteCount(Annotations.size());
			for (std::size_t Index = 0; Index < Annotations.size(); ++Index)
			{
				if ((Index & 1023u) == 0u)
				{
					CheckAnalysisCancellation();
				}
				const auto& Annotation = Annotations[Index];
				Hasher.WriteString(Annotation.Name);
				Hasher.WriteString(Annotation.RawText);
				Hasher.WriteString(Annotation.DefinitionId);
				Hasher.WriteU64(static_cast<std::uint64_t>(Annotation.Ordinal));
				HashPosition(Hasher, Annotation.Range.Begin);
				HashPosition(Hasher, Annotation.Range.End);
				HashPosition(Hasher, Annotation.NamePosition);
				if (!HashArguments(Hasher, Annotation.Arguments, 0))
				{
					return false;
				}
			}
			return true;
		}

		void HashComments(FStreamingSha256& Hasher, const std::vector<FSourceComment>& Comments)
		{
			Hasher.WriteTag(0x25u);
			Hasher.WriteCount(Comments.size());
			for (std::size_t Index = 0; Index < Comments.size(); ++Index)
			{
				if ((Index & 1023u) == 0u)
				{
					CheckAnalysisCancellation();
				}
				const auto& Comment = Comments[Index];
				Hasher.WriteString(Comment.Id);
				Hasher.WriteString(Comment.ModuleId);
				Hasher.WriteString(Comment.OwnerId);
				Hasher.WriteString(Comment.RawText);
				Hasher.WriteString(Comment.Text);
				Hasher.WriteU32(static_cast<std::uint32_t>(Comment.Kind));
				Hasher.WriteU32(static_cast<std::uint32_t>(Comment.Activity));
				Hasher.WriteU32(static_cast<std::uint32_t>(Comment.Association));
				HashRange(Hasher, Comment.Range);
				HashOrigin(Hasher, Comment.Origin);
			}
		}

		bool HashArgumentDefinitions(FStreamingSha256& Hasher,
			const std::vector<FAnnotationArgumentDefinition>& Definitions, const std::size_t Depth = 0)
		{
			if (Depth > MaxMetadataRecursionDepth)
			{
				return false;
			}
			Hasher.WriteTag(0x26u);
			Hasher.WriteCount(Definitions.size());
			for (std::size_t Index = 0; Index < Definitions.size(); ++Index)
			{
				if ((Index & 1023u) == 0u)
				{
					CheckAnalysisCancellation();
				}
				const auto& Def = Definitions[Index];
				Hasher.WriteString(Def.Name);
				Hasher.WriteString(Def.Detail);
				Hasher.WriteString(Def.Documentation);
				if (!HashArgumentDefinitions(Hasher, Def.Children, Depth + 1))
				{
					return false;
				}
			}
			return true;
		}

		bool HashSourceMetadata(FStreamingSha256& Hasher, const FSourceMetadataSnapshot& Snapshot)
		{
			Hasher.WriteTag(0x30u);
			Hasher.WriteU32(static_cast<std::uint32_t>(Snapshot.Retention));

			Hasher.WriteTag(0x31u);
			Hasher.WriteCount(Snapshot.Documents.size());
			for (const auto& Document : Snapshot.Documents)
			{
				CheckAnalysisCancellation();
				Hasher.WriteString(Document.Id);
				Hasher.WriteString(Document.ModuleId);
				Hasher.WriteString(Document.Text);
				Hasher.WriteCount(Document.LineOffsets.size());
				for (std::size_t Index = 0; Index < Document.LineOffsets.size(); ++Index)
				{
					if ((Index & 4095u) == 0u)
					{
						CheckAnalysisCancellation();
					}
					Hasher.WriteU64(static_cast<std::uint64_t>(Document.LineOffsets[Index]));
				}
				HashComments(Hasher, Document.Comments);
				Hasher.WriteTag(0x32u);
				Hasher.WriteCount(Document.Mappings.size());
				for (std::size_t Index = 0; Index < Document.Mappings.size(); ++Index)
				{
					if ((Index & 1023u) == 0u)
					{
						CheckAnalysisCancellation();
					}
					const auto& Mapping = Document.Mappings[Index];
					Hasher.WriteU64(static_cast<std::uint64_t>(Mapping.Begin));
					Hasher.WriteU64(static_cast<std::uint64_t>(Mapping.End));
					HashOrigin(Hasher, Mapping.Origin);
				}
			}

			Hasher.WriteTag(0x33u);
			Hasher.WriteCount(Snapshot.Nodes.size());
			for (std::size_t Index = 0; Index < Snapshot.Nodes.size(); ++Index)
			{
				if ((Index & 1023u) == 0u)
				{
					CheckAnalysisCancellation();
				}
				const auto& Node = Snapshot.Nodes[Index];
				Hasher.WriteString(Node.Id);
				Hasher.WriteString(Node.OwnerId);
				Hasher.WriteString(Node.ParentId);
				Hasher.WriteString(Node.Kind);
				Hasher.WriteString(Node.Name);
				Hasher.WriteString(Node.ModuleId);
				Hasher.WriteString(Node.TypeName);
				Hasher.WriteU32(Node.Target);
				Hasher.WriteU32(static_cast<std::uint32_t>(Node.CommentRetention));
				HashRange(Hasher, Node.Range);
				HashOrigin(Hasher, Node.Origin);
				if (!HashAnnotations(Hasher, Node.Annotations))
				{
					return false;
				}
				HashComments(Hasher, Node.Comments);
				Hasher.WriteString(Node.Documentation);
			}

			Hasher.WriteTag(0x34u);
			Hasher.WriteCount(Snapshot.Definitions.size());
			for (std::size_t Index = 0; Index < Snapshot.Definitions.size(); ++Index)
			{
				if ((Index & 1023u) == 0u)
				{
					CheckAnalysisCancellation();
				}
				const auto& Def = Snapshot.Definitions[Index];
				Hasher.WriteString(Def.Id);
				Hasher.WriteString(Def.ProviderId);
				Hasher.WriteString(Def.Name);
				Hasher.WriteString(Def.Detail);
				Hasher.WriteString(Def.Documentation);
				if (!HashArgumentDefinitions(Hasher, Def.Arguments, 0))
				{
					return false;
				}
				Hasher.WriteU32(Def.Targets);
				Hasher.WriteBool(Def.CaseSensitive);
			}
			return true;
		}

		void HashPreprocessLineMaps(FStreamingSha256& Hasher,
			const std::unordered_map<std::string, FPreprocessLineMap>& LineMaps)
		{
			std::vector<const std::string*> SortedKeys;
			SortedKeys.reserve(LineMaps.size());
			for (const auto& [Key, Map] : LineMaps)
			{
				SortedKeys.push_back(&Key);
			}
			std::sort(SortedKeys.begin(), SortedKeys.end(),
				[](const std::string* Left, const std::string* Right)
				{
					return *Left < *Right;
				});

			Hasher.WriteTag(0x40u);
			Hasher.WriteCount(SortedKeys.size());
			for (const std::string* KeyPtr : SortedKeys)
			{
				CheckAnalysisCancellation();
				const auto& Map = LineMaps.at(*KeyPtr);
				Hasher.WriteString(*KeyPtr);

				Hasher.WriteTag(0x41u);
				Hasher.WriteCount(Map.PhysicalLineActiveCode.size());
				for (std::size_t Index = 0; Index < Map.PhysicalLineActiveCode.size(); ++Index)
				{
					if ((Index & 8191u) == 0u)
					{
						CheckAnalysisCancellation();
					}
					Hasher.WriteBool(Map.PhysicalLineActiveCode[Index]);
				}

				Hasher.WriteTag(0x42u);
				Hasher.WriteCount(Map.ActiveMacros.size());
				for (std::size_t Index = 0; Index < Map.ActiveMacros.size(); ++Index)
				{
					if ((Index & 1023u) == 0u)
					{
						CheckAnalysisCancellation();
					}
					const auto& Macro = Map.ActiveMacros[Index];
					Hasher.WriteString(Macro.Name);
					Hasher.WriteString(Macro.Body);
					Hasher.WriteBool(Macro.bFunctionLike);
					Hasher.WriteBool(Macro.bVariadic);
					Hasher.WriteBool(Macro.bActive);
					Hasher.WriteBool(Macro.bPredefined);
					Hasher.WriteString(Macro.SourceName);
					Hasher.WriteCount(Macro.Parameters.size());
					for (const auto& Parameter : Macro.Parameters)
					{
						Hasher.WriteString(Parameter);
					}
					Hasher.WriteU32(Macro.Line);
					Hasher.WriteU32(Macro.Column);
					Hasher.WriteU32(Macro.DirectiveStartLine);
					Hasher.WriteU32(Macro.DirectiveEndLine);
					Hasher.WriteU64(static_cast<std::uint64_t>(Macro.ActivationOffset));
					Hasher.WriteU32(Macro.ActivationLine);
					Hasher.WriteU32(Macro.ActivationColumn);
					Hasher.WriteU64(Macro.EventSequence);
					Hasher.WriteBool(Macro.bImported);
					Hasher.WriteBool(Macro.bPublic);
				}

				Hasher.WriteTag(0x43u);
				Hasher.WriteCount(Map.OutByteToPhysical.size());
				for (std::size_t Index = 0; Index < Map.OutByteToPhysical.size(); ++Index)
				{
					if ((Index & 4095u) == 0u)
					{
						CheckAnalysisCancellation();
					}
					Hasher.WriteU32(Map.OutByteToPhysical[Index].Line);
					Hasher.WriteU32(Map.OutByteToPhysical[Index].Column);
				}

				Hasher.WriteTag(0x44u);
				Hasher.WriteString(Map.PreprocessedSource);
			}
		}

		void HashFamilyFields(FStreamingSha256& Hasher,
			const FProgram& Program,
			const FAnnotationProcessingOptions& Annotation,
			const std::vector<std::string_view>& Defines,
			const std::vector<FPredefinedMacro>& PredefinedMacros,
			const bool bExternalBindings,
			const std::uint64_t BindingRevision,
			const bool bThreadBound)
		{
			const auto& Environment = Program.ModuleEnvironment;
			const auto& SourcePreparation = *Program.CompileProcessingSession;
			const auto& Task = Program.ScriptCompileExtensionTask;

			Hasher.WriteString(Program.EntryModulePath);
			Hasher.WriteOptionalString(Environment != nullptr,
				Environment ? Environment->GetCompileFingerprint() : std::string_view{});
			Hasher.WriteString(SourcePreparation.Fingerprint());
			Hasher.WriteBool(bExternalBindings);
			Hasher.WriteU64(BindingRevision);
			Hasher.WriteBool(bThreadBound);
			Hasher.WriteBool(Task != nullptr);
			if (Task)
			{
				const auto& TaskOptions = Task->GetProcessingOptions();
				Hasher.WriteString(TaskOptions.ImplementationFingerprint);
				Hasher.WriteCount(TaskOptions.InitialDependencies.size());
				for (const auto& Dep : TaskOptions.InitialDependencies)
				{
					Hasher.WriteString(Dep.Path);
					Hasher.WriteBool(Dep.bExists);
					Hasher.WriteString(Dep.Content);
				}
			}

			Hasher.WriteCount(Defines.size());
			for (const auto Define : Defines)
			{
				Hasher.WriteString(Define);
			}
			Hasher.WriteCount(PredefinedMacros.size());
			for (const auto& Macro : PredefinedMacros)
			{
				Hasher.WriteString(Macro.Name);
				Hasher.WriteString(Macro.Body);
				Hasher.WriteString(Macro.SourceName);
				Hasher.WriteBool(Macro.bVariadic);
				Hasher.WriteCount(Macro.Parameters.size());
				for (const auto& Parameter : Macro.Parameters)
				{
					Hasher.WriteString(Parameter);
				}
			}
			Hasher.WriteU64(static_cast<std::uint64_t>(Annotation.MaxOperations));
			Hasher.WriteU64(static_cast<std::uint64_t>(Annotation.MaxSourceBytes));
			Hasher.WriteU64(static_cast<std::uint64_t>(Annotation.MaxProcessorsPerAnnotation));
			Hasher.WriteU64(Program.ConstantEvaluationLimits.MaxWork);
			Hasher.WriteU64(static_cast<std::uint64_t>(Program.ConstantEvaluationLimits.MaxCallDepth));
			Hasher.WriteU64(static_cast<std::uint64_t>(Program.ConstantEvaluationLimits.MaxExpressionDepth));
			Hasher.WriteU64(static_cast<std::uint64_t>(Program.ConstantEvaluationLimits.MaxMemoryBytes));
			Hasher.WriteU64(static_cast<std::uint64_t>(Program.ConstantEvaluationLimits.MaxCacheBytes));
		}

		// Streaming exact key builder (vs-pqs-v3). No 4 MiB concatenation buffer;
		// labels, path lists, short fields, large modules, line maps, and source
		// metadata stream directly into SHA-256 with cooperative cancellation.
		std::optional<FPreparedQueryKey> MakeKey(const FProgram& Program,
			const FAnnotationProcessingOptions& Annotation,
			const FCompileProcessingOptions& Processing,
			const std::vector<std::string_view>& Defines,
			const std::vector<FPredefinedMacro>& PredefinedMacros,
			const IHostBindingCatalog* Bindings,
			EPreparedQuerySkipReason& OutSkipReason)
		{
			OutSkipReason = EPreparedQuerySkipReason::None;
			const auto Reject = [&](const EPreparedQuerySkipReason Reason) -> std::optional<FPreparedQueryKey>
			{
				OutSkipReason = Reason;
				return std::nullopt;
			};

			const auto& Environment = Program.ModuleEnvironment;
			const auto& Task = Program.ScriptCompileExtensionTask;
			const auto CanUseReader = [&](const FCompileProcessingOptions& Options)
			{
				return !Options.ReadDependency ||
				    (Environment && Environment->ProvidesDependencyReader(Options));
			};
			if (Program.bDeclarationsPrepared) return Reject(EPreparedQuerySkipReason::DeclarationsAlreadyPrepared);
			if (!Program.SourceMetadata) return Reject(EPreparedQuerySkipReason::MissingSourceMetadata);
			if (!Program.CompileProcessingSession) return Reject(EPreparedQuerySkipReason::MissingProcessingSession);
			if (!Program.PrecompiledPackageModules.empty()) return Reject(EPreparedQuerySkipReason::PrecompiledModule);
			if (!Program.AnnotationDependencies.empty()) return Reject(EPreparedQuerySkipReason::ExistingAnnotationDependencies);
			if (!Program.CompileGeneratedOperations.empty()) return Reject(EPreparedQuerySkipReason::ExistingGeneratedOperations);
			if (CurrentConstantEvaluationRequest()) return Reject(EPreparedQuerySkipReason::ActiveConstantEvaluation);
			if (Annotation.Registry || Annotation.CheckCancelled || Annotation.ReadDependency)
			{
				return Reject(EPreparedQuerySkipReason::LegacyAnnotationOptions);
			}
			if (Processing.PrepareSource || Processing.CheckCancelled || !CanUseReader(Processing))
			{
				return Reject(EPreparedQuerySkipReason::CustomProcessingCallbacks);
			}

			const auto& SourcePreparation = *Program.CompileProcessingSession;
			const auto& Options = SourcePreparation.Options;
			const auto& Registry = Options.Registry;
			const bool bHasProcessors = HasProcessors(Registry);
			if (!SourcePreparation.Cacheable) return Reject(EPreparedQuerySkipReason::NonCacheableProcessingSession);
			if (Options.CheckCancelled || (!Task && !CanUseReader(Options)))
			{
				return Reject(EPreparedQuerySkipReason::CustomProcessingCallbacks);
			}
			if (!SourcePreparation.Diagnostics.empty()) return Reject(EPreparedQuerySkipReason::ProcessingSessionHasDiagnostics);
			if (!SourcePreparation.ReplayOperations.empty()) return Reject(EPreparedQuerySkipReason::ProcessingSessionHasReplayOps);
			if (Program.PackageSourceModules.empty()) return Reject(EPreparedQuerySkipReason::EmptyPackageSourceModules);
			if (Program.PreprocessLineMaps.size() != Program.PackageSourceModules.size())
			{
				return Reject(EPreparedQuerySkipReason::IncompletePreprocessLineMaps);
			}
			if (Task && (!Task->GetProcessingOptions().bCacheable ||
			        Task->GetProcessingOptions().ImplementationFingerprint.empty()))
			{
				return Reject(EPreparedQuerySkipReason::NonCacheableExtensionTask);
			}
			if (!Task && bHasProcessors &&
			    (!Registry->IsFrozen() || Options.ImplementationFingerprint.empty() ||
			        std::any_of(Registry->GetProcessors().begin(), Registry->GetProcessors().end(),
			            [](const auto& Desc) { return !Desc.Cacheable || Desc.Version.empty(); })))
			{
				return Reject(EPreparedQuerySkipReason::UnfrozenOrUnversionedProcessor);
			}

			FPreparedQueryKey Key;
			Key.EntryModulePath = Program.EntryModulePath;
			Key.Bindings = Bindings;
			const bool bExternalBindings = Bindings && Bindings != &StandardLibrary::GetBindingCatalog();
			Key.BindingRevision = bExternalBindings ? Bindings->GetRevision() : 0;
			if (bExternalBindings && (!Bindings->IsRuntimeSnapshot() || !Key.BindingRevision))
			{
				return Reject(EPreparedQuerySkipReason::UnstableExternalHostBindings);
			}
			Key.bThreadBound = Task || bHasProcessors || bExternalBindings;
			if (!Key.bThreadBound && !SourcePreparation.Dependencies.empty())
			{
				return Reject(EPreparedQuerySkipReason::UnexpectedDependenciesWithoutThreadBound);
			}

			// Compute wider candidate family digest for UP-05 cross-edit lookup.
			FStreamingSha256 FamilyHasher;
			FamilyHasher.WriteDomain("vs-pqs-family-v1");
			HashFamilyFields(FamilyHasher, Program, Annotation, Defines, PredefinedMacros,
				bExternalBindings, Key.BindingRevision, Key.bThreadBound);
			Key.FamilyDigest = FamilyHasher.Finalize();

			// Compute exact streaming vs-pqs-v3 digest.
			FStreamingSha256 ExactHasher;
			ExactHasher.WriteDomain("vs-pqs-v3");
			HashFamilyFields(ExactHasher, Program, Annotation, Defines, PredefinedMacros,
				bExternalBindings, Key.BindingRevision, Key.bThreadBound);

			ExactHasher.WriteTag(0x50u);
			ExactHasher.WriteCount(Program.PackageSourceModules.size());
			for (const auto& Module : Program.PackageSourceModules)
			{
				CheckAnalysisCancellation();
				if (Module.bFromPackage)
				{
					return Reject(EPreparedQuerySkipReason::PrecompiledModule);
				}
				if (!Module.GeneratedOperations.empty() || !Module.CompileGeneratedOperations.empty())
				{
					return Reject(EPreparedQuerySkipReason::ExistingGeneratedOperations);
				}
				const auto* Document = Program.SourceMetadata->FindDocument(Module.ModulePath + ":raw");
				if (!Document)
				{
					return Reject(EPreparedQuerySkipReason::MissingRawDocument);
				}
				ExactHasher.WriteString(Module.ModulePath);
				ExactHasher.WriteString(Module.SourceOwnerId);
				ExactHasher.WriteString(Document->Text);
				ExactHasher.WriteString(Module.Source);
				ExactHasher.WriteBool(SourcePreparation.ReadOnlyModules.count(Module.ModulePath) != 0);
				ExactHasher.WriteBool(Program.ProjectVisibleModulePaths.count(Module.ModulePath) != 0);
				ExactHasher.WriteCount(Module.Imports.size());
				for (const auto& Import : Module.Imports)
				{
					ExactHasher.WriteString(Import.Path);
					ExactHasher.WriteString(Import.ResolvedPath);
					ExactHasher.WriteBool(Import.bReExport);
					ExactHasher.WriteBool(Import.bImplicit);
				}
			}

			// Include exact preprocess line maps (file, spans, active flags, macros, line/col, order).
			HashPreprocessLineMaps(ExactHasher, Program.PreprocessLineMaps);

			// Stream full source metadata directly into SHA-256 without materializing an encoded buffer.
			if (!HashSourceMetadata(ExactHasher, *Program.SourceMetadata))
			{
				return Reject(EPreparedQuerySkipReason::MetadataDepthExceeded);
			}

			ExactHasher.WriteTag(0x60u);
			ExactHasher.WriteCount(SourcePreparation.Dependencies.size());
			for (const auto& Dependency : SourcePreparation.Dependencies)
			{
				CheckAnalysisCancellation();
				ExactHasher.WriteString(Dependency.Path);
				ExactHasher.WriteBool(Dependency.bExists);
				ExactHasher.WriteString(Dependency.Content);
			}

			Key.Digest = ExactHasher.Finalize();
			return Key;
		}

		// Guarantees an extension task is closed at most once, even when handed off to
		// VeroScriptProgramPreparation::Prepare which may return early or throw before closing.
		class FSingleCloseTaskProxy final : public IScriptCompileExtensionTask
		{
		public:
			explicit FSingleCloseTaskProxy(std::shared_ptr<IScriptCompileExtensionTask> InInner)
				: Inner(std::move(InInner))
			{
			}

			const FCompileProcessingOptions& GetProcessingOptions() const override
			{
				return Inner->GetProcessingOptions();
			}

			bool Close(std::vector<FScriptError>& Diagnostics) override
			{
				if (bClosed)
				{
					return bCloseSucceeded;
				}
				bClosed = true;
				bCloseSucceeded = Inner->Close(Diagnostics);
				return bCloseSucceeded;
			}

			bool MatchesPreparedProgram(const FPreparedProgram& Prepared, const IHostBindingCatalog* Bindings) override
			{
				return Inner->MatchesPreparedProgram(Prepared, Bindings);
			}

			bool WasClosed() const
			{
				return bClosed;
			}

		private:
			std::shared_ptr<IScriptCompileExtensionTask> Inner;
			bool bClosed = false;
			bool bCloseSucceeded = true;
		};

		// Scope guard ensuring a taken-over task is closed exactly once on the owning thread
		// across hits, early returns, close failures, cancellations, and exceptions.
		class FTaskCloseGuard
		{
		public:
			explicit FTaskCloseGuard(std::shared_ptr<FSingleCloseTaskProxy> InProxy)
				: Proxy(std::move(InProxy))
			{
			}

			~FTaskCloseGuard()
			{
				if (Proxy && !Proxy->WasClosed())
				{
					std::vector<FScriptError> Ignored;
					try
					{
						(void)Proxy->Close(Ignored);
					}
					catch (...)
					{
					}
				}
			}

			FTaskCloseGuard(const FTaskCloseGuard&) = delete;
			FTaskCloseGuard& operator=(const FTaskCloseGuard&) = delete;

			bool CloseNow(std::vector<FScriptError>& Diagnostics)
			{
				if (!Proxy || Proxy->WasClosed())
				{
					return true;
				}
				return Proxy->Close(Diagnostics);
			}

			bool NeedsClose() const
			{
				return Proxy && !Proxy->WasClosed();
			}

		private:
			std::shared_ptr<FSingleCloseTaskProxy> Proxy;
		};

		std::size_t EstimatePreparedBytes(const FPreparedProgram& Prepared)
		{
			std::size_t Bytes = 4096u;
			const auto& Program = Prepared.GetProgram();
			for (const auto& Module : Program.PackageSourceModules)
			{
				Bytes += Module.ModulePath.size() + Module.Source.size() + 256u;
			}
			for (const auto& Doc : Prepared.GetSourceMetadata().Documents)
			{
				Bytes += Doc.Id.size() + Doc.Text.size() + Doc.LineOffsets.size() * sizeof(std::size_t);
			}
			for (const auto& Dep : Prepared.GetDependencies())
			{
				Bytes += Dep.Path.size() + Dep.Content.size();
			}
			return Bytes;
		}

		struct FPreparedQueryStatsStore
		{
			mutable std::mutex Mutex;
			FPreparedQueryStatsSnapshot Snapshot;

			void RecordSkip(const EPreparedQuerySkipReason Reason)
			{
				if (Reason == EPreparedQuerySkipReason::None || Reason >= EPreparedQuerySkipReason::Count)
				{
					return;
				}
				{
					const std::lock_guard Lock(Mutex);
					++Snapshot.SkipCounts[static_cast<std::size_t>(Reason)];
				}
				if (ActiveAnalysisControl && ActiveAnalysisControl->RecordStage)
				{
					try
					{
						ActiveAnalysisControl->RecordStage(FPreparedQueryScope::SkipReasonStageName(Reason), 0.0);
					}
					catch (...)
					{
					}
				}
			}

			void RecordTerminal(const EPreparedQueryTerminalOutcome Outcome)
			{
				if (Outcome >= EPreparedQueryTerminalOutcome::Count)
				{
					return;
				}
				const std::lock_guard Lock(Mutex);
				++Snapshot.TerminalCounts[static_cast<std::size_t>(Outcome)];
			}

			void RecordCoalescedWait(const std::optional<EWorkspaceQueryKind> Kind, const double Milliseconds)
			{
				const std::lock_guard Lock(Mutex);
				++Snapshot.CoalescedWaitCount;
				if (Kind && *Kind < EWorkspaceQueryKind::Count)
				{
					auto& Entry = Snapshot.QueryKindStats[static_cast<std::size_t>(*Kind)];
					++Entry.WaitCount;
					Entry.WaitMilliseconds += Milliseconds;
				}
			}

			void RecordPrepareKind(const std::optional<EWorkspaceQueryKind> Kind, const double Milliseconds)
			{
				if (!Kind || *Kind >= EWorkspaceQueryKind::Count)
				{
					return;
				}
				const std::lock_guard Lock(Mutex);
				auto& Entry = Snapshot.QueryKindStats[static_cast<std::size_t>(*Kind)];
				++Entry.PrepareCount;
				Entry.PrepareMilliseconds += Milliseconds;
			}

			void RecordQueryKind(const EWorkspaceQueryKind Kind, const double Milliseconds, const bool bStale)
			{
				if (Kind >= EWorkspaceQueryKind::Count)
				{
					return;
				}
				const std::lock_guard Lock(Mutex);
				auto& Entry = Snapshot.QueryKindStats[static_cast<std::size_t>(Kind)];
				if (bStale)
				{
					++Entry.StaleVersionCount;
				}
				else
				{
					++Entry.QueryCount;
					Entry.QueryMilliseconds += Milliseconds;
				}
			}

			void RecordCandidateStored()
			{
				const std::lock_guard Lock(Mutex);
				++Snapshot.CandidateStoredCount;
			}

			void RecordCandidateEvicted(const std::size_t Count = 1)
			{
				if (!Count) return;
				const std::lock_guard Lock(Mutex);
				Snapshot.CandidateEvictedCount += Count;
			}

			void RecordCandidateRevoked(const std::size_t Count = 1)
			{
				if (!Count) return;
				const std::lock_guard Lock(Mutex);
				Snapshot.CandidateRevokedCount += Count;
			}

			void RecordCandidateLookup(const bool bHit)
			{
				const std::lock_guard Lock(Mutex);
				if (bHit)
				{
					++Snapshot.CandidateLookupHitCount;
				}
				else
				{
					++Snapshot.CandidateLookupMissCount;
				}
			}

			void RecordDeltaHit(const bool bCaller, const std::size_t ReplacedBodies)
			{
				const std::lock_guard Lock(Mutex);
				if (bCaller)
				{
					++Snapshot.DeltaCallerHitCount;
				}
				else
				{
					++Snapshot.DeltaBackgroundHitCount;
				}
				Snapshot.DeltaBodiesReplacedCount += static_cast<std::uint64_t>(ReplacedBodies);
			}

			void RecordDeltaRejected(const std::uint8_t RejectReason)
			{
				{
					const std::lock_guard Lock(Mutex);
					Snapshot.LastDeltaRejectReason = RejectReason;
				}
				RecordSkip(EPreparedQuerySkipReason::DeltaRejected);
			}

			FPreparedQueryStatsSnapshot Read() const
			{
				const std::lock_guard Lock(Mutex);
				return Snapshot;
			}

			void Reset()
			{
				const std::lock_guard Lock(Mutex);
				Snapshot = {};
			}
		};

		// Bounded cross-edit immutable candidate container shared across workspace versions.
		// Exact lookups never read from this store; only UP-05 cross-edit delta candidates do.
		struct FPreparedCandidateStore
		{
			mutable std::mutex Mutex;
			std::size_t MaxEntries = DefaultMaxCandidateEntries;
			std::size_t MaxEstimatedBytes = DefaultMaxCandidateEstimatedBytes;
			std::size_t CurrentEstimatedBytes = 0;
			std::deque<std::shared_ptr<const FPreparedCandidateSnapshot>> Entries;

			void SetLimits(const std::size_t InMaxEntries, const std::size_t InMaxEstimatedBytes,
				FPreparedQueryStatsStore& Stats)
			{
				std::size_t Evicted = 0;
				{
					const std::lock_guard Lock(Mutex);
					MaxEntries = InMaxEntries;
					MaxEstimatedBytes = InMaxEstimatedBytes;
					Evicted = EnforceLimitsLocked();
				}
				Stats.RecordCandidateEvicted(Evicted);
			}

			void Store(std::shared_ptr<const FPreparedCandidateSnapshot> Snapshot, FPreparedQueryStatsStore& Stats)
			{
				if (!Snapshot || !Snapshot->Prepared)
				{
					return;
				}
				std::size_t Evicted = 0;
				{
					const std::lock_guard Lock(Mutex);
					if (MaxEntries == 0 || MaxEstimatedBytes == 0 || Snapshot->EstimatedBytes > MaxEstimatedBytes)
					{
						Stats.RecordCandidateEvicted(1);
						return;
					}
					// Replace any older snapshot for the same family or superseded host revision
					// on the same entry so obsolete FModuleEnvironment / host snapshots are released.
					for (auto It = Entries.begin(); It != Entries.end();)
					{
						const bool bSameFamily = (*It)->FamilyDigest == Snapshot->FamilyDigest &&
						    (*It)->Bindings == Snapshot->Bindings &&
						    (*It)->bThreadBound == Snapshot->bThreadBound;
						const bool bSupersededHost = PathUtil::Equal((*It)->EntryModulePath, Snapshot->EntryModulePath) &&
						    ((*It)->Bindings != Snapshot->Bindings || (*It)->BindingRevision != Snapshot->BindingRevision);
						if (bSameFamily || bSupersededHost)
						{
							CurrentEstimatedBytes -= (*It)->EstimatedBytes;
							It = Entries.erase(It);
						}
						else
						{
							++It;
						}
					}
					CurrentEstimatedBytes += Snapshot->EstimatedBytes;
					Entries.push_back(std::move(Snapshot));
					Evicted = EnforceLimitsLocked();
				}
				Stats.RecordCandidateStored();
				Stats.RecordCandidateEvicted(Evicted);
			}

			std::shared_ptr<const FPreparedCandidateSnapshot> FindLatestForFamily(
				const FPreparedQueryKey& Key, const std::uint64_t CurrentVersion, FPreparedQueryStatsStore& Stats) const
			{
				std::shared_ptr<const FPreparedCandidateSnapshot> Found;
				{
					const std::lock_guard Lock(Mutex);
					for (auto It = Entries.rbegin(); It != Entries.rend(); ++It)
					{
						const auto& Candidate = *It;
						if (Candidate->FamilyDigest == Key.FamilyDigest &&
						    Candidate->Bindings == Key.Bindings &&
						    Candidate->BindingRevision == Key.BindingRevision &&
						    Candidate->bThreadBound == Key.bThreadBound &&
						    Candidate->WorkspaceVersion <= CurrentVersion)
						{
							Found = Candidate;
							break;
						}
					}
				}
				Stats.RecordCandidateLookup(Found != nullptr);
				return Found;
			}

			void RevokeForPath(const std::string_view Path, FPreparedQueryStatsStore& Stats)
			{
				const std::string TargetKey = PathUtil::IdentityKey(std::string(Path));
				const std::string TargetName = TargetKey.substr(TargetKey.find_last_of('/') + 1);
				std::size_t Revoked = 0;
				{
					const std::lock_guard Lock(Mutex);
					for (auto It = Entries.begin(); It != Entries.end();)
					{
						const auto& Candidate = *It;
						bool bMatches = PathUtil::IdentityKey(Candidate->EntryModulePath) == TargetKey;
						if (!bMatches)
						{
							for (const auto& Loaded : Candidate->LoadedModulePaths)
							{
								const std::string LoadedKey = PathUtil::IdentityKey(Loaded);
								if (LoadedKey == TargetKey ||
								    LoadedKey.substr(LoadedKey.find_last_of('/') + 1) == TargetName)
								{
									bMatches = true;
									break;
								}
							}
						}
						if (!bMatches)
						{
							for (const auto& Dep : Candidate->Dependencies)
							{
								if (PathUtil::IdentityKey(Dep.Path) == TargetKey)
								{
									bMatches = true;
									break;
								}
							}
						}
						if (bMatches)
						{
							CurrentEstimatedBytes -= Candidate->EstimatedBytes;
							It = Entries.erase(It);
							++Revoked;
						}
						else
						{
							++It;
						}
					}
				}
				Stats.RecordCandidateRevoked(Revoked);
			}

			void RevokeForHost(const IHostBindingCatalog* Bindings, FPreparedQueryStatsStore& Stats)
			{
				std::size_t Revoked = 0;
				{
					const std::lock_guard Lock(Mutex);
					for (auto It = Entries.begin(); It != Entries.end();)
					{
						if ((*It)->Bindings == Bindings)
						{
							CurrentEstimatedBytes -= (*It)->EstimatedBytes;
							It = Entries.erase(It);
							++Revoked;
						}
						else
						{
							++It;
						}
					}
				}
				Stats.RecordCandidateRevoked(Revoked);
			}

			void RevokeAll(FPreparedQueryStatsStore& Stats)
			{
				std::size_t Revoked = 0;
				{
					const std::lock_guard Lock(Mutex);
					Revoked = Entries.size();
					Entries.clear();
					CurrentEstimatedBytes = 0;
				}
				Stats.RecordCandidateRevoked(Revoked);
			}

			std::size_t Count() const
			{
				const std::lock_guard Lock(Mutex);
				return Entries.size();
			}

		private:
			std::size_t EnforceLimitsLocked()
			{
				std::size_t Evicted = 0;
				while (!Entries.empty() &&
				       (Entries.size() > MaxEntries || CurrentEstimatedBytes > MaxEstimatedBytes))
				{
					CurrentEstimatedBytes -= Entries.front()->EstimatedBytes;
					Entries.pop_front();
					++Evicted;
				}
				return Evicted;
			}
		};

		std::shared_ptr<const FPreparedCandidateSnapshot> MakeCandidateSnapshot(
			const FPreparedQueryKey& Key,
			const std::uint64_t WorkspaceVersion,
			const FProgramPreparationResult& Result)
		{
			if (!Result.Prepared || !Result.Prepared->IsCacheable() || !Result.Diagnostics.empty())
			{
				return nullptr;
			}
			auto Snapshot = std::make_shared<FPreparedCandidateSnapshot>();
			Snapshot->ExactDigest = Key.Digest;
			Snapshot->FamilyDigest = Key.FamilyDigest;
			Snapshot->EntryModulePath = Key.EntryModulePath;
			Snapshot->WorkspaceVersion = WorkspaceVersion;
			Snapshot->Prepared = Result.Prepared;
			Snapshot->Dependencies = Result.Dependencies;
			for (const auto& Module : Result.Prepared->GetProgram().PackageSourceModules)
			{
				Snapshot->LoadedModulePaths.push_back(Module.ModulePath);
			}
			Snapshot->Bindings = Key.Bindings;
			Snapshot->BindingRevision = Key.BindingRevision;
			Snapshot->EstimatedBytes = EstimatePreparedBytes(*Result.Prepared);
			Snapshot->bThreadBound = Key.bThreadBound;
			Snapshot->bDiagnosticFree = Result.Diagnostics.empty();
			return Snapshot;
		}

		struct FPreparationJob
		{
			FPreparedQueryKey Key;
			std::unique_ptr<FProgram> Input;
			std::atomic<std::size_t> Waiters{0};
			std::atomic<bool> Done{false};
			std::atomic<bool> TraceTaken{false};
			std::mutex Mutex;
			std::condition_variable Ready;
			FProgramPreparationResult Result;
			std::exception_ptr Failure;
			std::map<std::string, double> Stages;
			bool bReusable = false;
			bool bDeltaPrepared = false;
			double PrepareMilliseconds = 0.0;
		};

		struct FCallerPreparationJob
		{
			FPreparedQueryKey Key;
			std::thread::id OwnerThreadId;
			std::mutex Mutex;
			std::condition_variable Ready;
			bool bDone = false;
			bool bReusable = false;
			bool bLeaderCancelled = false;
			FProgramPreparationResult Result;
		};

		void RunPreparation(const std::shared_ptr<FPreparationJob>& Job,
			const std::shared_ptr<const std::atomic<bool>>& Retired,
			const std::shared_ptr<FPreparedCandidateStore>& Candidates,
			const std::shared_ptr<FPreparedQueryStatsStore>& Stats,
			const std::uint64_t WorkspaceVersion,
			FAnnotationProcessingOptions Options)
		{
			auto Program = std::move(Job->Input);
			FProgramPreparationResult Result;
			std::exception_ptr Failure;
			const auto Start = std::chrono::steady_clock::now();
			try
			{
				const FAnalysisControlScope Control(
				    [&]() { return Retired->load() || Job->Waiters.load() == 0; },
				    [&](std::string_view Name, double Milliseconds)
				    {
					    Job->Stages[std::string(Name)] += Milliseconds;
				    });
				const FAnalysisStage Stage("prepare.query");
				CheckAnalysisCancellation();
				const auto Processing = Program->CompileProcessingSession->Options;
				bool bDeltaApplied = false;
				if (Candidates && Stats)
				{
					auto PrevCandidate = Candidates->FindLatestForFamily(Job->Key, WorkspaceVersion, *Stats);
					if (PrevCandidate && PrevCandidate->Prepared && PrevCandidate->bDiagnosticFree)
					{
						FBodyOnlyDeltaOptions DeltaOpts;
						DeltaOpts.Annotation = Options;
						DeltaOpts.Processing = Processing;
						DeltaOpts.Bindings = Job->Key.Bindings;
						DeltaOpts.bAllowEquivalentHostRebind = false;
						DeltaOpts.bPreviousDiagnosticFree = PrevCandidate->bDiagnosticFree;
						auto Delta = VeroScriptProgramPreparation::TryPrepareBodyOnlyDelta(
							*PrevCandidate->Prepared, *Program, DeltaOpts);
						CheckAnalysisCancellation();
						if (Delta.bApplied && Delta.Preparation.Succeeded())
						{
							const FAnalysisStage DeltaStage("prepare.query.delta");
							Result = std::move(Delta.Preparation);
							bDeltaApplied = true;
							Job->bDeltaPrepared = true;
							Stats->RecordDeltaHit(false, Delta.ReplacedBodies);
							Program.reset();
						}
						else
						{
							Stats->RecordDeltaRejected(static_cast<std::uint8_t>(Delta.RejectReason));
						}
					}
				}
				if (!bDeltaApplied)
				{
					Result = VeroScriptProgramPreparation::Prepare(
					    std::move(Program), Options, nullptr, Job->Key.Bindings);
				}
				Job->bReusable = Result.Prepared && Result.Prepared->IsCacheable() &&
				    Result.Prepared->MatchesHost(nullptr, Job->Key.Bindings) &&
				    Result.Prepared->MatchesProcessing(Processing) &&
				    Result.Prepared->MatchesDependencies(Processing);
				CheckAnalysisCancellation();
			}
			catch (...)
			{
				Failure = std::current_exception();
			}
			const double ElapsedMs = std::chrono::duration<double, std::milli>(
				std::chrono::steady_clock::now() - Start).count();
			const bool bPublishable = Job->bReusable && !Failure && !Retired->load();
			if (bPublishable && Candidates && Stats)
			{
				Candidates->Store(MakeCandidateSnapshot(Job->Key, WorkspaceVersion, Result), *Stats);
			}
			{
				const std::lock_guard Lock(Job->Mutex);
				Job->bReusable = bPublishable;
				Job->Failure = std::move(Failure);
				Job->Result = std::move(Result);
				Job->PrepareMilliseconds = ElapsedMs;
				Job->Done.store(true);
			}
			Job->Ready.notify_all();
		}
	}

	struct FPreparedQuerySession::FImpl
	{
		struct FThreadBoundResult
		{
			FPreparedQueryKey Key;
			FProgramPreparationResult Result;
		};

		FProgramPreparationResult PrepareOnCaller(FPreparedQueryKey, std::unique_ptr<FProgram>&,
			const FAnnotationProcessingOptions&, std::optional<EWorkspaceQueryKind>);

		std::mutex Mutex;
		std::shared_ptr<std::atomic<bool>> Retired = std::make_shared<std::atomic<bool>>(false);
		std::shared_ptr<FPreparedCandidateStore> Candidates = std::make_shared<FPreparedCandidateStore>();
		std::shared_ptr<FPreparedQueryStatsStore> Stats = std::make_shared<FPreparedQueryStatsStore>();
		std::uint64_t WorkspaceVersion = 1;

		std::shared_ptr<FPreparationJob> Job;
		std::deque<std::shared_ptr<const FThreadBoundResult>> ThreadBoundResults;
		std::vector<std::shared_ptr<FCallerPreparationJob>> InFlightCallerJobs;
		std::thread Worker;
	};

	FProgramPreparationResult FPreparedQuerySession::FImpl::PrepareOnCaller(
		FPreparedQueryKey Key, std::unique_ptr<FProgram>& Program,
		const FAnnotationProcessingOptions& Annotation,
		const std::optional<EWorkspaceQueryKind> QueryKind)
	{
		// Arm single-close guard once TryPrepare commits to PrepareOnCaller.
		std::shared_ptr<FSingleCloseTaskProxy> TaskProxy;
		if (Program->ScriptCompileExtensionTask)
		{
			TaskProxy = std::make_shared<FSingleCloseTaskProxy>(Program->ScriptCompileExtensionTask);
			Program->ScriptCompileExtensionTask = TaskProxy;
		}
		FTaskCloseGuard TaskGuard(TaskProxy);

		const auto Processing = Program->CompileProcessingSession->Options;
		const auto CurrentHost = [&]()
		{
			return !Key.BindingRevision || Key.Bindings->GetRevision() == Key.BindingRevision;
		};
		const auto Validate = [&](const FPreparedProgram& Prepared)
		{
			if (!CurrentHost())
			{
				return false;
			}
			try
			{
				return TaskProxy ? TaskProxy->MatchesPreparedProgram(Prepared, Key.Bindings) :
				    Prepared.MatchesHost(nullptr, Key.Bindings) &&
				    Prepared.MatchesProcessing(Processing) && Prepared.MatchesDependencies(Processing);
			}
			catch (const FAnalysisCancelled&)
			{
				throw;
			}
			catch (const std::exception&)
			{
				return false;
			}
		};

		const auto CheckCancellationAndRecord = [&]()
		{
			if (Retired->load())
			{
				Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Retired);
				throw FAnalysisCancelled();
			}
			try
			{
				CheckAnalysisCancellation();
			}
			catch (const FAnalysisCancelled&)
			{
				Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Cancelled);
				throw;
			}
		};

		bool bBypassCache = false;
		bool bBypassInFlight = false;
		for (;;)
		{
			CheckCancellationAndRecord();

			std::shared_ptr<const FThreadBoundResult> Cached;
			std::shared_ptr<FCallerPreparationJob> PeerJob;
			std::shared_ptr<FCallerPreparationJob> OwnJob;
			bool bReentrant = false;
			{
				const std::lock_guard Lock(Mutex);
				if (Retired->load())
				{
					Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Retired);
					throw FAnalysisCancelled();
				}
				if (!bBypassCache)
				{
					for (auto It = ThreadBoundResults.rbegin(); It != ThreadBoundResults.rend(); ++It)
					{
						if ((*It)->Key == Key)
						{
							Cached = *It;
							break;
						}
					}
				}
				if (!Cached && !bBypassInFlight)
				{
					for (const auto& Active : InFlightCallerJobs)
					{
						if (Active->Key == Key)
						{
							if (Active->OwnerThreadId == std::this_thread::get_id())
							{
								bReentrant = true;
							}
							else
							{
								PeerJob = Active;
							}
							break;
						}
					}
					if (!PeerJob && !bReentrant)
					{
						OwnJob = std::make_shared<FCallerPreparationJob>();
						OwnJob->Key = Key;
						OwnJob->OwnerThreadId = std::this_thread::get_id();
						InFlightCallerJobs.push_back(OwnJob);
					}
				}
			}

			// 1. Exact completed hit (validated outside lock on this thread).
			if (Cached)
			{
				CheckCancellationAndRecord();
				if (Validate(*Cached->Result.Prepared))
				{
					FProgramPreparationResult Failed;
					if (!TaskGuard.CloseNow(Failed.Diagnostics))
					{
						Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Failed);
						return Failed;
					}
					const FAnalysisStage Stage("prepare.query.reused-validated");
					CheckCancellationAndRecord();
					Stats->RecordTerminal(EPreparedQueryTerminalOutcome::ExactHit);
					return Cached->Result;
				}
				Stats->RecordSkip(EPreparedQuerySkipReason::RevalidationRejected);
				bBypassCache = true;
				continue;
			}

			// 2. Coalesce with an in-flight leader on another thread (never hold Session.Mutex).
			if (PeerJob)
			{
				const auto WaitStart = std::chrono::steady_clock::now();
				{
					const FAnalysisStage JoinStage("prepare.query.caller.joined");
					std::unique_lock Lock(PeerJob->Mutex);
					while (!PeerJob->bDone && !Retired->load())
					{
						PeerJob->Ready.wait_for(Lock, std::chrono::milliseconds(5));
						Lock.unlock();
						CheckCancellationAndRecord();
						Lock.lock();
					}
				}
				const double WaitMs = std::chrono::duration<double, std::milli>(
					std::chrono::steady_clock::now() - WaitStart).count();
				Stats->RecordCoalescedWait(QueryKind, WaitMs);
				CheckCancellationAndRecord();

				bool bReusable = false;
				bool bLeaderCancelled = false;
				FProgramPreparationResult PeerResult;
				{
					const std::lock_guard Lock(PeerJob->Mutex);
					bReusable = PeerJob->bReusable;
					bLeaderCancelled = PeerJob->bLeaderCancelled;
					if (bReusable)
					{
						PeerResult = PeerJob->Result;
					}
				}
				if (bReusable && PeerResult.Prepared)
				{
					if (Validate(*PeerResult.Prepared))
					{
						FProgramPreparationResult Failed;
						if (!TaskGuard.CloseNow(Failed.Diagnostics))
						{
							Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Failed);
							return Failed;
						}
						const FAnalysisStage Stage("prepare.query.reused-validated");
						CheckCancellationAndRecord();
						Stats->RecordTerminal(EPreparedQueryTerminalOutcome::CoalescedHit);
						return PeerResult;
					}
					Stats->RecordSkip(EPreparedQuerySkipReason::RevalidationRejected);
					bBypassCache = true;
					bBypassInFlight = true;
					continue;
				}
				// Leader cancelled or failed: un-cancelled waiters re-compete or self-prepare.
				if (!bLeaderCancelled)
				{
					bBypassInFlight = true;
				}
				continue;
			}

			if (bReentrant)
			{
				Stats->RecordSkip(EPreparedQuerySkipReason::ReentrantCaller);
			}
			else if (!bBypassCache)
			{
				Stats->RecordSkip(EPreparedQuerySkipReason::ExactCacheMiss);
			}

			// 3. Leader (or direct re-entrant / fallback) runs preparation on THIS caller thread.
			struct FLeaderCleanup
			{
				FPreparedQuerySession::FImpl& Session;
				std::shared_ptr<FCallerPreparationJob> Job;
				bool bPublished = false;
				bool bCancelled = false;
				~FLeaderCleanup()
				{
					if (!Job) return;
					{
						const std::lock_guard SessionLock(Session.Mutex);
						auto& Jobs = Session.InFlightCallerJobs;
						Jobs.erase(std::remove(Jobs.begin(), Jobs.end(), Job), Jobs.end());
					}
					{
						const std::lock_guard JobLock(Job->Mutex);
						if (!bPublished)
						{
							Job->bReusable = false;
							Job->bLeaderCancelled = bCancelled;
						}
						Job->bDone = true;
					}
					Job->Ready.notify_all();
				}
			} LeaderCleanup{*this, OwnJob};

			if (OwnJob)
			{
				const FAnalysisStage StartedStage("prepare.query.caller.started");
			}

			const auto PrepareStart = std::chrono::steady_clock::now();
			FProgramPreparationResult Result;
			bool bDeltaPrepared = false;
			try
			{
				FAnalysisStage Stage("prepare.query.caller");
				bool bDeltaApplied = false;
				if (Candidates && Stats)
				{
					auto PrevCandidate = Candidates->FindLatestForFamily(Key, WorkspaceVersion, *Stats);
					if (PrevCandidate && PrevCandidate->Prepared && PrevCandidate->bDiagnosticFree)
					{
						FBodyOnlyDeltaOptions DeltaOpts;
						DeltaOpts.Annotation = Annotation;
						DeltaOpts.Processing = Processing;
						DeltaOpts.Bindings = Key.Bindings;
						DeltaOpts.bAllowEquivalentHostRebind = false;
						DeltaOpts.bPreviousDiagnosticFree = PrevCandidate->bDiagnosticFree;
						auto Delta = VeroScriptProgramPreparation::TryPrepareBodyOnlyDelta(
							*PrevCandidate->Prepared, *Program, DeltaOpts);
						CheckAnalysisCancellation();
						if (Delta.bApplied && Delta.Preparation.Succeeded())
						{
							const FAnalysisStage DeltaStage("prepare.query.caller.delta");
							Result = std::move(Delta.Preparation);
							bDeltaApplied = true;
							bDeltaPrepared = true;
							Stats->RecordDeltaHit(true, Delta.ReplacedBodies);
							Program.reset();
						}
						else
						{
							Stats->RecordDeltaRejected(static_cast<std::uint8_t>(Delta.RejectReason));
						}
					}
				}
				if (!bDeltaApplied)
				{
					Result = VeroScriptProgramPreparation::Prepare(
					    std::move(Program), Annotation, nullptr, Key.Bindings);
				}
			}
			catch (const FAnalysisCancelled&)
			{
				LeaderCleanup.bCancelled = true;
				Stats->RecordTerminal(Retired->load()
					? EPreparedQueryTerminalOutcome::Retired
					: EPreparedQueryTerminalOutcome::Cancelled);
				throw;
			}
			catch (...)
			{
				Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Failed);
				throw;
			}
			const double PrepareMs = std::chrono::duration<double, std::milli>(
				std::chrono::steady_clock::now() - PrepareStart).count();
			Stats->RecordPrepareKind(QueryKind, PrepareMs);

			// If Prepare returned early without closing the task, close it now on this thread
			// while preserving the original error and appending any cleanup diagnostics.
			if (TaskGuard.NeedsClose())
			{
				std::vector<FScriptError> CloseDiagnostics;
				const bool bClosedOk = TaskGuard.CloseNow(CloseDiagnostics);
				if (!bClosedOk)
				{
					Result.Prepared.reset();
					Result.Diagnostics.insert(Result.Diagnostics.end(),
						CloseDiagnostics.begin(), CloseDiagnostics.end());
				}
			}

			CheckCancellationAndRecord();

			const bool bCacheable = Result.Prepared && Result.Prepared->IsCacheable() &&
			    (TaskProxy ? CurrentHost() : Validate(*Result.Prepared));
			if (bCacheable)
			{
				auto Ready = std::make_shared<FThreadBoundResult>(FThreadBoundResult{Key, Result});
				{
					const std::lock_guard Lock(Mutex);
					if (Retired->load())
					{
						LeaderCleanup.bCancelled = true;
						Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Retired);
						throw FAnalysisCancelled();
					}
					for (auto It = ThreadBoundResults.begin(); It != ThreadBoundResults.end();)
					{
						const bool bSupersededHost = PathUtil::Equal((*It)->Key.EntryModulePath, Key.EntryModulePath) &&
						    ((*It)->Key.Bindings != Key.Bindings || (*It)->Key.BindingRevision != Key.BindingRevision);
						if ((*It)->Key == Key || bSupersededHost)
						{
							It = ThreadBoundResults.erase(It);
						}
						else
						{
							++It;
						}
					}
					ThreadBoundResults.push_back(std::move(Ready));
					while (ThreadBoundResults.size() > MaxThreadBoundCacheEntries)
					{
						ThreadBoundResults.pop_front();
					}
				}
				Candidates->Store(MakeCandidateSnapshot(Key, WorkspaceVersion, Result), *Stats);
				if (OwnJob)
				{
					const std::lock_guard JobLock(OwnJob->Mutex);
					OwnJob->Result = Result;
					OwnJob->bReusable = true;
					LeaderCleanup.bPublished = true;
				}
			}

			Stats->RecordTerminal(Result.Succeeded()
				? (bDeltaPrepared ? EPreparedQueryTerminalOutcome::DeltaPrepared
				                  : EPreparedQueryTerminalOutcome::PreparedCaller)
				: EPreparedQueryTerminalOutcome::Failed);
			return Result;
		}
	}

	FPreparedQuerySession::FPreparedQuerySession() : Impl(std::make_unique<FImpl>())
	{
	}

	FPreparedQuerySession::FPreparedQuerySession(std::unique_ptr<FImpl> InImpl)
		: Impl(std::move(InImpl))
	{
	}

	FPreparedQuerySession::~FPreparedQuerySession()
	{
		Retire();
		if (Impl->Worker.joinable())
		{
			Impl->Worker.join();
		}
	}

	std::shared_ptr<FPreparedQuerySession> FPreparedQuerySession::CreateNextVersion(
		const FPreparedQuerySession& Previous)
	{
		auto NextImpl = std::make_unique<FImpl>();
		NextImpl->Candidates = Previous.Impl->Candidates;
		NextImpl->Stats = Previous.Impl->Stats;
		NextImpl->WorkspaceVersion = Previous.Impl->WorkspaceVersion + 1u;
		return std::shared_ptr<FPreparedQuerySession>(new FPreparedQuerySession(std::move(NextImpl)));
	}

	void FPreparedQuerySession::Retire()
	{
		std::shared_ptr<FPreparationJob> BackgroundJob;
		std::vector<std::shared_ptr<FCallerPreparationJob>> CallerJobs;
		{
			const std::lock_guard Lock(Impl->Mutex);
			Impl->Retired->store(true);
			BackgroundJob = Impl->Job;
			CallerJobs = Impl->InFlightCallerJobs;
		}
		if (BackgroundJob)
		{
			const std::lock_guard JobLock(BackgroundJob->Mutex);
			BackgroundJob->Ready.notify_all();
		}
		for (const auto& CallerJob : CallerJobs)
		{
			const std::lock_guard JobLock(CallerJob->Mutex);
			CallerJob->Ready.notify_all();
		}
	}

	bool FPreparedQuerySession::IsRetired() const
	{
		return Impl->Retired->load();
	}

	std::uint64_t FPreparedQuerySession::GetWorkspaceVersion() const
	{
		return Impl->WorkspaceVersion;
	}

	FPreparedQueryStatsSnapshot FPreparedQuerySession::GetStats() const
	{
		return Impl->Stats->Read();
	}

	void FPreparedQuerySession::ResetStats() const
	{
		Impl->Stats->Reset();
	}

	void FPreparedQuerySession::RecordQueryKindMetrics(
		const EWorkspaceQueryKind Kind, const double QueryMilliseconds, const bool bStale) const
	{
		Impl->Stats->RecordQueryKind(Kind, QueryMilliseconds, bStale);
	}

	void FPreparedQuerySession::SetCandidateLimits(
		const std::size_t MaxEntries, const std::size_t MaxEstimatedBytes)
	{
		Impl->Candidates->SetLimits(MaxEntries, MaxEstimatedBytes, *Impl->Stats);
	}

	void FPreparedQuerySession::RevokeCandidatesForPath(const std::string_view Path)
	{
		Impl->Candidates->RevokeForPath(Path, *Impl->Stats);
	}

	void FPreparedQuerySession::RevokeCandidatesForHost(const IHostBindingCatalog* Bindings)
	{
		Impl->Candidates->RevokeForHost(Bindings, *Impl->Stats);
	}

	void FPreparedQuerySession::RevokeAllCandidates()
	{
		Impl->Candidates->RevokeAll(*Impl->Stats);
	}

	std::size_t FPreparedQuerySession::CandidateCount() const
	{
		return Impl->Candidates->Count();
	}

	std::shared_ptr<const FPreparedCandidateSnapshot> FPreparedQuerySession::FindPreviousCandidate(
		const FProgram& Program,
		const FAnnotationProcessingOptions& Annotation,
		const FCompileProcessingOptions& Processing,
		const std::vector<std::string_view>& Defines,
		const std::vector<FPredefinedMacro>& PredefinedMacros,
		const IHostBindingCatalog* Bindings) const
	{
		EPreparedQuerySkipReason SkipReason = EPreparedQuerySkipReason::None;
		const auto Key = MakeKey(Program, Annotation, Processing, Defines, PredefinedMacros, Bindings, SkipReason);
		if (!Key)
		{
			return nullptr;
		}
		return Impl->Candidates->FindLatestForFamily(*Key, Impl->WorkspaceVersion, *Impl->Stats);
	}

	bool FPreparedQuerySession::ComputeExactKeyDigest(
		const FProgram& Program,
		const FAnnotationProcessingOptions& Annotation,
		const FCompileProcessingOptions& Processing,
		const std::vector<std::string_view>& Defines,
		const std::vector<FPredefinedMacro>& PredefinedMacros,
		const IHostBindingCatalog* Bindings,
		std::array<std::uint8_t, 32>& OutDigest,
		EPreparedQuerySkipReason* OutSkipReason)
	{
		EPreparedQuerySkipReason SkipReason = EPreparedQuerySkipReason::None;
		const auto Key = MakeKey(Program, Annotation, Processing, Defines, PredefinedMacros, Bindings, SkipReason);
		if (OutSkipReason)
		{
			*OutSkipReason = SkipReason;
		}
		if (!Key)
		{
			OutDigest.fill(0);
			return false;
		}
		OutDigest = Key->Digest;
		return true;
	}

	thread_local const FPreparedQueryScope* FPreparedQueryScope::Current = nullptr;

	FPreparedQueryScope::FPreparedQueryScope(
		std::shared_ptr<FPreparedQuerySession> InSession,
		const std::optional<EWorkspaceQueryKind> InQueryKind)
		: Session(std::move(InSession)), QueryKind(InQueryKind), Previous(Current)
	{
		Current = this;
	}

	FPreparedQueryScope::~FPreparedQueryScope()
	{
		Current = Previous;
	}

	void FPreparedQueryScope::CheckCurrent()
	{
		if (Current && Current->Session && Current->Session->Impl->Retired->load())
		{
			throw FAnalysisCancelled();
		}
		CheckAnalysisCancellation();
	}

	bool FPreparedQueryScope::IsCurrentSessionRetired()
	{
		return Current && Current->Session && Current->Session->Impl->Retired->load();
	}

	const char* FPreparedQueryScope::SkipReasonStageName(const EPreparedQuerySkipReason Reason)
	{
		switch (Reason)
		{
		case EPreparedQuerySkipReason::NotEnteredNonExactSource: return "prepare.query.skip.not_exact_source";
		case EPreparedQuerySkipReason::NotEnteredFileCompile: return "prepare.query.skip.file_compile";
		case EPreparedQuerySkipReason::NotEnteredNativeFunctions: return "prepare.query.skip.native_functions";
		case EPreparedQuerySkipReason::NotEnteredProcessorReadObservation: return "prepare.query.skip.processor_read_observation";
		case EPreparedQuerySkipReason::NoActiveSession: return "prepare.query.skip.no_active_session";
		case EPreparedQuerySkipReason::DeclarationsAlreadyPrepared: return "prepare.query.skip.already_prepared";
		case EPreparedQuerySkipReason::MissingSourceMetadata: return "prepare.query.skip.missing_source_metadata";
		case EPreparedQuerySkipReason::MissingProcessingSession: return "prepare.query.skip.missing_processing_session";
		case EPreparedQuerySkipReason::PrecompiledModule: return "prepare.query.skip.precompiled_module";
		case EPreparedQuerySkipReason::ExistingAnnotationDependencies: return "prepare.query.skip.existing_annotation_dependencies";
		case EPreparedQuerySkipReason::ExistingGeneratedOperations: return "prepare.query.skip.existing_generated_operations";
		case EPreparedQuerySkipReason::ActiveConstantEvaluation: return "prepare.query.skip.active_constant_evaluation";
		case EPreparedQuerySkipReason::LegacyAnnotationOptions: return "prepare.query.skip.legacy_annotation_options";
		case EPreparedQuerySkipReason::CustomProcessingCallbacks: return "prepare.query.skip.custom_processing_callbacks";
		case EPreparedQuerySkipReason::NonCacheableProcessingSession: return "prepare.query.skip.non_cacheable_processing";
		case EPreparedQuerySkipReason::ProcessingSessionHasDiagnostics: return "prepare.query.skip.processing_diagnostics";
		case EPreparedQuerySkipReason::ProcessingSessionHasReplayOps: return "prepare.query.skip.processing_replay_ops";
		case EPreparedQuerySkipReason::EmptyPackageSourceModules: return "prepare.query.skip.empty_source_modules";
		case EPreparedQuerySkipReason::IncompletePreprocessLineMaps: return "prepare.query.skip.incomplete_line_maps";
		case EPreparedQuerySkipReason::NonCacheableExtensionTask: return "prepare.query.skip.non_cacheable_task";
		case EPreparedQuerySkipReason::UnfrozenOrUnversionedProcessor: return "prepare.query.skip.unfrozen_or_unversioned_processor";
		case EPreparedQuerySkipReason::UnstableExternalHostBindings: return "prepare.query.skip.unstable_external_bindings";
		case EPreparedQuerySkipReason::UnexpectedDependenciesWithoutThreadBound: return "prepare.query.skip.unexpected_dependencies";
		case EPreparedQuerySkipReason::MissingRawDocument: return "prepare.query.skip.missing_raw_document";
		case EPreparedQuerySkipReason::MetadataDepthExceeded: return "prepare.query.skip.metadata_depth_exceeded";
		case EPreparedQuerySkipReason::BackgroundBusyDifferentKey: return "prepare.query.skip.background_busy";
		case EPreparedQuerySkipReason::WorkerThreadStartFailed: return "prepare.query.skip.worker_start_failed";
		case EPreparedQuerySkipReason::ReentrantCaller: return "prepare.query.skip.reentrant_caller";
		case EPreparedQuerySkipReason::ExactCacheMiss: return "prepare.query.skip.exact_miss";
		case EPreparedQuerySkipReason::RevalidationRejected: return "prepare.query.skip.revalidation_rejected";
		case EPreparedQuerySkipReason::DeltaRejected: return "prepare.query.skip.delta_rejected";
		default: return "prepare.query.skip.unknown";
		}
	}

	void FPreparedQueryScope::RecordNotEntered(const EPreparedQuerySkipReason Reason)
	{
		RecordSkip(Reason);
	}

	void FPreparedQueryScope::RecordSkip(const EPreparedQuerySkipReason Reason)
	{
		if (Current && Current->Session)
		{
			Current->Session->Impl->Stats->RecordSkip(Reason);
		}
		else if (Reason != EPreparedQuerySkipReason::None &&
		         ActiveAnalysisControl && ActiveAnalysisControl->RecordStage)
		{
			try
			{
				ActiveAnalysisControl->RecordStage(SkipReasonStageName(Reason), 0.0);
			}
			catch (...)
			{
			}
		}
	}

	void FPreparedQueryScope::RecordTerminal(const EPreparedQueryTerminalOutcome Outcome)
	{
		if (Current && Current->Session)
		{
			Current->Session->Impl->Stats->RecordTerminal(Outcome);
		}
	}

	void FPreparedQueryScope::RecordDeltaRejected()
	{
		RecordSkip(EPreparedQuerySkipReason::DeltaRejected);
	}

	std::optional<FProgramPreparationResult> FPreparedQueryScope::TryPrepare(
		std::unique_ptr<FProgram>& Program,
		const FAnnotationProcessingOptions& Annotation,
		const FCompileProcessingOptions& Processing,
		const std::vector<std::string_view>& Defines,
		const std::vector<FPredefinedMacro>& PredefinedMacros,
		const IHostBindingCatalog* Bindings)
	{
		if (!Current || !Current->Session)
		{
			RecordSkip(EPreparedQuerySkipReason::NoActiveSession);
			return std::nullopt;
		}
		auto& Session = *Current->Session->Impl;
		const auto QueryKind = Current->QueryKind;
		EPreparedQuerySkipReason SkipReason = EPreparedQuerySkipReason::None;
		std::optional<FPreparedQueryKey> Key;
		try
		{
			Key = MakeKey(*Program, Annotation, Processing, Defines, PredefinedMacros, Bindings, SkipReason);
		}
		catch (const FAnalysisCancelled&)
		{
			Session.Stats->RecordTerminal(Session.Retired->load()
				? EPreparedQueryTerminalOutcome::Retired
				: EPreparedQueryTerminalOutcome::Cancelled);
			throw;
		}
		if (!Key)
		{
			Session.Stats->RecordSkip(SkipReason);
			return std::nullopt;
		}
		try
		{
			CheckAnalysisCancellation();
		}
		catch (const FAnalysisCancelled&)
		{
			Session.Stats->RecordTerminal(Session.Retired->load()
				? EPreparedQueryTerminalOutcome::Retired
				: EPreparedQueryTerminalOutcome::Cancelled);
			throw;
		}
		if (Key->bThreadBound)
		{
			return Session.PrepareOnCaller(std::move(*Key), Program, Annotation, QueryKind);
		}

		std::shared_ptr<FPreparationJob> Job;
		bool bJoined = false;
		bool bAlreadyCompleted = false;
		{
			const std::lock_guard Lock(Session.Mutex);
			if (Session.Retired->load())
			{
				Session.Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Retired);
				throw FAnalysisCancelled();
			}
			const auto& Active = Session.Job;
			if (Active && Active->Key == *Key &&
			    (Active->Done.load() ? Active->bReusable : Active->Waiters.load() != 0))
			{
				Job = Active;
				++Job->Waiters;
				bJoined = true;
				bAlreadyCompleted = Active->Done.load();
			}
			else
			{
				if (Active && !Active->Done.load())
				{
					// Keep one bounded worker per workspace version. Requests for
					// distinct preparations can still use the synchronous path.
					Session.Stats->RecordSkip(EPreparedQuerySkipReason::BackgroundBusyDifferentKey);
					return std::nullopt;
				}
				if (Session.Worker.joinable())
				{
					Session.Worker.join();
				}
				Job = std::make_shared<FPreparationJob>();
				Job->Key = std::move(*Key);
				Job->Waiters.store(1);
				Job->Input = std::move(Program);
				try
				{
					Session.Worker = std::thread(RunPreparation, Job, Session.Retired,
						Session.Candidates, Session.Stats, Session.WorkspaceVersion, Annotation);
				}
				catch (const std::system_error&)
				{
					Program = std::move(Job->Input);
					Session.Stats->RecordSkip(EPreparedQuerySkipReason::WorkerThreadStartFailed);
					return std::nullopt;
				}
				Session.Job = Job;
			}
		}
		if (!bJoined)
		{
			Session.Stats->RecordSkip(EPreparedQuerySkipReason::ExactCacheMiss);
		}
		struct FWaiter
		{
			FPreparationJob& Job;
			std::mutex& RegistrationMutex;
			~FWaiter()
			{
				const std::lock_guard Lock(RegistrationMutex);
				--Job.Waiters;
			}
		} Waiter{*Job, Session.Mutex};
		{
			const FAnalysisStage Stage(bJoined ? "prepare.query.joined" : "prepare.query.started");
		}
		const auto WaitStart = std::chrono::steady_clock::now();
		{
			std::unique_lock Lock(Job->Mutex);
			while (!Job->Done.load() && !Session.Retired->load())
			{
				Job->Ready.wait_for(Lock, std::chrono::milliseconds(5));
				Lock.unlock();
				try
				{
					CheckAnalysisCancellation();
				}
				catch (const FAnalysisCancelled&)
				{
					Session.Stats->RecordTerminal(Session.Retired->load()
						? EPreparedQueryTerminalOutcome::Retired
						: EPreparedQueryTerminalOutcome::Cancelled);
					throw;
				}
				Lock.lock();
			}
		}
		const double WaitMs = std::chrono::duration<double, std::milli>(
			std::chrono::steady_clock::now() - WaitStart).count();
		if (bJoined && !bAlreadyCompleted)
		{
			Session.Stats->RecordCoalescedWait(QueryKind, WaitMs);
		}
		if (Session.Retired->load())
		{
			Session.Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Retired);
			throw FAnalysisCancelled();
		}
		try
		{
			CheckAnalysisCancellation();
		}
		catch (const FAnalysisCancelled&)
		{
			Session.Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Cancelled);
			throw;
		}
		if (Job->Failure)
		{
			try
			{
				std::rethrow_exception(Job->Failure);
			}
			catch (const FAnalysisCancelled&)
			{
				Session.Stats->RecordTerminal(Session.Retired->load()
					? EPreparedQueryTerminalOutcome::Retired
					: EPreparedQueryTerminalOutcome::Cancelled);
				throw;
			}
			catch (...)
			{
				Session.Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Failed);
				throw;
			}
		}
		if (ActiveAnalysisControl && ActiveAnalysisControl->RecordStage && !Job->TraceTaken.exchange(true))
		{
			for (const auto& [Name, Milliseconds] : Job->Stages)
			{
				try
				{
					ActiveAnalysisControl->RecordStage(Name, Milliseconds);
				}
				catch (...)
				{
				}
			}
		}
		try
		{
			CheckCurrent();
		}
		catch (const FAnalysisCancelled&)
		{
			Session.Stats->RecordTerminal(Session.Retired->load()
				? EPreparedQueryTerminalOutcome::Retired
				: EPreparedQueryTerminalOutcome::Cancelled);
			throw;
		}
		if (!bJoined)
		{
			Session.Stats->RecordPrepareKind(QueryKind, Job->PrepareMilliseconds);
		}
		if (!Job->Result.Succeeded())
		{
			Session.Stats->RecordTerminal(EPreparedQueryTerminalOutcome::Failed);
		}
		else if (bAlreadyCompleted)
		{
			Session.Stats->RecordTerminal(EPreparedQueryTerminalOutcome::ExactHit);
		}
		else if (bJoined)
		{
			Session.Stats->RecordTerminal(EPreparedQueryTerminalOutcome::CoalescedHit);
		}
		else if (Job->bDeltaPrepared)
		{
			Session.Stats->RecordTerminal(EPreparedQueryTerminalOutcome::DeltaPrepared);
		}
		else
		{
			Session.Stats->RecordTerminal(EPreparedQueryTerminalOutcome::PreparedBackground);
		}
		return Job->Result;
	}
}
