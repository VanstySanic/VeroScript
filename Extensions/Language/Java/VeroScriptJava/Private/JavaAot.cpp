// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"
#include "VeroScriptJava.h"

#include <filesystem>
#include <unordered_map>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

using namespace VeroScript::Java;

namespace
{
	using FFactory = vs_interop_status(VS_INTEROP_CALL*)(vs_interop_aot_program**, vs_interop_buffer**);
	FFactory LoadFactory(const std::string& Path)
	{
		// A session can retain a program after the Java service closes. Never unload
		// its machine code while such Core owners may still exist. Canonical paths
		// deduplicate loads; the OS releases these module references at process exit.
		static std::mutex Mutex;
		static std::unordered_map<std::filesystem::path, FFactory> Factories;
		#if defined(_WIN32) && defined(__cpp_char8_t)
		const auto Input = std::filesystem::path(std::u8string(Path.begin(), Path.end()));
		#elif defined(_WIN32)
		const auto Input = std::filesystem::u8path(Path.begin(), Path.end());
		#else
		const auto Input = std::filesystem::path(Path);
		#endif
		const auto Physical = std::filesystem::canonical(Input);
		std::lock_guard<std::mutex> Lock(Mutex);
		if (const auto Found = Factories.find(Physical); Found != Factories.end()) return Found->second;
		#if defined(_WIN32)
		auto Library = LoadLibraryExW(Physical.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
		if (!Library) throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Cannot load Java AOT library (Windows error " + std::to_string(GetLastError()) + "): " + Path);
		auto Factory = reinterpret_cast<FFactory>(GetProcAddress(Library, "VeroScriptJavaAotCreate"));
		if (!Factory)
		{
			FreeLibrary(Library);
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Java AOT factory is missing: " + Path);
		}
		#else
		auto* Library = dlopen(Physical.c_str(), RTLD_NOW | RTLD_LOCAL);
		if (!Library) throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, std::string("Cannot load Java AOT library: ") + dlerror());
		auto Factory = reinterpret_cast<FFactory>(dlsym(Library, "VeroScriptJavaAotCreate"));
		if (!Factory)
		{
			dlclose(Library);
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Java AOT factory is missing: " + Path);
		}
		#endif
		try
		{
			Factories.emplace(Physical, Factory);
		}
		catch (...)
		{
			#if defined(_WIN32)
			FreeLibrary(Library);
			#else
			dlclose(Library);
			#endif
			throw;
		}
		return Factory;
	}
}

JAVA_RESULT(jobject, aotLoad, (JNIEnv* Env, jclass, jstring Path),
	auto Factory = LoadFactory(ReadText(Env, Path));
	vs_interop_aot_program* Program = nullptr;
	vs_interop_buffer* Error = nullptr;
	const auto Status = Factory(&Program, &Error);
	std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> ErrorOwner(Error, vs_interop_buffer_destroy);
	std::unique_ptr<vs_interop_aot_program, decltype(&vs_interop_aot_program_release)> ProgramOwner(Program, vs_interop_aot_program_release);
	if (Status != VS_INTEROP_STATUS_OK && Error)
	{
		const auto Message = vs_interop_buffer_view(Error);
		throw FError(Status, std::string(reinterpret_cast<const char*>(Message.data), static_cast<std::size_t>(Message.size)));
	}
	Check(Status);
	if (!Program) throw FError(VS_INTEROP_STATUS_ENGINE_ERROR, "Java AOT factory returned an empty program");
	return veroscript_java_retain_service(Env, 1, Program);
)
