# VeroScript for Rust

Installable Cargo SDK and source tools for Rust 1.85 or later.

Value-returning calls, including nested calls through `CallContext`, return an error
on explicit script exit. Use `Error::exit_code()` to read the exact code, including
`Some(0)` for `exit(0)`. `Session::run` reports script exit in its `RunResult`.
Migrate `Error { ... }` literals to `Error::new(status, message)` and assign the
`diagnostics` field afterward if needed.

The portable Rust SDK archive includes a Cargo workspace with locked dependencies. Use its `VeroScriptRust` crate as a path dependency with the matching native Interop SDK. To install the source tools, run `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` from the extracted workspace. The separate `.crate` downloads use Cargo's registry archive format.

To stage release archives, use [`package_release.py`](Resources/Tools/Packaging/package_release.py) with the published Interop and Runtime business version directories for the current host. The packaging step checks the isolated installation, the actual generated Cargo packages and an external embedding application. Use a cached Cargo registry with `--offline` to stage without fetching dependencies.

[User guide](../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#rust) · [Build and maintenance](../../../Resources/Docs/Developer/en-US/source-adapters.md#rust)
