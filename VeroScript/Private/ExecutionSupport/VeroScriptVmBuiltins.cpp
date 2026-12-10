// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptVm.h"
#include "VeroScriptTaskInitializationScope.h"
#include "TypeSupport/VeroScriptTemplateReflection.h"
#include "VeroScriptNumericBindings.h"
#include "VeroScriptStandardLibrary.h"

#include "VeroScriptBuiltins.h"
#include "VeroScriptConcurrent.h"
#include "VeroScriptDebugger.h"
#include "VeroScriptDiagnostics.h"
#include "VeroScriptEnvironment.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptHotReloadInternal.h"
#include "VeroScriptJit.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptMethodBindingInternal.h"
#include "VeroScriptModuleMeta.h"
#include "VeroScriptPath.h"
#include "VeroScriptNumericConversions.h"
#include "VeroScriptSourceMetadata.h"
#include "VeroScriptConsole.h"
#include "VeroScriptVmInternal.h"
#include "VeroScriptVmArguments.h"
#include "VeroScriptVariant.h"
#include "VeroScriptVmCleanup.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <thread>
#include <type_traits>
#include <unordered_set>

namespace VeroScript
{
	namespace
	{
		bool DecodeReflectionDescriptorType(
		    const std::string& DescriptorType,
		    const std::string_view Prefix,
		    std::string& OutArgument)
		{
			const std::size_t Hash = FindGenericTypeMarker(DescriptorType);
			if (Hash == std::string::npos || ModuleMeta::TypeSimpleName(DescriptorType.substr(0, Hash)) != Prefix)
			{
				return false;
			}
			const std::size_t Colon = DescriptorType.find(':', Hash + 1);
			if (Colon == std::string::npos || Colon == Hash + 1)
			{
				return false;
			}
			std::size_t Length = 0;
			const auto Parsed = std::from_chars(
			    DescriptorType.data() + Hash + 1,
			    DescriptorType.data() + Colon, Length);
			if (Parsed.ec != std::errc{} || Parsed.ptr != DescriptorType.data() + Colon || Length == 0 || Length != DescriptorType.size() - Colon - 1)
			{
				return false;
			}
			OutArgument = DescriptorType.substr(Colon + 1);
			return true;
		}

		using namespace MethodBindingDetail;

		bool IsPublicReflectedField(
		    const FBytecodeModule& Module,
		    const std::uint16_t TypeIndex,
		    const std::uint16_t FieldIndex)
		{
			if (TypeIndex >= Module.Types.size())
			{
				return false;
			}
			const FBytecodeTypeDesc& Type = Module.Types[TypeIndex];
			if (FieldIndex >= Type.Fields.size())
			{
				return false;
			}
			if (FieldIndex >= Type.OwnFieldStartIndex)
			{
				return Type.Fields[FieldIndex].Access == EMemberAccess::Public;
			}
			std::size_t Offset = 0;
			for (std::size_t Index = 0; Index < Type.BaseTypeIndices.size(); ++Index)
			{
				const std::uint16_t BaseIndex = Type.BaseTypeIndices[Index];
				if (BaseIndex >= Module.Types.size())
				{
					return false;
				}
				const std::size_t BaseCount = Module.Types[BaseIndex].Fields.size();
				if (FieldIndex < Offset + BaseCount)
				{
					for (const FBytecodeTypeDesc::FUsingMember& Using : Type.UsingMembers)
					{
						if (Using.Access == EMemberAccess::Public && Using.MemberName == Type.Fields[FieldIndex].Name && UsingNamesDirectBase(Module, Type, Using, Index) && Type.Fields[FieldIndex].Access != EMemberAccess::Private)
						{
							return true;
						}
					}
					return Index < Type.BaseInheritanceAccess.size() && Type.BaseInheritanceAccess[Index] == EMemberAccess::Public && IsPublicReflectedField(Module, BaseIndex, static_cast<std::uint16_t>(FieldIndex - Offset));
				}
				Offset += BaseCount;
			}
			return false;
		}

