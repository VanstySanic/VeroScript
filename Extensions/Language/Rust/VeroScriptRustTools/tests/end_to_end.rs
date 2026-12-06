// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use std::{
	ffi::{OsStr, OsString},
	fs,
	path::{Path, PathBuf},
	process::Command,
	sync::atomic::{AtomicUsize, Ordering},
};

#[test]
fn generated_artifacts_build_and_run() {
	let Some(cli) = std::env::var_os("VEROSCRIPT_RUST_TEST_CLI") else {
		return;
	};
	let scratch = Scratch::new();
	let tool = env!("CARGO_BIN_EXE_veroscript-rust");
	fs::write(
		scratch.0.join("roundtrip.rs"),
		include_str!("fixtures/transpile.rs"),
	)
	.unwrap();
	fs::write(scratch.0.join("host.rs"), include_str!("fixtures/host.rs")).unwrap();
	fs::write(
		scratch.0.join("main.rs"),
		include_str!("fixtures/binding_consumer.rs"),
	)
	.unwrap();
	succeeds(
		Command::new(tool)
			.current_dir(&scratch.0)
			.args(["transpile", "roundtrip.rs", "script", "--check"])
			.arg(&cli),
		0,
	);
	succeeds(
		script_command(&cli, &scratch.0, "vm").arg("script/module.vs"),
		42,
	);
	succeeds(
		Command::new(tool).current_dir(&scratch.0).args([
			"bindgen",
			"host.rs",
			"generated",
			"--module",
			"crate::sample",
		]),
		0,
	);
	succeeds(
		Command::new(&cli).current_dir(&scratch.0).args([
			"bindings",
			"validate",
			"generated/bindings.json",
		]),
		0,
	);

	let sdk = Path::new(env!("CARGO_MANIFEST_DIR")).join("../VeroScriptRust");
	let sdk = serde_json::to_string(sdk.to_str().unwrap()).unwrap();
	fs::write(
		scratch.0.join("Cargo.toml"),
		format!(
			r#"
[package]
name = "veroscript-rust-validation"
version = "0.3.1"
edition = "2024"
[workspace]
[[bin]]
name = "binding-consumer"
path = "main.rs"
[dependencies]
veroscript = {{ path = {sdk} }}
"#
		),
	)
	.unwrap();
	succeeds(
		Command::new(env!("CARGO"))
			.current_dir(&scratch.0)
			.env("CARGO_TARGET_DIR", scratch.0.join("cargo"))
			.args(["run", "--offline", "--quiet"]),
		0,
	);
}

#[test]
fn transpiled_arithmetic_and_discarded_expressions() {
	let Some(cli) = std::env::var_os("VEROSCRIPT_RUST_TEST_CLI") else {
		return;
	};
	let scratch = Scratch::new();
	let tool = env!("CARGO_BIN_EXE_veroscript-rust");
	let cases = [
		(
			"unsigned_limits",
			r#"
fn narrow(n: u32) -> u32 { let mut x = 4294967295u32; x -= n; x += n; x * 1u32 }
fn wide(n: u64) -> u64 { let mut x = 18446744073709551615u64; x -= n; x += n; x * 1u64 }
fn zero(n: u64) -> u64 { n * 0u64 }
fn discard() { if true { 7 } else { 11 }; }
pub fn main() -> i32 {
    (discard());
    if narrow(1) == 4294967295u32 && wide(2) == 18446744073709551615u64 && zero(4) == 0u64 {
        42
    } else {
        0
    }
}
"#,
			None,
		),
		(
			"discarded_call",
			"fn divide(n: i32) { let _value = 1 / n; } fn finish() { return (divide(0)); } pub fn main() -> i32 { (finish()); 42 }",
			Some("division by zero"),
		),
		(
			"add_overflow",
			"fn add(n: u32) -> u32 { 4294967295u32 + n } pub fn main() -> i32 { (add(1)); 42 }",
			Some("Rust integer overflow"),
		),
		(
			"sub_overflow",
			"fn sub(n: u64) -> u64 { let mut x = 0u64; x -= n; x } pub fn main() -> i32 { sub(1); 42 }",
			Some("Rust integer overflow"),
		),
		(
			"mul_overflow",
			"fn mul(n: u64) -> u64 { n * 2u64 } pub fn main() -> i32 { mul(18446744073709551615u64); 42 }",
			Some("Rust integer overflow"),
		),
	];
	let mut backends = vec!["vm"];
	if std::env::var_os("VEROSCRIPT_TEST_JIT_BACKEND").is_some() {
		backends.extend(["mixed", "jit"]);
	}
	for (name, source, failure) in cases {
		let input = format!("{name}.rs");
		fs::write(scratch.0.join(&input), source).unwrap();
		succeeds(
			Command::new(tool)
				.current_dir(&scratch.0)
				.args(["transpile", &input, name]),
			0,
		);
		for backend in &backends {
			let mut command = script_command(&cli, &scratch.0, backend);
			command.arg(scratch.0.join(name).join("module.vs"));
			if let Some(message) = failure {
				let output = command.output().unwrap();
				let stderr = String::from_utf8_lossy(&output.stderr);
				assert!(
					!output.status.success() && stderr.contains(message),
					"{name}, {backend}, {}: {stderr}",
					output.status
				);
			}
			else
			{
				succeeds(&mut command, 42);
			}
		}
	}
}

fn script_command(cli: &OsStr, dir: &Path, backend: &str) -> Command {
	let mut command = Command::new(cli);
	command
		.current_dir(dir)
		.args(["--lang", "en"])
		.arg(format!("--backend={backend}"));
	for (variable, flag) in [
		("VEROSCRIPT_TEST_VM_BACKEND", "--vm-backend="),
		("VEROSCRIPT_TEST_JIT_BACKEND", "--jit-backend="),
	] {
		if let Some(path) = std::env::var_os(variable) {
			let mut arg = OsString::from(flag);
			arg.push(path);
			command.arg(arg);
		}
	}
	if let Some(path) = std::env::var_os("VEROSCRIPT_STDLIB_DIR") {
		command.arg("--stdlib-path").arg(path);
	}
	command
}

fn succeeds(command: &mut Command, code: i32) {
	let output = command.output().unwrap();
	assert_eq!(
		output.status.code(),
		Some(code),
		"{command:?}\n{}\n{}",
		String::from_utf8_lossy(&output.stdout),
		String::from_utf8_lossy(&output.stderr)
	);
}

struct Scratch(PathBuf);

impl Scratch {
	fn new() -> Self {
		static NEXT: AtomicUsize = AtomicUsize::new(0);
		let base = std::env::var_os("CARGO_TARGET_DIR")
			.map(PathBuf::from)
			.unwrap_or_else(std::env::temp_dir);
		let path = std::path::absolute(&base).unwrap().join(format!(
			"veroscript-rust-e2e-{}-{}",
			std::process::id(),
			NEXT.fetch_add(1, Ordering::Relaxed),
		));
		fs::create_dir(&path).unwrap();
		Self(path)
	}
}

impl Drop for Scratch {
	fn drop(&mut self) {
		let _ = fs::remove_dir_all(&self.0);
	}
}
