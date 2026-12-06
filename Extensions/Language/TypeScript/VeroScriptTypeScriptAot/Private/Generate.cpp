// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "TypeScriptEmitter.h"

#include <VeroScriptCompile.h>
#include <VeroScriptPath.h>
#include <VeroScriptProgramPreparation.h>

#include <exception>
#include <filesystem>
#include <iostream>

#if defined(_WIN32)
int wmain(int argc, wchar_t** argv)
#else
int main(int argc, char** argv)
#endif
{
	if (argc != 2)
	{
		std::cerr << "usage: VeroScriptTypeScriptAot <script.vs>\n";
		return 2;
	}
	try
	{
		const auto Path = VeroScript::PathUtil::ToUtf8(std::filesystem::absolute(argv[1]));
		const auto Result = VeroScript::VeroScriptCompile::CompileFile(Path);
		if (!Result.bSuccess || !Result.PreparedProgram)
		{
			for (const auto& Diagnostic : Result.Diagnostics)
			{
				std::cerr << Diagnostic.Location.FileLabel << ':' << Diagnostic.Location.Line << ':'
					    << Diagnostic.Location.Column << ": " << Diagnostic.Message << '\n';
			}
			if (Result.Diagnostics.empty())
			{
				std::cerr << Result.Error.Message << '\n';
			}
			return 1;
		}
		const auto Code = EmitTypeScript(Result.PreparedProgram->GetProgram());
		std::cout << Code;
		return std::cout ? 0 : 1;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
