// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	namespace Detail
	{
		struct FAnnotationImageBudget
		{
			std::size_t Bytes = 0, Entries = 0;
		};
		thread_local FAnnotationImageBudget* AnnotationImageBudget = nullptr;
		struct FAnnotationImageGuard
		{
			FAnnotationImageGuard()
			{
				AnnotationImageBudget = &Budget;
			}

			~FAnnotationImageGuard()
			{
				AnnotationImageBudget = Previous;
			}

			FAnnotationImageBudget Budget;

			FAnnotationImageBudget* Previous = AnnotationImageBudget;
		};
		std::size_t AnnotationBytesRemaining()
		{
			return 64u * 1024u * 1024u - (AnnotationImageBudget ? AnnotationImageBudget->Bytes : 0);
		}
		bool ReserveAnnotationEntries(std::size_t Count)
		{
			if (!AnnotationImageBudget) return Count <= 65536;
			if (Count > 65536 - AnnotationImageBudget->Entries) return false;
			AnnotationImageBudget->Entries += Count;
			return true;
		}
		bool ConsumeAnnotationBytes(std::size_t Count)
		{
			if (Count > AnnotationBytesRemaining()) return false;
			if (AnnotationImageBudget)
			{
				AnnotationImageBudget->Bytes += Count;
			}

			return true;
		}

		constexpr bool CanReadBytes(
		    const std::size_t Size,
		    const std::size_t Offset,
		    const std::size_t Count) noexcept
		{
			return Offset <= Size && Count <= Size - Offset;
		}

		bool WriteString(std::vector<std::uint8_t>& Buffer, const std::string& Value)
		{
			if (Value.size() > 0xFFFFFFFFu)
			{
				return false;
			}
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Value.size()));
			for (const char Character : Value)
			{
				Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Character));
			}
			return true;
		}

		bool ReadString(
		    const std::uint8_t* Data,
		    const std::size_t Size,
		    std::size_t& Offset,
		    std::string& OutValue,
		    std::string& OutError)
		{
			if (Offset > Size || Size - Offset < 4)
			{
				OutError = "unexpected end of bytecode while reading string length";
				return false;
			}
			const std::uint32_t Length = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			if (Length > Size - Offset)
			{
				OutError = "unexpected end of bytecode while reading string data";
				return false;
			}
			OutValue.assign(reinterpret_cast<const char*>(Data + Offset), Length);
			Offset += Length;
			return true;
		}

		void WriteConstant(std::vector<std::uint8_t>& Buffer, const FBytecodeConstant& Constant)
		{
			Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Constant.Kind));
			switch (Constant.Kind)
			{
			case EConstantKind::I8:
				{
					Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Constant.I8));
					break;
				}
			case EConstantKind::U8:
				{
					Bytecode::WriteU8(Buffer, Constant.U8);
					break;
				}
			case EConstantKind::I16:
				{
					Bytecode::WriteU16LE(Buffer, static_cast<std::uint16_t>(Constant.I16));
					break;
				}
			case EConstantKind::U16:
				{
					Bytecode::WriteU16LE(Buffer, Constant.U16);
					break;
				}
			case EConstantKind::I32:
				{
					Bytecode::WriteI32LE(Buffer, Constant.I32);
					break;
				}
			case EConstantKind::U32:
				{
					Bytecode::WriteU32LE(Buffer, Constant.U32);
					break;
				}
			case EConstantKind::I64:
				{
					Bytecode::WriteU64LE(Buffer, static_cast<std::uint64_t>(Constant.I64));
					break;
				}
			case EConstantKind::U64:
				{
					Bytecode::WriteU64LE(Buffer, Constant.U64);
					break;
				}
			case EConstantKind::F64:
				{
					Bytecode::WriteF64LE(Buffer, Constant.F64);
					break;
				}
			case EConstantKind::F32:
				{
					Bytecode::WriteF32LE(Buffer, Constant.F32);
					break;
				}
			case EConstantKind::Bool:
				{
					Bytecode::WriteU8(Buffer, Constant.Bool ? 1 : 0);
					break;
				}
			case EConstantKind::Str:
				{
					Bytecode::WriteU16LE(Buffer, Constant.StringIndex);
					Bytecode::WriteU8(Buffer, Constant.bIsLinkageString ? 1u : 0u);
					break;
				}
			case EConstantKind::WStr:
				{
					Bytecode::WriteU16LE(Buffer, Constant.StringIndex);
					break;
				}
			case EConstantKind::Enum:
				{
					Bytecode::WriteU64LE(
					    Buffer, static_cast<std::uint64_t>(Constant.I64));
					Bytecode::WriteU16LE(Buffer, Constant.StringIndex);
					break;
				}
			default:
				{
					break;
				}
			}
		}

		bool ReadConstant(
		    const std::uint8_t* Data,
		    const std::size_t Size,
		    std::size_t& Offset,
		    FBytecodeConstant& OutConstant,
		    std::string& OutError)
		{
			if (!CanReadBytes(Size, Offset, 1))
			{
				OutError = "unexpected end of bytecode while reading constant";
				return false;
			}
			OutConstant.Kind = static_cast<EConstantKind>(Data[Offset++]);
			OutConstant.bIsLinkageString = false;
			switch (OutConstant.Kind)
			{
			case EConstantKind::I8:
				{
					if (!CanReadBytes(Size, Offset, 1))
					{
						OutError = "unexpected end of bytecode while reading i8 constant";
						return false;
					}
					OutConstant.I8 = static_cast<std::int8_t>(Data[Offset++]);
					return true;
				}
			case EConstantKind::U8:
				{
					if (!CanReadBytes(Size, Offset, 1))
					{
						OutError = "unexpected end of bytecode while reading u8 constant";
						return false;
					}
					OutConstant.U8 = Data[Offset++];
					return true;
				}
			case EConstantKind::I16:
				{
					if (!CanReadBytes(Size, Offset, 2))
					{
						OutError = "unexpected end of bytecode while reading i16 constant";
						return false;
					}
					OutConstant.I16 = static_cast<std::int16_t>(Bytecode::ReadU16LE(Data + Offset));
					Offset += 2;
					return true;
				}
			case EConstantKind::U16:
				{
					if (!CanReadBytes(Size, Offset, 2))
					{
						OutError = "unexpected end of bytecode while reading u16 constant";
						return false;
					}
					OutConstant.U16 = Bytecode::ReadU16LE(Data + Offset);
					Offset += 2;
					return true;
				}
			case EConstantKind::I32:
				{
					if (!CanReadBytes(Size, Offset, 4))
					{
						OutError = "unexpected end of bytecode while reading i32 constant";
						return false;
					}
					OutConstant.I32 = Bytecode::ReadI32LE(Data + Offset);
					Offset += 4;
					return true;
				}
			case EConstantKind::U32:
				{
					if (!CanReadBytes(Size, Offset, 4))
					{
						OutError = "unexpected end of bytecode while reading u32 constant";
						return false;
					}
					OutConstant.U32 = Bytecode::ReadU32LE(Data + Offset);
					Offset += 4;
					return true;
				}
			case EConstantKind::I64:
				{
					if (!CanReadBytes(Size, Offset, 8))
					{
						OutError = "unexpected end of bytecode while reading i64 constant";
						return false;
					}
					OutConstant.I64 =
					    static_cast<std::int64_t>(Bytecode::ReadU64LE(Data + Offset));
					Offset += 8;
					return true;
				}
			case EConstantKind::U64:
				{
					if (!CanReadBytes(Size, Offset, 8))
					{
						OutError = "unexpected end of bytecode while reading u64 constant";
						return false;
					}
					OutConstant.U64 = Bytecode::ReadU64LE(Data + Offset);
					Offset += 8;
					return true;
				}
			case EConstantKind::F64:
				{
					if (!CanReadBytes(Size, Offset, 8))
					{
						OutError = "unexpected end of bytecode while reading f64 constant";
						return false;
					}
					OutConstant.F64 = Bytecode::ReadF64LE(Data + Offset);
					Offset += 8;
					return true;
				}
			case EConstantKind::F32:
				{
					if (!CanReadBytes(Size, Offset, 4))
					{
						OutError = "unexpected end of bytecode while reading f32 constant";
						return false;
					}
					OutConstant.F32 = Bytecode::ReadF32LE(Data + Offset);
					Offset += 4;
					return true;
				}
			case EConstantKind::Bool:
				{
					if (!CanReadBytes(Size, Offset, 1))
					{
						OutError = "unexpected end of bytecode while reading bool constant";
						return false;
					}
					if (Data[Offset] > 1u)
					{
						OutError = "invalid bool constant encoding";
						return false;
					}
					OutConstant.Bool = Data[Offset++] != 0;
					return true;
				}
			case EConstantKind::Str:
			case EConstantKind::WStr:
				{
					const std::size_t Bytes = OutConstant.Kind == EConstantKind::Str ? 3u : 2u;
					if (!CanReadBytes(Size, Offset, Bytes))
					{
						OutError = "unexpected end of bytecode while reading string constant";
						return false;
					}
					OutConstant.StringIndex = Bytecode::ReadU16LE(Data + Offset);
					Offset += 2;
					if (OutConstant.Kind == EConstantKind::Str)
					{
						if (Data[Offset] > 1u)
						{
							OutError = "invalid string constant linkage role";
							return false;
						}
						OutConstant.bIsLinkageString = Data[Offset++] != 0u;
					}
					return true;
				}
			case EConstantKind::Enum:
				{
					if (!CanReadBytes(Size, Offset, 10))
					{
						OutError = "unexpected end of bytecode while reading enum constant";
						return false;
					}
					OutConstant.I64 =
					    static_cast<std::int64_t>(Bytecode::ReadU64LE(Data + Offset));
					OutConstant.StringIndex = Bytecode::ReadU16LE(Data + Offset + 8);
					Offset += 10;
					return true;
				}
			default:
				{
					OutError = "invalid constant kind in bytecode";
					return false;
				}
			}
		}

		bool WriteWString(std::vector<std::uint8_t>& Buffer, const std::u16string& Value)
		{
			if (Value.size() > 0xFFFFFFFFu)
			{
				return false;
			}
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Value.size()));
			for (const char16_t Character : Value)
			{
				Bytecode::WriteU16LE(Buffer, static_cast<std::uint16_t>(Character));
			}
			return true;
		}

		bool ReadWString(
		    const std::uint8_t* Data,
		    const std::size_t Size,
		    std::size_t& Offset,
		    std::u16string& OutValue,
		    std::string& OutError)
		{
			if (Offset > Size || Size - Offset < 4)
			{
				OutError = "unexpected end of bytecode while reading wstring length";
				return false;
			}
			const std::uint32_t Length = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			if (static_cast<std::size_t>(Length) > (Size - Offset) / 2)
			{
				OutError = "unexpected end of bytecode while reading wstring data";
				return false;
			}
			OutValue.clear();
			OutValue.reserve(Length);
			for (std::uint32_t Index = 0; Index < Length; ++Index)
			{
				OutValue.push_back(static_cast<char16_t>(Bytecode::ReadU16LE(Data + Offset)));
				Offset += 2;
			}
			return true;
		}

		bool WriteBytes(
		    std::vector<std::uint8_t>& Buffer,
		    const std::vector<std::uint8_t>& Bytes)
		{
			if (Bytes.size() > std::numeric_limits<std::uint32_t>::max())
			{
				return false;
			}
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Bytes.size()));
			for (const std::uint8_t Byte : Bytes)
			{
				Bytecode::WriteU8(Buffer, Byte);
			}
			return true;
		}

		bool ReadBytes(
		    const std::uint8_t* Data,
		    const std::size_t Size,
		    std::size_t& Offset,
		    std::vector<std::uint8_t>& OutBytes,
		    std::string& OutError)
		{
			if (Offset > Size || Size - Offset < 4)
			{
				OutError = "unexpected end of bytecode while reading byte length";
				return false;
			}
			const std::uint32_t Length = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			if (Length > Size - Offset)
			{
				OutError = "unexpected end of bytecode while reading byte data";
				return false;
			}
			OutBytes.assign(Data + Offset, Data + Offset + Length);
			Offset += Length;
			return true;
		}

		// Reject pathological section sizes that cannot fit in remaining bytes.
		constexpr std::uint32_t kMaxBytecodeSectionEntries = 1u << 22; // 4M

		bool ReadCount(
		    const std::uint8_t* Data,
		    const std::size_t Size,
		    std::size_t& Offset,
		    std::uint32_t& OutCount,
		    std::string& OutError,
		    const std::size_t MinBytesPerEntry = 1)
		{
			if (Offset > Size || Size - Offset < 4)
			{
				OutError = "unexpected end of bytecode while reading section count";
				return false;
			}
			OutCount = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			if (OutCount > kMaxBytecodeSectionEntries)
			{
				OutError = "bytecode section count exceeds safety limit";
				return false;
			}
			if (MinBytesPerEntry > 0 && OutCount > 0)
			{
				const std::size_t Remaining = Size - Offset;
				if (OutCount > Remaining / MinBytesPerEntry)
				{
					OutError = "bytecode section count exceeds remaining file size";
					return false;
				}
			}
			return true;
		}

		bool WriteTemplateParameters(std::vector<std::uint8_t>& Buffer, const FTemplateParameterList& List)
		{
			const auto& Parameters = List.GetParameters();
			if (Parameters.size() > 65536) return false;
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Parameters.size()));
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(List.GetEnclosingCount()));
			for (const auto& Parameter : Parameters)
			{
				Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Parameter.Kind));
				for (const auto* Value : {&Parameter.Id, &Parameter.Name, &Parameter.Namespace,
				         &Parameter.ValueTypeName, &Parameter.DefaultTypeName, &Parameter.DefaultSource})
				{
					if (!WriteString(Buffer, *Value)) return false;
				}
				Bytecode::WriteU32LE(Buffer, Parameter.Location.Line);
				Bytecode::WriteU32LE(Buffer, Parameter.Location.Column);
			}
			return true;
		}

		bool ReadTemplateParameters(const std::uint8_t* Data, const std::size_t Size, std::size_t& Offset,
		    FTemplateParameterList& List, std::string& Error)
		{
			std::uint32_t ParameterCount = 0;
			if (!ReadCount(Data, Size, Offset, ParameterCount, Error, 33) || ParameterCount > 65536 || !CanReadBytes(Size, Offset, 4))
			{
				Error = "invalid template parameter count";
				return false;
			}
			const auto EnclosingCount = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			if (EnclosingCount > ParameterCount)
			{
				Error = "invalid enclosing template parameter count";
				return false;
			}
			std::vector<FTemplateParameter> Parameters;
			std::unordered_set<std::string> ParameterNames;
			for (std::uint32_t Index = 0; Index < ParameterCount; ++Index)
			{
				if (!CanReadBytes(Size, Offset, 1) || Data[Offset] > static_cast<std::uint8_t>(ETemplateParameterKind::Value))
				{
					Error = "invalid template parameter kind";
					return false;
				}
				FTemplateParameter Parameter;
				Parameter.Kind = static_cast<ETemplateParameterKind>(Data[Offset++]);
				for (auto* Value : {&Parameter.Id, &Parameter.Name, &Parameter.Namespace,
				         &Parameter.ValueTypeName, &Parameter.DefaultTypeName, &Parameter.DefaultSource})
				{
					if (!ReadString(Data, Size, Offset, *Value, Error)) return false;
				}
				if (Parameter.Name.empty() || !ParameterNames.insert(Parameter.Name).second || (Parameter.Kind == ETemplateParameterKind::Type && (!Parameter.ValueTypeName.empty() || (!Parameter.DefaultSource.empty() && Parameter.DefaultSource != Parameter.DefaultTypeName))) || (Parameter.Kind == ETemplateParameterKind::Value && (Parameter.ValueTypeName.empty() || !Parameter.DefaultTypeName.empty())))
				{
					Error = "invalid type scope template parameter";
					return false;
				}
				if (!CanReadBytes(Size, Offset, 8))
				{
					Error = "truncated template parameter position";
					return false;
				}
				Parameter.Location.Line = Bytecode::ReadU32LE(Data + Offset);
				Parameter.Location.Column = Bytecode::ReadU32LE(Data + Offset + 4);
				Offset += 8;
				Parameters.push_back(std::move(Parameter));
			}
			List.Assign(std::move(Parameters), EnclosingCount);
			return true;
		}

		bool WriteTemplateInstance(std::vector<std::uint8_t>& Buffer, const FTemplateInstanceInfo& Instance)
		{
			if (!WriteString(Buffer, Instance.DeclarationId)) return false;
			for (const auto* Values : {&Instance.Arguments, &Instance.EnclosingArguments, &Instance.ValueTypeNames})
			{
				if (Values->size() > 65536) return false;
				Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Values->size()));
				for (const auto& Value : *Values)
				{
					if (!WriteString(Buffer, Value)) return false;
				}
			}
			return true;
		}

		bool ReadTemplateInstance(const std::uint8_t* Data, const std::size_t Size, std::size_t& Offset,
		    FTemplateInstanceInfo& Instance, std::string& Error)
		{
			if (!ReadString(Data, Size, Offset, Instance.DeclarationId, Error)) return false;
			for (auto* Values : {&Instance.Arguments, &Instance.EnclosingArguments, &Instance.ValueTypeNames})
			{
				std::uint32_t Count = 0;
				if (!ReadCount(Data, Size, Offset, Count, Error, 4) || Count > 65536)
				{
					Error = "invalid template instance argument count";
					return false;
				}
				for (std::uint32_t Index = 0; Index < Count; ++Index)
				{
					std::string Value;
					if (!ReadString(Data, Size, Offset, Value, Error)) return false;
					Values->push_back(std::move(Value));
				}
			}
			return true;
		}

		bool WriteTypeScope(std::vector<std::uint8_t>& Buffer, const FTypeDeclarationScope& Scope)
		{
			for (const auto* Value : {&Scope.Id, &Scope.ScopeId, &Scope.ParentScopeId, &Scope.SimpleName,
			         &Scope.QualifiedName, &Scope.OwnerTypeName, &Scope.OwnerFunctionName, &Scope.AccessTypeName,
			         &Scope.AccessModulePath, &Scope.ModulePath, &Scope.Kind, &Scope.DisplayName})
			{
				if (!WriteString(Buffer, *Value)) return false;
			}
			for (const auto* Values : {&Scope.EnclosingTypeParameters, &Scope.FunctionTypeParameters,
			         &Scope.ConcreteTypeArguments, &Scope.ForbiddenRuntimeNames})
			{
				if (Values->size() > 65536) return false;
				Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Values->size()));
				for (const auto& Value : *Values)
				{
					if (!WriteString(Buffer, Value)) return false;
				}
			}
			Bytecode::WriteU32LE(Buffer, Scope.OwnTemplateParameterCount);
			if (!WriteTemplateParameters(Buffer, Scope.EnclosingTemplateParameters)) return false;
			Bytecode::WriteU32LE(Buffer, Scope.OwnTypeParameterCount);
			Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Scope.Access));
			Bytecode::WriteU8(Buffer, Scope.bLocal ? 1u : 0u);
			Bytecode::WriteU8(Buffer, Scope.bExported ? 1u : 0u);
			Bytecode::WriteU8(Buffer, Scope.bPublicPath ? 1u : 0u);
			return true;
		}

		bool ReadTypeScope(const std::uint8_t* Data, const std::size_t Size, std::size_t& Offset,
		    FTypeDeclarationScope& Scope, std::string& Error)
		{
			for (auto* Value : {&Scope.Id, &Scope.ScopeId, &Scope.ParentScopeId, &Scope.SimpleName,
			         &Scope.QualifiedName, &Scope.OwnerTypeName, &Scope.OwnerFunctionName, &Scope.AccessTypeName,
			         &Scope.AccessModulePath, &Scope.ModulePath, &Scope.Kind, &Scope.DisplayName})
			{
				if (!ReadString(Data, Size, Offset, *Value, Error)) return false;
			}
			for (auto* Values : {&Scope.EnclosingTypeParameters, &Scope.FunctionTypeParameters,
			         &Scope.ConcreteTypeArguments, &Scope.ForbiddenRuntimeNames})
			{
				std::uint32_t Count = 0;
				if (!ReadCount(Data, Size, Offset, Count, Error, 4) || Count > 65536) return false;
				for (std::uint32_t Index = 0; Index < Count; ++Index)
				{
					std::string Value;
					if (!ReadString(Data, Size, Offset, Value, Error)) return false;
					Values->push_back(std::move(Value));
				}
			}
			if (!CanReadBytes(Size, Offset, 4)) return false;
			Scope.OwnTemplateParameterCount = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			if (!ReadTemplateParameters(Data, Size, Offset, Scope.EnclosingTemplateParameters, Error)) return false;
			if (!CanReadBytes(Size, Offset, 8) || Data[Offset + 4] > static_cast<std::uint8_t>(EMemberAccess::Private) || Data[Offset + 5] > 1 || Data[Offset + 6] > 1 || Data[Offset + 7] > 1)
			{
				Error = "invalid type scope flags";
				return false;
			}
			Scope.OwnTypeParameterCount = Bytecode::ReadU32LE(Data + Offset);
			Scope.Access = static_cast<EMemberAccess>(Data[Offset + 4]);
			Scope.bLocal = Data[Offset + 5] != 0;
			Scope.bExported = Data[Offset + 6] != 0;
			Scope.bPublicPath = Data[Offset + 7] != 0;
			Offset += 8;
			return true;
		}

		bool WritePauseMarkers(std::vector<std::uint8_t>& Buffer, const std::vector<std::uint32_t>& Markers)
		{
			if (Markers.size() > kMaxBytecodeSectionEntries) return false;
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Markers.size()));
			for (const auto Offset : Markers)
			{
				Bytecode::WriteU32LE(Buffer, Offset);
			}
			return true;
		}

		bool ReadPauseMarkers(const std::uint8_t* Data, std::size_t Size, std::size_t& Offset,
		    std::vector<std::uint32_t>& Out, std::string& Error)
		{
			std::uint32_t Count = 0;
			if (!ReadCount(Data, Size, Offset, Count, Error, 4)) return false;
			Out.reserve(Count);
			for (std::uint32_t I = 0; I < Count; ++I, Offset += 4)
			{
				Out.push_back(Bytecode::ReadU32LE(Data + Offset));
			}
			return true;
		}

		bool ValidatePauseMarkers(const std::vector<std::uint8_t>& Code,
		    const std::vector<std::uint32_t>& Markers,
		    const std::vector<std::uint8_t>& Boundaries, std::string& Error)
		{
			if (Markers.size() > kMaxBytecodeSectionEntries || Markers.size() > Code.size())
			{
				Error = "pause marker count exceeds bytecode safety limit";
				return false;
			}
			std::size_t Previous = 0;
			bool First = true;
			for (const auto Ip : Markers)
			{
				if ((!First && Ip <= Previous) || Ip >= Code.size() || Code.size() - Ip <= 1 ||
				    Ip >= Boundaries.size() || !Boundaries[Ip] ||
				    static_cast<EOpcode>(Code[Ip]) != EOpcode::Nop ||
				    static_cast<EOpcode>(Code[Ip + 1]) == EOpcode::Nop)
				{
					Error = "invalid pause marker offset";
					return false;
				}
				First = false;
				Previous = Ip;
			}
			return true;
		}

		// Parallel opcode→source mapping (sparse slots with Line==0 allowed).
		bool WriteDebugLines(
		    std::vector<std::uint8_t>& Buffer,
		    const std::vector<FDebugLine>& Lines)
		{
			if (Lines.size() > kMaxBytecodeSectionEntries)
			{
				return false;
			}
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Lines.size()));
			for (const FDebugLine& Line : Lines)
			{
				Bytecode::WriteU32LE(Buffer, Line.Line);
				Bytecode::WriteU32LE(Buffer, Line.Column);
				Bytecode::WriteU16LE(Buffer, Line.FileIndex);
			}
			return true;
		}

		bool ReadDebugLines(
		    const std::uint8_t* Data,
		    const std::size_t Size,
		    std::size_t& Offset,
		    std::vector<FDebugLine>& OutLines,
		    std::string& OutError)
		{
			std::uint32_t Count = 0;
			if (!ReadCount(Data, Size, Offset, Count, OutError, 10))
			{
				return false;
			}
			OutLines.clear();
			OutLines.reserve(Count);
			for (std::uint32_t Index = 0; Index < Count; ++Index)
			{
				if (!CanReadBytes(Size, Offset, 10))
				{
					OutError = "unexpected end of bytecode while reading debug line";
					return false;
				}
				FDebugLine Line;
				Line.Line = Bytecode::ReadU32LE(Data + Offset);
				Offset += 4;
				Line.Column = Bytecode::ReadU32LE(Data + Offset);
				Offset += 4;
				Line.FileIndex = Bytecode::ReadU16LE(Data + Offset);
				Offset += 2;
				OutLines.push_back(Line);
			}
			return true;
		}

		bool WriteStringList(
		    std::vector<std::uint8_t>& Buffer,
		    const std::vector<std::string>& Values)
		{
			if (Values.size() > kMaxBytecodeSectionEntries)
			{
				return false;
			}
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Values.size()));
			for (const std::string& Value : Values)
			{
				if (!WriteString(Buffer, Value))
				{
					return false;
				}
			}
			return true;
		}

		bool ValidAnnotationText(std::string_view Text)
		{
			for (std::size_t I = 0; I < Text.size();)
			{
				const auto C = static_cast<unsigned char>(Text[I++]);
				if (C < 0x80)
				{
					continue;
				}

				unsigned N = C >= 0xF0 && C <= 0xF4 ? 3
				    : C >= 0xE0 && C <= 0xEF        ? 2
				    : C >= 0xC2 && C <= 0xDF        ? 1
				                                    : 0;
				if (!N || N > Text.size() - I) return false;
				std::uint32_t Value = C & ((1u << (6 - N)) - 1);
				for (unsigned J = 0; J < N; ++J)
				{
					const auto B = static_cast<unsigned char>(Text[I++]);
					if ((B & 0xC0) != 0x80) return false;
					Value = (Value << 6) | (B & 63);
				}
				if ((N == 1 && Value < 0x80) || (N == 2 && Value < 0x800) || (N == 3 && Value < 0x10000) ||
				    Value > 0x10FFFF || (Value >= 0xD800 && Value <= 0xDFFF))
				{
					return false;
				}
			}
			return true;
		}
		bool ReadAnnotationString(const std::uint8_t* D, std::size_t Size, std::size_t& Offset, std::string& Value, std::string& Error)
		{
			if (!CanReadBytes(Size, Offset, 4) || Bytecode::ReadU32LE(D + Offset) > 1024 * 1024)
			{
				Error = "annotation string exceeds safety limit";
				return false;
			}
			return ReadString(D, Size, Offset, Value, Error);
		}
		bool InvalidAnnotationImage(std::string& Error, const char* Message)
		{
			if (Error.empty())
			{
				Error = Message;
			}

			return false;
		}

		bool WriteAnnotationPosition(std::vector<std::uint8_t>& B, const FAnnotationSourcePosition& P)
		{
			if (P.FileLabel.size() > 1024 * 1024 || !P.Line || !P.Column || !ValidAnnotationText(P.FileLabel) || !WriteString(B, P.FileLabel)) return false;
			Bytecode::WriteU32LE(B, P.Line);
			Bytecode::WriteU32LE(B, P.Column);
			return true;
		}
		bool ReadAnnotationPosition(const std::uint8_t* D, std::size_t Size, std::size_t& Offset, FAnnotationSourcePosition& P, std::string& Error)
		{
			if (!ReadAnnotationString(D, Size, Offset, P.FileLabel, Error) ||
			    !ValidAnnotationText(P.FileLabel) || !CanReadBytes(Size, Offset, 8))
			{
				return InvalidAnnotationImage(Error, "invalid annotation source position");
			}

			P.Line = Bytecode::ReadU32LE(D + Offset);
			P.Column = Bytecode::ReadU32LE(D + Offset + 4);
			Offset += 8;
			return (P.Line && P.Column) || InvalidAnnotationImage(Error, "invalid annotation source position");
		}
		bool WriteAnnotationArguments(std::vector<std::uint8_t>& B, const std::vector<FAnnotationArgument>& Args, std::size_t Depth, std::size_t& Nodes)
		{
			if ((Depth >= 64 && !Args.empty()) || Args.size() > 4096 || Nodes > 4096 - Args.size()) return false;
			Nodes += Args.size();
			Bytecode::WriteU32LE(B, static_cast<std::uint32_t>(Args.size()));
			for (const auto& A : Args)
			{
				if (A.Name.size() > 1024 * 1024 || A.RawText.size() > 1024 * 1024 || A.Value.size() > 1024 * 1024 || A.Name.empty() || static_cast<unsigned>(A.Kind) > 2 || static_cast<unsigned>(A.ScalarKind) > 4 || !ValidAnnotationText(A.Name) || !ValidAnnotationText(A.RawText) || !ValidAnnotationText(A.Value)) return false;
				if ((A.Kind != EAnnotationArgumentKind::Group && !A.Children.empty()) || (A.Kind != EAnnotationArgumentKind::Scalar && (!A.Value.empty() || !A.RawText.empty()))) return false;
				if (!WriteString(B, A.Name) || !WriteString(B, A.RawText) || !WriteString(B, A.Value)) return false;
				Bytecode::WriteU8(B, static_cast<std::uint8_t>(A.Kind));
				Bytecode::WriteU8(B, static_cast<std::uint8_t>(A.ScalarKind));
				if (!WriteAnnotationPosition(B, A.Range.Begin) || !WriteAnnotationPosition(B, A.Range.End) || !WriteAnnotationArguments(B, A.Children, Depth + 1, Nodes)) return false;
			}
			return true;
		}
		bool ReadAnnotationArguments(const std::uint8_t* D, std::size_t Size, std::size_t& Offset, std::vector<FAnnotationArgument>& Args, std::size_t Depth, std::size_t& Nodes, std::string& Error)
		{
			std::uint32_t Count = 0;
			if (!ReadCount(D, Size, Offset, Count, Error, 26) || (Depth >= 64 && Count) || Count > 4096 ||
			    Nodes > 4096 - Count)
			{
				return InvalidAnnotationImage(Error, "annotation argument budget exceeded");
			}

			Nodes += Count;
			Args.reserve(Count);
			for (std::uint32_t I = 0; I < Count; ++I)
			{
				FAnnotationArgument A;
				if (!ReadAnnotationString(D, Size, Offset, A.Name, Error) ||
				    !ReadAnnotationString(D, Size, Offset, A.RawText, Error) ||
				    !ReadAnnotationString(D, Size, Offset, A.Value, Error) || !CanReadBytes(Size, Offset, 2))
				{
					return InvalidAnnotationImage(Error, "invalid annotation argument");
				}

				A.Kind = static_cast<EAnnotationArgumentKind>(D[Offset++]);
				A.ScalarKind = static_cast<EAnnotationScalarKind>(D[Offset++]);
				if (A.Name.size() > 1024 * 1024 || A.RawText.size() > 1024 * 1024 ||
				    A.Value.size() > 1024 * 1024 || A.Name.empty() || static_cast<unsigned>(A.Kind) > 2 ||
				    static_cast<unsigned>(A.ScalarKind) > 4 || !ValidAnnotationText(A.Name) ||
				    !ValidAnnotationText(A.RawText) || !ValidAnnotationText(A.Value) ||
				    !ReadAnnotationPosition(D, Size, Offset, A.Range.Begin, Error) ||
				    !ReadAnnotationPosition(D, Size, Offset, A.Range.End, Error) ||
				    !ReadAnnotationArguments(D, Size, Offset, A.Children, Depth + 1, Nodes, Error))
				{
					return InvalidAnnotationImage(Error, "invalid annotation argument");
				}

				if ((A.Kind != EAnnotationArgumentKind::Group && !A.Children.empty()) ||
				    (A.Kind != EAnnotationArgumentKind::Scalar && (!A.Value.empty() || !A.RawText.empty())))
				{
					return InvalidAnnotationImage(Error, "invalid annotation argument");
				}

				Args.push_back(std::move(A));
			}
			return true;
		}
		bool WriteGeneratedOperations(std::vector<std::uint8_t>& B, const std::vector<FAnnotationGenerationOperation>& Ops)
		{
			if (!ReserveAnnotationEntries(Ops.size())) return false;
			const auto Start = B.size();
			Bytecode::WriteU32LE(B, static_cast<std::uint32_t>(Ops.size()));
			std::unordered_set<std::string> Ids;
			for (const auto& Op : Ops)
			{
				if ((Op.Kind != EAnnotationOperation::AddMethod && Op.Kind != EAnnotationOperation::CompleteMethodBody) || static_cast<unsigned>(Op.Access) > 2 || Op.TargetId.size() > 1024 * 1024 || Op.ProcessorId.size() > 1024 * 1024 || Op.GenerationId.size() > 1024 * 1024 || Op.TargetId.empty() || Op.GenerationId.empty() || !Ids.insert(Op.GenerationId).second || Op.Source.empty() || Op.Source.size() > 1024 * 1024 || !ValidAnnotationText(Op.Source)) return false;
				Bytecode::WriteU8(B, static_cast<std::uint8_t>(Op.Kind));
				Bytecode::WriteU8(B, static_cast<std::uint8_t>(Op.Access));
				if (!WriteString(B, Op.TargetId) || !WriteString(B, Op.Source) || !WriteString(B, Op.ProcessorId) || !WriteString(B, Op.GenerationId) || !WriteAnnotationPosition(B, Op.Origin) || B.size() - Start > 64 * 1024 * 1024) return false;
			}
			return ConsumeAnnotationBytes(B.size() - Start);
		}
		bool ReadGeneratedOperations(const std::uint8_t* D, std::size_t Size, std::size_t& Offset, std::vector<FAnnotationGenerationOperation>& Ops, std::string& Error)
		{
			std::uint32_t Count = 0;
			const auto Start = Offset;
			Size = Offset <= Size ? Offset + std::min<std::size_t>(Size - Offset, AnnotationBytesRemaining())
			                      : Size;
			if (!ReadCount(D, Size, Offset, Count, Error, 30) || !ReserveAnnotationEntries(Count))
			{
				Error = "annotation image entry budget exceeded";
				return false;
			}
			Ops.reserve(Count);
			std::unordered_set<std::string> Ids;
			for (std::uint32_t I = 0; I < Count; ++I)
			{
				FAnnotationGenerationOperation Op;
				if (!CanReadBytes(Size, Offset, 2))
				{
					return InvalidAnnotationImage(Error, "truncated generated template operation");
				}

				Op.Kind = static_cast<EAnnotationOperation>(D[Offset++]);
				Op.Access = static_cast<EMemberAccess>(D[Offset++]);
				if (!ReadAnnotationString(D, Size, Offset, Op.TargetId, Error) ||
				    !CanReadBytes(Size, Offset, 4) || Bytecode::ReadU32LE(D + Offset) > 1024 * 1024 ||
				    !ReadAnnotationString(D, Size, Offset, Op.Source, Error) ||
				    !ReadAnnotationString(D, Size, Offset, Op.ProcessorId, Error) ||
				    !ReadAnnotationString(D, Size, Offset, Op.GenerationId, Error) ||
				    !ReadAnnotationPosition(D, Size, Offset, Op.Origin, Error))
				{
					return InvalidAnnotationImage(Error, "invalid generated template operation");
				}

				if ((Op.Kind != EAnnotationOperation::AddMethod &&
				        Op.Kind != EAnnotationOperation::CompleteMethodBody) ||
				    static_cast<unsigned>(Op.Access) > 2 || Op.TargetId.size() > 1024 * 1024 ||
				    Op.ProcessorId.size() > 1024 * 1024 || Op.GenerationId.size() > 1024 * 1024 ||
				    Op.TargetId.empty() || Op.GenerationId.empty() || !Ids.insert(Op.GenerationId).second ||
				    Op.Source.empty() || !ValidAnnotationText(Op.Source) || Offset - Start > 64 * 1024 * 1024)
				{
					Error = "invalid generated template operation";
					return false;
				}
				Ops.push_back(std::move(Op));
			}
			return ConsumeAnnotationBytes(Offset - Start) || InvalidAnnotationImage(Error, "annotation image byte budget exceeded");
		}
		bool WriteDeclMeta(
		    std::vector<std::uint8_t>& Buffer,
		    const FDeclMeta& Meta)
		{
			if (Meta.size() > kMaxBytecodeSectionEntries)
			{
				return false;
			}
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Meta.size()));
			for (const auto& Pair : Meta)
			{
				if (!WriteString(Buffer, Pair.first) || !WriteString(Buffer, Pair.second))
				{
					return false;
				}
			}
			if (!ReserveAnnotationEntries(Meta.Annotations.size())) return false;
			const auto Begin = Buffer.size();
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Meta.Annotations.size()));
			for (const auto& A : Meta.Annotations)
			{
				if (A.Name.size() > 1024 * 1024 || A.Name.empty() || !ValidAnnotationText(A.Name) || !WriteString(Buffer, A.Name)) return false;
				Bytecode::WriteU64LE(Buffer, A.Ordinal);
				std::size_t Nodes = 0;
				if (!WriteAnnotationPosition(Buffer, A.Range.Begin) || !WriteAnnotationPosition(Buffer, A.Range.End) || !WriteAnnotationPosition(Buffer, A.NamePosition) || !WriteAnnotationArguments(Buffer, A.Arguments, 0, Nodes) || Buffer.size() - Begin > 64 * 1024 * 1024) return false;
			}
			if (!ConsumeAnnotationBytes(Buffer.size() - Begin)) return false;
			FSourceMetadataSnapshot Extra;
			Extra.Retention = Meta.CommentRetention;
			FSourceNodeMetadata Node;
			Node.Id = Meta.StableId.empty() ? "metadata" : Meta.StableId;
			Node.Range = Meta.SourceRange;
			Node.Annotations = Meta.Annotations;
			Node.Comments = Meta.Comments;
			Node.Documentation = Meta.Documentation;
			Extra.Nodes.push_back(std::move(Node));
			std::vector<std::uint8_t> Encoded;
			std::string Error;
			return EncodeSourceMetadata(Extra, Encoded, Error) && WriteBytes(Buffer, Encoded);
		}

		bool ReadStringList(
		    const std::uint8_t* Data,
		    const std::size_t Size,
		    std::size_t& Offset,
		    std::vector<std::string>& OutValues,
		    std::string& OutError)
		{
			std::uint32_t Count = 0;
			if (!ReadCount(Data, Size, Offset, Count, OutError, 4))
			{
				return false;
			}
			OutValues.clear();
			OutValues.reserve(Count);
			for (std::uint32_t Index = 0; Index < Count; ++Index)
			{
				std::string Value;
				if (!ReadString(Data, Size, Offset, Value, OutError))
				{
					return false;
				}
				OutValues.push_back(std::move(Value));
			}
			return true;
		}

		bool ReadDeclMeta(
		    const std::uint8_t* Data,
		    const std::size_t Size,
		    std::size_t& Offset,
		    FDeclMeta& OutMeta,
		    std::string& OutError)
		{
			std::uint32_t Count = 0;
			if (!ReadCount(Data, Size, Offset, Count, OutError, 8))
			{
				return false;
			}
			OutMeta.clear();
			OutMeta.Annotations.clear();
			OutMeta.reserve(Count);
			for (std::uint32_t Index = 0; Index < Count; ++Index)
			{
				std::string Key;
				std::string Value;
				if (!ReadString(Data, Size, Offset, Key, OutError) || !ReadString(Data, Size, Offset, Value, OutError))
				{
					return false;
				}
				OutMeta.emplace_back(std::move(Key), std::move(Value));
			}
			const auto Begin = Offset;
			const auto AnnotationSize = Offset <= Size ? Offset + std::min<std::size_t>(Size - Offset, AnnotationBytesRemaining()) : Size;
			std::uint32_t AnnotationCount = 0;
			if (!ReadCount(Data, AnnotationSize, Offset, AnnotationCount, OutError, 48) ||
			    !ReserveAnnotationEntries(AnnotationCount))
			{
				OutError = "annotation image entry budget exceeded";
				return false;
			}
			OutMeta.Annotations.reserve(AnnotationCount);
			for (std::uint32_t I = 0; I < AnnotationCount; ++I)
			{
				FDeclarationAnnotation A;
				if (!ReadAnnotationString(Data, AnnotationSize, Offset, A.Name, OutError) || A.Name.empty() ||
				    !ValidAnnotationText(A.Name) || !CanReadBytes(AnnotationSize, Offset, 8))
				{
					return InvalidAnnotationImage(OutError, "invalid structured annotation header");
				}

				A.Ordinal = Bytecode::ReadU64LE(Data + Offset);
				Offset += 8;
				std::size_t Nodes = 0;
				if (!ReadAnnotationPosition(Data, AnnotationSize, Offset, A.Range.Begin, OutError) ||
				    !ReadAnnotationPosition(Data, AnnotationSize, Offset, A.Range.End, OutError) ||
				    !ReadAnnotationPosition(Data, AnnotationSize, Offset, A.NamePosition, OutError) ||
				    !ReadAnnotationArguments(Data, AnnotationSize, Offset, A.Arguments, 0, Nodes, OutError) ||
				    Offset - Begin > 64 * 1024 * 1024)
				{
					return InvalidAnnotationImage(OutError, "invalid structured annotation");
				}

				OutMeta.Annotations.push_back(std::move(A));
			}
			if (!ConsumeAnnotationBytes(Offset - Begin)) return InvalidAnnotationImage(OutError, "annotation image byte budget exceeded");
			std::uint32_t ExtraSize = 0;
			if (!CanReadBytes(Size, Offset, 4)) return InvalidAnnotationImage(OutError, "truncated metadata length");
			ExtraSize = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			if (ExtraSize > 64u * 1024u * 1024u || !CanReadBytes(Size, Offset, ExtraSize)) return InvalidAnnotationImage(OutError, "invalid metadata length");
			auto Extra = DecodeSourceMetadata(Data + Offset, ExtraSize, OutError);
			if (!Extra || Extra->Nodes.size() != 1) return false;
			Offset += ExtraSize;
			const auto& Node = Extra->Nodes.front();
			OutMeta.StableId = Node.Id == "metadata" ? "" : Node.Id;
			OutMeta.Annotations = Node.Annotations;
			OutMeta.Comments = Node.Comments;
			OutMeta.Documentation = Node.Documentation;
			OutMeta.SourceRange = Node.Range;
			OutMeta.CommentRetention = Extra->Retention;
			return true;
		}

		bool ValidateConstantReference(
		    const FBytecodeModule& Module,
		    const FBytecodeConstant& Constant,
		    const std::string& Context,
		    std::string& OutError)
		{
			if (Constant.bIsLinkageString && Constant.Kind != EConstantKind::Str)
			{
				OutError = Context + ": linkage role requires a string constant";
				return false;
			}
			switch (Constant.Kind)
			{
			case EConstantKind::I8:
			case EConstantKind::U8:
			case EConstantKind::I16:
			case EConstantKind::U16:
			case EConstantKind::I32:
			case EConstantKind::U32:
			case EConstantKind::I64:
			case EConstantKind::U64:
			case EConstantKind::F64:
			case EConstantKind::F32:
			case EConstantKind::Bool:
			case EConstantKind::Str:
			case EConstantKind::WStr:
			case EConstantKind::Enum:
				{
					break;
				}
			default:
				{
					OutError = Context + ": invalid constant kind";
					return false;
				}
			}
			if ((Constant.Kind == EConstantKind::Str || Constant.Kind == EConstantKind::Enum) && Constant.StringIndex >= Module.StringPool.size())
			{
				OutError = Context + ": string constant index out of range";
				return false;
			}
			if (Constant.Kind == EConstantKind::WStr && Constant.StringIndex >= Module.WStringPool.size())
			{
				OutError = Context + ": wstring constant index out of range";
				return false;
			}
			return true;
		}

		bool ValidateCode(
		    const FBytecodeModule& Module,
		    const std::vector<std::uint8_t>& Code,
		    const std::uint16_t LocalCount,
		    const std::string& Context,
		    std::string& OutError,
		    std::vector<std::uint8_t>* const OutInstructionBoundaries = nullptr,
		    const bool bAllowSuspension = false)
		{
			if (Code.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
			{
				OutError = Context + ": bytecode exceeds signed jump-offset range";
				return false;
			}
			std::vector<std::uint8_t> InstructionBoundary(Code.size() + 1, 0);
			for (std::size_t Ip = 0; Ip < Code.size();)
			{
				InstructionBoundary[Ip] = 1;
				if (Code[Ip] > static_cast<std::uint8_t>(EOpcode::SuspendAwait))
				{
					OutError = Context + ": invalid opcode at byte " + std::to_string(Ip);
					return false;
				}
				const EOpcode Opcode = static_cast<EOpcode>(Code[Ip]);
				const std::size_t InstructionSize = Bytecode::InstructionSize(Opcode);
				if (InstructionSize == 0 || InstructionSize > Code.size() - Ip)
				{
					OutError = Context + ": truncated instruction at byte " + std::to_string(Ip);
					return false;
				}
				Ip += InstructionSize;
			}
			InstructionBoundary[Code.size()] = 1;

			const auto FailIndex = [&](const char* Kind, const std::size_t Ip)
			{
				OutError = Context + ": " + Kind + " index out of range at byte " + std::to_string(Ip);
				return false;
			};
			const auto CheckJump = [&](const std::size_t Ip, const std::size_t Size,
			                           const std::size_t OperandOffset) -> bool
			{
				const std::int64_t Target =
				    static_cast<std::int64_t>(Ip + Size) + Bytecode::ReadI32LE(Code.data() + Ip + OperandOffset);
				if (Target < 0 || static_cast<std::size_t>(Target) > Code.size() || !InstructionBoundary[static_cast<std::size_t>(Target)])
				{
					OutError = Context + ": jump target is not an instruction boundary at byte " + std::to_string(Ip);
					return false;
				}
				return true;
			};

			for (std::size_t Ip = 0; Ip < Code.size();)
			{
				const EOpcode Opcode = static_cast<EOpcode>(Code[Ip]);
				const std::size_t Size = Bytecode::InstructionSize(Opcode);
				const auto OperandU16 = [&]()
				{
					return Bytecode::ReadU16LE(Code.data() + Ip + 1);
				};
				switch (Opcode)
				{
				case EOpcode::CallNative:
					{
						if (OperandU16() >= Module.NativeReferences.size() ||
						    Code[Ip + 3] != Module.NativeReferences[OperandU16()].ArgumentCount)
						{
							return FailIndex("native reference", Ip);
						}
						break;
					}
				case EOpcode::CallMemory:
					{
						const auto& Natives = StandardLibrary::GetBindingCatalog().GetNativeFunctions();
						if (OperandU16() >= Natives.size() ||
						    Code[Ip + 3] != NativeRuntimeArgumentCount(Natives[OperandU16()]))
						{
							return FailIndex("memory member", Ip);
						}
						break;
					}
				case EOpcode::ConstI32:
					{
						const std::uint16_t Index = OperandU16();
						if (Index >= Module.Constants.size())
						{
							return FailIndex("constant", Ip);
						}
						const EConstantKind Kind = Module.Constants[Index].Kind;
						if (Kind != EConstantKind::I8 && Kind != EConstantKind::U8 && Kind != EConstantKind::I16 && Kind != EConstantKind::U16 && Kind != EConstantKind::I32 && Kind != EConstantKind::U32 && Kind != EConstantKind::I64 && Kind != EConstantKind::U64 && Kind != EConstantKind::Enum)
						{
							OutError = Context + ": integer opcode references non-integer constant at byte " + std::to_string(Ip);
							return false;
						}
						break;
					}
				case EOpcode::ConstF64:
					{
						if (OperandU16() >= Module.Constants.size())
						{
							return FailIndex("constant", Ip);
						}
						if (Module.Constants[OperandU16()].Kind != EConstantKind::F64 && Module.Constants[OperandU16()].Kind != EConstantKind::F32)
						{
							OutError = Context + ": floating opcode references non-floating constant at byte " + std::to_string(Ip);
							return false;
						}
						break;
					}
				case EOpcode::ConstStr:
					{
						if (OperandU16() >= Module.Constants.size())
						{
							return FailIndex("constant", Ip);
						}
						if (Module.Constants[OperandU16()].Kind != EConstantKind::Str && Module.Constants[OperandU16()].Kind != EConstantKind::WStr)
						{
							OutError = Context + ": string opcode references non-string constant at byte " + std::to_string(Ip);
							return false;
						}
						break;
					}
				case EOpcode::ConstBool:
					{
						if (Code[Ip + 1] > 1)
						{
							OutError = Context + ": invalid bool literal at byte " + std::to_string(Ip);
							return false;
						}
						break;
					}
				case EOpcode::LoadLocal:
				case EOpcode::StoreLocal:
				case EOpcode::MakeLocalRef:
				case EOpcode::GetIndexRef:
				case EOpcode::GetIndexPathRef:
				case EOpcode::GetMapEntryRef:
				case EOpcode::BindLocal:
				case EOpcode::TakeLocal:
				case EOpcode::IncLocal:
				case EOpcode::AddLocalImm:
				case EOpcode::JmpIfLocalGeImm:
					{
						if (OperandU16() >= LocalCount)
						{
							return FailIndex("local", Ip);
						}
						break;
					}
				case EOpcode::AddLocalLocal:
					{
						if (OperandU16() >= LocalCount || Bytecode::ReadU16LE(Code.data() + Ip + 3) >= LocalCount)
						{
							return FailIndex("local", Ip);
						}
						break;
					}
				case EOpcode::BeginLocalStatic:
				case EOpcode::CommitLocalStatic:
				case EOpcode::LoadGlobal:
				case EOpcode::StoreGlobal:
				case EOpcode::MakeGlobalRef:
					{
						if (Opcode == EOpcode::BeginLocalStatic && !CheckJump(Ip, Size, 3)) return false;
						if (OperandU16() >= Module.GlobalNames.size())
						{
							return FailIndex("global", Ip);
						}
						break;
					}
				case EOpcode::LoadField:
				case EOpcode::StoreField:
				case EOpcode::LoadThisField:
				case EOpcode::StoreThisField:
				case EOpcode::InitializeThisField:
				case EOpcode::LoadFieldKeep:
				case EOpcode::MakeThisFieldRef:
				case EOpcode::MakeFieldRef:
				case EOpcode::IncField:
				case EOpcode::CallMethod:
				case EOpcode::NewNativeArray:
				case EOpcode::NewUninitializedNativeArray:
				case EOpcode::NewDynamicArray:
				case EOpcode::NewMap:
				case EOpcode::NewSet:
				case EOpcode::NewQueue:
				case EOpcode::NewStack:
				case EOpcode::NewOrderedMap:
				case EOpcode::NewDeque:
				case EOpcode::NewChannel:
				case EOpcode::CheckedCast:
				case EOpcode::BoxVariant:
				case EOpcode::VariantIs:
				case EOpcode::CloneValueOfType:
					{
						if (OperandU16() >= Module.StringPool.size())
						{
							return FailIndex("string", Ip);
						}
						if (Opcode == EOpcode::CloneValueOfType)
						{
							const auto& Name = Module.StringPool[OperandU16()];
							if (Bytecode::ReadU16LE(Code.data() + Ip + 3) > 1 || Name.empty() || Name == "void" || Runtime::IsReferenceTypeName(Name) || Name.find('\0') != std::string::npos)
							{
								OutError = Context + ": invalid value copy view";
								return false;
							}
						}
						if (Opcode == EOpcode::BoxVariant || Opcode == EOpcode::VariantIs)
						{
							const auto& Name = Module.StringPool[OperandU16()];
							if (Name.empty() || Name == "void" || Name == "nullptr" || Name == "variant" || Runtime::IsReferenceTypeName(Name) || Name.find('\0') != std::string::npos || CanonicalizeNativeElementTypeName(Name) != Name)
							{
								OutError = Context + ": invalid variant type operand at byte " + std::to_string(Ip);
								return false;
							}
						}
						break;
					}
				case EOpcode::TryCast:
					{
						if (OperandU16() >= Module.StringPool.size())
						{
							return FailIndex("string", Ip);
						}
						{
							const std::uint16_t OptionalTypeIndex =
							    Bytecode::ReadU16LE(Code.data() + Ip + 3);
							if (OptionalTypeIndex >= Module.Types.size())
							{
								return FailIndex("type", Ip);
							}
							const FBytecodeTypeDesc& OptionalType = Module.Types[OptionalTypeIndex];
							const std::string& TargetType = Module.StringPool[OperandU16()];
							if (TargetType == "variant")
							{
								OutError = Context + ": try_cast<variant> is not a valid bytecode operation";
								return false;
							}
							const bool bBuiltinOptional = OptionalType.Kind == EScriptObjectKind::Struct && OptionalType.Name.rfind("optional#", 0) == 0 && OptionalType.Fields.size() == 3 && OptionalType.Fields[0].Name == "present" && OptionalType.Fields[0].TypeName == "bool" && OptionalType.Fields[1].Name == "value" && OptionalType.Fields[1].TypeName == TargetType && OptionalType.Fields[2].Name == "empty_value" && OptionalType.Fields[2].TypeName == TargetType;
							if (!bBuiltinOptional)
							{
								OutError = Context + ": try_cast requires matching builtin optional<T> metadata at byte " + std::to_string(Ip);
								return false;
							}
						}
						break;
					}
				case EOpcode::SuspendYield:
					{
						if (!bAllowSuspension || Code[Ip + 1] > 1)
						{
							OutError = Context + ": invalid coroutine yield";
							return false;
						}
						break;
					}
				case EOpcode::SuspendAwait:
					{
						if (OperandU16() >= Module.StringPool.size())
						{
							return FailIndex("string", Ip);
						}
						const auto& Type = Module.StringPool[OperandU16()];
						if (!bAllowSuspension || !NativeChannelElementTypeIsValid(Type))
						{
							OutError = Context + ": invalid coroutine await";
							return false;
						}
						break;
					}
				case EOpcode::NewObject:
				case EOpcode::NewUninitializedObject:
					{
						if (OperandU16() >= Module.Types.size())
						{
							return FailIndex("type", Ip);
						}
						if (Module.Types[OperandU16()].bIsStatic)
						{
							OutError = "cannot construct static type from bytecode: " + Module.Types[OperandU16()].Name;
							return false;
						}
						break;
					}
				case EOpcode::Call:
				case EOpcode::CallBoundMethod:
					{
						const std::uint16_t FunctionIndex = OperandU16();
						if (FunctionIndex >= Module.Functions.size())
						{
							return FailIndex("function", Ip);
						}
						if (Code[Ip + 3] != Module.Functions[FunctionIndex].ParamCount)
						{
							OutError = Context + ": call argument count mismatch at byte " + std::to_string(Ip);
							return false;
						}
						break;
					}
				case EOpcode::MakeClosure:
					{
						const std::uint16_t FunctionIndex = OperandU16();
						if (FunctionIndex >= Module.Functions.size())
						{
							return FailIndex("closure function", Ip);
						}
						const FBytecodeFunction& Closure = Module.Functions[FunctionIndex];
						if (Code[Ip + 3] != Closure.Captures.size())
						{
							OutError = Context + ": closure capture count mismatch at byte " + std::to_string(Ip);
							return false;
						}
						break;
					}
				case EOpcode::CallBuiltin:
					{
						const auto Builtin = static_cast<EBuiltinId>(Code[Ip + 1]);
						if (Builtin >= EBuiltinId::Count)
						{
							OutError = Context + ": invalid builtin id at byte " + std::to_string(Ip);
							return false;
						}
						const Builtins::FDescriptor* const Descriptor =
						    Builtins::LookupById(Builtin);
						if (!Descriptor || !Descriptor->AcceptsArgCount(Code[Ip + 2]))
						{
							OutError = Context + ": invalid argument count for builtin '" + std::string(Descriptor ? Descriptor->Name : "<unknown>") + "' at byte " + std::to_string(Ip);
							return false;
						}
						break;
					}
				case EOpcode::Jmp:
				case EOpcode::JmpIfFalse:
					{
						if (!CheckJump(Ip, Size, 1))
						{
							return false;
						}
						break;
					}
				default:
					{
						break;
					}
				}
				if (Opcode == EOpcode::JmpIfLocalGeImm && !CheckJump(Ip, Size, 7))
				{
					return false;
				}
				Ip += Size;
			}
			if (OutInstructionBoundaries)
			{
				*OutInstructionBoundaries = std::move(InstructionBoundary);
			}
			return true;
		}
	}

