# VeroScript Rust SDK

Use Rust 1.85 or later and the VeroScript Interop SDK for your target. Extract the workspace archive before adding its host crate to your application.

```toml
[dependencies]
veroscript = { path = "path/to/VeroScriptRustSDK-0.3.1-any/VeroScriptRust" }
```

Set `VEROSCRIPT_INTEROP_LIB_DIR` to the absolute `lib` directory of the installed Interop SDK. For shared linking, make the SDK's `bin` directory on Windows or `lib` directory on Linux and macOS visible to the native loader. Set `VEROSCRIPT_STDLIB_DIR` to the matching Runtime's `stdlib` directory when running scripts that import the standard library.

From the workspace root, install the source tools against the included locked Cargo dependencies.

```sh
cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools
veroscript-rust --version
```

The three separate `.crate` files use the Cargo registry archive format. Use the workspace archive for local installation and path dependencies. The archive also includes the Rust AOT CMake helper and generator sources. To use AOT, build the generator against matching Core and C++ AOT inputs, then pass its path to `veroscript-rust aot --generator`.
