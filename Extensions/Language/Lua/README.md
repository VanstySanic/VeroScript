# VeroScript for Lua

Native SDK and source tools for PUC Lua 5.4 with 64-bit integers and double-precision numbers.

Extract the Lua SDK for your platform. Set `LUA_PATH` to the extracted `share/lua/5.4/?.lua` and `LUA_CPATH` to `lib/lua/5.4/?.dll` on Windows or `lib/lua/5.4/?.so` on Linux and macOS. Then load the SDK with `require("veroscript")`. Windows packages include `bin/VeroScriptLuaInterpreter.exe` and its matching Lua DLL. Linux and macOS packages use an existing PUC Lua 5.4 interpreter.

To stage a release archive, pass the published Interop and Runtime business version directories for the current host and the pinned PUC Lua 5.4.9 source archive to [`package_release.py`](Resources/Tools/Packaging/package_release.py). It builds and tests with CMake, then checks the archive from a separate extraction before handing it off for publication.

On an Intel Mac, `--cross-macos-arm64` takes the published ARM64 Interop and Runtime directories. It verifies the archive's ARM64 images, deployment target and native library linkage. Runtime tests require an Apple Silicon Mac.

[User guide](../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#lua) · [Build and maintenance](../../../Resources/Docs/Developer/en-US/source-adapters.md#lua)

In a host callback, `context:call` and `context:invoke` return the script value
on success. If the script requests an exit, they raise a Lua error table with
`exit_requested = true`, the exact `exit_code`, and a `message`. Use `pcall` to
inspect it. The outer run still reports the requested exit even when the
callback catches the error. The nested call only writes back `ref` slots when
it returns normally.