		bool FindDeclaringFieldType(
		    const FBytecodeModule& Module,
		    const std::uint16_t TypeIndex,
		    const std::uint16_t FieldIndex,
		    std::uint16_t& OutDeclaringType)
		{
			if (TypeIndex >= Module.Types.size())
			{
				return false;
			}
			const FBytecodeTypeDesc& Type = Module.Types[TypeIndex];
			if (FieldIndex >= Type.Fields.size())
			{
				return false;
			}
			if (FieldIndex >= Type.OwnFieldStartIndex)
			{
				OutDeclaringType = TypeIndex;
				return true;
			}
			std::size_t Offset = 0;
			for (const std::uint16_t Base : Type.BaseTypeIndices)
			{
				if (Base >= Module.Types.size())
				{
					return false;
				}
				const std::size_t Count = Module.Types[Base].Fields.size();
				if (FieldIndex >= Offset && FieldIndex - Offset < Count)
				{
					return FindDeclaringFieldType(Module, Base,
					    static_cast<std::uint16_t>(FieldIndex - Offset),
					    OutDeclaringType);
				}
				Offset += Count;
			}
			return false;
		}

		bool MapPublicReflectedFieldIndex(
		    const FBytecodeModule& Module,
		    const std::uint16_t ReceiverType,
		    const std::uint16_t OwnerType,
		    const std::uint16_t OwnerField,
		    std::uint16_t& OutField)
		{
			if (ReceiverType == OwnerType)
			{
				OutField = OwnerField;
				return ReceiverType < Module.Types.size() && OwnerField < Module.Types[ReceiverType].Fields.size();
			}
			if (ReceiverType >= Module.Types.size())
			{
				return false;
			}
			const FBytecodeTypeDesc& Type = Module.Types[ReceiverType];
			std::size_t Offset = 0;
			bool bFound = false;
			for (std::size_t Index = 0; Index < Type.BaseTypeIndices.size(); ++Index)
			{
				const std::uint16_t Base = Type.BaseTypeIndices[Index];
				if (Base >= Module.Types.size())
				{
					return false;
				}
				std::uint16_t BaseField = 0;
				if (Index < Type.BaseInheritanceAccess.size() && Type.BaseInheritanceAccess[Index] == EMemberAccess::Public && MapPublicReflectedFieldIndex(Module, Base, OwnerType, OwnerField, BaseField))
				{
					const std::size_t Mapped = Offset + BaseField;
					if (bFound || Mapped >= Type.Fields.size())
					{
						return false;
					}
					OutField = static_cast<std::uint16_t>(Mapped);
					bFound = true;
				}
				Offset += Module.Types[Base].Fields.size();
			}
			return bFound;
		}

		bool TryNarrowSignedInteger(
		    const FValue& Value,
		    const std::int64_t Minimum,
		    const std::int64_t Maximum,
		    std::int64_t& OutValue)
		{
			if (const auto* BoolValue = std::get_if<bool>(&Value))
			{
				OutValue = *BoolValue ? 1 : 0;
				return true;
			}
			if (!Runtime::IsNumericValue(Value))
			{
				return false;
			}
			const long double Numeric = static_cast<long double>(Runtime::ToDouble(Value));
			if (!std::isfinite(Numeric))
			{
				return false;
			}
			const long double Truncated = std::trunc(Numeric);
			if (Truncated < static_cast<long double>(Minimum) || Truncated > static_cast<long double>(Maximum))
			{
				return false;
			}
			OutValue = static_cast<std::int64_t>(Truncated);
			return true;
		}

		bool TryNarrowUnsignedInteger(
		    const FValue& Value,
		    const std::uint64_t Maximum,
		    std::uint64_t& OutValue)
		{
			if (const auto* BoolValue = std::get_if<bool>(&Value))
			{
				OutValue = *BoolValue ? 1u : 0u;
				return true;
			}
			if (!Runtime::IsNumericValue(Value))
			{
				return false;
			}
			const long double Numeric = static_cast<long double>(Runtime::ToDouble(Value));
			if (!std::isfinite(Numeric) || Numeric < 0.0L)
			{
				return false;
			}
			const long double Truncated = std::trunc(Numeric);
			if (Truncated > static_cast<long double>(Maximum))
			{
				return false;
			}
			OutValue = static_cast<std::uint64_t>(Truncated);
			return true;
		}

