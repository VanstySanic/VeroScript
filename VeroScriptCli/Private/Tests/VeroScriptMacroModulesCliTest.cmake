# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)
foreach(_required IN ITEMS VERO_CLI VERO_WORK)
	if(NOT DEFINED ${_required} OR "${${_required}}" STREQUAL "")
		message(FATAL_ERROR "${_required} is required")
	endif()
endforeach()
file(MAKE_DIRECTORY "${VERO_WORK}")
function(run_cli expected)
	execute_process(COMMAND "${VERO_CLI}" ${ARGN}
		WORKING_DIRECTORY "${VERO_WORK}"
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
	string(REPLACE "\r\n" "\n" output "${output}")
	if(NOT result EQUAL 0 OR NOT output MATCHES "${expected}")
		message(FATAL_ERROR "macro CLI failed (${result}): ${ARGN}\n${output}\n${error}")
	endif()
endfunction()
function(expect_cli_failure)
	execute_process(COMMAND "${VERO_CLI}" ${ARGN}
		WORKING_DIRECTORY "${VERO_WORK}"
		RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
	if(NOT result MATCHES "^[1-9][0-9]*$")
		message(FATAL_ERROR "expected CLI rejection (${result}): ${ARGN}\n${output}\n${error}")
	endif()
endfunction()
file(WRITE "${VERO_WORK}/library.vs" [=[
#export define VALUE 21
#export define DOUBLE(x) ((x) * 2)
int initialized = 0;
initialized += 1;
export int value() { return VALUE + initialized - 1; }
]=])
run_cli("" --emit-package library.vslib --package-version 7 library.vs)
run_cli("Kind: library" package inspect library.vslib)
file(WRITE "${VERO_WORK}/invalid-import.vslib" "VSPK")
file(WRITE "${VERO_WORK}/invalid-library-consumer.vs" "\nimport \"invalid-import.vslib\";\n")
execute_process(COMMAND "${VERO_CLI}" --lang en-US --check invalid-library-consumer.vs
	WORKING_DIRECTORY "${VERO_WORK}"
	RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT result MATCHES "^[1-9][0-9]*$"
		OR NOT error MATCHES "invalid-library-consumer[.]vs:2:1: invalid library import [^\n]*invalid-import[.]vslib: package header is too small")
	message(FATAL_ERROR "expected CLI import diagnostic with its location and package error (${result})\n${output}\n${error}")
endif()
file(WRITE "${VERO_WORK}/implicit-main.vs" [=[
#ifdef PRIVATE
#error private macro leaked
#endif
int main(){print(DOUBLE(VALUE));return 0;}
]=])
run_cli("^42\n$" --backend=vm --bc-cache=off --implicit-import library.vslib implicit-main.vs)
run_cli("^42\n$" --backend=mixed --bc-cache=off --implicit-import library.vs implicit-main.vs)
run_cli("" --emit-package mixed.VsLiB library.vs)
run_cli("Kind: library" package inspect mixed.VsLiB)
file(WRITE "${VERO_WORK}/mixed-import.vs"
	"import \"mixed.VsLiB\"; int main(){print(DOUBLE(value()));return 0;}\n")
run_cli("^42\n$" --backend=vm --bc-cache=off mixed-import.vs)
file(WRITE "${VERO_WORK}/compiler-entry.vs"
	"import \"compiler.vs\"; export void register_extension(std::compiler::registration reg){}\n")
run_cli("" compiler-package compiler-entry.vs compiler.VsLiB)
file(WRITE "${VERO_WORK}/compiler-import.vs" "import compiler \"compiler.VsLiB\"; int main(){return 0;}\n")
run_cli("" --check compiler-import.vs)
file(WRITE "${VERO_WORK}/configured-extension.vs" [=[
import "compiler.vs";
export void register_extension(std::compiler::registration reg)
{
    std::compiler::configuration_value config = std::compiler::configuration("setting");
    if (!config.exists() || config.value() != "a=b")
    {
        throw "configuration must retain the exact string value";
    }
}
]=])
run_cli("" compiler-package configured-extension.vs configured-extension.vslib)
file(WRITE "${VERO_WORK}/configured-consumer.vs" "int main(){return 0;}\n")
foreach(locale IN ITEMS en-US fr-FR ja-JP ko-KR zh-CN zh-TW)
	run_cli("" --lang "${locale}" --backend=vm --no-compiler-imports --compiler-config setting=a=b
		--compiler-config empty= --compiler-instructions 0 --compiler-timeout 0
		--compiler-extension configured-extension.vslib configured-consumer.vs)
endforeach()
expect_cli_failure(--compiler-config "{\"setting\":\"not-json\"}" --check configured-consumer.vs)
expect_cli_failure(--compiler-config "{\"setting\":\"a=b\"}"
	--compiler-extension configured-extension.vslib --check configured-consumer.vs)
expect_cli_failure(--compiler-config setting=a=b --compiler-config setting=other --check configured-consumer.vs)
expect_cli_failure(--compiler-instructions -1 --check configured-consumer.vs)
expect_cli_failure(--compiler-timeout invalid --check configured-consumer.vs)
# The retired suffix must not select the compiled-library loading or output path.
file(COPY_FILE "${VERO_WORK}/library.vslib" "${VERO_WORK}/retired.vspkg")
expect_cli_failure(package inspect retired.vspkg)
expect_cli_failure(--emit-package retired-output.vspkg library.vs)
expect_cli_failure(compiler-package library.vs retired-compiler.vspkg)
file(WRITE "${VERO_WORK}/retired-import.vs" "import \"retired.vspkg\";\n")
expect_cli_failure(--check retired-import.vs)
foreach(retired_output IN ITEMS retired-output.vspkg retired-compiler.vspkg)
	if(EXISTS "${VERO_WORK}/${retired_output}")
		message(FATAL_ERROR "retired library output was created: ${retired_output}")
	endif()
endforeach()
file(WRITE "${VERO_WORK}/facade.vs" "export import \"library.vslib\";\n")
run_cli("" --emit-package facade.vslib facade.vs)
file(WRITE "${VERO_WORK}/main.vs"
	"import \"library.vslib\"; import \"facade.vslib\";\nint main(){print(DOUBLE(value()));return 0;}\n")
foreach(backend IN ITEMS vm mixed)
	run_cli("^42\n$" "--backend=${backend}" --bc-cache=off main.vs)
endforeach()
if(DEFINED VERO_JIT_BACKEND AND NOT "${VERO_JIT_BACKEND}" STREQUAL "")
	run_cli("^42\n$" "--jit-backend=${VERO_JIT_BACKEND}" --backend=jit --bc-cache=off main.vs)
endif()
file(WRITE "${VERO_WORK}/cached.vs" "import \"library.vslib\"; int main(){print(DOUBLE(VALUE));return 0;}\n")
run_cli("^42\n$" --backend=vm --bc-cache-dir "${VERO_WORK}/cache" cached.vs)
run_cli("^42\n$" --backend=vm --bc-cache-dir "${VERO_WORK}/cache" cached.vs)
file(WRITE "${VERO_WORK}/library.vs" "#export define VALUE 22\n#export define DOUBLE(x) ((x) * 2)\n")
run_cli("" --emit-package library.vslib --package-version 7 library.vs)
run_cli("^44\n$" --backend=vm --bc-cache-dir "${VERO_WORK}/cache" cached.vs)
file(WRITE "${VERO_WORK}/aot-library.vs" "#define PRIVATE 999\n#export define VALUE 21\n#export define DOUBLE(x) ((x) * 2)\n")
run_cli("^42\n$" --backend=vm --bc-cache-dir "${VERO_WORK}/implicit-cache" --implicit-import aot-library.vs implicit-main.vs)
run_cli("^42\n$" --backend=vm --bc-cache-dir "${VERO_WORK}/implicit-cache" --implicit-import aot-library.vs implicit-main.vs)
file(WRITE "${VERO_WORK}/aot-library.vs" "#define PRIVATE 999\n#export define VALUE 22\n#export define DOUBLE(x) ((x) * 2)\n")
run_cli("^44\n$" --backend=vm --bc-cache-dir "${VERO_WORK}/implicit-cache" --implicit-import aot-library.vs implicit-main.vs)
file(WRITE "${VERO_WORK}/aot-library.vs" "#define PRIVATE 999\n#export define VALUE 21\n#export define DOUBLE(x) ((x) * 2)\n")
file(WRITE "${VERO_WORK}/aot-main.vs" "import \"aot-library.vs\";\n#ifdef PRIVATE\n#error private macro leaked\n#endif\nint main(){print(DOUBLE(VALUE));return 0;}\n")
foreach(target IN ITEMS cpp csharp python)
	run_cli("" aot "--target=${target}" aot-main.vs -o "macro.${target}")
	run_cli("" aot "--target=${target}" --implicit-import aot-library.vs implicit-main.vs -o "implicit-macro.${target}")
	if(NOT EXISTS "${VERO_WORK}/macro.${target}")
		message(FATAL_ERROR "macro AOT did not create ${target} output")
	endif()
	if(NOT EXISTS "${VERO_WORK}/implicit-macro.${target}")
		message(FATAL_ERROR "implicit macro AOT did not create ${target} output")
	endif()
endforeach()

# N10: CLI --help does not advertise stale VSIC v1, and #define_export is rejected with exit 3.
execute_process(COMMAND "${VERO_CLI}" --help
	WORKING_DIRECTORY "${VERO_WORK}"
	RESULT_VARIABLE help_rc OUTPUT_VARIABLE help_out ERROR_VARIABLE help_err TIMEOUT 30)
if(NOT help_rc EQUAL 0 OR help_out MATCHES "VSIC v1")
	message(FATAL_ERROR "CLI --help failed or still advertises VSIC v1 (${help_rc})\n${help_out}\n${help_err}")
endif()

file(WRITE "${VERO_WORK}/legacy-define-export.vs" "#define_export OLD 1\nint main(){return OLD;}\n")
execute_process(COMMAND "${VERO_CLI}" --lang en-US --check legacy-define-export.vs
	WORKING_DIRECTORY "${VERO_WORK}"
	RESULT_VARIABLE legacy_rc OUTPUT_VARIABLE legacy_out ERROR_VARIABLE legacy_err TIMEOUT 30)
if(NOT legacy_rc EQUAL 3 OR NOT legacy_err MATCHES "legacy-define-export[.]vs:1:2:.*#export define")
	message(FATAL_ERROR "expected exit 3 and #export define hint for #define_export (${legacy_rc})\n${legacy_out}\n${legacy_err}")
endif()

# N10: CLI --check consistency across --compile-threads and --incremental-cache.
set(N10_DIR "${VERO_WORK}/n10-check")
file(REMOVE_RECURSE "${N10_DIR}")
file(MAKE_DIRECTORY "${N10_DIR}")
set(N10_CACHE "${N10_DIR}/icache")
file(WRITE "${N10_DIR}/check.vs" "int main(){return BUMP(2);}\n")

function(n10_expect expected_rc expected_out_regex expected_err_regex)
	execute_process(COMMAND "${VERO_CLI}" ${ARGN}
		WORKING_DIRECTORY "${N10_DIR}"
		RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 30)
	string(REPLACE "\r\n" "\n" out "${out}")
	string(REPLACE "\r\n" "\n" err "${err}")
	if(NOT rc EQUAL ${expected_rc})
		message(FATAL_ERROR "N10 CLI expected rc=${expected_rc}, got ${rc}: ${ARGN}\nstdout:\n${out}\nstderr:\n${err}")
	endif()
	if(NOT "${expected_out_regex}" STREQUAL "" AND NOT out MATCHES "${expected_out_regex}")
		message(FATAL_ERROR "N10 CLI stdout mismatch for ${ARGN}:\n${out}")
	endif()
	if(NOT "${expected_err_regex}" STREQUAL "" AND NOT err MATCHES "${expected_err_regex}")
		message(FATAL_ERROR "N10 CLI stderr mismatch for ${ARGN}:\n${err}")
	endif()
endfunction()

# Valid --macro / --predefined-macro with threads 0/1/2, cache, and combined; must return 0 and not execute.
n10_expect(0 "^$" "" --check --macro "BUMP(x)=((x)+1)" check.vs)
n10_expect(0 "^$" "" --check --macro "BUMP(x)=((x)+1)" --compile-threads 0 check.vs)
n10_expect(0 "^$" "" --check --macro "BUMP(x)=((x)+1)" --compile-threads 1 check.vs)
n10_expect(0 "^$" "" --check --macro "BUMP(x)=((x)+1)" --compile-threads 2 check.vs)
n10_expect(0 "^$" "" --check --macro "BUMP(x)=((x)+1)" --incremental-cache "${N10_CACHE}" check.vs)
# Reopen populated cache + multi-thread + --predefined-macro alias + '=' form
n10_expect(0 "^$" "" --check --predefined-macro "BUMP(x)=((x)+1)" --incremental-cache "${N10_CACHE}" --compile-threads 2 check.vs)
n10_expect(0 "^$" "" --check "--macro=BUMP(x)=((x)+1)" "--incremental-cache=${N10_CACHE}" "--compile-threads=2" check.vs)
n10_expect(0 "^$" "" --check "--predefined-macro=BUMP(x)=((x)+1)" "--incremental-cache=${N10_CACHE}" "--compile-threads=1" check.vs)

# Failing macro body or missing macro must fail with exit 3 and recover afterward.
n10_expect(3 "^$" "check[.]vs:" --lang en-US --check --macro "BUMP(x)=((x)+NoSuchMacroSym)" --incremental-cache "${N10_CACHE}" --compile-threads 2 check.vs)
n10_expect(3 "^$" "check[.]vs:" --lang en-US --check --incremental-cache "${N10_CACHE}" --compile-threads 2 check.vs)
n10_expect(0 "^$" "" --check --macro "BUMP(x)=((x)+1)" --incremental-cache "${N10_CACHE}" --compile-threads 2 check.vs)

# MissingSymbol negative case: exit 3, check.vs:1:19, exact localized text in en-US and zh-CN across all modes.
file(WRITE "${N10_DIR}/check.vs" "int main(){return MissingSymbol;}\n")
foreach(lang IN ITEMS en-US zh-CN)
	execute_process(COMMAND "${VERO_CLI}" --lang "${lang}" --check check.vs
		WORKING_DIRECTORY "${N10_DIR}"
		RESULT_VARIABLE base_rc OUTPUT_VARIABLE base_out ERROR_VARIABLE base_err TIMEOUT 30)
	string(REPLACE "\r\n" "\n" base_err "${base_err}")
	if(NOT base_rc EQUAL 3 OR NOT base_err MATCHES "check[.]vs:1:19:")
		message(FATAL_ERROR "N10 baseline (${lang}) expected rc=3 and check.vs:1:19, got rc=${base_rc}\n${base_err}")
	endif()
	foreach(variant IN ITEMS "t0" "t1" "t2" "cache" "combo")
		if(variant STREQUAL "t0")
			set(_extra --compile-threads 0)
		elseif(variant STREQUAL "t1")
			set(_extra --compile-threads 1)
		elseif(variant STREQUAL "t2")
			set(_extra --compile-threads 2)
		elseif(variant STREQUAL "cache")
			set(_extra --incremental-cache "${N10_CACHE}")
		else()
			set(_extra --incremental-cache "${N10_CACHE}" --compile-threads 2)
		endif()
		execute_process(COMMAND "${VERO_CLI}" --lang "${lang}" --check ${_extra} check.vs
			WORKING_DIRECTORY "${N10_DIR}"
			RESULT_VARIABLE var_rc OUTPUT_VARIABLE var_out ERROR_VARIABLE var_err TIMEOUT 30)
		string(REPLACE "\r\n" "\n" var_err "${var_err}")
		if(NOT var_rc EQUAL 3 OR NOT var_err STREQUAL base_err)
			message(FATAL_ERROR "N10 (${lang} / ${variant}) diverged from baseline:\nexpected rc=3:\n${base_err}\ngot rc=${var_rc}:\n${var_err}")
		endif()
	endforeach()
endforeach()

# Invalid CLI arguments must return 2.
n10_expect(2 "" "" --check --compile-threads=bogus check.vs)
n10_expect(2 "" "" --check --macro=notvalid check.vs)

# Constant return control passes across all combinations.
file(WRITE "${N10_DIR}/check.vs" "int main(){return 2;}\n")
n10_expect(0 "^$" "" --check check.vs)
n10_expect(0 "^$" "" --check --compile-threads 0 check.vs)
n10_expect(0 "^$" "" --check --compile-threads 1 check.vs)
n10_expect(0 "^$" "" --check --compile-threads 2 check.vs)
n10_expect(0 "^$" "" --check --incremental-cache "${N10_CACHE}" check.vs)
n10_expect(0 "^$" "" --check --incremental-cache "${N10_CACHE}" --compile-threads 2 check.vs)
