// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"

using namespace VeroScript::Java;

JAVA_RESULT(jobjectArray, sessionDiagnostics, (JNIEnv* Env, jclass, jlong Raw),
	auto *Session = VeroScript::Java::Session(Raw).Session;
	const auto Count = vs_interop_session_diagnostic_count(Session);
	FLocal Type(Env, Env->FindClass("org/veroscript/Diagnostic"));
	CheckJvm(Env);
	auto Constructor = Env->GetMethodID(static_cast<jclass>(Type.Value), "<init>",
		"(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;JJILjava/util/List;)V");
	CheckJvm(Env);
	FLocal MapType(Env, Env->FindClass("java/util/ArrayList"));
	CheckJvm(Env);
	auto MapConstructor = Env->GetMethodID(static_cast<jclass>(MapType.Value), "<init>", "()V");
	CheckJvm(Env);
	auto Put = Env->GetMethodID(static_cast<jclass>(MapType.Value), "add", "(Ljava/lang/Object;)Z");
	CheckJvm(Env);
	auto Output = Env->NewObjectArray(ArraySize(Count), static_cast<jclass>(Type.Value), nullptr);
	CheckJvm(Env);
	for (uint64_t Index = 0; Index < Count; ++Index)
	{
		vs_interop_diagnostic Diagnostic{};
		Diagnostic.struct_size = sizeof(Diagnostic);
		Check(vs_interop_session_get_diagnostic(Session, Index, &Diagnostic), Session);
		uint32_t Severity = 0;
		Check(vs_interop_session_get_diagnostic_severity(Session, Index, &Severity), Session);
		uint64_t ArgumentCount = 0;
		Check(vs_interop_session_diagnostic_argument_count(Session, Index, &ArgumentCount), Session);
		FLocal Arguments(Env, Env->NewObject(static_cast<jclass>(MapType.Value), MapConstructor));
		CheckJvm(Env);
		for (uint64_t ArgumentIndex = 0; ArgumentIndex < ArgumentCount; ++ArgumentIndex)
		{
			vs_interop_string_view Value{};
			Check(vs_interop_session_get_diagnostic_argument(Session, Index, ArgumentIndex, &Value), Session);
			FLocal ValueText(Env, Text(Env, Value));
			Env->CallBooleanMethod(Arguments.Value, Put, ValueText.Value);
			CheckJvm(Env);
		}
		FLocal Message(Env, Text(Env, Diagnostic.message)), MessageId(Env, Text(Env, Diagnostic.message_id)),
			File(Env, Text(Env, Diagnostic.file_label));
		FLocal Item(Env, Env->NewObject(static_cast<jclass>(Type.Value), Constructor, Message.Value, MessageId.Value,
							 File.Value, static_cast<jlong>(Diagnostic.line), static_cast<jlong>(Diagnostic.column),
							 static_cast<jint>(Severity), Arguments.Value));
		CheckJvm(Env);
		Env->SetObjectArrayElement(Output, static_cast<jsize>(Index), Item.Value);
		CheckJvm(Env);
	}
	return Output;
)

JAVA_VOID(sessionCompileOptions, (JNIEnv* Env, jclass, jlong Raw, jobject Input),
	auto &State = Session(Raw);
	if (!Input)
	{
		Check(vs_interop_session_set_script_compile_options(State.Session, nullptr), State.Session);
		return;
	}
	FDescriptors Pool(Env, &State);
	vs_interop_script_compile_options Options{};
	Options.struct_size = sizeof(Options);
	Options.allow_source_imports = Boolean(Env, Input, "allowSourceImports");
	Options.max_instructions = Nonnegative(Long(Env, Input, "maxInstructions"));
	Options.timeout_milliseconds = Nonnegative(Long(Env, Input, "timeoutMilliseconds"));
	FLocal Allowed(Env, Object(Env, Input, "allowedRoots", "()Ljava/util/List;"));
	auto AllowedRoots = Pool.StringList(Allowed.Value);
	Options.allowed_roots = AllowedRoots.values;
	Options.allowed_root_count = AllowedRoots.count;
	FLocal RootList(Env, Object(Env, Input, "roots", "()Ljava/util/List;"));
	FLocal RootItems(Env, Items(Env, RootList.Value));
	auto Roots = static_cast<jobjectArray>(RootItems.Value);
	const auto RootCount = Env->GetArrayLength(Roots);
	std::vector<vs_interop_compile_extension_root> NativeRoots;
	NativeRoots.reserve(static_cast<size_t>(RootCount));
	for (jsize Index = 0; Index < RootCount; ++Index)
	{
		FLocal Item(Env, Env->GetObjectArrayElement(Roots, Index));
		CheckJvm(Env);
		NativeRoots.push_back({Pool.String(Item.Value, "path"), Pool.String(Item.Value, "registrationEntry")});
	}
	Options.roots = NativeRoots.data();
	Options.root_count = NativeRoots.size();
	FLocal Configuration(Env, Object(Env, Input, "configuration", "()Ljava/util/Map;"));
	FLocal Entries(Env, Object(Env, Configuration.Value, "entrySet", "()Ljava/util/Set;"));
	FLocal EntryItems(Env, Items(Env, Entries.Value));
	auto Config = static_cast<jobjectArray>(EntryItems.Value);
	const auto ConfigCount = Env->GetArrayLength(Config);
	std::vector<vs_interop_compile_configuration> NativeConfig;
	NativeConfig.reserve(static_cast<size_t>(ConfigCount));
	for (jsize Index = 0; Index < ConfigCount; ++Index)
	{
		FLocal Entry(Env, Env->GetObjectArrayElement(Config, Index));
		CheckJvm(Env);
		FLocal Key(Env, Object(Env, Entry.Value, "getKey", "()Ljava/lang/Object;"));
		FLocal Value(Env, Object(Env, Entry.Value, "getValue", "()Ljava/lang/Object;"));
		NativeConfig.push_back({Pool.Save(ReadText(Env, static_cast<jstring>(Key.Value))),
			Pool.Save(ReadText(Env, static_cast<jstring>(Value.Value)))});
	}
	Options.configuration = NativeConfig.data();
	Options.configuration_count = NativeConfig.size();
	Check(vs_interop_session_set_script_compile_options(State.Session, &Options), State.Session);
)

