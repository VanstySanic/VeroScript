// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	bool VeroScriptBytecodeIO::SerializeBytecode(
	    const FBytecodeModule& Module,
	    const std::uint64_t SourceFingerprint,
	    std::vector<std::uint8_t>& OutBytes,
	    std::string& OutError)
	try
	{
		Detail::FAnnotationImageGuard AnnotationBudget;
		OutBytes.clear();
		std::string ValidationError;
		if (!ValidateModule(Module, ValidationError))
		{
			OutError = std::move(ValidationError);
			return false;
		}
		const auto SectionCountFits = [](const std::size_t Count)
		{
			return Count <= Detail::kMaxBytecodeSectionEntries;
		};
		if (!SectionCountFits(Module.StringPool.size()) || !SectionCountFits(Module.WStringPool.size()) || !SectionCountFits(Module.Constants.size()) || !SectionCountFits(Module.Types.size()) || !SectionCountFits(Module.Interfaces.size()) || !SectionCountFits(Module.Enums.size()) || !SectionCountFits(Module.Functions.size()) || !SectionCountFits(Module.GlobalNames.size()) || !SectionCountFits(Module.GlobalTypeNames.size()) || !SectionCountFits(Module.GlobalMetadata.size()) || !SectionCountFits(Module.DebugFiles.size()) || !SectionCountFits(Module.GlobalInitRanges.size()) || !SectionCountFits(Module.PackageTemplateModules.size()) || !SectionCountFits(Module.PackageComponents.size()) || !SectionCountFits(Module.PackageTypeOwners.size()) || !SectionCountFits(Module.PackageInterfaceOwners.size()) || !SectionCountFits(Module.PackageEnumOwners.size()) || !SectionCountFits(Module.PackageFunctionOwners.size()) || !SectionCountFits(Module.PackageGlobalOwners.size()) || !SectionCountFits(Module.PackageInitSegments.size()))
		{
			OutError = "bytecode section count exceeds serialization safety limit";
			return false;
		}

		std::vector<std::uint8_t> Buffer;
		bool bWriteOk = true;
		const auto EmitString = [&](const std::string& Value)
		{
			if (bWriteOk && !Detail::WriteString(Buffer, Value))
			{
				bWriteOk = false;
			}
		};
		const auto EmitWString = [&](const std::u16string& Value)
		{
			if (bWriteOk && !Detail::WriteWString(Buffer, Value))
			{
				bWriteOk = false;
			}
		};
		const auto EmitStringList = [&](const std::vector<std::string>& Values)
		{
			if (bWriteOk && !Detail::WriteStringList(Buffer, Values))
			{
				bWriteOk = false;
			}
		};
		const auto EmitDeclMeta = [&](const FDeclMeta& Meta)
		{
			if (bWriteOk && !Detail::WriteDeclMeta(Buffer, Meta))
			{
				bWriteOk = false;
			}
		};

		if (Module.Version != VEROSCRIPT_BC_VERSION)
		{
			OutError = "bytecode module version mismatch";
			return false;
		}
		Bytecode::WriteU32LE(Buffer, VEROSCRIPT_BC_MAGIC);
		Bytecode::WriteU16LE(Buffer, Module.Version.Major);
		Bytecode::WriteU16LE(Buffer, Module.Version.Minor);
		Bytecode::WriteU16LE(Buffer, Module.Version.Patch);
		Bytecode::WriteU64LE(Buffer, SourceFingerprint);
		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.NativeReferences.size()));
		for (const auto& Reference : Module.NativeReferences)
		{
			EmitString(Reference.Name);
			EmitString(Reference.Signature);
			EmitString(Reference.ProviderId);
			Bytecode::WriteU16LE(Buffer, Reference.ArgumentCount);
		}


		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.StringPool.size()));
		for (const std::string& StringValue : Module.StringPool)
		{
			EmitString(StringValue);
		}

		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.WStringPool.size()));
		for (const std::u16string& WStringValue : Module.WStringPool)
		{
			EmitWString(WStringValue);
		}

		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.Constants.size()));
		for (const FBytecodeConstant& Constant : Module.Constants)
		{
			Detail::WriteConstant(Buffer, Constant);
		}

		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.Types.size()));
		for (const FBytecodeTypeDesc& TypeDesc : Module.Types)
		{
			EmitString(TypeDesc.Name);
			Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(TypeDesc.Kind));
			Bytecode::WriteU32LE(
			    Buffer,
			    static_cast<std::uint32_t>(TypeDesc.BaseTypeIndices.size()));
			for (const std::uint16_t BaseIndex : TypeDesc.BaseTypeIndices)
			{
				Bytecode::WriteU16LE(Buffer, BaseIndex);
			}
			for (std::size_t BaseIndex = 0; BaseIndex < TypeDesc.BaseTypeIndices.size(); ++BaseIndex)
			{
				Bytecode::WriteU8(Buffer, BaseIndex < TypeDesc.BaseInheritanceAccess.size() ? static_cast<std::uint8_t>(TypeDesc.BaseInheritanceAccess[BaseIndex]) : static_cast<std::uint8_t>(EMemberAccess::Private));
			}
			Bytecode::WriteU32LE(Buffer,
			    static_cast<std::uint32_t>(TypeDesc.UsingMembers.size()));
			for (const FBytecodeTypeDesc::FUsingMember& Using : TypeDesc.UsingMembers)
			{
				EmitString(Using.BaseTypeName);
				EmitString(Using.MemberName);
				Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Using.Access));
			}
			Bytecode::WriteU32LE(
			    Buffer,
			    static_cast<std::uint32_t>(TypeDesc.ImplementedInterfaceIndices.size()));
			for (const std::uint16_t InterfaceIndex : TypeDesc.ImplementedInterfaceIndices)
			{
				Bytecode::WriteU16LE(Buffer, InterfaceIndex);
			}
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(TypeDesc.Fields.size()));
			for (const FBytecodeFieldDesc& Field : TypeDesc.Fields)
			{
				EmitString(Field.Name);
				EmitString(Field.TypeName);
				EmitString(Field.DeclaredTypeName.empty()
				        ? Field.TypeName
				        : Field.DeclaredTypeName);
				std::uint8_t Flags = 0;
				if (Field.bHasDefault)
				{
					Flags |= 0x01u;
				}
				if (Field.bHasInitCode)
				{
					Flags |= 0x02u;
				}
				if (Field.bIsMutable)
				{
					Flags |= 0x04u;
				}
				Flags |= static_cast<std::uint8_t>(Field.Access) << 3u;
				if (Field.bIsConst)
				{
					Flags |= 0x20u;
				}
				Bytecode::WriteU8(Buffer, Flags);
				if (Field.bHasDefault)
				{
					Detail::WriteConstant(Buffer, Field.DefaultValue);
				}
				if (Field.bHasInitCode)
				{
					Bytecode::WriteU16LE(Buffer, Field.InitLocalCount);
					if (bWriteOk && !Detail::WriteBytes(Buffer, Field.InitCode))
					{
						bWriteOk = false;
					}
				}
				EmitDeclMeta(Field.DeclMeta);
			}
			Bytecode::WriteU16LE(Buffer, TypeDesc.OwnFieldStartIndex);
			Bytecode::WriteU16LE(Buffer, TypeDesc.DestructorFunctionIndex);
			Bytecode::WriteU16LE(Buffer, TypeDesc.CopyConstructorIndex);
			Bytecode::WriteU32LE(Buffer, TypeDesc.KeyHashFunctionIndex);
			Bytecode::WriteU32LE(Buffer, TypeDesc.KeyEqualsFunctionIndex);
			Bytecode::WriteU8(Buffer, TypeDesc.bDestructorVirtual ? 1u : 0u);
			Bytecode::WriteU8(Buffer, TypeDesc.bDestructorPureVirtual ? 1u : 0u);
			Bytecode::WriteU8(Buffer, TypeDesc.bIsAbstract ? 1u : 0u);
			Bytecode::WriteU8(Buffer, TypeDesc.bIsStatic ? 1u : 0u);
			const bool bHasHostBase = !TypeDesc.HostBaseTypeName.empty();
			Bytecode::WriteU8(Buffer, bHasHostBase ? 1u : 0u);
			if (bHasHostBase)
			{
				EmitString(TypeDesc.HostBaseTypeName);
				Bytecode::WriteU32LE(Buffer, TypeDesc.HostBaseTypeId);
			}
			EmitDeclMeta(TypeDesc.DeclMeta);
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(TypeDesc.StaticFields.size()));
			for (const FBytecodeFieldDesc& StaticField : TypeDesc.StaticFields)
			{
				EmitString(StaticField.Name);
				EmitString(StaticField.TypeName);
				EmitString(StaticField.DeclaredTypeName.empty()
				        ? StaticField.TypeName
				        : StaticField.DeclaredTypeName);
				Bytecode::WriteU8(Buffer, (StaticField.bIsConst ? 1u : 0u) | (StaticField.bConstexpr ? 2u : 0u));
				EmitDeclMeta(StaticField.DeclMeta);
			}
		}

		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.Interfaces.size()));
		for (const FBytecodeInterfaceDesc& InterfaceDesc : Module.Interfaces)
		{
			EmitString(InterfaceDesc.Name);
			for (const std::uint16_t BaseIndex : InterfaceDesc.BaseInterfaceIndices)
			{
				if (BaseIndex >= Module.Interfaces.size())
				{
					return false;
				}
			}
			Bytecode::WriteU32LE(
			    Buffer,
			    static_cast<std::uint32_t>(InterfaceDesc.BaseInterfaceIndices.size()));
			for (const std::uint16_t BaseIndex : InterfaceDesc.BaseInterfaceIndices)
			{
				Bytecode::WriteU16LE(Buffer, BaseIndex);
			}
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(InterfaceDesc.Fields.size()));
			for (const FBytecodeFieldDesc& Field : InterfaceDesc.Fields)
			{
				EmitString(Field.Name);
				EmitString(Field.TypeName);
				EmitString(Field.DeclaredTypeName.empty()
				        ? Field.TypeName
				        : Field.DeclaredTypeName);
				std::uint8_t Flags = 0;
				if (Field.bHasDefault)
				{
					Flags |= 0x01u;
				}
				if (Field.bHasInitCode)
				{
					Flags |= 0x02u;
				}
				if (Field.bIsMutable)
				{
					Flags |= 0x04u;
				}
				if (Field.bIsConst)
				{
					Flags |= 0x08u;
				}
				Bytecode::WriteU8(Buffer, Flags);
				if (Field.bHasDefault)
				{
					Detail::WriteConstant(Buffer, Field.DefaultValue);
				}
				if (Field.bHasInitCode)
				{
					Bytecode::WriteU16LE(Buffer, Field.InitLocalCount);
					if (bWriteOk && !Detail::WriteBytes(Buffer, Field.InitCode))
					{
						bWriteOk = false;
					}
				}
				EmitDeclMeta(Field.DeclMeta);
			}
			EmitDeclMeta(InterfaceDesc.DeclMeta);
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(InterfaceDesc.StaticFields.size()));
			for (const FBytecodeFieldDesc& StaticField : InterfaceDesc.StaticFields)
			{
				EmitString(StaticField.Name);
				EmitString(StaticField.TypeName);
				EmitString(StaticField.DeclaredTypeName.empty()
				        ? StaticField.TypeName
				        : StaticField.DeclaredTypeName);
				Bytecode::WriteU8(Buffer, (StaticField.bIsConst ? 1u : 0u) | (StaticField.bConstexpr ? 2u : 0u));
				EmitDeclMeta(StaticField.DeclMeta);
			}
		}

		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.Enums.size()));
		for (const FBytecodeEnumDesc& EnumDesc : Module.Enums)
		{
			EmitString(EnumDesc.Name);
			Bytecode::WriteU8(Buffer, EnumDesc.bScoped ? static_cast<std::uint8_t>(1) : static_cast<std::uint8_t>(0));
			EmitString(EnumDesc.UnderlyingTypeName);
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(EnumDesc.Members.size()));
			for (const FBytecodeEnumMemberDesc& Member : EnumDesc.Members)
			{
				EmitString(Member.Name);
				Bytecode::WriteU64LE(
				    Buffer, static_cast<std::uint64_t>(Member.Value));
				EmitDeclMeta(Member.DeclMeta);
			}
			EmitDeclMeta(EnumDesc.DeclMeta);
		}

		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.Functions.size()));
		for (const FBytecodeFunction& Function : Module.Functions)
		{
			EmitString(Function.Name);
			bWriteOk &= Detail::WriteTemplateInstance(Buffer, Function.TemplateInstance);
			EmitString(Function.ModulePath);
			std::uint8_t Flags = 0;
			if (Function.bReturnsVoid)
			{
				Flags |= 0x01u;
			}
			if (Function.bIsMethod)
			{
				Flags |= 0x02u;
			}
			if (Function.bIsVirtual)
			{
				Flags |= 0x04u;
			}
			if (Function.bIsConstMethod)
			{
				Flags |= 0x08u;
			}
			if (Function.bPackageExported)
			{
				Flags |= 0x10u;
			}
			if (Function.bIsAbstract)
			{
				Flags |= 0x20u;
			}
			if (Function.bDeleted)
			{
				Flags |= 0x40u;
			}
			if (Function.bReturnsRef)
			{
				Flags |= 0x80u;
			}
			Bytecode::WriteU8(Buffer, Flags);
			Bytecode::WriteU8(Buffer,
			    static_cast<std::uint8_t>(Function.Access) | (Function.bIsStaticMethod ? 0x04u : 0u) | (Function.bConstexpr ? 0x08u : 0u) | (Function.bUsesLocalStaticStorage ? 0x10u : 0u));
			Bytecode::WriteU16LE(Buffer, Function.OwnerTypeIndex);
			Bytecode::WriteU8(Buffer, Function.ParamCount);
			Bytecode::WriteU16LE(Buffer, Function.LocalCount);
			EmitString(Function.ClosureTypeName);
			Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Function.SpecialMemberKind));
			Bytecode::WriteU8(Buffer, (Function.bDefaulted ? 1u : 0u) | (Function.bExplicitCopy ? 2u : 0u));
			EmitString(Function.UnavailableReason);
			Bytecode::WriteU64LE(Buffer, Function.LocalStaticSemanticIdentity);
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Function.LocalStaticInitializers.size()));
			for (const auto& Initializer : Function.LocalStaticInitializers)
			{
				Bytecode::WriteU16LE(Buffer, Initializer.GlobalSlot);
				Bytecode::WriteU32LE(Buffer, Initializer.BeginOffset);
				Bytecode::WriteU32LE(Buffer, Initializer.CommitOffset);
				Bytecode::WriteU32LE(Buffer, Initializer.EndOffset);
				Bytecode::WriteU32LE(Buffer, Initializer.ScopeEndOffset);
				EmitString(Initializer.Name);
			}
			Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Function.Captures.size()));
			for (const auto& Capture : Function.Captures)
			{
				EmitString(Capture.Name);
				EmitString(Capture.TypeName);
				Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Capture.Mode));
				Bytecode::WriteU8(Buffer, (Capture.bWritable ? 1u : 0u) | (Capture.bStableStorage ? 2u : 0u));
			}
			{
				const std::size_t RawFlagCount = Function.ParamFlags.size();
				const std::uint8_t FlagCount = RawFlagCount > 255u
				    ? static_cast<std::uint8_t>(255u)
				    : static_cast<std::uint8_t>(RawFlagCount);
				Bytecode::WriteU8(Buffer, FlagCount);
				for (std::uint8_t FlagIndex = 0; FlagIndex < FlagCount; ++FlagIndex)
				{
					Bytecode::WriteU8(Buffer, Function.ParamFlags[FlagIndex]);
				}
			}
			if (bWriteOk && !Detail::WriteBytes(Buffer, Function.Code))
			{
				bWriteOk = false;
			}
			if (bWriteOk && !Detail::WritePauseMarkers(Buffer, Function.PauseMarkerOffsets))
			{
				bWriteOk = false;
			}
			EmitStringList(Function.LocalNames);
			if (bWriteOk && !Detail::WriteDebugLines(Buffer, Function.DebugLines))
			{
				bWriteOk = false;
			}
			Bytecode::WriteU32LE(
			    Buffer,
			    static_cast<std::uint32_t>(Function.ExceptionRegions.size()));
			for (const FBytecodeExceptionRegion& Region : Function.ExceptionRegions)
			{
				Bytecode::WriteU32LE(Buffer, Region.BeginOffset);
				Bytecode::WriteU32LE(Buffer, Region.EndOffset);
				Bytecode::WriteU32LE(Buffer, Region.FinallyOffset);
				Bytecode::WriteU32LE(Buffer, Region.FinallyEndOffset);
				Bytecode::WriteU32LE(
				    Buffer,
				    static_cast<std::uint32_t>(Region.Catches.size()));
				for (const FBytecodeCatchHandler& Handler : Region.Catches)
				{
					EmitString(Handler.TypeName);
					Bytecode::WriteU16LE(Buffer, Handler.LocalSlot);
					Bytecode::WriteU16LE(Buffer, Handler.RethrowSlot);
					Bytecode::WriteU32LE(Buffer, Handler.HandlerOffset);
				}
			}
			EmitDeclMeta(Function.DeclMeta);
		}

		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.GlobalNames.size()));
		for (const std::string& GlobalName : Module.GlobalNames)
		{
			EmitString(GlobalName);
		}
		EmitStringList(Module.GlobalTypeNames);
		Bytecode::WriteU32LE(
		    Buffer,
		    static_cast<std::uint32_t>(Module.GlobalMetadata.size()));
		for (const FBytecodeGlobalMeta& Meta : Module.GlobalMetadata)
		{
			EmitString(Meta.ModulePath);
			EmitString(Meta.DeclaredTypeName);
			Bytecode::WriteU8(Buffer, (Meta.bConst ? 1u : 0u) | (Meta.bConstexpr ? 2u : 0u));
			Bytecode::WriteU8(Buffer, Meta.bExported ? 1u : 0u);
			Bytecode::WriteU8(Buffer, (Meta.bStaticMember ? 1u : 0u) | (Meta.bLocalStatic ? 2u : 0u));
			if (Meta.bConstexpr)
			{
				EmitString(EncodeTemplateArgument({ETemplateParameterKind::Value, {}, *Meta.ConstantValue}));
			}
			EmitDeclMeta(Meta.DeclMeta);
		}
		EmitString(Module.EntryModulePath);

		if (bWriteOk && !Detail::WriteBytes(Buffer, Module.InitCode))
		{
			bWriteOk = false;
		}
		if (bWriteOk && !Detail::WritePauseMarkers(Buffer, Module.InitPauseMarkerOffsets))
		{
			bWriteOk = false;
		}
		Bytecode::WriteU16LE(Buffer, Module.InitLocalCount);
		Bytecode::WriteI32LE(Buffer, Module.MainFunctionIndex);
		EmitStringList(Module.DebugFiles);
		if (bWriteOk && !Detail::WriteDebugLines(Buffer, Module.InitDebugLines))
		{
			bWriteOk = false;
		}
		Bytecode::WriteU32LE(
		    Buffer,
		    static_cast<std::uint32_t>(Module.GlobalInitRanges.size()));
		for (const FBytecodeGlobalInitRange& Range : Module.GlobalInitRanges)
		{
			Bytecode::WriteU16LE(Buffer, Range.GlobalSlot);
			Bytecode::WriteU64LE(
			    Buffer, static_cast<std::uint64_t>(Range.BeginOffset));
			Bytecode::WriteU64LE(
			    Buffer, static_cast<std::uint64_t>(Range.EndOffset));
			Bytecode::WriteU8(Buffer, Range.bDemandInitialized ? 1u : 0u);
		}
		EmitString(Module.PackageInterfaceSource);
		EmitString(Module.PackageInterfaceError);
		Bytecode::WriteU8(
		    Buffer, Module.bContainsPackageDependencies ? 1u : 0u);
		Bytecode::WriteU32LE(
		    Buffer,
		    static_cast<std::uint32_t>(Module.PackageTemplateModules.size()));
		for (const FBytecodePackageTemplateModule& Template :
		    Module.PackageTemplateModules)
		{
			EmitString(Template.ModulePath);
			EmitString(Template.Source);
			EmitString(Template.FacadePath);
			EmitString(Template.OwnerComponentId);
			EmitString(Template.SourceOwnerId);
			if (bWriteOk && !Detail::WriteGeneratedOperations(Buffer, Template.GeneratedOperations))
			{
				bWriteOk = false;
			}

			std::vector<std::uint8_t> ProcessingBytes, InitialMetadataBytes;
			FSourceMetadataSnapshot EmptyInitialMetadata;
			if (!EncodeCompileOperations(Template.CompileGeneratedOperations, ProcessingBytes, OutError) ||
			    !Detail::WriteBytes(Buffer, ProcessingBytes) ||
			    !EncodeSourceMetadata(
			        Template.InitialSourceMetadata ? *Template.InitialSourceMetadata : EmptyInitialMetadata,
			        InitialMetadataBytes, OutError) ||
			    !Detail::WriteBytes(Buffer, InitialMetadataBytes))
			{
				bWriteOk = false;
			}

			std::uint8_t Flags = 0;
			if (Template.bDeclarationOnly)
			{
				Flags |= 0x01u;
			}
			if (Template.bFromPackage)
			{
				Flags |= 0x02u;
			}
			if (Template.bPackageSurface)
			{
				Flags |= 0x04u;
			}
			Bytecode::WriteU8(Buffer, Flags);
			Bytecode::WriteU32LE(
			    Buffer,
			    static_cast<std::uint32_t>(Template.Imports.size()));
			for (const FBytecodePackageTemplateImport& Import : Template.Imports)
			{
				EmitString(Import.ResolvedModulePath);
				Bytecode::WriteU8(Buffer, Import.bReExport ? 1u : 0u);
			}
		}
		Bytecode::WriteU32LE(
		    Buffer, static_cast<std::uint32_t>(Module.PackageComponents.size()));
		for (const FBytecodePackageComponent& Component : Module.PackageComponents)
		{
			EmitString(Component.Id);
			Bytecode::WriteU64LE(Buffer, Component.Fingerprint);
		}
		EmitStringList(Module.PackageTypeOwners);
		EmitStringList(Module.PackageInterfaceOwners);
		EmitStringList(Module.PackageEnumOwners);
		EmitStringList(Module.PackageFunctionOwners);
		EmitStringList(Module.PackageGlobalOwners);
		Bytecode::WriteU32LE(
		    Buffer, static_cast<std::uint32_t>(Module.PackageInitSegments.size()));
		for (const FBytecodePackageInitSegment& Segment :
		    Module.PackageInitSegments)
		{
			EmitString(Segment.OwnerId);
			Bytecode::WriteU64LE(
			    Buffer, static_cast<std::uint64_t>(Segment.BeginOffset));
			Bytecode::WriteU64LE(
			    Buffer, static_cast<std::uint64_t>(Segment.EndOffset));
		}

		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.PublicMacros.size()));
		for (const auto& M : Module.PublicMacros)
		{
			bWriteOk &= Detail::WriteString(Buffer, M.Name);
			Bytecode::WriteU8(Buffer, M.bFunctionLike ? 1 : 0);
			Bytecode::WriteU8(Buffer, M.bVariadic ? 1 : 0);
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(M.Parameters.size()));
			for (const auto& P : M.Parameters)
			{
				bWriteOk &= Detail::WriteString(Buffer, P);
			}

			bWriteOk &= Detail::WriteString(Buffer, M.Body);
			bWriteOk &= Detail::WriteString(Buffer, M.OriginModule);
			Bytecode::WriteU64LE(Buffer, M.Revision);
			Bytecode::WriteU64LE(Buffer, M.DefinitionOrdinal);
			Bytecode::WriteU8(Buffer, M.SourceName.empty() ? 0 : 1);
			if (!M.SourceName.empty())
			{
				bWriteOk &= Detail::WriteString(Buffer, M.SourceName);
				Bytecode::WriteU32LE(Buffer, M.Line);
				Bytecode::WriteU32LE(Buffer, M.Column);
				Bytecode::WriteU32LE(Buffer, M.DirectiveStartLine);
				Bytecode::WriteU32LE(Buffer, M.DirectiveEndLine);
			}
		}

		std::vector<std::uint8_t> SourceMetadataBytes;
		FSourceMetadataSnapshot EmptySourceMetadata;
		if (!EncodeSourceMetadata(Module.SourceMetadata ? *Module.SourceMetadata : EmptySourceMetadata,
		        SourceMetadataBytes, OutError) ||
		    !Detail::WriteBytes(Buffer, SourceMetadataBytes))
		{
			bWriteOk = false;
		}

		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.RequiredExternalDependencies.size()));
		for (const auto& D : Module.RequiredExternalDependencies)
		{
			for (const auto* V : {&D.Id, &D.Version, &D.Abi, &D.BuildIdentity, &D.ContentIdentity})
			{
				EmitString(*V);
			}
		}

		const auto EmitScopes = [&](const auto& Declarations)
		{
			Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Declarations.size()));
			for (const auto& Declaration : Declarations)
			{
				bWriteOk &= Detail::WriteTypeScope(Buffer, Declaration.Scope);
				bWriteOk &= Detail::WriteTemplateInstance(Buffer, Declaration.TemplateInstance);
				if constexpr (!std::is_same_v<std::decay_t<decltype(Declaration)>, FBytecodeEnumDesc>)
				{
					Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Declaration.NestedTypes.size()));
					for (const auto& Child : Declaration.NestedTypes)
					{
						bWriteOk &= Detail::WriteTypeScope(Buffer, Child.Scope);
						EmitString(Child.DeclarationId);
					}
				}
			}
		};
		EmitScopes(Module.Types);
		EmitScopes(Module.Interfaces);
		EmitScopes(Module.Enums);
		Bytecode::WriteU32LE(Buffer, static_cast<std::uint32_t>(Module.TemplateDeclarations.size()));
		for (const auto& Declaration : Module.TemplateDeclarations)
		{
			for (const auto* Value : {&Declaration.Id, &Declaration.Kind, &Declaration.Name, &Declaration.Owner,
			         &Declaration.ModulePath, &Declaration.ReturnType, &Declaration.SourceFile})
			{
				EmitString(*Value);
			}
			bWriteOk &= Detail::WriteTemplateParameters(Buffer, Declaration.Parameters);
			bWriteOk &= Detail::WriteTemplateParameters(Buffer, Declaration.EnclosingParameters);
			EmitStringList(Declaration.ParameterTypeNames);
			Bytecode::WriteU8(Buffer, static_cast<std::uint8_t>(Declaration.Access));
			Bytecode::WriteU8(Buffer, (Declaration.bStatic ? 1u : 0u) | (Declaration.bConst ? 2u : 0u) | (Declaration.bExported ? 4u : 0u));
			Bytecode::WriteU32LE(Buffer, Declaration.Line);
			Bytecode::WriteU32LE(Buffer, Declaration.Column);
		}

		Bytecode::WriteU64LE(Buffer, VEROSCRIPT_BYTECODE_LAYOUT);

		if (!bWriteOk)
		{
			OutError = "bytecode contains a string or section too large to serialize";
			return false;
		}
		if (Buffer.size() > VEROSCRIPT_BYTECODE_MAX_BYTES)
		{
			OutError = "serialized bytecode exceeds safety limit";
			return false;
		}
		OutBytes = std::move(Buffer);
		OutError.clear();
		return true;
	}
	catch (const std::bad_alloc&)
	{
		OutBytes.clear();
		OutError.clear();
		OutError = "out of memory";
		return false;
	}
	catch (const std::length_error&)
	{
		OutBytes.clear();
		OutError.clear();
		OutError = "size overflow";
		return false;
	}

	bool VeroScriptBytecodeIO::WriteFile(
	    const std::string& Path,
	    const FBytecodeModule& Module,
	    const std::uint64_t SourceFingerprint)
	{
		std::string IgnoredError;
		return WriteFile(Path, Module, SourceFingerprint, IgnoredError);
	}

	bool VeroScriptBytecodeIO::WriteFile(
	    const std::string& Path,
	    const FBytecodeModule& Module,
	    const std::uint64_t SourceFingerprint,
	    std::string& OutError)
	try
	{
		OutError.clear();
		std::vector<std::uint8_t> Buffer;
		std::string SerializeError;
		if (!SerializeBytecode(Module, SourceFingerprint, Buffer, SerializeError))
		{
			OutError = std::move(SerializeError);
			return false;
		}
		{
			const std::filesystem::path Parent = PathUtil::FromUtf8(Path).parent_path();
			if (!Parent.empty())
			{
				std::error_code DirectoryError;
				std::filesystem::create_directories(Parent, DirectoryError);
				if (DirectoryError)
				{
					OutError = "failed to create bytecode cache directory: " + DirectoryError.message();
					return false;
				}
			}
		}
		const std::filesystem::path FinalPath = PathUtil::FromUtf8(Path);
		const std::filesystem::path TempPath =
		    PathUtil::MakeTemporarySiblingPath(FinalPath);
		{
			std::ofstream OutputStream(TempPath, std::ios::binary | std::ios::trunc);
			if (!OutputStream)
			{
				OutError = "failed to open temporary bytecode cache file";
				return false;
			}
			OutputStream.write(
			    reinterpret_cast<const char*>(Buffer.data()),
			    static_cast<std::streamsize>(Buffer.size()));
			if (!OutputStream)
			{
				OutputStream.close();
				std::error_code RemoveTemp;
				std::filesystem::remove(TempPath, RemoveTemp);
				OutError = "failed to write temporary bytecode cache file";
				return false;
			}
			OutputStream.close();
			if (!OutputStream)
			{
				std::error_code RemoveTemp;
				std::filesystem::remove(TempPath, RemoveTemp);
				OutError = "failed to flush temporary bytecode cache file";
				return false;
			}
		}

		std::error_code RenameError;
		const bool bReplaced = PathUtil::ReplaceFileAtomically(
		    TempPath, FinalPath, RenameError);
		if (!bReplaced)
		{
			// Windows cannot rename over an existing file — replace then rename.
			// A failed replacement leaves the existing destination intact.
			std::error_code RemoveTemp;
			std::filesystem::remove(TempPath, RemoveTemp);
			OutError = "failed to replace bytecode cache file: " + RenameError.message();
			return false;
		}
		OutError.clear();
		return true;
	}
	catch (const std::bad_alloc&)
	{
		OutError = "out of memory";
		return false;
	}
	catch (const std::length_error&)
	{
		OutError = "size overflow";
		return false;
	}

