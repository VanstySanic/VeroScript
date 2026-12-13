// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptLexer.h"
#include "VeroScriptParser.h"
#include "VeroScriptVm.h"

#include "VeroScriptAst.h"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

namespace
{
	bool Expect(const bool Condition, const char* Message)
	{
		if (!Condition)
		{
			std::cerr << "FAIL: " << Message << '\n';
		}
		return Condition;
	}

	bool Run(
		const std::string& Source,
		std::string& OutOutput,
		std::string* OutError = nullptr)
	{
		VeroScript::VeroScriptLexer Lexer(Source, "ft.vs");
		const std::vector<VeroScript::FToken>& Tokens = Lexer.Tokenize();
		if (Lexer.HasError())
		{
			if (OutError)
			{
				*OutError = "lex";
			}
			return false;
		}
		VeroScript::VeroScriptParser Parser(Tokens, "ft.vs");
		std::unique_ptr<VeroScript::FProgram> Program = Parser.ParseProgram();
		if (!Program || Parser.HasError())
		{
			if (OutError)
			{
				*OutError = Parser.GetError().Message;
			}
			return false;
		}
		VeroScript::VeroScriptCompiler Compiler;
		std::unique_ptr<VeroScript::FBytecodeModule> Module = Compiler.Compile(*Program);
		if (!Module || Compiler.HasError())
		{
			if (OutError)
			{
				*OutError = Compiler.GetError().Message;
			}
			return false;
		}
		std::ostringstream Output;
		std::istringstream In;
		std::ostringstream Errors;
		VeroScript::VeroScriptVm Vm(Output, In, Errors);
		VeroScript::Test::Configure(Vm);
		if (!Vm.Execute(*Module, VeroScript::ERunMode::Script))
		{
			if (OutError)
			{
				*OutError = Vm.GetError().Message;
			}
			return false;
		}
		OutOutput = Output.str();
		return true;
	}

	bool CompileFails(const std::string& Source, std::string* OutError = nullptr)
	{
		VeroScript::VeroScriptLexer Lexer(Source, "ft.vs");
		const std::vector<VeroScript::FToken>& Tokens = Lexer.Tokenize();
		if (Lexer.HasError())
		{
			return true;
		}
		VeroScript::VeroScriptParser Parser(Tokens, "ft.vs");
		std::unique_ptr<VeroScript::FProgram> Program = Parser.ParseProgram();
		if (!Program || Parser.HasError())
		{
			if (OutError)
			{
				*OutError = Parser.GetError().Message;
			}
			return true;
		}
		VeroScript::VeroScriptCompiler Compiler;
		std::unique_ptr<VeroScript::FBytecodeModule> Module = Compiler.Compile(*Program);
		if (!Module || Compiler.HasError())
		{
			if (OutError)
			{
				*OutError = Compiler.GetError().Message;
			}
			return true;
		}
		return false;
	}
}