		std::int64_t ResolveJoinTimeoutMs()
		{
			const auto Env = Environment::GetUtf8("VERO_JOIN_TIMEOUT_MS");
			if (Env && !Env->empty())
			{
				std::int64_t Parsed = 0;
				const std::string_view Text(*Env);
				const auto Result = std::from_chars(
				    Text.data(), Text.data() + Text.size(), Parsed, 10);
				if (Result.ec == std::errc{} && Result.ptr == Text.data() + Text.size() && Parsed >= 0)
				{
					return Parsed;
				}
			}
			return 30000;
		}

		std::chrono::steady_clock::time_point MakeSaturatingWaitDeadline(
		    const std::int64_t TimeoutMs)
		{
			const auto Now = std::chrono::steady_clock::now();
			if (TimeoutMs <= 0)
			{
				return Now;
			}

			const auto MaximumRemaining =
			    std::chrono::steady_clock::time_point::max() - Now;
			const long double MaximumMilliseconds =
			    std::chrono::duration<long double, std::milli>(MaximumRemaining).count();
			if (MaximumMilliseconds <= 0.0L || static_cast<long double>(TimeoutMs) >= MaximumMilliseconds)
			{
				return std::chrono::steady_clock::time_point::max();
			}

			return Now + std::chrono::milliseconds(TimeoutMs);
		}

		constexpr std::int64_t JoinTimeoutGraceMs = 1000;

	}

