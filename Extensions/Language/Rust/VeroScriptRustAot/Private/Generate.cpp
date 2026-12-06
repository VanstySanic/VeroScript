// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include <VeroScriptCppCoreAot.h>
#include <VeroScriptPath.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>

#if defined(_WIN32)
int wmain(int argc, wchar_t** argv)
#else
int main(int argc, char** argv)
#endif
{
	namespace fs = std::filesystem;
	using VeroScript::PathUtil::ToUtf8;
	if (argc != 5 && argc != 6)
	{
		std::cerr << "usage: VeroScriptRustCoreAotGenerate <source> <target> <directory> <factory> [--require-native]\n";
		return 2;
	}
	try
	{
		VeroScript::FCoreAotOptions options;
		options.Target = ToUtf8(fs::path(argv[2]));
		options.FactoryName = ToUtf8(fs::path(argv[4]));
		if (argc == 6)
		{
			if (ToUtf8(fs::path(argv[5])) != "--require-native") return 2;
			options.bRequireAllNative = true;
		}

		const auto inputPath = fs::absolute(argv[1]);
		if (fs::file_size(inputPath) > 16 * 1024 * 1024)
		{
			throw std::runtime_error("Core AOT input exceeds 16 MiB");
		}
		std::ifstream input(inputPath, std::ios::binary);
		if (!input)
		{
			throw std::runtime_error("cannot open Core AOT input");
		}
		const std::string source(std::istreambuf_iterator<char>(input), {});
		if (input.bad())
		{
			throw std::runtime_error("cannot read Core AOT input");
		}

		VeroScript::FCoreAotSourceBundle bundle;
		std::string error;
		if (!VeroScript::CompileSourceToCoreAot(source, ToUtf8(inputPath), {}, options, bundle, error))
		{
			std::cerr << error << '\n';
			return 1;
		}
		const auto output = fs::path(argv[3]);
		const auto write = [&](const char* name, const auto& data) {
			std::ofstream file(output / name, std::ios::binary | std::ios::trunc);
			file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
			file.close();
			if (!file)
			{
				throw std::runtime_error(std::string("cannot write ") + name);
			}
		};
		write("generated.cpp", bundle.Source);
		write("program.vsbc", bundle.Bytecode);
		write("program.vsapp", bundle.Application);
		write("aot.json", bundle.ManifestJson);
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
