// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	std::unique_ptr<FBytecodeModule> VeroScriptBytecodeIO::ReadFile(
	    const std::string& Path,
	    const std::uint64_t ExpectedFingerprint,
	    std::string& OutError)
	try
	{
		std::ifstream InputStream(
		    PathUtil::FromUtf8(Path),
		    std::ios::binary | std::ios::ate);
		if (!InputStream)
		{
			OutError = "cannot open bytecode cache: " + Path;
			return nullptr;
		}

		const std::streampos EndPosition = InputStream.tellg();
		if (EndPosition <= 0)
		{
			OutError = "bytecode cache is empty";
			return nullptr;
		}
		const std::streamoff EndOffset = EndPosition;
		if (static_cast<std::uintmax_t>(EndOffset) > static_cast<std::uintmax_t>(std::numeric_limits<std::size_t>::max()))
		{
			OutError = "bytecode cache is too large for this platform";
			return nullptr;
		}
		if (static_cast<std::uint64_t>(EndOffset) > VEROSCRIPT_BYTECODE_MAX_BYTES)
		{
			OutError = "bytecode cache exceeds safety limit";
			return nullptr;
		}

		const std::size_t FileSize = static_cast<std::size_t>(EndOffset);
		if (FileSize > static_cast<std::size_t>(
		                   std::numeric_limits<std::streamsize>::max()))
		{
			OutError = "bytecode cache is too large for this stream";
			return nullptr;
		}
		std::vector<std::uint8_t> Buffer(FileSize);
		InputStream.seekg(0, std::ios::beg);
		if (!InputStream.read(
		        reinterpret_cast<char*>(Buffer.data()),
		        static_cast<std::streamsize>(FileSize)) ||
		    InputStream.peek() != std::char_traits<char>::eof())
		{
			OutError = "failed to read bytecode cache";
			return nullptr;
		}
		return DeserializeBytecode(FByteView(Buffer), ExpectedFingerprint, OutError);
	}
	catch (const std::bad_alloc&)
	{
		OutError.clear();
		OutError = "out of memory";
		return nullptr;
	}
	catch (const std::length_error&)
	{
		OutError.clear();
		OutError = "size overflow";
		return nullptr;
	}

	std::unique_ptr<FBytecodeModule> VeroScriptBytecodeIO::DeserializeBytecode(
	    const FByteView Bytes,
	    const std::optional<std::uint64_t> ExpectedFingerprint,
	    std::string& OutError)
	try
	{
		Detail::FAnnotationImageGuard AnnotationBudget;
		OutError.clear();
		if (Bytes.Size != 0 && Bytes.Data == nullptr)
		{
			OutError = "bytecode data pointer is null";
			return nullptr;
		}
		std::size_t Offset = 0;
		const auto* const Data = Bytes.Data;
		const std::size_t Size = Bytes.Size;
		if (Size > VEROSCRIPT_BYTECODE_MAX_BYTES)
		{
			OutError = "bytecode data exceeds safety limit";
			return nullptr;
		}
		if (Size < 26)
		{
			OutError = "bytecode cache header is too small";
			return nullptr;
		}

		if (Bytecode::ReadU64LE(Data + Size - 8) != VEROSCRIPT_BYTECODE_LAYOUT)
		{
			OutError = "bytecode layout mismatch";
			return nullptr;
		}

		const std::uint32_t Magic = Bytecode::ReadU32LE(Data + Offset);
		Offset += 4;
		FSemanticVersion Version;
		Version.Major = Bytecode::ReadU16LE(Data + Offset);
		Offset += 2;
		Version.Minor = Bytecode::ReadU16LE(Data + Offset);
		Offset += 2;
		Version.Patch = Bytecode::ReadU16LE(Data + Offset);
		Offset += 2;
		const std::uint64_t Fingerprint = Bytecode::ReadU64LE(Data + Offset);
		Offset += 8;

		if (Magic != VEROSCRIPT_BC_MAGIC)
		{
			OutError = "invalid bytecode cache magic";
			return nullptr;
		}
		if (Version != VEROSCRIPT_BC_VERSION)
		{
			OutError = "bytecode cache version mismatch";
			return nullptr;
		}
		if (ExpectedFingerprint && Fingerprint != *ExpectedFingerprint)
		{
			OutError = "bytecode cache is stale";
			return nullptr;
		}

		auto Module = std::make_unique<FBytecodeModule>();
		Module->Version = Version;

		std::uint32_t Count = 0;
		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError, 14) || Count > 0xFFFF) return nullptr;
		Module->NativeReferences.reserve(Count);
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			FBytecodeNativeReference Reference;
			if (!Detail::ReadString(Data, Size, Offset, Reference.Name, OutError)
			    || !Detail::ReadString(Data, Size, Offset, Reference.Signature, OutError)
			    || !Detail::ReadString(Data, Size, Offset, Reference.ProviderId, OutError)
			    || Offset > Size || Size - Offset < 2)
			{
				if (OutError.empty())
				{
					OutError = "unexpected end of native reference descriptor";
				}
				return nullptr;
			}
			Reference.ArgumentCount = Bytecode::ReadU16LE(Data + Offset);
			Offset += 2;
			Module->NativeReferences.push_back(std::move(Reference));
		}

		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError, 4))
		{
			return nullptr;
		}
		Module->StringPool.reserve(Count);
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			std::string StringValue;
			if (!Detail::ReadString(Data, Size, Offset, StringValue, OutError))
			{
				return nullptr;
			}
			Module->StringPool.push_back(std::move(StringValue));
		}

		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError, 4))
		{
			return nullptr;
		}
		Module->WStringPool.reserve(Count);
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			std::u16string WStringValue;
			if (!Detail::ReadWString(Data, Size, Offset, WStringValue, OutError))
			{
				return nullptr;
			}
			Module->WStringPool.push_back(std::move(WStringValue));
		}

		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError))
		{
			return nullptr;
		}
		Module->Constants.reserve(Count);
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			FBytecodeConstant Constant;
			if (!Detail::ReadConstant(Data, Size, Offset, Constant, OutError))
			{
				return nullptr;
			}
			Module->Constants.push_back(Constant);
		}

		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError))
		{
			return nullptr;
		}
		Module->Types.reserve(Count);
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			FBytecodeTypeDesc TypeDesc;
			if (!Detail::ReadString(Data, Size, Offset, TypeDesc.Name, OutError))
			{
				return nullptr;
			}
			if (!Detail::CanReadBytes(Size, Offset, 1))
			{
				OutError = "unexpected end of bytecode while reading type kind";
				return nullptr;
			}
			TypeDesc.Kind = static_cast<EScriptObjectKind>(Data[Offset++]);
			std::uint32_t BaseCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, BaseCount, OutError, 2))
			{
				return nullptr;
			}
			TypeDesc.BaseTypeIndices.reserve(BaseCount);
			for (std::uint32_t BaseIdx = 0; BaseIdx < BaseCount; ++BaseIdx)
			{
				if (!Detail::CanReadBytes(Size, Offset, 2))
				{
					OutError = "unexpected end of bytecode while reading base type index";
					return nullptr;
				}
				TypeDesc.BaseTypeIndices.push_back(Bytecode::ReadU16LE(Data + Offset));
				Offset += 2;
			}
			if (!Detail::CanReadBytes(Size, Offset, BaseCount))
			{
				OutError = "unexpected end of bytecode while reading base access";
				return nullptr;
			}
			for (std::uint32_t BaseIdx = 0; BaseIdx < BaseCount; ++BaseIdx)
			{
				const std::uint8_t Access = Data[Offset++];
				if (Access > static_cast<std::uint8_t>(EMemberAccess::Private))
				{
					OutError = "invalid base access";
					return nullptr;
				}
				TypeDesc.BaseInheritanceAccess.push_back(static_cast<EMemberAccess>(Access));
			}
			std::uint32_t UsingCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, UsingCount, OutError, 9))
			{
				return nullptr;
			}
			TypeDesc.UsingMembers.reserve(UsingCount);
			for (std::uint32_t UsingIndex = 0; UsingIndex < UsingCount; ++UsingIndex)
			{
				FBytecodeTypeDesc::FUsingMember Using;
				if (!Detail::ReadString(
				        Data, Size, Offset, Using.BaseTypeName, OutError) ||
				    !Detail::ReadString(
				        Data, Size, Offset, Using.MemberName, OutError) ||
				    !Detail::CanReadBytes(Size, Offset, 1))
				{
					OutError = "invalid using member metadata";
					return nullptr;
				}
				const std::uint8_t Access = Data[Offset++];
				if (Access > static_cast<std::uint8_t>(EMemberAccess::Private) || Using.MemberName.empty())
				{
					OutError = "invalid using member access";
					return nullptr;
				}
				Using.Access = static_cast<EMemberAccess>(Access);
				TypeDesc.UsingMembers.push_back(std::move(Using));
			}
			std::uint32_t InterfaceCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, InterfaceCount, OutError, 2))
			{
				return nullptr;
			}
			TypeDesc.ImplementedInterfaceIndices.reserve(InterfaceCount);
			for (std::uint32_t IfaceIdx = 0; IfaceIdx < InterfaceCount; ++IfaceIdx)
			{
				if (!Detail::CanReadBytes(Size, Offset, 2))
				{
					OutError = "unexpected end of bytecode while reading implemented interface index";
					return nullptr;
				}
				TypeDesc.ImplementedInterfaceIndices.push_back(Bytecode::ReadU16LE(Data + Offset));
				Offset += 2;
			}
			std::uint32_t FieldCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, FieldCount, OutError, 17))
			{
				return nullptr;
			}
			TypeDesc.Fields.reserve(FieldCount);
			for (std::uint32_t FieldIndex = 0; FieldIndex < FieldCount; ++FieldIndex)
			{
				FBytecodeFieldDesc Field;
				if (!Detail::ReadString(Data, Size, Offset, Field.Name, OutError))
				{
					return nullptr;
				}
				if (!Detail::ReadString(Data, Size, Offset, Field.TypeName, OutError))
				{
					return nullptr;
				}
				if (!Detail::ReadString(Data, Size, Offset, Field.DeclaredTypeName, OutError))
				{
					return nullptr;
				}
				if (!Detail::CanReadBytes(Size, Offset, 1))
				{
					OutError = "unexpected end of bytecode while reading field flags";
					return nullptr;
				}
				const std::uint8_t Flags = Data[Offset++];
				if ((Flags & ~0x3fu) != 0 || ((Flags >> 3u) & 0x03u) > static_cast<std::uint8_t>(EMemberAccess::Private))
				{
					OutError = "invalid field flags";
					return nullptr;
				}
				Field.bHasDefault = (Flags & 0x01u) != 0;
				Field.bHasInitCode = (Flags & 0x02u) != 0;
				Field.bIsMutable = (Flags & 0x04u) != 0;
				Field.bIsConst = (Flags & 0x20u) != 0;
				Field.Access = static_cast<EMemberAccess>((Flags >> 3u) & 0x03u);
				if (Field.bHasDefault)
				{
					if (!Detail::ReadConstant(Data, Size, Offset, Field.DefaultValue, OutError))
					{
						return nullptr;
					}
				}
				if (Field.bHasInitCode)
				{
					if (!Detail::CanReadBytes(Size, Offset, 2))
					{
						OutError = "unexpected end of bytecode while reading field init locals";
						return nullptr;
					}
					Field.InitLocalCount = Bytecode::ReadU16LE(Data + Offset);
					Offset += 2;
					if (!Detail::ReadBytes(Data, Size, Offset, Field.InitCode, OutError))
					{
						return nullptr;
					}
				}
				if (!Detail::ReadDeclMeta(Data, Size, Offset, Field.DeclMeta, OutError))
				{
					return nullptr;
				}
				TypeDesc.Fields.push_back(std::move(Field));
			}
			if (!Detail::CanReadBytes(Size, Offset, 18))
			{
				OutError = "unexpected end of bytecode while reading type destructor metadata";
				return nullptr;
			}
			TypeDesc.OwnFieldStartIndex = Bytecode::ReadU16LE(Data + Offset);
			Offset += 2;
			TypeDesc.DestructorFunctionIndex = Bytecode::ReadU16LE(Data + Offset);
			Offset += 2;
			TypeDesc.CopyConstructorIndex = Bytecode::ReadU16LE(Data + Offset);
			Offset += 2;
			TypeDesc.KeyHashFunctionIndex = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			TypeDesc.KeyEqualsFunctionIndex = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			if (Data[Offset] > 1u)
			{
				OutError = "invalid type destructor virtual flag";
				return nullptr;
			}
			TypeDesc.bDestructorVirtual = Data[Offset++] != 0;
			if (Data[Offset] > 1u)
			{
				OutError = "invalid type destructor pure-virtual flag";
				return nullptr;
			}
			TypeDesc.bDestructorPureVirtual = Data[Offset++] != 0;
			if (Data[Offset] > 1u)
			{
				OutError = "invalid type abstract flag";
				return nullptr;
			}
			TypeDesc.bIsAbstract = Data[Offset++] != 0;
			if (Data[Offset] > 1u)
			{
				OutError = "invalid type static flag";
				return nullptr;
			}
			TypeDesc.bIsStatic = Data[Offset++] != 0;
			if (Offset >= Size)
			{
				OutError = "unexpected end of bytecode while reading type host base flag";
				return nullptr;
			}
			if (Data[Offset] > 1u)
			{
				OutError = "invalid type host base flag";
				return nullptr;
			}
			const bool bHasHostBase = Data[Offset++] != 0;
			if (bHasHostBase)
			{
				if (!Detail::ReadString(Data, Size, Offset, TypeDesc.HostBaseTypeName, OutError))
				{
					return nullptr;
				}
				if (!Detail::CanReadBytes(Size, Offset, 4))
				{
					OutError = "unexpected end of bytecode while reading type host base id";
					return nullptr;
				}
				TypeDesc.HostBaseTypeId = Bytecode::ReadU32LE(Data + Offset);
				Offset += 4;
			}
			if (!Detail::ReadDeclMeta(Data, Size, Offset, TypeDesc.DeclMeta, OutError))
			{
				return nullptr;
			}
			std::uint32_t StaticFieldCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, StaticFieldCount, OutError, 17))
			{
				return nullptr;
			}
			TypeDesc.StaticFields.reserve(StaticFieldCount);
			for (std::uint32_t StaticIndex = 0; StaticIndex < StaticFieldCount; ++StaticIndex)
			{
				FBytecodeFieldDesc StaticField;
				if (!Detail::ReadString(Data, Size, Offset, StaticField.Name, OutError) || !Detail::ReadString(Data, Size, Offset, StaticField.TypeName, OutError) || !Detail::ReadString(Data, Size, Offset, StaticField.DeclaredTypeName, OutError))
				{
					return nullptr;
				}
				if (!Detail::CanReadBytes(Size, Offset, 1) || Data[Offset] > 3u || Data[Offset] == 2u)
				{
					OutError = "invalid static field const flag";
					return nullptr;
				}
				StaticField.bConstexpr = (Data[Offset] & 2u) != 0;
				StaticField.bIsConst = (Data[Offset++] & 1u) != 0;
				if (!Detail::ReadDeclMeta(Data, Size, Offset, StaticField.DeclMeta, OutError))
				{
					return nullptr;
				}
				TypeDesc.StaticFields.push_back(std::move(StaticField));
			}
			Module->Types.push_back(std::move(TypeDesc));
		}

		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError))
		{
			return nullptr;
		}
		Module->Interfaces.reserve(Count);
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			FBytecodeInterfaceDesc InterfaceDesc;
			if (!Detail::ReadString(Data, Size, Offset, InterfaceDesc.Name, OutError))
			{
				return nullptr;
			}
			std::uint32_t BaseCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, BaseCount, OutError, 2))
			{
				return nullptr;
			}
			InterfaceDesc.BaseInterfaceIndices.reserve(BaseCount);
			for (std::uint32_t BaseIndex = 0; BaseIndex < BaseCount; ++BaseIndex)
			{
				if (!Detail::CanReadBytes(Size, Offset, 2))
				{
					OutError = "unexpected end of bytecode while reading interface base index";
					return nullptr;
				}
				InterfaceDesc.BaseInterfaceIndices.push_back(
				    Bytecode::ReadU16LE(Data + Offset));
				Offset += 2;
			}
			std::uint32_t FieldCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, FieldCount, OutError, 17))
			{
				return nullptr;
			}
			InterfaceDesc.Fields.reserve(FieldCount);
			for (std::uint32_t FieldIndex = 0; FieldIndex < FieldCount; ++FieldIndex)
			{
				FBytecodeFieldDesc Field;
				if (!Detail::ReadString(Data, Size, Offset, Field.Name, OutError) || !Detail::ReadString(Data, Size, Offset, Field.TypeName, OutError) || !Detail::ReadString(Data, Size, Offset, Field.DeclaredTypeName, OutError))
				{
					return nullptr;
				}
				if (Offset >= Size)
				{
					OutError = "unexpected end of bytecode while reading interface field flags";
					return nullptr;
				}
				const std::uint8_t Flags = Data[Offset++];
				if ((Flags & ~0x0fu) != 0)
				{
					OutError = "invalid interface field flags";
					return nullptr;
				}
				Field.bHasDefault = (Flags & 0x01u) != 0;
				Field.bHasInitCode = (Flags & 0x02u) != 0;
				Field.bIsMutable = (Flags & 0x04u) != 0;
				Field.bIsConst = (Flags & 0x08u) != 0;
				if (Field.bHasDefault && !Detail::ReadConstant(Data, Size, Offset, Field.DefaultValue, OutError))
				{
					return nullptr;
				}
				if (Field.bHasInitCode)
				{
					if (!Detail::CanReadBytes(Size, Offset, 2))
					{
						OutError = "unexpected end of bytecode while reading interface field init locals";
						return nullptr;
					}
					Field.InitLocalCount = Bytecode::ReadU16LE(Data + Offset);
					Offset += 2;
					if (!Detail::ReadBytes(Data, Size, Offset, Field.InitCode, OutError))
					{
						return nullptr;
					}
				}
				if (!Detail::ReadDeclMeta(Data, Size, Offset, Field.DeclMeta, OutError))
				{
					return nullptr;
				}
				InterfaceDesc.Fields.push_back(std::move(Field));
			}
			if (!Detail::ReadDeclMeta(Data, Size, Offset, InterfaceDesc.DeclMeta, OutError))
			{
				return nullptr;
			}
			std::uint32_t StaticFieldCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, StaticFieldCount, OutError, 17))
			{
				return nullptr;
			}
			InterfaceDesc.StaticFields.reserve(StaticFieldCount);
			for (std::uint32_t StaticIndex = 0; StaticIndex < StaticFieldCount; ++StaticIndex)
			{
				FBytecodeFieldDesc StaticField;
				if (!Detail::ReadString(Data, Size, Offset, StaticField.Name, OutError) || !Detail::ReadString(Data, Size, Offset, StaticField.TypeName, OutError) || !Detail::ReadString(Data, Size, Offset, StaticField.DeclaredTypeName, OutError))
				{
					return nullptr;
				}
				if (!Detail::CanReadBytes(Size, Offset, 1) || Data[Offset] > 1u)
				{
					OutError = "invalid static interface field const flag";
					return nullptr;
				}
				StaticField.bConstexpr = (Data[Offset] & 2u) != 0;
				StaticField.bIsConst = (Data[Offset++] & 1u) != 0;
				if (!Detail::ReadDeclMeta(Data, Size, Offset, StaticField.DeclMeta, OutError))
				{
					return nullptr;
				}
				InterfaceDesc.StaticFields.push_back(std::move(StaticField));
			}
			Module->Interfaces.push_back(std::move(InterfaceDesc));
		}
		const std::size_t LoadedInterfaceCount = Module->Interfaces.size();
		for (std::size_t Index = 0; Index < LoadedInterfaceCount; ++Index)
		{
			for (const std::uint16_t BaseIndex : Module->Interfaces[Index].BaseInterfaceIndices)
			{
				if (BaseIndex >= LoadedInterfaceCount)
				{
					OutError = "interface base index out of range";
					return nullptr;
				}
			}
		}
		const std::size_t LoadedTypeCount = Module->Types.size();
		for (std::size_t Index = 0; Index < LoadedTypeCount; ++Index)
		{
			const FBytecodeTypeDesc& TypeDesc = Module->Types[Index];
			if (TypeDesc.bDestructorPureVirtual && (!TypeDesc.bDestructorVirtual || !TypeDesc.bIsAbstract))
			{
				OutError = "pure virtual destructor requires virtual abstract type metadata: " + TypeDesc.Name + " (virtual=" + (TypeDesc.bDestructorVirtual ? "true" : "false") + ", abstract=" + (TypeDesc.bIsAbstract ? "true" : "false") + ')';
				return nullptr;
			}
			if (TypeDesc.bIsStatic && ((TypeDesc.Kind != EScriptObjectKind::Class && TypeDesc.Kind != EScriptObjectKind::Struct) || !TypeDesc.BaseTypeIndices.empty() || !TypeDesc.ImplementedInterfaceIndices.empty() || !TypeDesc.Fields.empty() || TypeDesc.DestructorFunctionIndex != std::numeric_limits<std::uint16_t>::max() || TypeDesc.bDestructorVirtual || TypeDesc.bDestructorPureVirtual || TypeDesc.bIsAbstract || !TypeDesc.HostBaseTypeName.empty() || TypeDesc.HostBaseTypeId != 0))
			{
				OutError = "static type has instance-only type metadata: " + TypeDesc.Name;
				return nullptr;
			}
			for (const std::uint16_t BaseIndex : TypeDesc.BaseTypeIndices)
			{
				if (BaseIndex >= LoadedTypeCount)
				{
					OutError = "type base index out of range";
					return nullptr;
				}
			}
			for (const std::uint16_t InterfaceIndex : TypeDesc.ImplementedInterfaceIndices)
			{
				if (InterfaceIndex >= LoadedInterfaceCount)
				{
					OutError = "implemented interface index out of range";
					return nullptr;
				}
			}
			if (TypeDesc.OwnFieldStartIndex > TypeDesc.Fields.size())
			{
				OutError = "type OwnFieldStartIndex out of range";
				return nullptr;
			}
		}

		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError))
		{
			return nullptr;
		}
		Module->Enums.reserve(Count);
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			FBytecodeEnumDesc EnumDesc;
			if (!Detail::ReadString(Data, Size, Offset, EnumDesc.Name, OutError))
			{
				return nullptr;
			}
			if (Offset >= Size)
			{
				OutError = "unexpected end of bytecode while reading enum scoped flag";
				return nullptr;
			}
			if (Data[Offset] > 1u)
			{
				OutError = "invalid enum scoped flag";
				return nullptr;
			}
			EnumDesc.bScoped = Data[Offset++] != 0;
			if (!Detail::ReadString(
			        Data, Size, Offset, EnumDesc.UnderlyingTypeName, OutError))
			{
				return nullptr;
			}
			std::uint32_t MemberCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, MemberCount, OutError, 16))
			{
				return nullptr;
			}
			EnumDesc.Members.reserve(MemberCount);
			for (std::uint32_t MemberIndex = 0; MemberIndex < MemberCount; ++MemberIndex)
			{
				FBytecodeEnumMemberDesc Member;
				if (!Detail::ReadString(Data, Size, Offset, Member.Name, OutError))
				{
					return nullptr;
				}
				if (!Detail::CanReadBytes(Size, Offset, 8))
				{
					OutError = "unexpected end of bytecode while reading enum member value";
					return nullptr;
				}
				Member.Value =
				    static_cast<std::int64_t>(Bytecode::ReadU64LE(Data + Offset));
				Offset += 8;
				if (!Detail::ReadDeclMeta(Data, Size, Offset, Member.DeclMeta, OutError))
				{
					return nullptr;
				}
				EnumDesc.Members.push_back(std::move(Member));
			}
			if (!Detail::ReadDeclMeta(Data, Size, Offset, EnumDesc.DeclMeta, OutError))
			{
				return nullptr;
			}
			Module->Enums.push_back(std::move(EnumDesc));
		}

		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError))
		{
			return nullptr;
		}
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			FBytecodeFunction Function;
			if (!Detail::ReadString(Data, Size, Offset, Function.Name, OutError))
			{
				return nullptr;
			}
			if (!Detail::ReadTemplateInstance(Data, Size, Offset, Function.TemplateInstance, OutError)) return nullptr;
			if (!Detail::ReadString(Data, Size, Offset, Function.ModulePath, OutError))
			{
				return nullptr;
			}
			if (!Detail::CanReadBytes(Size, Offset, 7))
			{
				OutError = "unexpected end of bytecode while reading function header";
				return nullptr;
			}
			const std::uint8_t Flags = Data[Offset++];
			Function.bReturnsVoid = (Flags & 0x01u) != 0;
			Function.bIsMethod = (Flags & 0x02u) != 0;
			Function.bIsVirtual = (Flags & 0x04u) != 0;
			Function.bIsConstMethod = (Flags & 0x08u) != 0;
			Function.bPackageExported = (Flags & 0x10u) != 0;
			Function.bIsAbstract = (Flags & 0x20u) != 0;
			Function.bDeleted = (Flags & 0x40u) != 0;
			Function.bReturnsRef = (Flags & 0x80u) != 0;
			const std::uint8_t AccessFlags = Data[Offset++];
			if ((AccessFlags & ~0x1Fu) != 0 || (AccessFlags & 0x03u) > static_cast<std::uint8_t>(EMemberAccess::Private))
			{
				OutError = "invalid function access flags";
				return nullptr;
			}
			Function.Access = static_cast<EMemberAccess>(AccessFlags & 0x03u);
			Function.bIsStaticMethod = (AccessFlags & 0x04u) != 0;
			Function.bConstexpr = (AccessFlags & 0x08u) != 0;
			Function.bUsesLocalStaticStorage = (AccessFlags & 0x10u) != 0;
			Function.OwnerTypeIndex = Bytecode::ReadU16LE(Data + Offset);
			Offset += 2;
			Function.ParamCount = Data[Offset++];
			Function.LocalCount = Bytecode::ReadU16LE(Data + Offset);
			Offset += 2;
			if (!Detail::ReadString(Data, Size, Offset, Function.ClosureTypeName, OutError))
			{
				return nullptr;
			}
			if (!Detail::CanReadBytes(Size, Offset, 2) || Data[Offset] > static_cast<std::uint8_t>(ESpecialMemberKind::Inequality) || (Data[Offset + 1] & ~3u) != 0)
			{
				OutError = "invalid special member metadata";
				return nullptr;
			}
			Function.SpecialMemberKind = static_cast<ESpecialMemberKind>(Data[Offset++]);
			const auto SpecialFlags = Data[Offset++];
			Function.bDefaulted = (SpecialFlags & 1u) != 0;
			Function.bExplicitCopy = (SpecialFlags & 2u) != 0;
			if (!Detail::ReadString(Data, Size, Offset, Function.UnavailableReason, OutError)) return nullptr;
			if (!Detail::CanReadBytes(Size, Offset, 8)) return nullptr;
			Function.LocalStaticSemanticIdentity = Bytecode::ReadU64LE(Data + Offset);
			Offset += 8;
			std::uint32_t InitializerCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, InitializerCount, OutError, 22) || InitializerCount > std::numeric_limits<std::uint16_t>::max())
			{
				return nullptr;
			}
			Function.LocalStaticInitializers.resize(InitializerCount);
			for (auto& Initializer : Function.LocalStaticInitializers)
			{
				if (!Detail::CanReadBytes(Size, Offset, 18)) return nullptr;
				Initializer.GlobalSlot = Bytecode::ReadU16LE(Data + Offset);
				Initializer.BeginOffset = Bytecode::ReadU32LE(Data + Offset + 2);
				Initializer.CommitOffset = Bytecode::ReadU32LE(Data + Offset + 6);
				Initializer.EndOffset = Bytecode::ReadU32LE(Data + Offset + 10);
				Initializer.ScopeEndOffset = Bytecode::ReadU32LE(Data + Offset + 14);
				Offset += 18;
				if (!Detail::ReadString(Data, Size, Offset, Initializer.Name, OutError)) return nullptr;
			}
			if (!Detail::CanReadBytes(Size, Offset, 1))
			{
				OutError = "missing closure capture count";
				return nullptr;
			}
			Function.Captures.resize(Data[Offset++]);
			for (auto& Capture : Function.Captures)
			{
				if (!Detail::ReadString(Data, Size, Offset, Capture.Name, OutError) || !Detail::ReadString(Data, Size, Offset, Capture.TypeName, OutError) || !Detail::CanReadBytes(Size, Offset, 2))
				{
					return nullptr;
				}
				Capture.Mode = static_cast<EClosureCaptureMode>(Data[Offset++]);
				const auto Writable = Data[Offset++];
				if (Capture.Mode > EClosureCaptureMode::Reference || Writable > 3u)
				{
					OutError = "invalid closure capture flags";
					return nullptr;
				}
				Capture.bWritable = (Writable & 1u) != 0;
				Capture.bStableStorage = (Writable & 2u) != 0;
			}
			if (Offset >= Size)
			{
				OutError = "unexpected end of bytecode while reading param flags";
				return nullptr;
			}
			{
				const std::uint8_t FlagCount = Data[Offset++];
				Function.ParamFlags.resize(FlagCount);
				if (!Detail::CanReadBytes(Size, Offset, FlagCount))
				{
					OutError = "unexpected end of bytecode while reading param flags";
					return nullptr;
				}
				for (std::uint8_t FlagIndex = 0; FlagIndex < FlagCount; ++FlagIndex)
				{
					Function.ParamFlags[FlagIndex] = Data[Offset++];
				}
			}
			if (!Detail::ReadBytes(Data, Size, Offset, Function.Code, OutError))
			{
				return nullptr;
			}
			if (!Detail::ReadPauseMarkers(Data, Size, Offset, Function.PauseMarkerOffsets, OutError)) return nullptr;
			if (!Detail::ReadStringList(Data, Size, Offset, Function.LocalNames, OutError))
			{
				return nullptr;
			}
			if (!Detail::ReadDebugLines(Data, Size, Offset, Function.DebugLines, OutError))
			{
				return nullptr;
			}
			std::uint32_t RegionCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, RegionCount, OutError, 20))
			{
				return nullptr;
			}
			Function.ExceptionRegions.reserve(RegionCount);
			for (std::uint32_t RegionIndex = 0; RegionIndex < RegionCount; ++RegionIndex)
			{
				if (Offset > Size || Size - Offset < 20)
				{
					OutError = "unexpected end of bytecode while reading exception region";
					return nullptr;
				}
				FBytecodeExceptionRegion Region;
				Region.BeginOffset = Bytecode::ReadU32LE(Data + Offset);
				Region.EndOffset = Bytecode::ReadU32LE(Data + Offset + 4);
				Region.FinallyOffset = Bytecode::ReadU32LE(Data + Offset + 8);
				Region.FinallyEndOffset = Bytecode::ReadU32LE(Data + Offset + 12);
				Offset += 16;
				std::uint32_t CatchCount = 0;
				if (!Detail::ReadCount(Data, Size, Offset, CatchCount, OutError, 12))
				{
					return nullptr;
				}
				Region.Catches.reserve(CatchCount);
				for (std::uint32_t CatchIndex = 0; CatchIndex < CatchCount; ++CatchIndex)
				{
					FBytecodeCatchHandler Handler;
					if (!Detail::ReadString(Data, Size, Offset, Handler.TypeName, OutError))
					{
						return nullptr;
					}
					if (Offset > Size || Size - Offset < 8)
					{
						OutError = "unexpected end of bytecode while reading catch handler";
						return nullptr;
					}
					Handler.LocalSlot = Bytecode::ReadU16LE(Data + Offset);
					Handler.RethrowSlot = Bytecode::ReadU16LE(Data + Offset + 2);
					Handler.HandlerOffset = Bytecode::ReadU32LE(Data + Offset + 4);
					Offset += 8;
					Region.Catches.push_back(std::move(Handler));
				}
				Function.ExceptionRegions.push_back(std::move(Region));
			}
			if (!Detail::ReadDeclMeta(Data, Size, Offset, Function.DeclMeta, OutError))
			{
				return nullptr;
			}
			Module->Functions.push_back(std::move(Function));
		}

		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError))
		{
			return nullptr;
		}
		Module->GlobalNames.reserve(Count);
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			std::string GlobalName;
			if (!Detail::ReadString(Data, Size, Offset, GlobalName, OutError))
			{
				return nullptr;
			}
			Module->GlobalNames.push_back(std::move(GlobalName));
		}
		if (!Detail::ReadStringList(
		        Data, Size, Offset, Module->GlobalTypeNames, OutError))
		{
			return nullptr;
		}
		if (!Detail::ReadCount(Data, Size, Offset, Count, OutError))
		{
			return nullptr;
		}
		Module->GlobalMetadata.reserve(Count);
		for (std::uint32_t Index = 0; Index < Count; ++Index)
		{
			FBytecodeGlobalMeta Meta;
			if (!Detail::ReadString(Data, Size, Offset, Meta.ModulePath, OutError) || !Detail::ReadString(Data, Size, Offset, Meta.DeclaredTypeName, OutError))
			{
				return nullptr;
			}
			if (!Detail::CanReadBytes(Size, Offset, 3))
			{
				OutError = "unexpected end of bytecode while reading global reflection flags";
				return nullptr;
			}
			const std::uint8_t ConstFlag = Data[Offset++];
			const std::uint8_t ExportFlag = Data[Offset++];
			const std::uint8_t StaticFlag = Data[Offset++];
			if (ConstFlag > 3u || (ConstFlag == 2u) || ExportFlag > 1u || StaticFlag > 2u)
			{
				OutError = "invalid global reflection flags";
				return nullptr;
			}
			Meta.bConst = (ConstFlag & 1u) != 0;
			Meta.bConstexpr = (ConstFlag & 2u) != 0;
			Meta.bExported = ExportFlag != 0u;
			Meta.bStaticMember = (StaticFlag & 1u) != 0;
			Meta.bLocalStatic = (StaticFlag & 2u) != 0;
			if (Meta.bConstexpr)
			{
				std::string Encoded;
				FTemplateArgument Value;
				if (!Detail::ReadString(Data, Size, Offset, Encoded, OutError) || !DecodeTemplateArgument(Encoded, Value) || Value.Kind != ETemplateParameterKind::Value)
				{
					OutError = "invalid compiled constexpr global value";
					return nullptr;
				}
				Meta.ConstantValue = std::move(Value.Value);
			}
			if (!Detail::ReadDeclMeta(Data, Size, Offset, Meta.DeclMeta, OutError))
			{
				return nullptr;
			}
			Module->GlobalMetadata.push_back(std::move(Meta));
		}
		if (!Detail::ReadString(
		        Data, Size, Offset, Module->EntryModulePath, OutError))
		{
			return nullptr;
		}

		if (!Detail::ReadBytes(Data, Size, Offset, Module->InitCode, OutError))
		{
			return nullptr;
		}
		if (!Detail::ReadPauseMarkers(Data, Size, Offset, Module->InitPauseMarkerOffsets, OutError)) return nullptr;
		if (!Detail::CanReadBytes(Size, Offset, 2))
		{
			OutError = "unexpected end of bytecode while reading init locals";
			return nullptr;
		}
		Module->InitLocalCount = Bytecode::ReadU16LE(Data + Offset);
		Offset += 2;
		if (!Detail::CanReadBytes(Size, Offset, 4))
		{
			OutError = "unexpected end of bytecode while reading main index";
			return nullptr;
		}
		Module->MainFunctionIndex = Bytecode::ReadI32LE(Data + Offset);
		Offset += 4;
		if (!Detail::ReadStringList(Data, Size, Offset, Module->DebugFiles, OutError))
		{
			return nullptr;
		}
		if (!Detail::ReadDebugLines(Data, Size, Offset, Module->InitDebugLines, OutError))
		{
			return nullptr;
		}
		std::uint32_t InitRangeCount = 0;
		if (!Detail::ReadCount(
		        Data, Size, Offset, InitRangeCount, OutError, 19))
		{
			return nullptr;
		}
		Module->GlobalInitRanges.reserve(InitRangeCount);
		for (std::uint32_t Index = 0; Index < InitRangeCount; ++Index)
		{
			if (Offset > Size || Size - Offset < 19)
			{
				OutError =
				    "unexpected end of bytecode while reading global initializer range";
				return nullptr;
			}
			FBytecodeGlobalInitRange Range;
			Range.GlobalSlot = Bytecode::ReadU16LE(Data + Offset);
			Offset += 2;
			const std::uint64_t Begin = Bytecode::ReadU64LE(Data + Offset);
			Offset += 8;
			const std::uint64_t End = Bytecode::ReadU64LE(Data + Offset);
			Offset += 8;
			if (Begin > std::numeric_limits<std::size_t>::max() || End > std::numeric_limits<std::size_t>::max())
			{
				OutError =
				    "global initializer range is too large for this platform";
				return nullptr;
			}
			Range.BeginOffset = static_cast<std::size_t>(Begin);
			Range.EndOffset = static_cast<std::size_t>(End);
			if (Data[Offset] > 1)
			{
				OutError = "invalid deferred initializer flag";
				return nullptr;
			}
			Range.bDemandInitialized = Data[Offset++] != 0;
			Module->GlobalInitRanges.push_back(Range);
		}
		if (!Detail::ReadString(
		        Data,
		        Size,
		        Offset,
		        Module->PackageInterfaceSource,
		        OutError))
		{
			return nullptr;
		}
		if (!Detail::ReadString(
		        Data,
		        Size,
		        Offset,
		        Module->PackageInterfaceError,
		        OutError))
		{
			return nullptr;
		}
		if (Offset >= Size)
		{
			OutError =
			    "unexpected end of bytecode while reading package dependency flag";
			return nullptr;
		}
		const std::uint8_t PackageDependencyFlag = Data[Offset++];
		if (PackageDependencyFlag > 1u)
		{
			OutError = "invalid package dependency flag";
			return nullptr;
		}
		Module->bContainsPackageDependencies = PackageDependencyFlag != 0;
		std::uint32_t TemplateModuleCount = 0;
		if (!Detail::ReadCount(
		        Data, Size, Offset, TemplateModuleCount, OutError, 13))
		{
			return nullptr;
		}
		Module->PackageTemplateModules.reserve(TemplateModuleCount);
		for (std::uint32_t TemplateIndex = 0;
		    TemplateIndex < TemplateModuleCount;
		    ++TemplateIndex)
		{
			FBytecodePackageTemplateModule Template;
			if (!Detail::ReadString(
			        Data, Size, Offset, Template.ModulePath, OutError) ||
			    !Detail::ReadString(
			        Data, Size, Offset, Template.Source, OutError) ||
			    !Detail::ReadString(
			        Data, Size, Offset, Template.FacadePath, OutError) ||
			    !Detail::ReadString(Data, Size, Offset, Template.OwnerComponentId, OutError) || !Detail::ReadString(Data, Size, Offset, Template.SourceOwnerId, OutError) || !Detail::ReadGeneratedOperations(Data, Size, Offset, Template.GeneratedOperations, OutError))
			{
				return nullptr;
			}
			const auto ReadMetadataBlob = [&](std::size_t& Begin, std::size_t& Length)
			{
				if (!Detail::CanReadBytes(Size, Offset, 4))
				{
					OutError = "truncated template metadata length";
					return false;
				}
				Length = Bytecode::ReadU32LE(Data + Offset);
				Offset += 4;
				Begin = Offset;
				if (Length > 64u * 1024u * 1024u || !Detail::CanReadBytes(Size, Offset, Length))
				{
					OutError = "invalid template metadata length";
					return false;
				}
				Offset += Length;
				return true;
			};
			std::size_t ProcessingBegin = 0, ProcessingSize = 0, InitialBegin = 0, InitialSize = 0;
			if (!ReadMetadataBlob(ProcessingBegin, ProcessingSize) ||
			    !DecodeCompileOperations(
			        Data + ProcessingBegin, ProcessingSize, Template.CompileGeneratedOperations, OutError) ||
			    !ReadMetadataBlob(InitialBegin, InitialSize))
			{
				return nullptr;
			}

			Template.InitialSourceMetadata = DecodeSourceMetadata(Data + InitialBegin, InitialSize, OutError);
			if (!Template.InitialSourceMetadata) return nullptr;
			if (Offset >= Size)
			{
				OutError = "unexpected end while reading package template flags";
				return nullptr;
			}
			const std::uint8_t TemplateFlags = Data[Offset++];
			if ((TemplateFlags & ~0x07u) != 0)
			{
				OutError = "invalid package template flags";
				return nullptr;
			}
			Template.bDeclarationOnly = (TemplateFlags & 0x01u) != 0;
			Template.bFromPackage = (TemplateFlags & 0x02u) != 0;
			Template.bPackageSurface = (TemplateFlags & 0x04u) != 0;
			std::uint32_t ImportCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, ImportCount, OutError, 5))
			{
				return nullptr;
			}
			Template.Imports.reserve(ImportCount);
			for (std::uint32_t ImportIndex = 0;
			    ImportIndex < ImportCount;
			    ++ImportIndex)
			{
				FBytecodePackageTemplateImport Import;
				if (!Detail::ReadString(
				        Data,
				        Size,
				        Offset,
				        Import.ResolvedModulePath,
				        OutError) ||
				    Offset >= Size)
				{
					if (OutError.empty())
					{
						OutError = "unexpected end while reading package template import";
					}
					return nullptr;
				}
				const std::uint8_t ReExport = Data[Offset++];
				if (ReExport > 1u)
				{
					OutError = "invalid package template re-export flag";
					return nullptr;
				}
				Import.bReExport = ReExport != 0;
				Template.Imports.push_back(std::move(Import));
			}
			Module->PackageTemplateModules.push_back(std::move(Template));
		}
		std::uint32_t PackageComponentCount = 0;
		if (!Detail::ReadCount(
		        Data, Size, Offset, PackageComponentCount, OutError, 12))
		{
			return nullptr;
		}
		Module->PackageComponents.reserve(PackageComponentCount);
		for (std::uint32_t ComponentIndex = 0;
		    ComponentIndex < PackageComponentCount;
		    ++ComponentIndex)
		{
			FBytecodePackageComponent Component;
			if (!Detail::ReadString(
			        Data, Size, Offset, Component.Id, OutError) ||
			    Offset > Size || Size - Offset < 8)
			{
				if (OutError.empty())
				{
					OutError = "unexpected end while reading package component";
				}
				return nullptr;
			}
			Component.Fingerprint = Bytecode::ReadU64LE(Data + Offset);
			Offset += 8;
			Module->PackageComponents.push_back(std::move(Component));
		}
		if (!Detail::ReadStringList(
		        Data, Size, Offset, Module->PackageTypeOwners, OutError) ||
		    !Detail::ReadStringList(
		        Data, Size, Offset, Module->PackageInterfaceOwners, OutError) ||
		    !Detail::ReadStringList(
		        Data, Size, Offset, Module->PackageEnumOwners, OutError) ||
		    !Detail::ReadStringList(
		        Data, Size, Offset, Module->PackageFunctionOwners, OutError) ||
		    !Detail::ReadStringList(
		        Data, Size, Offset, Module->PackageGlobalOwners, OutError))
		{
			return nullptr;
		}
		std::uint32_t PackageInitSegmentCount = 0;
		if (!Detail::ReadCount(
		        Data, Size, Offset, PackageInitSegmentCount, OutError, 20))
		{
			return nullptr;
		}
		Module->PackageInitSegments.reserve(PackageInitSegmentCount);
		for (std::uint32_t SegmentIndex = 0;
		    SegmentIndex < PackageInitSegmentCount;
		    ++SegmentIndex)
		{
			FBytecodePackageInitSegment Segment;
			if (!Detail::ReadString(
			        Data, Size, Offset, Segment.OwnerId, OutError) ||
			    Offset > Size || Size - Offset < 16)
			{
				if (OutError.empty())
				{
					OutError =
					    "unexpected end while reading package initializer segment";
				}
				return nullptr;
			}
			const std::uint64_t Begin = Bytecode::ReadU64LE(Data + Offset);
			Offset += 8;
			const std::uint64_t End = Bytecode::ReadU64LE(Data + Offset);
			Offset += 8;
			if (Begin > static_cast<std::uint64_t>(
			                std::numeric_limits<std::size_t>::max()) ||
			    End > static_cast<std::uint64_t>(
			              std::numeric_limits<std::size_t>::max()))
			{
				OutError = "package initializer segment offset overflow";
				return nullptr;
			}
			Segment.BeginOffset = static_cast<std::size_t>(Begin);
			Segment.EndOffset = static_cast<std::size_t>(End);
			Module->PackageInitSegments.push_back(std::move(Segment));
		}

		// The macro tail has its own bounded count, strings and total budget. Check
		// before allocation, even when the enclosing bytecode image is otherwise valid.
		const auto TailStart = Offset;
		const auto ReadMacroCount = [&](std::uint32_t& Count, std::size_t Limit)
		{
			if (!Detail::CanReadBytes(Size, Offset, 4))
			{
				return false;
			}

			Count = Bytecode::ReadU32LE(Data + Offset);
			Offset += 4;
			return Count <= Limit && Count <= (Size - Offset) / 4;
		};
		const auto ReadMacroString = [&](std::string& Text, std::size_t Limit)
		{
			if (!Detail::CanReadBytes(Size, Offset, 4))
			{
				return false;
			}

			const auto Length = Bytecode::ReadU32LE(Data + Offset);
			if (Length > Limit || Offset - TailStart > MaxPublicMacroTableBytes - 4 ||
			    Length > MaxPublicMacroTableBytes - (Offset - TailStart) - 4)
			{
				return false;
			}

			return Detail::ReadString(Data, Size, Offset, Text, OutError);
		};
		const auto ReadMacroBool = [&](bool& Value)
		{
			if (!Detail::CanReadBytes(Size, Offset, 1) || Data[Offset] > 1)
			{
				return false;
			}

			Value = Data[Offset++] != 0;
			return true;
		};
		std::uint32_t MacroCount = 0;
		if (!ReadMacroCount(MacroCount, MaxPublicMacroCount))
		{
			OutError = "invalid public macro tail size or count";
			return nullptr;
		}
		for (std::uint32_t I = 0; I < MacroCount; ++I)
		{
			FPublicMacro M;
			std::uint32_t Params = 0;
			bool bLocation = false;
			if (!ReadMacroString(M.Name, MaxPublicMacroTableBytes) ||
			    !ReadMacroBool(M.bFunctionLike) || !ReadMacroBool(M.bVariadic) ||
			    !ReadMacroCount(Params, MaxPublicMacroParameters))
			{
				OutError = "invalid public macro header";
				return nullptr;
			}
			for (std::uint32_t P = 0; P < Params; ++P)
			{
				std::string Name;
				if (!ReadMacroString(Name, MaxPublicMacroTableBytes))
				{
					OutError = "invalid public macro parameter";
					return nullptr;
				}
				M.Parameters.push_back(std::move(Name));
			}
			if (!ReadMacroString(M.Body, MaxPublicMacroBodyBytes) ||
			    !ReadMacroString(M.OriginModule, MaxPublicMacroTableBytes) ||
			    !Detail::CanReadBytes(Size, Offset, 16))
			{
				OutError = "invalid public macro body or origin";
				return nullptr;
			}
			M.Revision = Bytecode::ReadU64LE(Data + Offset);
			Offset += 8;
			M.DefinitionOrdinal = Bytecode::ReadU64LE(Data + Offset);
			Offset += 8;
			if (!ReadMacroBool(bLocation))
			{
				OutError = "invalid public macro location flag";
				return nullptr;
			}
			if (bLocation)
			{
				if (!ReadMacroString(M.SourceName, MaxPublicMacroTableBytes) ||
				    M.SourceName.empty() || !Detail::CanReadBytes(Size, Offset, 16))
				{
					OutError = "invalid public macro location";
					return nullptr;
				}
				M.Line = Bytecode::ReadU32LE(Data + Offset);
				Offset += 4;
				M.Column = Bytecode::ReadU32LE(Data + Offset);
				Offset += 4;
				M.DirectiveStartLine = Bytecode::ReadU32LE(Data + Offset);
				Offset += 4;
				M.DirectiveEndLine = Bytecode::ReadU32LE(Data + Offset);
				Offset += 4;
			}
			if (Offset - TailStart > MaxPublicMacroTableBytes)
			{
				OutError = "invalid public macro tail size or count";
				return nullptr;
			}
			Module->PublicMacros.push_back(std::move(M));
		}

		std::uint32_t SourceMetadataSize = 0;
		if (!Detail::CanReadBytes(Size, Offset, 4))
		{
			OutError = "truncated source metadata length";
			return nullptr;
		}
		SourceMetadataSize = Bytecode::ReadU32LE(Data + Offset);
		Offset += 4;
		if (SourceMetadataSize > 64u * 1024u * 1024u ||
		    !Detail::CanReadBytes(Size, Offset, SourceMetadataSize))
		{
			OutError = "invalid source metadata length";
			return nullptr;
		}
		Module->SourceMetadata = DecodeSourceMetadata(Data + Offset, SourceMetadataSize, OutError);
		if (!Module->SourceMetadata) return nullptr;
		Offset += SourceMetadataSize;
		std::uint32_t ExternalCount = 0;
		if (!Detail::ReadCount(Data, Size, Offset, ExternalCount, OutError, 20) || ExternalCount > 4096)
		{
			OutError = "invalid external dependency count";
			return nullptr;
		}
		std::size_t ExternalBytes = 0;
		for (std::uint32_t I = 0; I < ExternalCount; ++I)
		{
			FExternalDependency D;
			for (auto* V : {&D.Id, &D.Version, &D.Abi, &D.BuildIdentity, &D.ContentIdentity})
			{
				if (!Detail::CanReadBytes(Size, Offset, 4) ||
				    Bytecode::ReadU32LE(Data + Offset) > 1024u * 1024u ||
				    Bytecode::ReadU32LE(Data + Offset) > 8u * 1024u * 1024u - ExternalBytes ||
				    !Detail::ReadString(Data, Size, Offset, *V, OutError))
				{
					OutError = "invalid external dependency identity";
					return nullptr;
				}
				ExternalBytes += V->size();
			}
			Module->RequiredExternalDependencies.push_back(std::move(D));
		}
		const auto ReadScopes = [&](auto& Declarations)
		{
			std::uint32_t Count = 0;
			if (!Detail::ReadCount(Data, Size, Offset, Count, OutError, 72) || Count != Declarations.size())
			{
				OutError = "invalid type scope table size";
				return false;
			}
			for (auto& Declaration : Declarations)
			{
				if (!Detail::ReadTypeScope(Data, Size, Offset, Declaration.Scope, OutError) || !Detail::ReadTemplateInstance(Data, Size, Offset, Declaration.TemplateInstance, OutError))
				{
					return false;
				}
				if constexpr (!std::is_same_v<std::decay_t<decltype(Declaration)>, FBytecodeEnumDesc>)
				{
					std::uint32_t ChildCount = 0;
					if (!Detail::ReadCount(Data, Size, Offset, ChildCount, OutError, 76) || ChildCount > 65536) return false;
					for (std::uint32_t Index = 0; Index < ChildCount; ++Index)
					{
						FNestedTypeDeclaration Child;
						if (!Detail::ReadTypeScope(Data, Size, Offset, Child.Scope, OutError) || !Detail::ReadString(Data, Size, Offset, Child.DeclarationId, OutError))
						{
							return false;
						}
						Declaration.NestedTypes.push_back(std::move(Child));
					}
				}
			}
			return true;
		};
		if (!ReadScopes(Module->Types) || !ReadScopes(Module->Interfaces) || !ReadScopes(Module->Enums)) return nullptr;
		std::uint32_t TemplateDeclarationCount = 0;
		if (!Detail::ReadCount(Data, Size, Offset, TemplateDeclarationCount, OutError, 58) || TemplateDeclarationCount > 65536)
		{
			OutError = "invalid template declaration count";
			return nullptr;
		}
		for (std::uint32_t Index = 0; Index < TemplateDeclarationCount; ++Index)
		{
			FTemplateDeclarationInfo Declaration;
			for (auto* Value : {&Declaration.Id, &Declaration.Kind, &Declaration.Name, &Declaration.Owner,
			         &Declaration.ModulePath, &Declaration.ReturnType, &Declaration.SourceFile})
			{
				if (!Detail::ReadString(Data, Size, Offset, *Value, OutError)) return nullptr;
			}
			if (!Detail::ReadTemplateParameters(Data, Size, Offset, Declaration.Parameters, OutError) || !Detail::ReadTemplateParameters(Data, Size, Offset, Declaration.EnclosingParameters, OutError))
			{
				return nullptr;
			}
			std::uint32_t ParameterCount = 0;
			if (!Detail::ReadCount(Data, Size, Offset, ParameterCount, OutError, 4) || ParameterCount > 65536) return nullptr;
			for (std::uint32_t Parameter = 0; Parameter < ParameterCount; ++Parameter)
			{
				std::string Type;
				if (!Detail::ReadString(Data, Size, Offset, Type, OutError)) return nullptr;
				Declaration.ParameterTypeNames.push_back(std::move(Type));
			}
			if (!Detail::CanReadBytes(Size, Offset, 10) || Data[Offset] > static_cast<std::uint8_t>(EMemberAccess::Private) || Data[Offset + 1] > 7u)
			{
				OutError = "invalid template declaration flags";
				return nullptr;
			}
			Declaration.Access = static_cast<EMemberAccess>(Data[Offset]);
			Declaration.bStatic = (Data[Offset + 1] & 1u) != 0;
			Declaration.bConst = (Data[Offset + 1] & 2u) != 0;
			Declaration.bExported = (Data[Offset + 1] & 4u) != 0;
			Declaration.Line = Bytecode::ReadU32LE(Data + Offset + 2);
			Declaration.Column = Bytecode::ReadU32LE(Data + Offset + 6);
			Offset += 10;
			Module->TemplateDeclarations.push_back(std::move(Declaration));
		}

		if (!Detail::CanReadBytes(Size, Offset, 8) || Bytecode::ReadU64LE(Data + Offset) != VEROSCRIPT_BYTECODE_LAYOUT)
		{
			OutError = "bytecode layout mismatch";
			return nullptr;
		}
		Offset += 8;
		if (Offset != Size)
		{
			OutError = "trailing bytes in bytecode file";
			return nullptr;
		}

		if (Module->MainFunctionIndex >= 0)
		{
			if (Module->MainFunctionIndex > 0xFFFF || static_cast<std::size_t>(Module->MainFunctionIndex) >= Module->Functions.size())
			{
				OutError = "main function index out of range";
				return nullptr;
			}
		}
		if (Module->Functions.size() > 0xFFFF)
		{
			OutError = "too many functions in bytecode module";
			return nullptr;
		}
		for (const FBytecodeTypeDesc& TypeDesc : Module->Types)
		{
			if (TypeDesc.DestructorFunctionIndex != static_cast<std::uint16_t>(-1) && TypeDesc.DestructorFunctionIndex >= Module->Functions.size())
			{
				OutError = "destructor function index out of range";
				return nullptr;
			}
			if (TypeDesc.KeyHashFunctionIndex != ~0u && TypeDesc.KeyHashFunctionIndex >= Module->Functions.size())
			{
				OutError = "key hash function index out of range";
				return nullptr;
			}
			if (TypeDesc.KeyEqualsFunctionIndex != ~0u && TypeDesc.KeyEqualsFunctionIndex >= Module->Functions.size())
			{
				OutError = "key equals function index out of range";
				return nullptr;
			}
		}
		for (const FBytecodeFunction& Function : Module->Functions)
		{
			if (Function.LocalCount < Function.ParamCount)
			{
				OutError = "function LocalCount is less than ParamCount";
				return nullptr;
			}
		}
		for (const FBytecodeConstant& Constant : Module->Constants)
		{
			if ((Constant.Kind == EConstantKind::Str || Constant.Kind == EConstantKind::Enum) && Constant.StringIndex >= Module->StringPool.size())
			{
				OutError = "constant string index out of range";
				return nullptr;
			}
			if (Constant.Kind == EConstantKind::WStr && Constant.StringIndex >= Module->WStringPool.size())
			{
				OutError = "constant wstring index out of range";
				return nullptr;
			}
		}

		if (!ValidateModule(*Module, OutError))
		{
			return nullptr;
		}
		Runtime::RebuildModuleIndices(*Module);
		return Module;
	}
	catch (const std::bad_alloc&)
	{
		OutError.clear();
		OutError = "out of memory";
		return nullptr;
	}
	catch (const std::length_error&)
	{
		OutError.clear();
		OutError = "size overflow";
		return nullptr;
	}
