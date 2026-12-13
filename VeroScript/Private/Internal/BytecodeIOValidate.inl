// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

	bool VeroScriptBytecodeIO::ValidateModule(
	    const FBytecodeModule& Module,
	    std::string& OutError)
	try
	{
		OutError.clear();
		constexpr std::size_t MaxU16Entries =
		    std::numeric_limits<std::uint16_t>::max();
		if (!ValidateRuntimeTypeScopes(Module, OutError) || !ValidateTemplateMetadata(Module, OutError)) return false;
		const auto CheckU16Table = [&](const std::size_t Count, const char* Name)
		{
			if (Count > MaxU16Entries)
			{
				OutError = std::string("too many ") + Name + " in bytecode module";
				return false;
			}
			return true;
		};
		if (!ValidateExternalDependencies(Module.RequiredExternalDependencies, OutError)) return false;
		if (!ValidatePublicMacros(Module.PublicMacros, OutError))
		{
			return false;
		}

		if (Module.Version != VEROSCRIPT_BC_VERSION)
		{
			OutError = "bytecode module version mismatch";
			return false;
		}
		if (!CheckU16Table(Module.NativeReferences.size(), "native references")) return false;
		for (const auto& Reference : Module.NativeReferences)
		{
			if (Reference.Name.empty() || Reference.Signature.empty() || Reference.ArgumentCount > 255)
			{
				OutError = "invalid native reference descriptor";
				return false;
			}
		}
		if (!CheckU16Table(Module.StringPool.size(), "strings") || !CheckU16Table(Module.WStringPool.size(), "wide strings") || !CheckU16Table(Module.Constants.size(), "constants") || !CheckU16Table(Module.Types.size(), "types") || !CheckU16Table(Module.Interfaces.size(), "interfaces") || !CheckU16Table(Module.Enums.size(), "enums") || !CheckU16Table(Module.Functions.size(), "functions") || !CheckU16Table(Module.GlobalNames.size(), "globals") || !CheckU16Table(Module.DebugFiles.size(), "debug files"))
		{
			return false;
		}
		if (Module.MainFunctionIndex >= 0 && (Module.MainFunctionIndex > std::numeric_limits<std::uint16_t>::max() || static_cast<std::size_t>(Module.MainFunctionIndex) >= Module.Functions.size()))
		{
			OutError = "main function index out of range";
			return false;
		}

		for (std::size_t Index = 0; Index < Module.Constants.size(); ++Index)
		{
			if (!Detail::ValidateConstantReference(
			        Module,
			        Module.Constants[Index],
			        "constant " + std::to_string(Index),
			        OutError))
			{
				return false;
			}
		}

		std::unordered_set<std::string> TypeNames;
		for (std::size_t TypeIndex = 0; TypeIndex < Module.Types.size(); ++TypeIndex)
		{
			const FBytecodeTypeDesc& TypeDesc = Module.Types[TypeIndex];
			if (TypeDesc.BaseTypeIndices.size() > Detail::kMaxBytecodeSectionEntries || TypeDesc.UsingMembers.size() > Detail::kMaxBytecodeSectionEntries || TypeDesc.ImplementedInterfaceIndices.size() > Detail::kMaxBytecodeSectionEntries || TypeDesc.StaticFields.size() > Detail::kMaxBytecodeSectionEntries)
			{
				OutError = "type metadata section count exceeds safety limit: " + TypeDesc.Name;
				return false;
			}
			if (!TypeNames.insert(TypeDesc.Name).second)
			{
				OutError = "duplicate type linkage name: " + TypeDesc.Name;
				return false;
			}
			if (TypeDesc.Kind != EScriptObjectKind::Struct && TypeDesc.Kind != EScriptObjectKind::Class)
			{
				OutError = "invalid object kind for type " + TypeDesc.Name;
				return false;
			}
			if (TypeDesc.Fields.size() > MaxU16Entries || TypeDesc.OwnFieldStartIndex > TypeDesc.Fields.size())
			{
				OutError = "field layout out of range for type " + TypeDesc.Name;
				return false;
			}
			if (!TypeDesc.BaseInheritanceAccess.empty() && TypeDesc.BaseInheritanceAccess.size() != TypeDesc.BaseTypeIndices.size())
			{
				OutError = "base access metadata size mismatch";
				return false;
			}
			for (const EMemberAccess Access : TypeDesc.BaseInheritanceAccess)
			{
				if (Access > EMemberAccess::Private)
				{
					OutError = "invalid base access metadata";
					return false;
				}
			}
			for (const FBytecodeTypeDesc::FUsingMember& Using : TypeDesc.UsingMembers)
			{
				if (Using.MemberName.empty() || Using.Access > EMemberAccess::Private)
				{
					OutError = "invalid using member metadata";
					return false;
				}
			}
			for (const std::uint16_t BaseIndex : TypeDesc.BaseTypeIndices)
			{
				if (BaseIndex >= Module.Types.size() || BaseIndex == TypeIndex)
				{
					OutError = "type base index out of range or self-referential";
					return false;
				}
			}
			for (const std::uint16_t InterfaceIndex :
			    TypeDesc.ImplementedInterfaceIndices)
			{
				if (InterfaceIndex >= Module.Interfaces.size())
				{
					OutError = "implemented interface index out of range";
					return false;
				}
			}
			if (TypeDesc.DestructorFunctionIndex != std::numeric_limits<std::uint16_t>::max() && TypeDesc.DestructorFunctionIndex >= Module.Functions.size())
			{
				OutError = "destructor function index out of range";
				return false;
			}
			if (TypeDesc.CopyConstructorIndex != 0xFFFF)
			{
				if (TypeDesc.CopyConstructorIndex >= Module.Functions.size())
				{
					OutError = "copy constructor index out of range";
					return false;
				}
				const auto& Copy = Module.Functions[TypeDesc.CopyConstructorIndex];
				if (Copy.SpecialMemberKind != ESpecialMemberKind::CopyConstructor || Copy.OwnerTypeIndex != TypeIndex)
				{
					OutError = "copy constructor owner mismatch";
					return false;
				}
			}
			if ((TypeDesc.KeyHashFunctionIndex == ~0u) != (TypeDesc.KeyEqualsFunctionIndex == ~0u))
			{
				OutError = "incomplete struct key protocol metadata on type: " + TypeDesc.Name;
				return false;
			}
			if (TypeDesc.KeyHashFunctionIndex != ~0u)
			{
				if (TypeDesc.Kind != EScriptObjectKind::Struct || TypeDesc.bIsStatic)
				{
					OutError = "struct key protocol metadata is only valid on non-static structs: " + TypeDesc.Name;
					return false;
				}
				if (TypeDesc.KeyHashFunctionIndex >= Module.Functions.size() ||
				    TypeDesc.KeyEqualsFunctionIndex >= Module.Functions.size())
				{
					OutError = "struct key protocol function index out of range on type: " + TypeDesc.Name;
					return false;
				}
				const auto& HashFn = Module.Functions[TypeDesc.KeyHashFunctionIndex];
				const auto& EqFn = Module.Functions[TypeDesc.KeyEqualsFunctionIndex];
				if (!HashFn.bIsMethod || HashFn.bIsStaticMethod || HashFn.bDeleted || !HashFn.bIsConstMethod ||
				    HashFn.Access != EMemberAccess::Public || HashFn.OwnerTypeIndex != TypeIndex ||
				    HashFn.ParamCount != 0)
				{
					OutError = "invalid struct key hash function metadata on type: " + TypeDesc.Name;
					return false;
				}
				if (!EqFn.bIsMethod || EqFn.bIsStaticMethod || EqFn.bDeleted || !EqFn.bIsConstMethod ||
				    EqFn.Access != EMemberAccess::Public || EqFn.OwnerTypeIndex != TypeIndex ||
				    EqFn.ParamCount != 1)
				{
					OutError = "invalid struct key equals function metadata on type: " + TypeDesc.Name;
					return false;
				}
			}
			if (TypeDesc.bDestructorPureVirtual && (!TypeDesc.bDestructorVirtual || !TypeDesc.bIsAbstract))
			{
				OutError = "pure virtual destructor requires virtual abstract type metadata: " + TypeDesc.Name + " (virtual=" + (TypeDesc.bDestructorVirtual ? "true" : "false") + ", abstract=" + (TypeDesc.bIsAbstract ? "true" : "false") + ')';
				return false;
			}
			if (TypeDesc.bIsStatic && ((TypeDesc.Kind != EScriptObjectKind::Class && TypeDesc.Kind != EScriptObjectKind::Struct) || !TypeDesc.BaseTypeIndices.empty() || !TypeDesc.ImplementedInterfaceIndices.empty() || !TypeDesc.Fields.empty() || TypeDesc.DestructorFunctionIndex != std::numeric_limits<std::uint16_t>::max() || TypeDesc.bDestructorVirtual || TypeDesc.bDestructorPureVirtual || TypeDesc.bIsAbstract || !TypeDesc.HostBaseTypeName.empty() || TypeDesc.HostBaseTypeId != 0))
			{
				OutError = "static type has instance-only type metadata: " + TypeDesc.Name;
				return false;
			}
			if (TypeDesc.HostBaseTypeName.empty() && TypeDesc.HostBaseTypeId != 0)
			{
				OutError = "host base id requires a host base name for type " + TypeDesc.Name;
				return false;
			}
			std::unordered_set<std::string> FieldNames;
			for (std::size_t FieldIndex = 0;
			    FieldIndex < TypeDesc.Fields.size();
			    ++FieldIndex)
			{
				const FBytecodeFieldDesc& Field = TypeDesc.Fields[FieldIndex];
				const std::string Context = "field " + TypeDesc.Name + "." + Field.Name;
				if (Field.Access > EMemberAccess::Private)
				{
					OutError = Context + ": invalid access metadata";
					return false;
				}
				if (Field.bIsConst && Field.bIsMutable)
				{
					OutError = Context + ": const field cannot be mutable";
					return false;
				}
				if (!FieldNames.insert(Field.Name).second)
				{
					OutError = "duplicate field: " + TypeDesc.Name + "." + Field.Name;
					return false;
				}
				if (Field.bHasDefault && !Detail::ValidateConstantReference(Module, Field.DefaultValue, Context, OutError))
				{
					return false;
				}
				if (Field.bHasInitCode && !Detail::ValidateCode(Module, Field.InitCode, Field.InitLocalCount, Context, OutError))
				{
					return false;
				}
			}
			for (const FBytecodeFieldDesc& Field : TypeDesc.StaticFields)
			{
				const std::string Context =
				    "static field " + TypeDesc.Name + "." + Field.Name;
				if (Field.bIsMutable || (Field.bConstexpr && !Field.bIsConst))
				{
					OutError = Context + ": static field cannot be mutable or have invalid constexpr qualifiers";
					return false;
				}
				if (Field.bHasDefault || Field.bHasInitCode || !Field.InitCode.empty() || Field.InitLocalCount != 0)
				{
					OutError = Context + ": static field initializers must use module globals";
					return false;
				}
				if (!FieldNames.insert(Field.Name).second)
				{
					OutError = "duplicate field: " + TypeDesc.Name + "." + Field.Name;
					return false;
				}
				if (Field.bHasDefault && !Detail::ValidateConstantReference(Module, Field.DefaultValue, Context, OutError))
				{
					return false;
				}
				if (Field.bHasInitCode && !Detail::ValidateCode(Module, Field.InitCode, Field.InitLocalCount, Context, OutError))
				{
					return false;
				}
			}
		}
		{
			std::vector<std::vector<std::size_t>> DerivedTypes(Module.Types.size());
			std::vector<std::size_t> RemainingBases(Module.Types.size(), 0);
			std::vector<std::size_t> Ready;
			for (std::size_t TypeIndex = 0; TypeIndex < Module.Types.size(); ++TypeIndex)
			{
				RemainingBases[TypeIndex] = Module.Types[TypeIndex].BaseTypeIndices.size();
				if (RemainingBases[TypeIndex] == 0)
				{
					Ready.push_back(TypeIndex);
				}
				for (const std::uint16_t BaseIndex : Module.Types[TypeIndex].BaseTypeIndices)
				{
					DerivedTypes[BaseIndex].push_back(TypeIndex);
				}
			}
			std::size_t VisitedCount = 0;
			while (!Ready.empty())
			{
				const std::size_t TypeIndex = Ready.back();
				Ready.pop_back();
				++VisitedCount;
				for (const std::size_t DerivedIndex : DerivedTypes[TypeIndex])
				{
					if (--RemainingBases[DerivedIndex] == 0)
					{
						Ready.push_back(DerivedIndex);
					}
				}
			}
			if (VisitedCount != Module.Types.size())
			{
				OutError = "cyclic type inheritance";
				return false;
			}
		}

		std::unordered_set<std::string> InterfaceNames;
		for (std::size_t InterfaceIndex = 0;
		    InterfaceIndex < Module.Interfaces.size();
		    ++InterfaceIndex)
		{
			const FBytecodeInterfaceDesc& Interface = Module.Interfaces[InterfaceIndex];
			if (Interface.BaseInterfaceIndices.size() > Detail::kMaxBytecodeSectionEntries || Interface.Fields.size() > Detail::kMaxBytecodeSectionEntries || Interface.StaticFields.size() > Detail::kMaxBytecodeSectionEntries)
			{
				OutError = "interface metadata section count exceeds safety limit: " + Interface.Name;
				return false;
			}
			if (!InterfaceNames.insert(Interface.Name).second)
			{
				OutError = "duplicate interface linkage name: " + Interface.Name;
				return false;
			}
			for (const std::uint16_t BaseIndex : Interface.BaseInterfaceIndices)
			{
				if (BaseIndex >= Module.Interfaces.size() || BaseIndex == InterfaceIndex)
				{
					OutError = "interface base index out of range or self-referential";
					return false;
				}
			}
			std::unordered_set<std::string> FieldNames;
			for (const FBytecodeFieldDesc& Field : Interface.Fields)
			{
				const std::string Context =
				    "interface field " + Interface.Name + "." + Field.Name;
				if (Field.bIsConst && Field.bIsMutable)
				{
					OutError = Context + ": const field cannot be mutable";
					return false;
				}
				if (Field.bIsMutable)
				{
					OutError = Context + ": interface field cannot be mutable";
					return false;
				}
				if (!FieldNames.insert(Field.Name).second)
				{
					OutError = "duplicate interface field: " + Interface.Name + "." + Field.Name;
					return false;
				}
				if (Field.bHasDefault && !Detail::ValidateConstantReference(Module, Field.DefaultValue, Context, OutError))
				{
					return false;
				}
				if (Field.bHasInitCode && !Detail::ValidateCode(Module, Field.InitCode, Field.InitLocalCount, Context, OutError))
				{
					return false;
				}
			}
			for (const FBytecodeFieldDesc& Field : Interface.StaticFields)
			{
				const std::string Context =
				    "static interface field " + Interface.Name + "." + Field.Name;
				if (Field.bIsMutable || (Field.bConstexpr && !Field.bIsConst))
				{
					OutError = Context + ": static field cannot be mutable or have invalid constexpr qualifiers";
					return false;
				}
				if (Field.bHasDefault || Field.bHasInitCode || !Field.InitCode.empty() || Field.InitLocalCount != 0)
				{
					OutError = Context + ": static field initializers must use module globals";
					return false;
				}
				if (!FieldNames.insert(Field.Name).second)
				{
					OutError = "duplicate interface field: " + Interface.Name + "." + Field.Name;
					return false;
				}
				if (Field.bHasDefault && !Detail::ValidateConstantReference(Module, Field.DefaultValue, Context, OutError))
				{
					return false;
				}
				if (Field.bHasInitCode && !Detail::ValidateCode(Module, Field.InitCode, Field.InitLocalCount, Context, OutError))
				{
					return false;
				}
			}
		}
		{
			std::vector<std::vector<std::size_t>> DerivedInterfaces(Module.Interfaces.size());
			std::vector<std::size_t> RemainingBases(Module.Interfaces.size(), 0);
			std::vector<std::size_t> Ready;
			for (std::size_t InterfaceIndex = 0;
			    InterfaceIndex < Module.Interfaces.size();
			    ++InterfaceIndex)
			{
				RemainingBases[InterfaceIndex] =
				    Module.Interfaces[InterfaceIndex].BaseInterfaceIndices.size();
				if (RemainingBases[InterfaceIndex] == 0)
				{
					Ready.push_back(InterfaceIndex);
				}
				for (const std::uint16_t BaseIndex :
				    Module.Interfaces[InterfaceIndex].BaseInterfaceIndices)
				{
					DerivedInterfaces[BaseIndex].push_back(InterfaceIndex);
				}
			}
			std::size_t VisitedCount = 0;
			while (!Ready.empty())
			{
				const std::size_t InterfaceIndex = Ready.back();
				Ready.pop_back();
				++VisitedCount;
				for (const std::size_t DerivedIndex : DerivedInterfaces[InterfaceIndex])
				{
					if (--RemainingBases[DerivedIndex] == 0)
					{
						Ready.push_back(DerivedIndex);
					}
				}
			}
			if (VisitedCount != Module.Interfaces.size())
			{
				OutError = "cyclic interface inheritance";
				return false;
			}
		}

		std::unordered_set<std::string> EnumNames;
		for (const FBytecodeEnumDesc& EnumDesc : Module.Enums)
		{
			if (EnumDesc.Members.size() > Detail::kMaxBytecodeSectionEntries)
			{
				OutError = "enum member count exceeds safety limit: " + EnumDesc.Name;
				return false;
			}
			if (!EnumNames.insert(EnumDesc.Name).second)
			{
				OutError = "duplicate enum linkage name: " + EnumDesc.Name;
				return false;
			}
			std::unordered_set<std::string> MemberNames;
			for (const FBytecodeEnumMemberDesc& Member : EnumDesc.Members)
			{
				if (!MemberNames.insert(Member.Name).second)
				{
					OutError = "duplicate enum member: " + EnumDesc.Name + "." + Member.Name;
					return false;
				}
			}
		}

		std::unordered_set<std::string> FunctionNames;
		std::unordered_set<std::uint16_t> LocalStaticSlots;
		const auto IsConstantScalar = [&](const std::string_view Name)
		{
			FTemplateValueType Type;
			return TryGetTemplateValueType(Name, Type) || std::any_of(Module.Enums.begin(), Module.Enums.end(), [&](const auto& Enum)
			{
				return Enum.Name == Name;
			});
		};
		for (const FBytecodeFunction& Function : Module.Functions)
		{
			if (Function.Access > EMemberAccess::Private || (Function.bIsMethod && Function.bIsStaticMethod))
			{
				OutError = "invalid function access metadata: " + Function.Name;
				return false;
			}
			if (!FunctionNames.insert(Function.Name).second)
			{
				OutError = "duplicate function linkage name: " + Function.Name;
				return false;
			}
			if (Function.LocalCount < Function.ParamCount || Function.Captures.size() > std::numeric_limits<std::uint8_t>::max() || Function.LocalCount < static_cast<std::size_t>(Function.ParamCount) + Function.Captures.size() || Function.LocalNames.size() > Function.LocalCount)
			{
				OutError = "invalid frame metadata for function " + Function.Name;
				return false;
			}
			if (!Function.ParamFlags.empty() && Function.ParamFlags.size() != Function.ParamCount)
			{
				OutError = "parameter flag count mismatch for function " + Function.Name;
				return false;
			}
			for (const std::uint8_t Flags : Function.ParamFlags)
			{
				if ((Flags & ~(BytecodeParamFlagRef | BytecodeParamFlagConstRef)) != 0 || ((Flags & BytecodeParamFlagRef) == 0 && (Flags & BytecodeParamFlagConstRef) != 0))
				{
					OutError = "invalid parameter flags for function " + Function.Name;
					return false;
				}
			}
			if (Function.bReturnsVoid && Function.bReturnsRef)
			{
				OutError = "void function cannot return a reference: " + Function.Name;
				return false;
			}
			if (!Function.ClosureTypeName.empty())
			{
				std::vector<std::string> SignatureParams;
				std::string SignatureReturn;
				if (!Runtime::ParseFunctionType(
				        Function.ClosureTypeName, SignatureParams, SignatureReturn) ||
				    SignatureParams.size() != Function.ParamCount || Runtime::IsReferenceTypeName(SignatureReturn) != Function.bReturnsRef || (SignatureReturn == "void") != Function.bReturnsVoid)
				{
					OutError = "function signature metadata mismatch: " + Function.Name + " (signature=" + Function.ClosureTypeName + ", decoded_params=" + std::to_string(SignatureParams.size()) + ", bytecode_params=" + std::to_string(Function.ParamCount) + ')';
					return false;
				}
			}
			std::unordered_set<std::string> CaptureNames;
			for (std::size_t CaptureIndex = 0;
			    CaptureIndex < Function.Captures.size();
			    ++CaptureIndex)
			{
				const std::string& CaptureName = Function.Captures[CaptureIndex].Name;
				const std::string& CaptureType = Function.Captures[CaptureIndex].BindingTypeName();
				if (CaptureName.empty() || !CaptureNames.insert(CaptureName).second || CaptureType.empty())
				{
					OutError = "invalid closure capture metadata for function " + Function.Name;
					return false;
				}
				const auto& Capture = Function.Captures[CaptureIndex];
				if (Capture.Mode > EClosureCaptureMode::Reference || (Capture.Mode == EClosureCaptureMode::MutableValue && !Capture.bWritable) || (Capture.bStableStorage && (Capture.Mode != EClosureCaptureMode::Value || Capture.bWritable)))
				{
					OutError = "invalid closure capture mode: " + Function.Name;
					return false;
				}
				std::string_view ValueType = Capture.TypeName;
				if (ValueType.empty() || ValueType.rfind("ref ", 0) == 0 || ValueType.rfind("const ref ", 0) == 0)
				{
					OutError = "invalid closure capture type for function " + Function.Name;
					return false;
				}
			}
			if (Function.bConstexpr)
			{
				std::vector<std::string> ParameterTypes;
				std::string ReturnType;
				if (Function.bReturnsVoid || Function.bReturnsRef || Function.bIsMethod || Function.bIsVirtual || Function.bIsAbstract || Function.bDeleted || Function.bDefaulted || BytecodeFunctionHasRefParams(Function) ||
				    !Runtime::ParseFunctionType(Function.ClosureTypeName, ParameterTypes, ReturnType) || !IsConstantScalar(ReturnType) ||
				    std::any_of(ParameterTypes.begin(), ParameterTypes.end(), [&](const auto& Type)
				{
					return !IsConstantScalar(Type);
				}))
				{
					OutError = "invalid constexpr function metadata: " + Function.Name;
					return false;
				}
			}
			if (Function.Code.empty() && !Function.bIsAbstract && !Function.bDeleted)
			{
				OutError = "non-abstract function has empty bytecode: " + Function.Name;
				return false;
			}
			if (Function.bIsMethod && Function.OwnerTypeIndex != std::numeric_limits<std::uint16_t>::max() && Function.OwnerTypeIndex >= Module.Types.size())
			{
				OutError = "method owner type index out of range for function " + Function.Name;
				return false;
			}
			if (!Function.bIsMethod && Function.bIsVirtual)
			{
				OutError = "non-method function cannot be virtual: " + Function.Name;
				return false;
			}
			if (Function.bIsAbstract && (!Function.bIsMethod || !Function.bIsVirtual))
			{
				OutError =
				    "abstract function must be a virtual instance method: " + Function.Name;
				return false;
			}
			if (Function.bDeleted && (Function.bIsAbstract || !Function.Code.empty() || Function.bIsVirtual))
			{
				OutError = "deleted function must be non-virtual declaration-only metadata: " + Function.Name;
				return false;
			}
			if (static_cast<std::uint8_t>(Function.SpecialMemberKind) > static_cast<std::uint8_t>(ESpecialMemberKind::Inequality) || (Function.bDefaulted && Function.bDeleted) || (!Function.UnavailableReason.empty() && !Function.bDefaulted) || (Function.bExplicitCopy && Function.SpecialMemberKind != ESpecialMemberKind::CopyConstructor))
			{
				OutError = "contradictory special member metadata: " + Function.Name;
				return false;
			}
			if (Function.bDefaulted && Function.SpecialMemberKind == ESpecialMemberKind::None)
			{
				if (!Function.bIsMethod || Function.OwnerTypeIndex >= Module.Types.size() || Function.ParamCount != 0 || !Function.bReturnsVoid || Function.bIsConstMethod || Function.bIsStaticMethod)
				{
					OutError = "invalid defaulted constructor/destructor metadata";
					return false;
				}
				const auto Leaf = MethodLinkageBareLeaf(Function.Name);
				const auto Owner = ModuleMeta::TypeSimpleName(Module.Types[Function.OwnerTypeIndex].Name);
				if (Leaf != Owner && Leaf != "~" + Owner)
				{
					OutError = "defaulted ordinary method metadata";
					return false;
				}
			}
			if (Function.SpecialMemberKind != ESpecialMemberKind::None)
			{
				std::vector<std::string> Parameters;
				std::string Return;
				const bool bParsedFn = Runtime::ParseFunctionType(Function.ClosureTypeName, Parameters, Return);
				const bool bValidSpecialParam =
				    bParsedFn &&
				    Function.OwnerTypeIndex < Module.Types.size() &&
				    (Parameters == std::vector<std::string>{"const ref " + Module.Types[Function.OwnerTypeIndex].Name} ||
				        (Module.Types[Function.OwnerTypeIndex].Kind == EScriptObjectKind::Class &&
				            Parameters == std::vector<std::string>{"const ref const " + Module.Types[Function.OwnerTypeIndex].Name}));
				if (!Function.bIsMethod || Function.bIsStaticMethod || Function.OwnerTypeIndex >= Module.Types.size() || !bValidSpecialParam || Function.ParamCount != 1 || Function.ParamFlags != std::vector<std::uint8_t>{3})
				{
					OutError = "invalid special member owner/signature: " + Function.Name;
					return false;
				}
				const auto& Owner = Module.Types[Function.OwnerTypeIndex];
				const auto Kind = Function.SpecialMemberKind;
				const auto Leaf = MethodLinkageBareLeaf(Function.Name);
				if ((Kind == ESpecialMemberKind::CopyConstructor && Leaf != ModuleMeta::TypeSimpleName(Owner.Name)) || (Kind == ESpecialMemberKind::CopyAssignment && Leaf != "operator=" && Leaf != "@copy_assign") || (Kind == ESpecialMemberKind::Equality && Leaf != "operator==") || (Kind == ESpecialMemberKind::Inequality && Leaf != "operator!="))
				{
					OutError = "invalid special member name: " + Function.Name;
					return false;
				}
				if ((Kind == ESpecialMemberKind::CopyConstructor && (Return != "void" || Function.bIsConstMethod || Owner.Kind != EScriptObjectKind::Struct)) || (Kind == ESpecialMemberKind::CopyAssignment && (Return != "ref " + Owner.Name || Function.bIsConstMethod || Owner.Kind != EScriptObjectKind::Struct)) || ((Kind == ESpecialMemberKind::Equality || Kind == ESpecialMemberKind::Inequality) && (Return != "bool" || !Function.bIsConstMethod)))
				{
					OutError = "invalid special member result type: " + Function.Name;
					return false;
				}
			}
			for (std::size_t Ip = 0; Ip < Function.Code.size();)
			{
				const auto Op = static_cast<EOpcode>(Function.Code[Ip]);
				if (Op == EOpcode::DefaultCopyConstruct && (!Function.bDefaulted || Function.SpecialMemberKind != ESpecialMemberKind::CopyConstructor))
				{
					OutError = "default copy instruction outside its constructor";
					return false;
				}
				Ip += Bytecode::InstructionSize(Op);
			}
			if (Function.DebugLines.size() > Function.Code.size())
			{
				OutError = "debug line table exceeds bytecode size for function " + Function.Name;
				return false;
			}
			for (const FDebugLine& Line : Function.DebugLines)
			{
				if (Line.Line != 0 && Line.FileIndex >= Module.DebugFiles.size())
				{
					OutError = "debug file index out of range for function " + Function.Name;
					return false;
				}
			}
			std::vector<std::uint8_t> InstructionBoundaries;
			if (!Detail::ValidateCode(
			        Module,
			        Function.Code,
			        Function.LocalCount,
			        "function " + Function.Name,
			        OutError,
			        &InstructionBoundaries, !Function.bConstexpr))
			{
				return false;
			}
			if (!Detail::ValidatePauseMarkers(Function.Code, Function.PauseMarkerOffsets, InstructionBoundaries, OutError)) return false;
			std::vector<const FBytecodeLocalStaticInitializer*> StaticRanges;
			for (const auto& Initializer : Function.LocalStaticInitializers)
			{
				if (Initializer.GlobalSlot >= Module.GlobalMetadata.size() || !Module.GlobalMetadata[Initializer.GlobalSlot].bLocalStatic || !LocalStaticSlots.insert(Initializer.GlobalSlot).second || Initializer.Name.empty() || Initializer.BeginOffset >= Initializer.CommitOffset || Initializer.CommitOffset > Function.Code.size() || Function.Code.size() - Initializer.CommitOffset < 3u || Initializer.EndOffset != Initializer.CommitOffset + 3u || Initializer.ScopeEndOffset < Initializer.EndOffset || Initializer.ScopeEndOffset > Function.Code.size() || !InstructionBoundaries[Initializer.ScopeEndOffset] || Initializer.CommitOffset - Initializer.BeginOffset < 7u || !InstructionBoundaries[Initializer.BeginOffset] || !InstructionBoundaries[Initializer.CommitOffset] || static_cast<EOpcode>(Function.Code[Initializer.BeginOffset]) != EOpcode::BeginLocalStatic || static_cast<EOpcode>(Function.Code[Initializer.CommitOffset]) != EOpcode::CommitLocalStatic || Bytecode::ReadU16LE(Function.Code.data() + Initializer.BeginOffset + 1u) != Initializer.GlobalSlot || Bytecode::ReadU16LE(Function.Code.data() + Initializer.CommitOffset + 1u) != Initializer.GlobalSlot || static_cast<std::int64_t>(Initializer.BeginOffset) + 7 + Bytecode::ReadI32LE(Function.Code.data() + Initializer.BeginOffset + 3u) != Initializer.EndOffset)
				{
					OutError = "invalid local static initializer metadata: " + Function.Name;
					return false;
				}
				StaticRanges.push_back(&Initializer);
			}
			std::sort(StaticRanges.begin(), StaticRanges.end(), [](const auto* A, const auto* B)
			{
				return A->BeginOffset < B->BeginOffset;
			});
			for (std::size_t Index = 1; Index < StaticRanges.size(); ++Index)
			{
				if (StaticRanges[Index]->BeginOffset < StaticRanges[Index - 1u]->EndOffset)
				{
					OutError = "overlapping local static initializer ranges: " + Function.Name;
					return false;
				}
			}
			const auto StaticAt = [&](const std::size_t Offset) -> const FBytecodeLocalStaticInitializer*
			{
				const auto It = std::upper_bound(StaticRanges.begin(), StaticRanges.end(), Offset,
				    [](const std::size_t Position, const auto* Range)
				{
					return Position < Range->BeginOffset;
				});
				if (It == StaticRanges.begin()) return nullptr;
				const auto* Range = *(It - 1);
				return Offset < Range->EndOffset ? Range : nullptr;
			};
			bool bUsesStatics = !StaticRanges.empty();
			for (std::size_t Ip = 0; Ip < Function.Code.size();)
			{
				const auto Op = static_cast<EOpcode>(Function.Code[Ip]);
				const auto Size = Bytecode::InstructionSize(Op);
				const auto* Range = StaticAt(Ip);
				if (Op == EOpcode::StoreLocal || Op == EOpcode::MakeLocalRef)
				{
					const auto Slot = Bytecode::ReadU16LE(Function.Code.data() + Ip + 1u);
					if (Slot >= Function.ParamCount && Slot - Function.ParamCount < Function.Captures.size())
					{
						const auto& Capture = Function.Captures[Slot - Function.ParamCount];
						if (Capture.Mode == EClosureCaptureMode::Value && Capture.bWritable)
						{
							OutError = "value receiver capture cannot be rebound or borrowed: " + Function.Name;
							return false;
						}
					}
				}
				if ((Op == EOpcode::BeginLocalStatic && (!Range || Range->BeginOffset != Ip)) || (Op == EOpcode::CommitLocalStatic && (!Range || Range->CommitOffset != Ip)))
				{
					OutError = "local static instruction has no matching initializer: " + Function.Name;
					return false;
				}
				if (Op == EOpcode::LoadGlobal || Op == EOpcode::StoreGlobal || Op == EOpcode::MakeGlobalRef)
				{
					const auto Slot = Bytecode::ReadU16LE(Function.Code.data() + Ip + 1u);
					bUsesStatics = bUsesStatics || (Slot < Module.GlobalMetadata.size() && Module.GlobalMetadata[Slot].bLocalStatic);
				}
				if (Op == EOpcode::Jmp || Op == EOpcode::JmpIfFalse || Op == EOpcode::JmpIfLocalGeImm)
				{
					const auto Target = static_cast<std::size_t>(static_cast<std::int64_t>(Ip + Size) + Bytecode::ReadI32LE(Function.Code.data() + Ip + Size - 4u));
					const auto* Destination = StaticAt(Target);
					if ((Destination && Target != Destination->BeginOffset && Destination != Range) || (Range && Destination != Range))
					{
						OutError = "jump crosses a local static initializer boundary: " + Function.Name;
						return false;
					}
				}
				if (Range && Op == EOpcode::Return)
				{
					OutError = "return leaves an uncommitted local static initializer: " + Function.Name;
					return false;
				}
				Ip += Size;
			}
			if ((bUsesStatics && !Function.bUsesLocalStaticStorage) || (StaticRanges.empty() != (Function.LocalStaticSemanticIdentity == 0)))
			{
				OutError = "local static function flags are inconsistent: " + Function.Name;
				return false;
			}
			for (const auto& Region : Function.ExceptionRegions)
			{
				const auto EntersInitializer = [&](const std::uint32_t Offset)
				{
					const auto* Range = StaticAt(Offset);
					return Range && Offset != Range->BeginOffset;
				};
				if (EntersInitializer(Region.FinallyOffset) || std::any_of(Region.Catches.begin(), Region.Catches.end(), [&](const auto& Handler)
				{
					return EntersInitializer(Handler.HandlerOffset);
				}))
				{
					OutError = "exception handler enters a local static initializer: " + Function.Name;
					return false;
				}
			}
			if (Function.ExceptionRegions.size() > Detail::kMaxBytecodeSectionEntries)
			{
				OutError = "exception region count exceeds safety limit: " + Function.Name;
				return false;
			}
			std::unordered_set<std::uint32_t> FinallyEnds;
			for (const FBytecodeExceptionRegion& Region : Function.ExceptionRegions)
			{
				if (Region.BeginOffset >= Region.EndOffset || Region.EndOffset > Function.Code.size() || !InstructionBoundaries[Region.BeginOffset] || !InstructionBoundaries[Region.EndOffset])
				{
					OutError = "invalid exception protected range in function " + Function.Name;
					return false;
				}
				if (Region.Catches.size() > Detail::kMaxBytecodeSectionEntries)
				{
					OutError = "catch handler count exceeds safety limit: " + Function.Name;
					return false;
				}
				const bool bHasFinally =
				    Region.FinallyOffset != std::numeric_limits<std::uint32_t>::max();
				if (bHasFinally != (Region.FinallyEndOffset != std::numeric_limits<std::uint32_t>::max()))
				{
					OutError = "incomplete finally metadata in function " + Function.Name;
					return false;
				}
				if (bHasFinally)
				{
					if (Region.FinallyOffset < Region.EndOffset || Region.FinallyOffset >= Region.FinallyEndOffset || Region.FinallyEndOffset > Function.Code.size() || !InstructionBoundaries[Region.FinallyOffset] || !InstructionBoundaries[Region.FinallyEndOffset])
					{
						OutError = "invalid finally range in function " + Function.Name;
						return false;
					}
					// Both endpoints are validated instruction boundaries. Walk back
					// only over the final instruction's operands; shared or nested
					// cleanup ranges must not rescan their entire bodies per region.
					std::size_t LastIp = Region.FinallyEndOffset - 1;
					while (!InstructionBoundaries[LastIp])
					{
						--LastIp;
					}
					if (static_cast<EOpcode>(Function.Code[LastIp]) != EOpcode::EndFinally)
					{
						OutError = "finally range must end with EndFinally in function " + Function.Name;
						return false;
					}
					FinallyEnds.insert(static_cast<std::uint32_t>(LastIp));
				}
				if (Region.Catches.empty() && !bHasFinally)
				{
					OutError = "exception region has no handler in function " + Function.Name;
					return false;
				}
				std::unordered_set<std::string> CatchTypes;
				bool bSawCatchAll = false;
				std::uint32_t PreviousHandlerOffset = 0;
				bool bHasPreviousHandler = false;
				for (const FBytecodeCatchHandler& Handler : Region.Catches)
				{
					if (Handler.LocalSlot >= Function.LocalCount || Handler.RethrowSlot >= Function.LocalCount || Handler.HandlerOffset >= Function.Code.size() || Handler.HandlerOffset < Region.EndOffset || (bHasFinally && Handler.HandlerOffset >= Region.FinallyOffset) || !InstructionBoundaries[Handler.HandlerOffset] || (bHasPreviousHandler && Handler.HandlerOffset <= PreviousHandlerOffset))
					{
						OutError = "invalid catch handler target in function " + Function.Name;
						return false;
					}
					PreviousHandlerOffset = Handler.HandlerOffset;
					bHasPreviousHandler = true;
					if (bSawCatchAll)
					{
						OutError = "catch-all handler must be last in function " + Function.Name;
						return false;
					}
					if (Handler.TypeName.empty())
					{
						bSawCatchAll = true;
					}
					else if (!CatchTypes.insert(Handler.TypeName).second)
					{
						OutError = "duplicate catch type in function " + Function.Name;
						return false;
					}
				}
			}
			if (Function.ExceptionRegions.size() > 1)
			{
				// Check interval structure in O(n log n), without changing source
				// order. A pairwise scan lets otherwise small hostile bytecode make
				// package/cache loading spend quadratic time in validation.
				std::vector<const FBytecodeExceptionRegion*> Ordered;
				Ordered.reserve(Function.ExceptionRegions.size());
				for (const FBytecodeExceptionRegion& Region : Function.ExceptionRegions)
				{
					Ordered.push_back(&Region);
				}
				std::sort(Ordered.begin(), Ordered.end(), [](const auto* Left, const auto* Right)
				{
					return Left->BeginOffset != Right->BeginOffset
					    ? Left->BeginOffset < Right->BeginOffset
					    : Left->EndOffset > Right->EndOffset;
				});
				std::vector<const FBytecodeExceptionRegion*> Active;
				for (const FBytecodeExceptionRegion* Region : Ordered)
				{
					while (!Active.empty() && Region->BeginOffset >= Active.back()->EndOffset)
					{
						Active.pop_back();
					}
					if (!Active.empty() && (Region->EndOffset > Active.back()->EndOffset || (Region->BeginOffset == Active.back()->BeginOffset && Region->EndOffset == Active.back()->EndOffset)))
					{
						OutError = "exception protected ranges must be strictly nested or disjoint in function " + Function.Name;
						return false;
					}
					Active.push_back(Region);
				}
			}
			for (std::size_t Ip = 0; Ip < Function.Code.size();)
			{
				const EOpcode Opcode = static_cast<EOpcode>(Function.Code[Ip]);
				if (Opcode == EOpcode::EndFinally && FinallyEnds.find(static_cast<std::uint32_t>(Ip)) == FinallyEnds.end())
				{
					OutError = "orphan EndFinally opcode in function " + Function.Name;
					return false;
				}
				Ip += Bytecode::InstructionSize(Opcode);
			}
		}
		if (Module.MainFunctionIndex >= 0)
		{
			const FBytecodeFunction& Main =
			    Module.Functions[static_cast<std::size_t>(Module.MainFunctionIndex)];
			const std::string_view LinkageName(Main.Name);
			const std::size_t UnitSeparator = LinkageName.find('\x1F');
			const std::size_t IdentityStart = UnitSeparator == std::string_view::npos
			    ? 0
			    : UnitSeparator + 1;
			// A private module path is part of the linkage prefix and may itself
			// contain "#fn". Only the free-function marker after the identity
			// separator belongs to main's signature.
			const std::size_t Signature = LinkageName.find("#fn#", IdentityStart);
			const std::size_t LeafEnd = Signature == std::string_view::npos
			    ? LinkageName.size()
			    : Signature;
			const std::string_view LeafName = LinkageName.substr(
			    IdentityStart,
			    LeafEnd - IdentityStart);
			std::vector<std::string> ParamTypes;
			std::string ReturnType;
			if (LeafName != "main" || Main.bIsMethod || Main.bIsAbstract || Main.bDeleted || !Runtime::ParseFunctionType(Main.ClosureTypeName, ParamTypes, ReturnType) || ParamTypes.size() != Main.ParamCount || Main.ParamCount > 1 || (Main.ParamCount == 1 && ParamTypes[0] != "string[]") || Main.ParamFlags.size() != Main.ParamCount || (ReturnType != "void" && ReturnType != "int") || Main.bReturnsVoid != (ReturnType == "void") || std::any_of(Main.ParamFlags.begin(), Main.ParamFlags.end(), [](const std::uint8_t Flags)
			{
				return Flags != 0;
			}))
			{
				OutError = "invalid main signature in bytecode module";
				return false;
			}
		}

		std::unordered_set<std::string> GlobalNames;
		for (const std::string& GlobalName : Module.GlobalNames)
		{
			if (!GlobalNames.insert(GlobalName).second)
			{
				OutError = "duplicate global linkage name: " + GlobalName;
				return false;
			}
		}
		if (!Module.GlobalTypeNames.empty() && Module.GlobalTypeNames.size() != Module.GlobalNames.size())
		{
			OutError = "global type metadata count does not match global count";
			return false;
		}
		if (!Module.GlobalMetadata.empty() && Module.GlobalMetadata.size() != Module.GlobalNames.size())
		{
			OutError = "global reflection metadata count does not match global count";
			return false;
		}
		for (std::size_t I = 0; I < Module.GlobalMetadata.size(); ++I)
		{
			const auto& Meta = Module.GlobalMetadata[I];
			if (Meta.bLocalStatic && (!LocalStaticSlots.count(static_cast<std::uint16_t>(I)) || Meta.bStaticMember || Meta.bExported))
			{
				OutError = "local static storage has no unique function owner or is exported";
				return false;
			}
			if (!Meta.bConstexpr && Meta.ConstantValue)
			{
				OutError = "constant payload requires constexpr metadata";
				return false;
			}
			if (!Meta.bConstexpr)
			{
				continue;
			}
			FTemplateValueType Expected;
			if (I >= Module.GlobalTypeNames.size() || !Meta.bConst || !Meta.ConstantValue)
			{
				OutError = "invalid constexpr global metadata";
				return false;
			}
			if (!TryGetTemplateValueType(Module.GlobalTypeNames[I], Expected))
			{
				const auto Enum = std::find_if(Module.Enums.begin(), Module.Enums.end(), [&](const auto& Type)
				{
					return Type.Name == Module.GlobalTypeNames[I];
				});
				if (Enum == Module.Enums.end() || !TryGetTemplateValueType(Enum->UnderlyingTypeName, Expected))
				{
					OutError = "invalid constexpr global type";
					return false;
				}
				Expected.Name = Enum->Name;
				Expected.bEnum = true;
				Expected.bScopedEnum = Enum->bScoped;
			}
			const auto& Actual = Meta.ConstantValue->Type;
			if (Actual.Name != Expected.Name || Actual.Width != Expected.Width || Actual.bUnsigned != Expected.bUnsigned || Actual.bBoolean != Expected.bBoolean || Actual.bEnum != Expected.bEnum || Actual.bScopedEnum != Expected.bScopedEnum || EncodeTemplateArgument({ETemplateParameterKind::Value, {}, *Meta.ConstantValue}).empty())
			{
				OutError = "invalid constexpr global value type or bits";
				return false;
			}
		}
		std::vector<std::uint8_t> InitInstructionBoundaries;
		if (!Detail::ValidateCode(
		        Module,
		        Module.InitCode,
		        Module.InitLocalCount,
		        "module initializer",
		        OutError,
		        &InitInstructionBoundaries))
		{
			return false;
		}
		if (!Detail::ValidatePauseMarkers(Module.InitCode, Module.InitPauseMarkerOffsets, InitInstructionBoundaries, OutError)) return false;
		for (std::size_t Ip = 0; Ip < Module.InitCode.size();)
		{
			const auto Op = static_cast<EOpcode>(Module.InitCode[Ip]);
			if (Op == EOpcode::BeginLocalStatic || Op == EOpcode::CommitLocalStatic)
			{
				OutError = "local static initialization requires a function frame";
				return false;
			}
			Ip += Bytecode::InstructionSize(Op);
		}
		std::unordered_set<std::uint16_t> DeferredGlobals;
		for (const FBytecodeGlobalInitRange& Range : Module.GlobalInitRanges)
		{
			if (Range.GlobalSlot >= Module.GlobalNames.size() || Range.EndOffset <= Range.BeginOffset || Range.EndOffset > Module.InitCode.size() || !InitInstructionBoundaries[Range.BeginOffset] || !InitInstructionBoundaries[Range.EndOffset])
			{
				OutError =
				    "global initializer range is invalid or not instruction-aligned";
				return false;
			}
			if (Range.bDemandInitialized)
			{
				if (!DeferredGlobals.insert(Range.GlobalSlot).second)
				{
					OutError = "duplicate deferred global initializer";
					return false;
				}
				if (Range.GlobalSlot >= Module.GlobalMetadata.size() || Module.GlobalMetadata[Range.GlobalSlot].bLocalStatic)
				{
					OutError = "deferred global initializer requires a module global";
					return false;
				}
				for (std::size_t Ip = Range.BeginOffset; Ip < Range.EndOffset;)
				{
					const auto Opcode = static_cast<EOpcode>(Module.InitCode[Ip]);
					const auto Size = Bytecode::InstructionSize(Opcode);
					if (Opcode == EOpcode::Jmp || Opcode == EOpcode::JmpIfFalse || Opcode == EOpcode::JmpIfLocalGeImm)
					{
						const auto Target = static_cast<std::int64_t>(Ip + Size)
						    + Bytecode::ReadI32LE(Module.InitCode.data() + Ip + Size - 4);
						if (Target < static_cast<std::int64_t>(Range.BeginOffset) || Target > static_cast<std::int64_t>(Range.EndOffset))
						{
							OutError = "deferred global initializer branch leaves its code range";
							return false;
						}
					}
					Ip += Size;
				}
			}
		}
		{
			std::vector<const FBytecodeGlobalInitRange*> OrderedRanges;
			OrderedRanges.reserve(Module.GlobalInitRanges.size());
			for (const FBytecodeGlobalInitRange& Range : Module.GlobalInitRanges)
			{
				OrderedRanges.push_back(&Range);
			}
			std::stable_sort(
			    OrderedRanges.begin(),
			    OrderedRanges.end(),
			    [](const FBytecodeGlobalInitRange* const Left,
			        const FBytecodeGlobalInitRange* const Right)
			{
				if (Left->BeginOffset != Right->BeginOffset)
				{
					return Left->BeginOffset < Right->BeginOffset;
				}
				return Left->EndOffset > Right->EndOffset;
			});
			std::vector<const FBytecodeGlobalInitRange*> OpenRanges;
			for (const FBytecodeGlobalInitRange* const Range : OrderedRanges)
			{
				while (!OpenRanges.empty() && Range->BeginOffset >= OpenRanges.back()->EndOffset)
				{
					OpenRanges.pop_back();
				}
				if (!OpenRanges.empty())
				{
					const FBytecodeGlobalInitRange* const Parent =
					    OpenRanges.back();
					if (Range->EndOffset > Parent->EndOffset)
					{
						OutError =
						    "global initializer ranges overlap without nesting";
						return false;
					}
					if (Range->BeginOffset == Parent->BeginOffset && Range->EndOffset == Parent->EndOffset)
					{
						OutError = "duplicate global initializer bytecode range";
						return false;
					}
				}
				OpenRanges.push_back(Range);
			}
		}
		if (Module.InitDebugLines.size() > Module.InitCode.size())
		{
			OutError = "module initializer debug line table exceeds bytecode size";
			return false;
		}
		for (const FDebugLine& Line : Module.InitDebugLines)
		{
			if (Line.Line != 0 && Line.FileIndex >= Module.DebugFiles.size())
			{
				OutError = "module initializer debug file index out of range";
				return false;
			}
		}
		if (Module.PackageTemplateModules.size() > Detail::kMaxBytecodeSectionEntries)
		{
			OutError = "package template module count exceeds safety limit";
			return false;
		}
		std::unordered_set<std::string> TemplateModulePaths;
		for (const FBytecodePackageTemplateModule& Template :
		    Module.PackageTemplateModules)
		{
			if (Template.ModulePath.empty() || Template.Source.empty())
			{
				OutError = "package template module path/source must not be empty";
				return false;
			}
			if (!TemplateModulePaths.insert(Template.ModulePath).second)
			{
				OutError = "duplicate package template module: " + Template.ModulePath;
				return false;
			}
			if (Template.Imports.size() > Detail::kMaxBytecodeSectionEntries)
			{
				OutError = "package template import count exceeds safety limit";
				return false;
			}
			if (Template.bFromPackage && Template.bPackageSurface && Template.FacadePath.empty())
			{
				OutError = "surface package template requires a facade path";
				return false;
			}
			for (const FBytecodePackageTemplateImport& Import : Template.Imports)
			{
				if (Import.ResolvedModulePath.empty())
				{
					OutError = "package template import path must not be empty";
					return false;
				}
			}
		}
		if (Module.PackageComponents.size() > Detail::kMaxBytecodeSectionEntries)
		{
			OutError = "package component count exceeds safety limit";
			return false;
		}
		std::unordered_set<std::string> PackageComponentIds;
		for (const FBytecodePackageComponent& Component : Module.PackageComponents)
		{
			if (Component.Id.empty() || !PackageComponentIds.insert(Component.Id).second)
			{
				OutError = Component.Id.empty()
				    ? "package component identity must not be empty"
				    : "duplicate package component identity: " + Component.Id;
				return false;
			}
		}
		std::size_t GenerationCount = 0, GenerationBytes = 0;
		std::vector<std::uint8_t> ProcessingBytes;
		if (Module.SourceMetadata && !EncodeSourceMetadata(*Module.SourceMetadata, ProcessingBytes, OutError)) return false;
		for (const auto& Template : Module.PackageTemplateModules)
		{
			if (!EncodeCompileOperations(Template.CompileGeneratedOperations, ProcessingBytes, OutError) ||
			    (Template.InitialSourceMetadata &&
			        !EncodeSourceMetadata(*Template.InitialSourceMetadata, ProcessingBytes, OutError)))
			{
				return false;
			}

			for (const auto& O : Template.CompileGeneratedOperations)
			{
				if (O.Scope.ModuleId != Template.ModulePath)
				{
					OutError = "processing operation module does not match its package template";
					return false;
				}
			}

			if (!Template.OwnerComponentId.empty() && !PackageComponentIds.count(Template.OwnerComponentId))
			{
				OutError = "unknown template owner component";
				return false;
			}
			for (const auto& Op : Template.GeneratedOperations)
			{
				if (++GenerationCount > 65536 || Op.Source.size() > 1024 * 1024 ||
				    GenerationBytes > 64 * 1024 * 1024 - Op.Source.size() ||
				    Op.TargetId.rfind(Template.ModulePath + '\x1F', 0) != 0)
				{
					OutError = "invalid template generation budget or target";
					return false;
				}
				GenerationBytes += Op.Source.size();
			}
		}
		const auto ValidateOwners =
		    [&](const std::vector<std::string>& Owners,
		        const std::size_t DefinitionCount,
		        const char* Kind)
		{
			if (Owners.size() > DefinitionCount)
			{
				OutError = std::string("package ") + Kind + " owner table exceeds definition table";
				return false;
			}
			for (const std::string& Owner : Owners)
			{
				if (!Owner.empty() && PackageComponentIds.find(Owner) == PackageComponentIds.end())
				{
					OutError = std::string("unknown package ") + Kind + " owner: " + Owner;
					return false;
				}
			}
			return true;
		};
		if (!ValidateOwners(Module.PackageTypeOwners, Module.Types.size(), "type") || !ValidateOwners(Module.PackageInterfaceOwners, Module.Interfaces.size(), "interface") || !ValidateOwners(Module.PackageEnumOwners, Module.Enums.size(), "enum") || !ValidateOwners(Module.PackageFunctionOwners, Module.Functions.size(), "function") || !ValidateOwners(Module.PackageGlobalOwners, Module.GlobalNames.size(), "global"))
		{
			return false;
		}
		if (Module.PackageInitSegments.size() > Detail::kMaxBytecodeSectionEntries)
		{
			OutError = "package initializer segment count exceeds safety limit";
			return false;
		}
		std::size_t PreviousEnd = 0;
		for (const FBytecodePackageInitSegment& Segment :
		    Module.PackageInitSegments)
		{
			if (Segment.OwnerId.empty() || PackageComponentIds.find(Segment.OwnerId) == PackageComponentIds.end())
			{
				OutError = "unknown package initializer owner: " + Segment.OwnerId;
				return false;
			}
			if (Segment.BeginOffset >= Segment.EndOffset || Segment.EndOffset > Module.InitCode.size() || Segment.BeginOffset < PreviousEnd || !InitInstructionBoundaries[Segment.BeginOffset] || !InitInstructionBoundaries[Segment.EndOffset])
			{
				OutError = "invalid or overlapping package initializer segment";
				return false;
			}
			PreviousEnd = Segment.EndOffset;
		}
		return true;
	}
	catch (const std::bad_alloc&)
	{
		OutError.clear();
		OutError = "out of memory";
		return false;
	}
	catch (const std::length_error&)
	{
		OutError.clear();
		OutError = "size overflow";
		return false;
	}

	std::string VeroScriptBytecodeIO::GetCachePathForScript(
	    const std::string_view ScriptPath,
	    const std::string_view CacheRootDirectory)
	{
		const std::filesystem::path Script = PathUtil::FromUtf8(ScriptPath);
		const std::string FileName = PathUtil::ToUtf8(Script.filename()) + ".vsbc";
		if (CacheRootDirectory.empty())
		{
			std::filesystem::path Directory = Script.parent_path();
			if (Directory.empty())
			{
				Directory = ".";
			}
			return PathUtil::ToUtf8(Directory / ".verocache" / PathUtil::FromUtf8(FileName));
		}

		std::filesystem::path Root = PathUtil::FromUtf8(CacheRootDirectory);
		if (Root.empty())
		{
			Root = ".";
		}

		// Prefer a stable absolute identity so shared cache roots do not thrash on basename.
		std::error_code PathError;
		std::filesystem::path Absolute = std::filesystem::weakly_canonical(Script, PathError);
		if (PathError || Absolute.empty())
		{
			PathError.clear();
			Absolute = std::filesystem::absolute(Script, PathError);
			if (PathError || Absolute.empty())
			{
				Absolute = Script;
			}
		}
		const std::string Identity = PathUtil::ToUtf8(Absolute);
		std::uint64_t Hash = 14695981039346656037ull;
		for (const unsigned char Byte : Identity)
		{
			Hash ^= Byte;
			Hash *= 1099511628211ull;
		}
		char Hex[17];
		for (int Index = 15; Index >= 0; --Index)
		{
			const unsigned Nibble = static_cast<unsigned>((Hash >> (Index * 4)) & 0xFu);
			Hex[15 - Index] = static_cast<char>(Nibble < 10 ? ('0' + Nibble) : ('a' + Nibble - 10));
		}
		Hex[16] = '\0';
		return PathUtil::ToUtf8(Root / Hex / PathUtil::FromUtf8(FileName));
	}
