# VeroScript for Visual Basic

Put the downloaded 0.7.1 Visual Basic and C# `.nupkg` files in a local NuGet source. Add that folder to your `NuGet.Config` along with any other feeds your project uses.

```sh
dotnet add package VeroScript.VisualBasic --version 0.7.1 --no-restore
dotnet restore --configfile NuGet.Config
dotnet tool install VeroScript.VisualBasicTools --version 0.7.1 --tool-path ./.tools --configfile NuGet.Config
```

The packaged library targets `.NET 8`, `.NET 9`, `net10.0-android` (Android API 26+, `arm64-v8a` / `x86_64`), and `net10.0-ios` (iOS 15.0+, `arm64` device and `arm64`/`x86_64` simulator) using the matching `VeroScript.CSharp` library and Interop ABI `0x00000102`. On desktop, set `VEROSCRIPT_INTEROP_LIBRARY` to the absolute path of the shared library if it is not available beside the application. `vs-vb` supplies `analyze`, `bind`, `transpile` and `aot`. AOT uses the matching VeroScript Runtime executable through `--runtime`.

In a host callback, `InvokeFunction` and `InvokeCallable` throw `VeroScriptExitException` when the nested script calls `exit(code)`. Read its `ExitCode` property to distinguish a normal return from an explicit exit, including `exit(0)`. The outer session reports the same exit code in its structured result.

To build the NuGet packages and their symbol packages from the repository root, use a NuGet configuration with the matching C# packages and the required .NET target packs and Roslyn packages (`package-visualbasic.py` enables `-p:VeroScriptIncludeMobile=true` by default to include `net10.0-android` and `net10.0-ios`):

```sh
python Extensions/Language/VisualBasic/Resources/Tools/Packaging/package-visualbasic.py --nuget-config path/to/NuGet.Config --output out/visualbasic
```

[User guide](../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#visual-basic) · [Build and maintenance](../../../Resources/Docs/Developer/en-US/source-adapters.md#visual-basic)