int main()
{
	std::string Output;
	std::string Error;

	if (!Expect(
			Run(
				"void main() {\n"
				"    int x = 1;\n"
				"    switch (x) {\n"
				"    case 1:\n"
				"        print(\"a\");\n"
				"        fallthrough;\n"
				"    case 2:\n"
				"        print(\"b\");\n"
				"    }\n"
				"}\n",
				Output,
					&Error),
			"basic fallthrough should run"))
	{
		std::cerr << Error << '\n';
		return EXIT_FAILURE;
	}
	if (!Expect(Output == "a\nb\n", "basic fallthrough output"))
	{
		std::cerr << "got: [" << Output << "]\n";
		return EXIT_FAILURE;
	}

	if (!Expect(
			Run(
				"void main() {\n"
				"    int x = 2;\n"
				"    switch (x) {\n"
				"    case 1:\n"
				"        print(\"a\");\n"
				"        fallthrough;\n"
				"    case 2:\n"
				"        print(\"b\");\n"
				"    }\n"
				"}\n",
				Output,
					&Error),
			"match later case without prior fallthrough"))
	{
		std::cerr << Error << '\n';
		return EXIT_FAILURE;
	}
	if (!Expect(Output == "b\n", "later case only output"))
	{
		std::cerr << "got: [" << Output << "]\n";
		return EXIT_FAILURE;
	}

	if (!Expect(
			Run(
				"void main() {\n"
				"    int x = 1;\n"
				"    switch (x) {\n"
				"    case 1:\n"
				"        print(\"one\");\n"
				"        fallthrough;\n"
				"    default:\n"
				"        print(\"def\");\n"
				"    }\n"
				"}\n",
				Output,
					&Error),
			"fallthrough into default"))
	{
		std::cerr << Error << '\n';
		return EXIT_FAILURE;
	}
	if (!Expect(Output == "one\ndef\n", "fallthrough into default output"))
	{
		std::cerr << "got: [" << Output << "]\n";
		return EXIT_FAILURE;
	}

	if (!Expect(
			Run(
				"void main() {\n"
				"    int x = 1;\n"
				"    switch (x) {\n"
				"    case 1:\n"
				"        print(\"a\");\n"
				"    case 2:\n"
				"        print(\"b\");\n"
				"    }\n"
				"}\n",
				Output,
					&Error),
			"no implicit fallthrough"))
	{
		std::cerr << Error << '\n';
		return EXIT_FAILURE;
	}
	if (!Expect(Output == "a\n", "no implicit fallthrough output"))
	{
		std::cerr << "got: [" << Output << "]\n";
		return EXIT_FAILURE;
	}

	if (!Expect(
			CompileFails(
				"void main() {\n"
				"    switch (1) {\n"
				"    case 1:\n"
				"        fallthrough;\n"
				"    }\n"
				"}\n",
					&Error),
			"last-case fallthrough should fail"))
	{
		return EXIT_FAILURE;
	}

	if (!Expect(
			CompileFails(
				"void main() {\n"
				"    switch (1) {\n"
				"    case 1:\n"
				"        if (true) { fallthrough; }\n"
				"        print(1);\n"
				"    case 2:\n"
				"        break;\n"
				"    }\n"
				"}\n",
					&Error),
			"nested fallthrough should fail"))
	{
		return EXIT_FAILURE;
	}

	if (!Expect(
			CompileFails(
				"void main() {\n"
				"    switch (1) {\n"
				"    case 1:\n"
				"        break;\n"
				"        fallthrough;\n"
				"    case 2:\n"
				"        break;\n"
				"    }\n"
				"}\n",
					&Error),
			"unreachable fallthrough should fail"))
	{
		return EXIT_FAILURE;
	}

	if (!Expect(
			CompileFails(
				"void main() { fallthrough; }\n",
					&Error),
			"fallthrough outside switch should fail"))
	{
		return EXIT_FAILURE;
	}

	// CORE-04: explicit fallthrough into returning case satisfies return reachability.
	if (!Expect(
			Run(
				"int f(int n) {\n"
				"    switch (n) {\n"
				"    case 0: fallthrough;\n"
				"    case 1: return 4;\n"
				"    default: return 9;\n"
				"    }\n"
				"}\n"
				"void main() { print(f(0)); print(f(1)); print(f(2)); }\n",
				Output,
				&Error),
			"fallthrough into returning case should compile and run")
		|| !Expect(Output == "4\n4\n9\n", "fallthrough returning case output"))
	{
		std::cerr << Error << " got: [" << Output << "]\n";
		return EXIT_FAILURE;
	}

	if (!Expect(
			Run(
				"int f(int n) {\n"
				"    switch (n) {\n"
				"    case 0: fallthrough;\n"
				"    case 1: fallthrough;\n"
				"    case 2: return 7;\n"
				"    default: return 9;\n"
				"    }\n"
				"}\n"
				"void main() { print(f(0)); print(f(1)); print(f(2)); print(f(3)); }\n",
				Output,
				&Error),
			"multi-level fallthrough into returning case should compile and run")
		|| !Expect(Output == "7\n7\n7\n9\n", "multi-level fallthrough output"))
	{
		std::cerr << Error << " got: [" << Output << "]\n";
		return EXIT_FAILURE;
	}

	if (!Expect(
			CompileFails(
				"int f(int n) {\n"
				"    switch (n) {\n"
				"    case 0: fallthrough;\n"
				"    case 1: break;\n"
				"    default: return 9;\n"
				"    }\n"
				"}\n"
				"void main() { print(f(0)); }\n",
				&Error),
			"multi-level fallthrough into break without trailing return should fail"))
	{
		return EXIT_FAILURE;
	}

	if (!Expect(
			CompileFails(
				"int f(int n, bool skip) {\n"
				"    switch (n) {\n"
				"    case 1:\n"
				"        if (skip) break;\n"
				"        return 4;\n"
				"    default:\n"
				"        return 9;\n"
				"    }\n"
				"}\n"
				"void main() { print(f(1, true)); }\n",
				&Error),
			"conditional break in switch without trailing return should fail"))
	{
		return EXIT_FAILURE;
	}

	std::cout << "VeroScriptFallthroughTests passed\n";
	return EXIT_SUCCESS;
}
