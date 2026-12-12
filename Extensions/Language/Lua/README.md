# VeroScript for Lua

Native SDK and source tools for PUC Lua 5.4 with 64-bit integers and double-precision numbers.

Extract the Lua SDK for your platform. Set `LUA_PATH` to the extracted `share/lua/5.4/?.lua` and `LUA_CPATH` to `lib/lua/5.4/?.dll` on Windows or `lib/lua/5.4/?.so` on Linux and macOS. Then load the SDK with `require("veroscript")`. Windows packages include `bin/VeroScriptLuaInterpreter.exe` and its matching Lua DLL. Linux and macOS packages use an existing PUC Lua 5.4 interpreter.

To stage a release archive, pass the published Interop and Runtime business version directories for the current host and the pinned PUC Lua 5.4.9 source archive to [`package_release.py`](Resources/Tools/Packaging/package_release.py). It builds and tests with CMake, then checks the archive from a separate extraction before handing it off for publication.

Desktop cross-architecture options on `package_release.py`:

- `--cross-windows-x86`: builds the 32-bit Windows (`win-x86`) archive on x64 Windows using `-A Win32`.
- `--cross-windows-arm64`: uses an activated x64-hosted ARM64 MSVC environment (with `--toolchain` and optional `--dumpbin`) and verifies archive linkage and exports without execution.
- `--cross-linux-arm64`: cross-builds on x64 Linux (with `--toolchain` and `--sysroot`) and runs the installed smoke test under `qemu-aarch64`.
- `--cross-macos-arm64`: builds the Apple Silicon archive on Intel macOS using the published ARM64 Interop and Runtime directories, verifying ARM64 images, deployment target, and native library linkage (runtime tests require an Apple Silicon Mac).

## Mobile Embedding (Android & iOS)

To stage a static mobile SDK archive across all platform slices, run `package_release.py` with `--mobile android --ndk <ndk-dir>` or `--mobile ios` (passing the matching `VeroScriptInteropMobileSDK` archive or directory to `--interop`, without `--runtime`). The packager validates the resulting archive through `verify_lua_mobile_sdk`.

For direct CMake builds targeting Android (API 26+, `arm64-v8a` / `x86_64`, 16 KiB ELF page alignment via `-Wl,-z,max-page-size=16384`) and iOS (15.0+, `arm64` / simulator `arm64` & `x86_64`), configure `VeroScriptLua` with `-DVEROSCRIPT_LUA_STATIC=ON` (automatically enabled for Android and iOS CMake toolchains), `-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>` (or a matching external target Lua 5.4 library), and `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>`. When built against an external Lua 5.4 library (`VeroScriptLua_BUNDLED_LUA=OFF`, `SDK-03`), the installed `VeroScriptLuaConfig.cmake` remains relocatable by calling `find_dependency(Lua 5.4 EXACT)` and exposing the imported `VeroScript::LuaExternal` interface target.

Link `VeroScript::VeroScriptLua` into your mobile host and register the module into each `lua_State*` via `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` or `veroscript_lua_register_module(L, stdlib_dir, localization_dir)` declared in `VeroScriptLua.h`. Ensure every `lua_State*` in the process uses the same PUC Lua 5.4 ABI (64-bit `lua_Integer`, `double` `lua_Number`). See [`Resources/Examples/MobileEmbedding`](Resources/Examples/MobileEmbedding) for a complete mobile CMake consumer.

[User guide](../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#lua) · [Build and maintenance](../../../Resources/Docs/Developer/en-US/source-adapters.md#lua)

In a host callback, `context:call` and `context:invoke` return the script value
on success. If the script requests an exit, they raise a Lua error table with
`exit_requested = true`, the exact `exit_code`, and a `message`. Use `pcall` to
inspect it. The outer run still reports the requested exit even when the
callback catches the error. The nested call only writes back `ref` slots when
it returns normally.
