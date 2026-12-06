# VeroScript for Visual Basic

Put the downloaded 0.3.1 Visual Basic and C# `.nupkg` files in a local NuGet source. Add that folder to your `NuGet.Config` along with any other feeds your project uses.

```sh
dotnet add package VeroScript.VisualBasic --version 0.3.1 --no-restore
dotnet restore --configfile NuGet.Config
dotnet tool install VeroScript.VisualBasicTools --version 0.3.1 --tool-path ./.tools --configfile NuGet.Config
```

The packaged desktop library targets .NET 8 and 9 and uses the matching `VeroScript.CSharp` library. Use the native Interop SDK for your host. Set `VEROSCRIPT_INTEROP_LIBRARY` to the absolute path of the shared library if it is not available beside the application. `vs-vb` supplies `analyze`, `bind`, `transpile` and `aot`. AOT uses the matching VeroScript Runtime executable through `--runtime`.

To build the NuGet packages and their symbol packages from the repository root, use a NuGet configuration with the matching C# packages and the required .NET target packs and Roslyn packages:

```sh
python Extensions/Language/VisualBasic/Resources/Tools/Packaging/package-visualbasic.py --nuget-config path/to/NuGet.Config --output out/visualbasic
```

[User guide](../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#visual-basic) · [Build and maintenance](../../../Resources/Docs/Developer/en-US/source-adapters.md#visual-basic)