	bool VeroScriptVm::CallBuiltin(const EBuiltinId Builtin, const std::uint8_t ArgumentCount)
	{
		// These pure builtins have no capability gate; the caller still checks every
		// execution step. They can replace their live operand directly. Failed
		// probes retain the ordinary argument consumption, diagnostics and cleanup.
		const std::size_t StackBase = Frames.empty() ? 0u : Frames.back().StackBase;
		if (!bHasError && ArgumentCount == 1u && OperandStack.size() > StackBase)
		{
			FValue& Value = OperandStack.back();
			if (Builtin == EBuiltinId::ToInt)
			{
				if (std::holds_alternative<std::int32_t>(Value)) return true;
				if (const auto* Wide = std::get_if<std::int64_t>(&Value);
				    Wide && *Wide >= std::numeric_limits<std::int32_t>::min() && *Wide <= std::numeric_limits<std::int32_t>::max())
				{
					Value = static_cast<std::int32_t>(*Wide);
					return true;
				}
			}
			else if (Builtin == EBuiltinId::ToInt64)
			{
				if (std::holds_alternative<std::int64_t>(Value)) return true;
				if (const auto* Narrow = std::get_if<std::int32_t>(&Value))
				{
					Value = static_cast<std::int64_t>(*Narrow);
					return true;
				}
			}
			else if (Builtin == EBuiltinId::Len || Builtin == EBuiltinId::ArrayPrepareSort)
			{
				std::int64_t Length = 0;
				if (Runtime::TryGetStringLength(Value, Length))
				{
					Value = Length;
					return true;
				}
				if (const auto* Array = std::get_if<FDynamicArrayHandle>(&Value);
				    Array && *Array && (*Array)->HasScalarElements() && (*Array)->Elements.empty())
				{
					const std::size_t Size = (*Array)->ScalarSize();
					if (Size <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
					{
						// Sort prepares the same length slot; zero skips the script heap.
						const bool Sorted = Builtin == EBuiltinId::ArrayPrepareSort && Size > 1 && TrySortIntegerArray(**Array);
						Value = Sorted ? std::int64_t{0} : static_cast<std::int64_t>(Size);
						return true;
					}
				}
			}
			else if (Builtin == EBuiltinId::ToString)
			{
				if (std::holds_alternative<std::string>(Value)) return true;
				if (Runtime::IsIntegerValue(Value) || std::holds_alternative<bool>(Value))
				{
					Value = Runtime::ValueToString(Value);
					return true;
				}
			}
		}
		// Always consume the operands the instruction claimed were pushed, even when
		// validation fails, so a bad CallBuiltin cannot leave the operand stack unbalanced.
		// Builtin arity is normally 1-3. Keep those arguments inline so ordinary VM
		// conversion/math/IO calls do not allocate a vector on every invocation.
		VmDetail::FArgumentBuffer Arguments(ArgumentCount);
		const auto Dispatch = [&]() -> bool
		{
			for (int Index = static_cast<int>(ArgumentCount) - 1; Index >= 0; --Index)
			{
				Arguments[static_cast<std::size_t>(Index)] = Pop();
				if (bHasError)
				{
					return false;
				}
			}

			const Builtins::FDescriptor* const BuiltinDescriptor = Builtins::LookupById(Builtin);
			if (!BuiltinDescriptor)
			{
				ReportError("unknown builtin");
				return false;
			}
			if (!BuiltinDescriptor->AcceptsArgCount(ArgumentCount))
			{
				if (BuiltinDescriptor->ArgCount != BuiltinDescriptor->MaxArgCount)
				{
					ReportErrorId(
					    "diag.name_expects_between_n_and_m_arguments",
					    {},
					    {std::string(BuiltinDescriptor->Name),
					        std::to_string(BuiltinDescriptor->ArgCount),
					        std::to_string(BuiltinDescriptor->MaxArgCount)});
				}
				else
				{
					ReportError(
					    std::string(BuiltinDescriptor->Name) + " expects exactly " + std::to_string(BuiltinDescriptor->ArgCount) + " argument(s)");
				}
				return false;
			}
			if (bIsolatedReload)
			{
				const bool bConsole = (Builtin >= EBuiltinId::ConsoleWrite && Builtin <= EBuiltinId::ConsoleIsInteractive) ||
				    (Builtin >= EBuiltinId::ConsoleSupportsColor && Builtin <= EBuiltinId::ConsoleHeight);
				const bool bChannelEffect = (Builtin >= EBuiltinId::MakeChannel && Builtin <= EBuiltinId::ChannelRecv) ||
				    Builtin == EBuiltinId::ChannelClose ||
				    (Builtin >= EBuiltinId::ChannelTrySend && Builtin <= EBuiltinId::ChannelRecvFor) ||
				    Builtin == EBuiltinId::ChannelSetCapacity;
				const bool bTaskEffect = Builtin == EBuiltinId::JoinTask || Builtin == EBuiltinId::JoinTaskFor ||
				    Builtin == EBuiltinId::CancelTask ||
				    (Builtin >= EBuiltinId::TypedTaskBind && Builtin <= EBuiltinId::TaskArrayCancelAll);
				const bool bSynchronizationEffect = Builtin >= EBuiltinId::MakeMutex &&
				    Builtin <= EBuiltinId::SynchronizedFetchAdd && Builtin != EBuiltinId::SynchronizedLoad;
				if (bConsole || bChannelEffect || bTaskEffect || bSynchronizationEffect ||
				    Builtin == EBuiltinId::MemoryCopy || Builtin == EBuiltinId::MemoryFill ||
				    Builtin == EBuiltinId::MemoryWrite || Builtin == EBuiltinId::ArrayShuffle ||
				    Builtin == EBuiltinId::RandomNextUInt || Builtin == EBuiltinId::RandomIndex)
				{
					ReportError("builtin '" + std::string(BuiltinDescriptor->Name) + "' is unavailable during reload preparation");
					return false;
				}
			}
			if (Builtin == EBuiltinId::Spawn || Builtin == EBuiltinId::SpawnResult ||
			    Builtin == EBuiltinId::SpawnCallable || Builtin == EBuiltinId::SpawnCallableResult)
			{
				if (VmDetail::FTaskInitializationScope::BlocksSpawn(*this))
				{
					ReportErrorId("diag.task_spawn_during_initialization");
					return false;
				}
				if (ActiveModule)
				{
					for (const auto& Type : ActiveModule->GlobalTypeNames)
					{
						if (Variant::ContainsType(*ActiveModule, Type))
						{
							ReportErrorId("diag.variant_worker_transfer_unsupported");
							return false;
						}
					}
				}
			}
			if (Builtin == EBuiltinId::VariantEmpty)
			{
				Push(Variant::Empty());
				return true;
			}
			if (Builtin == EBuiltinId::VariantHasValue || Builtin == EBuiltinId::VariantTypeName)
			{
				if (!ValidateVariantValue(Arguments[0])) return false;
				if (Builtin == EBuiltinId::VariantHasValue)
				{
					Push(Variant::HasValue(Arguments[0]));
				}
				else
				{
					Push(std::string(Variant::TypeName(Arguments[0])));
				}
				return true;
			}
			std::string_view RequiredCapability;
			if (!Capabilities.bAllowNondeterminism &&
			    (Builtin == EBuiltinId::Now || Builtin == EBuiltinId::SteadyNow ||
			        Builtin == EBuiltinId::Cwd || Builtin == EBuiltinId::Sleep ||
			        Builtin == EBuiltinId::MemoryObjectId || Builtin == EBuiltinId::Exit ||
			        (Builtin >= EBuiltinId::ConsoleWrite && Builtin <= EBuiltinId::ConsoleHeight)))
			{
				ReportError(bIsolatedReload ? "non-deterministic builtin is disabled during reload preparation"
				    : "non-deterministic builtin is disabled during compilation");
				return false;
			}
			if (Builtin >= EBuiltinId::SourceMetadataString && Builtin <= EBuiltinId::SourceMetadataDefinition)
			{
				return CallSourceMetadataBuiltin(Builtin, ArgumentCount ? &Arguments[0] : nullptr, ArgumentCount);
			}

			if ((Builtin >= EBuiltinId::MemoryAvailable && Builtin <= EBuiltinId::MemoryWrite))
			{
				return CallMemoryBuiltin(Builtin, ArgumentCount ? &Arguments[0] : nullptr, ArgumentCount);
			}
			if (!IsBuiltinAllowed(Builtin, RequiredCapability))
			{
				ReportError(
				    "builtin '" + std::string(BuiltinDescriptor->Name) + "' is denied by the " + std::string(RequiredCapability) + " capability");
				return false;
			}

			if (Builtin == EBuiltinId::MethodBindingResolve || Builtin == EBuiltinId::MethodBindingValidate ||
			    Builtin == EBuiltinId::MethodBindingInvoke)
			{
				return CallMethodBindingBuiltin(Builtin, ArgumentCount ? &Arguments[0] : nullptr, ArgumentCount);
			}

			if (Builtin >= EBuiltinId::ScalarParse && Builtin <= EBuiltinId::NumericTypeValidate)
			{
				return CallStandardLibraryBuiltin(Builtin, ArgumentCount ? &Arguments[0] : nullptr, ArgumentCount);
			}
			if (Builtin >= EBuiltinId::MakeMutex && Builtin <= EBuiltinId::SynchronizedFetchAdd)
			{
				return CallSynchronizationBuiltin(Builtin, ArgumentCount ? &Arguments[0] : nullptr, ArgumentCount);
			}
			if (Builtin >= EBuiltinId::TypedTaskBind && Builtin <= EBuiltinId::TaskArrayCancelAll)
			{
				return CallTypedTaskBuiltin(Builtin, ArgumentCount ? &Arguments[0] : nullptr, ArgumentCount);
			}
			if (Builtin >= EBuiltinId::ArrayReverse && Builtin <= EBuiltinId::RandomIndex)
			{
				return CallArrayAlgorithmBuiltin(Builtin, ArgumentCount ? &Arguments[0] : nullptr, ArgumentCount);
			}
			if (Builtin == EBuiltinId::ChannelSend || Builtin == EBuiltinId::ChannelTrySend || Builtin == EBuiltinId::ChannelSendFor || Builtin == EBuiltinId::ChannelRecv || Builtin == EBuiltinId::ChannelTryRecv || Builtin == EBuiltinId::ChannelRecvFor || Builtin == EBuiltinId::ChannelSetCapacity)
			{
				if (const auto* Channel = std::get_if<FChannelHandle>(&Arguments[0]); Channel && *Channel && (*Channel)->GetRole() != FChannel::ERole::Ordinary)
				{
					ReportError("generic channel operations cannot modify synchronization capabilities");
					return false;
				}
			}

			if (Arguments.size() == 1 && Numerics::IsValue(Arguments.front()))
			{
				FNumericOperationContext Context = GetNumericOperationContext();
				FNumericError NumericError;
				std::string_view Target;
				switch (Builtin)
				{
				case EBuiltinId::ToInt:
					{
						Target = "int";
						break;
					}
				case EBuiltinId::ToUnsigned:
					{
						Target = "unsigned int";
						break;
					}
				case EBuiltinId::ToInt64:
					{
						Target = "int64";
						break;
					}
				case EBuiltinId::ToUInt64:
					{
						Target = "uint64";
						break;
					}
				case EBuiltinId::ToInt8:
					{
						Target = "int8";
						break;
					}
				case EBuiltinId::ToUInt8:
					{
						Target = "uint8";
						break;
					}
				case EBuiltinId::ToInt16:
					{
						Target = "int16";
						break;
					}
				case EBuiltinId::ToUInt16:
					{
						Target = "uint16";
						break;
					}
				case EBuiltinId::ToFloat:
					{
						Target = "float";
						break;
					}
				case EBuiltinId::ToDouble:
					{
						Target = "double";
						break;
					}
				default:
					{
						break;
					}
				}
				if (!Target.empty())
				{
					FValue Converted;
					if (!Numerics::ConvertValue(Arguments.front(), Target, Converted, Context, NumericError))
					{
						ReportErrorId(NumericError.MessageId, {},
						    {NumericError.Reason ? NumericError.Reason : "",
						        std::to_string(NumericError.Offset)});
						return false;
					}
					Push(std::move(Converted));
					return true;
				}
				if (Builtin == EBuiltinId::ToString || Builtin == EBuiltinId::Print ||
				    Builtin == EBuiltinId::Eprint || Builtin == EBuiltinId::ConsoleWrite ||
				    Builtin == EBuiltinId::ConsoleError)
				{
					std::string Text;
					if (!Numerics::FormatValue(Arguments.front(), Text, Context, NumericError))
					{
						ReportErrorId(NumericError.MessageId, {},
						    {NumericError.Reason ? NumericError.Reason : "",
						        std::to_string(NumericError.Offset)});
						return false;
					}
					Arguments[0] = std::move(Text);
				}
			}
			switch (Builtin)
			{
#include "Internal/VmBuiltinsCoreAndMath.inl"
#include "Internal/VmBuiltinsIoStringsMisc.inl"
#include "Internal/VmBuiltinsConcurrency.inl"
#include "Internal/VmBuiltinsWeakAndReflection.inl"
			default:
				{
					ReportErrorId("diag.unknown_builtin");
					return false;
				}
			}
		};
		const auto Cleanup = [&]() -> bool
		{
			const bool HadError = bHasError;
			FScriptError Pending = std::move(Error), Failure;
			bHasError = false;
			Error = {};
			bool Ok = true;
			for (std::size_t I = Arguments.size(); I > 0; --I)
			{
				if (!ReleaseValue(Arguments[I - 1], {}))
				{
					VmDetail::RecordCleanupFailure(Ok, Failure, bHasError, Error);
				}
				Arguments[I - 1] = std::int32_t{0};
			}
			return VmDetail::FinishCleanup(Ok, HadError, std::move(Pending), std::move(Failure), bExitRequested, bHasError, Error);
		};
		bool Ok = false;
		try
		{
			Ok = Dispatch();
		}
		catch (...)
		{
			(void)Cleanup();
			throw;
		}
		return Cleanup() && Ok;
	}

	bool VeroScriptVm::IsBuiltinAllowed(
	    const EBuiltinId Builtin,
	    std::string_view& OutCapability) const
	{
		auto Requires = [&OutCapability](const bool bAllowed, const std::string_view Name)
		{
			if (!bAllowed)
			{
				OutCapability = Name;
				return false;
			}
			return true;
		};

		switch (Builtin)
		{
		case EBuiltinId::ReadFile:
		case EBuiltinId::ReadBytes:
			{
				return Requires(Capabilities.bAllowFileRead, "file read");
			}
		case EBuiltinId::Exists:
			{
				return Requires(Capabilities.bAllowFileRead, "file read");
			}
		case EBuiltinId::IsFile:
			{
				return Requires(Capabilities.bAllowFileRead, "file read");
			}
		case EBuiltinId::IsDirectory:
			{
				return Requires(Capabilities.bAllowFileRead, "file read");
			}
		case EBuiltinId::ListDir:
			{
				return Requires(Capabilities.bAllowFileRead, "file read");
			}
		case EBuiltinId::Cwd:
			{
				return Requires(Capabilities.bAllowFileRead, "file read");
			}
		case EBuiltinId::WriteFile:
		case EBuiltinId::WriteBytes:
			{
				return Requires(Capabilities.bAllowFileWrite, "file write");
			}
		case EBuiltinId::AppendFile:
		case EBuiltinId::AppendBytes:
			{
				return Requires(Capabilities.bAllowFileWrite, "file write");
			}
		case EBuiltinId::MkDir:
			{
				return Requires(Capabilities.bAllowFileWrite, "file write");
			}
		case EBuiltinId::DeleteFile:
			{
				return Requires(Capabilities.bAllowFileDelete, "file delete");
			}
		case EBuiltinId::RemoveDir:
			{
				return Requires(Capabilities.bAllowFileDelete, "file delete");
			}
		case EBuiltinId::GetEnv:
		case EBuiltinId::TryGetEnv:
			{
				return Requires(Capabilities.bAllowEnvironmentRead, "environment read");
			}
		case EBuiltinId::SetEnv:
		case EBuiltinId::UnsetEnv:
			{
				return Requires(Capabilities.bAllowEnvironmentWrite, "environment write");
			}
		case EBuiltinId::ChDir:
			{
				return Requires(Capabilities.bAllowEnvironmentWrite, "environment write") && Requires(Capabilities.bAllowProcessDirectoryChange, "process directory change");
			}
		case EBuiltinId::Print:
			{
				return Requires(Capabilities.bAllowConsoleOutput, "console output");
			}
		case EBuiltinId::Eprint:
			{
				return Requires(Capabilities.bAllowConsoleOutput, "console output");
			}
		case EBuiltinId::ConsoleWrite:
			{
				return Requires(Capabilities.bAllowConsoleOutput, "console output");
			}
		case EBuiltinId::ConsoleError:
			{
				return Requires(Capabilities.bAllowConsoleOutput, "console output");
			}
		case EBuiltinId::ConsoleFlush:
			{
				return Requires(Capabilities.bAllowConsoleOutput, "console output");
			}
		case EBuiltinId::ConsoleSetColor:
		case EBuiltinId::ConsoleResetStyle:
		case EBuiltinId::ConsoleClearLine:
		case EBuiltinId::ConsoleMoveCursor:
		case EBuiltinId::ConsoleSetCursorVisible:
		case EBuiltinId::ConsoleClear:
			{
				return Requires(Capabilities.bAllowConsoleOutput, "console output");
			}
		case EBuiltinId::ReadLine:
		case EBuiltinId::TryReadLine:
		case EBuiltinId::TryReadToken:
			{
				return Requires(Capabilities.bAllowConsoleInput && !ExecutionCleanup, "console input");
			}
		case EBuiltinId::ReadToken:
			{
				return Requires(Capabilities.bAllowConsoleInput && !ExecutionCleanup, "console input");
			}
		case EBuiltinId::ReadString:
			{
				return Requires(Capabilities.bAllowConsoleInput && !ExecutionCleanup, "console input");
			}
		case EBuiltinId::ReadInt:
			{
				return Requires(Capabilities.bAllowConsoleInput && !ExecutionCleanup, "console input");
			}
		case EBuiltinId::ReadDouble:
			{
				return Requires(Capabilities.bAllowConsoleInput && !ExecutionCleanup, "console input");
			}
		case EBuiltinId::ReadBool:
			{
				return Requires(Capabilities.bAllowConsoleInput && !ExecutionCleanup, "console input");
			}
		case EBuiltinId::Spawn:
			{
				return Requires(Capabilities.bAllowTaskSpawn && !ExecutionCleanup, "task spawn");
			}
		case EBuiltinId::SpawnResult:
			{
				return Requires(Capabilities.bAllowTaskSpawn && !ExecutionCleanup, "task spawn");
			}
		case EBuiltinId::SpawnCallable:
			{
				return Requires(Capabilities.bAllowTaskSpawn && !ExecutionCleanup, "task spawn");
			}
		case EBuiltinId::SpawnCallableResult:
			{
				return Requires(Capabilities.bAllowTaskSpawn && !ExecutionCleanup, "task spawn");
			}
		default:
			{
				return true;
			}
		}
	}

	bool VeroScriptVm::EvalBorrowedStringBuiltin(
	    const EBuiltinId Builtin,
	    const std::string& Text,
	    const FValue* const Arg1,
	    const FValue* const Arg2,
	    FValue& OutResult)
	{
		switch (Builtin)
		{
		case EBuiltinId::Substr:
			{
				if (!Arg1 || !Arg2 || !Runtime::IsIntegerValue(*Arg1) || !Runtime::IsIntegerValue(*Arg2))
				{
					ReportError("__substr expects (string, int64, int64)");
					return false;
				}
				std::size_t Start = 0;
				std::int64_t Count = 0;
				if (!Runtime::TryGetSizeValue(*Arg1, Start) || !Runtime::TryGetInteger64(*Arg2, Count) || Count < 0 || Start > Text.size())
				{
					ReportError("substr start/count out of range");
					return false;
				}
				const std::size_t MaxCount = Text.size() - Start;
				const std::uint64_t RequestedCount = static_cast<std::uint64_t>(Count);
				const std::size_t UseCount = RequestedCount < MaxCount
				    ? static_cast<std::size_t>(RequestedCount)
				    : MaxCount;
				const StandardLibrary::FServiceContext Context{StandardLibraryLimits, GetMemoryWork()};
				if (!ReportStandardLibraryResult(Context.CheckText(Text.size()))) return false;
				std::string Result;
				if (!ReportStandardLibraryResult(StandardLibrary::Repeat(std::string_view(Text).substr(Start, UseCount), 1, Result, Context))) return false;
				OutResult = std::move(Result);
				return true;
			}
		case EBuiltinId::Find:
		case EBuiltinId::StringLastFind:
			{
				const auto* Needle = Arg1 ? std::get_if<std::string>(Arg1) : nullptr;
				if (!Needle)
				{
					ReportError(Builtin == EBuiltinId::Find ? "__find expects two string arguments" : "__string_last_find expects two string arguments");
					return false;
				}
				std::int64_t Position = -1;
				const StandardLibrary::FServiceContext Context{StandardLibraryLimits, GetMemoryWork()};
				const auto Result = Builtin == EBuiltinId::Find
				    ? StandardLibrary::FirstFind(Text, *Needle, Position, Context)
				    : StandardLibrary::LastFind(Text, *Needle, Position, Context);
				if (!ReportStandardLibraryResult(Result)) return false;
				OutResult = Position;
				return true;
			}
		case EBuiltinId::StringStartsWith:
		case EBuiltinId::StringEndsWith:
			{
				const auto* Part = Arg1 ? std::get_if<std::string>(Arg1) : nullptr;
				if (!Part)
				{
					ReportError(Builtin == EBuiltinId::StringStartsWith ? "__string_starts_with expects two string arguments" : "__string_ends_with expects two string arguments");
					return false;
				}
				bool Matches = false;
				const StandardLibrary::FServiceContext Context{StandardLibraryLimits, GetMemoryWork()};
				const auto Result = Builtin == EBuiltinId::StringStartsWith
				    ? StandardLibrary::StartsWith(Text, *Part, Matches, Context)
				    : StandardLibrary::EndsWith(Text, *Part, Matches, Context);
				if (!ReportStandardLibraryResult(Result)) return false;
				OutResult = Matches;
				return true;
			}
		case EBuiltinId::CharCode:
			{
				if (!Arg1 || !Runtime::IsIntegerValue(*Arg1))
				{
					ReportError("__char_code expects (string, int64)");
					return false;
				}
				std::size_t Index = 0;
				if (!Runtime::TryGetSizeValue(*Arg1, Index) || Index >= Text.size())
				{
					ReportError("char index out of range");
					return false;
				}
				OutResult = static_cast<std::int32_t>(static_cast<unsigned char>(Text[Index]));
				return true;
			}
		default:
			return false;
		}
	}
}
