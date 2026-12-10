// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"

namespace VeroScript::Java
{
	vs_interop_string_view FDescriptors::Save(std::string Value)
	{
		Strings.push_back(std::move(Value));
		return View(Strings.back());
	}
	vs_interop_string_view FDescriptors::String(jobject Value, const char *Name)
	{
		return Save(VeroScript::Java::String(Env, Value, Name));
	}
	vs_interop_string_list FDescriptors::StringArray(jobjectArray Array)
	{
		if (!Array)
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Missing string list");
		}
		auto Size = Env->GetArrayLength(Array);
		auto &Storage = StringArrays.emplace_back();
		Storage.reserve(static_cast<size_t>(Size));
		for (jsize Index = 0; Index < Size; ++Index)
		{
			FLocal Item(Env, Env->GetObjectArrayElement(Array, Index));
			CheckJvm(Env);
			Storage.push_back(Save(ReadText(Env, static_cast<jstring>(Item.Value))));
		}
		return {Storage.data(), static_cast<uint64_t>(Storage.size())};
	}
	vs_interop_string_list FDescriptors::StringList(jobject List)
	{
		FLocal Array(Env, Items(Env, List));
		return StringArray(static_cast<jobjectArray>(Array.Value));
	}
	vs_interop_native_type_desc FDescriptors::Type(jobject Input, unsigned Depth)
	{
		if (Depth > 64)
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Native type nesting exceeds 64");
		}
		vs_interop_native_type_desc Result{};
		Result.struct_size = sizeof(Result);
		Result.type = static_cast<uint32_t>(Int(Env, Input, "kind"));
		Result.name = String(Input, "name");
		FLocal Arguments(Env, Object(Env, Input, "arguments", "()Ljava/util/List;"));
		FLocal Array(Env, Items(Env, Arguments.Value));
		auto ItemsArray = static_cast<jobjectArray>(Array.Value);
		auto Size = Env->GetArrayLength(ItemsArray);
		auto &Storage = Types.emplace_back();
		Storage.reserve(static_cast<size_t>(Size));
		for (jsize Index = 0; Index < Size; ++Index)
		{
			FLocal Item(Env, Env->GetObjectArrayElement(ItemsArray, Index));
			CheckJvm(Env);
			Storage.push_back(Type(Item.Value, Depth + 1));
		}
		Result.type_arguments = Storage.data();
		Result.type_argument_count = Storage.size();
		return Result;
	}
	vs_interop_annotation_list FDescriptors::AnnotationList(jobject List)
	{
		FLocal Array(Env, Items(Env, List));
		auto ItemsArray = static_cast<jobjectArray>(Array.Value);
		auto Size = Env->GetArrayLength(ItemsArray);
		auto &Storage = Annotations.emplace_back();
		Storage.reserve(static_cast<size_t>(Size));
		for (jsize Index = 0; Index < Size; ++Index)
		{
			FLocal Item(Env, Env->GetObjectArrayElement(ItemsArray, Index));
			CheckJvm(Env);
			vs_interop_annotation Annotation{};
			Annotation.struct_size = sizeof(Annotation);
			Annotation.name = String(Item.Value, "name");
			FLocal Args(Env, Object(Env, Item.Value, "arguments", "()Ljava/util/List;"));
			FLocal ArgArray(Env, Items(Env, Args.Value));
			auto Arguments = static_cast<jobjectArray>(ArgArray.Value);
			const auto ArgumentCount = Env->GetArrayLength(Arguments);
			auto &ArgumentStorage = AnnotationArguments.emplace_back();
			ArgumentStorage.reserve(static_cast<size_t>(ArgumentCount));
			for (jsize ArgumentIndex = 0; ArgumentIndex < ArgumentCount; ++ArgumentIndex)
			{
				FLocal Argument(Env, Env->GetObjectArrayElement(Arguments, ArgumentIndex));
				CheckJvm(Env);
				vs_interop_annotation_argument NativeArgument{};
				NativeArgument.name = String(Argument.Value, "name");
				NativeArgument.value = String(Argument.Value, "value");
				NativeArgument.has_value = Boolean(Env, Argument.Value, "hasValue");
				ArgumentStorage.push_back(NativeArgument);
			}
			Annotation.arguments = ArgumentStorage.data();
			Annotation.argument_count = ArgumentStorage.size();
			Storage.push_back(Annotation);
		}
		return {Storage.data(), static_cast<uint64_t>(Storage.size())};
	}
	void FDescriptors::Params(jobject List, const vs_interop_native_param_desc *&OutParams, uint64_t &OutCount,
		vs_interop_string_list &Names, vs_interop_string_list &Documentation,
		const vs_interop_annotation_list *&OutAnnotations, uint64_t &AnnotationCount)
	{
		FLocal Array(Env, Items(Env, List));
		auto ItemsArray = static_cast<jobjectArray>(Array.Value);
		auto Size = Env->GetArrayLength(ItemsArray);
		auto &Storage = Parameters.emplace_back();
		Storage.reserve(static_cast<size_t>(Size));
		auto &NameStorage = StringArrays.emplace_back();
		NameStorage.reserve(static_cast<size_t>(Size));
		auto &DocStorage = StringArrays.emplace_back();
		DocStorage.reserve(static_cast<size_t>(Size));
		auto &AnnotationStorage = AnnotationLists.emplace_back();
		AnnotationStorage.reserve(static_cast<size_t>(Size));
		for (jsize Index = 0; Index < Size; ++Index)
		{
			FLocal Item(Env, Env->GetObjectArrayElement(ItemsArray, Index));
			CheckJvm(Env);
			FLocal NativeType(Env, Object(Env, Item.Value, "type", "()Lorg/veroscript/NativeType;"));
			vs_interop_native_param_desc Parameter{};
			Parameter.struct_size = sizeof(Parameter);
			Parameter.type = Type(NativeType.Value);
			Parameter.flags = static_cast<uint32_t>(Int(Env, Item.Value, "flags"));
			Storage.push_back(Parameter);
			NameStorage.push_back(String(Item.Value, "name"));
			DocStorage.push_back(String(Item.Value, "documentation"));
			FLocal AnnotationInput(Env, Object(Env, Item.Value, "annotations", "()Ljava/util/List;"));
			AnnotationStorage.push_back(AnnotationList(AnnotationInput.Value));
		}
		OutParams = Storage.data();
		OutCount = Storage.size();
		Names = {NameStorage.data(), static_cast<uint64_t>(NameStorage.size())};
		Documentation = {DocStorage.data(), static_cast<uint64_t>(DocStorage.size())};
		OutAnnotations = AnnotationStorage.data();
		AnnotationCount = AnnotationStorage.size();
	}
	vs_interop_host_type_desc FDescriptors::HostType(jobject Input)
	{
		vs_interop_host_type_desc Result{};
		Result.struct_size = sizeof(Result);
		Result.name = String(Input, "name");
		Result.kind = static_cast<uint32_t>(Int(Env, Input, "kind"));
		Result.documentation = String(Input, "documentation");
		FLocal AnnotationInput(Env, Object(Env, Input, "annotations", "()Ljava/util/List;"));
		Result.annotations = AnnotationList(AnnotationInput.Value);
		Result.inheritable = Boolean(Env, Input, "inheritable");
		Result.scoped_enum = Boolean(Env, Input, "scopedEnum");
		Result.enum_underlying_type_name = String(Input, "enumStorage");
		return Result;
	}
	vs_interop_host_function_desc FDescriptors::Function(jobject Input)
	{
		vs_interop_host_function_desc Result{};
		Result.struct_size = sizeof(Result);
		Result.name = String(Input, "name");
		Result.documentation = String(Input, "documentation");
		Result.return_documentation = String(Input, "returnDocumentation");
		FLocal ReturnType(Env, Object(Env, Input, "returnType", "()Lorg/veroscript/NativeType;"));
		Result.return_type = Type(ReturnType.Value);
		FLocal ParamsInput(Env, Object(Env, Input, "parameters", "()Ljava/util/List;"));
		Params(ParamsInput.Value, Result.parameters, Result.parameter_count, Result.parameter_names,
			Result.parameter_documentation, Result.parameter_annotations, Result.parameter_annotation_count);
		FLocal Callback(Env, Object(Env, Input, "callback", "()Lorg/veroscript/Bindings$NativeFunction;"));
		Result.callback = NativeCallback;
		Result.user_data = Session->Add(Env, Callback.Value);
		FLocal AnnotationInput(Env, Object(Env, Input, "annotations", "()Ljava/util/List;"));
		Result.annotations = AnnotationList(AnnotationInput.Value);
		FLocal TypeParams(Env, Object(Env, Input, "typeParameters", "()Ljava/util/List;"));
		Result.type_parameters = StringList(TypeParams.Value);
		Result.script_return_type_name = String(Input, "scriptReturnType");
		Result.is_generic_host_object_cast = Boolean(Env, Input, "genericHostObjectCast");
		return Result;
	}
	vs_interop_host_member_desc FDescriptors::Member(jobject Input)
	{
		vs_interop_host_member_desc Result{};
		Result.struct_size = sizeof(Result);
		Result.kind = static_cast<uint32_t>(Int(Env, Input, "kind"));
		Result.name = String(Input, "name");
		Result.documentation = String(Input, "documentation");
		Result.return_documentation = String(Input, "returnDocumentation");
		Result.enum_value = Long(Env, Input, "enumValue");
		FLocal ReturnType(Env, Object(Env, Input, "returnType", "()Lorg/veroscript/NativeType;"));
		Result.return_type = Type(ReturnType.Value);
		FLocal ParamsInput(Env, Object(Env, Input, "parameters", "()Ljava/util/List;"));
		Params(ParamsInput.Value, Result.parameters, Result.parameter_count, Result.parameter_names,
			Result.parameter_documentation, Result.parameter_annotations, Result.parameter_annotation_count);
		FLocal Callback(Env, Object(Env, Input, "callback", "()Lorg/veroscript/Bindings$NativeFunction;"));
		if (Callback.Value)
		{
			Result.callback = NativeCallback;
			Result.user_data = Session->Add(Env, Callback.Value);
		}
		FLocal AnnotationInput(Env, Object(Env, Input, "annotations", "()Ljava/util/List;"));
		Result.annotations = AnnotationList(AnnotationInput.Value);
		Result.is_operator = Boolean(Env, Input, "operator");
		Result.is_const_method = Boolean(Env, Input, "constMethod");
		Result.mutable_this = Boolean(Env, Input, "mutableThis");
		return Result;
	}
	vs_interop_host_type_protocol FDescriptors::Protocol(jobject Input)
	{
		Session->PendingProtocols.reserve(Session->PendingProtocols.size() + 4);
		vs_interop_host_type_protocol Result{};
		Result.struct_size = sizeof(Result);
		const auto Read = [&](const char *Name, vs_interop_native_callback &Function, void *&Data)
		{
			FLocal Callback(Env, Object(Env, Input, Name, "()Lorg/veroscript/Bindings$NativeFunction;"));
			if (!Callback.Value) return;
			auto *Owner = Session->Add(Env, Callback.Value);
			Function = NativeCallback;
			Data = Owner;
		};
		Read("cloneValue", Result.clone_callback, Result.clone_user_data);
		Read("equalsValue", Result.equals_callback, Result.equals_user_data);
		Read("hashValue", Result.hash_callback, Result.hash_user_data);
		Read("subclassFactory", Result.subclass_factory_callback, Result.subclass_factory_user_data);
		return Result;
	}
} // namespace VeroScript::Java
