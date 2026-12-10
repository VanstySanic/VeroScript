// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use std::ffi::{CStr, c_char};
use std::path::PathBuf;
use veroscript::{
	Config, ExecutionBackend, NativeType, Parameter, Passing, RunMode, Scalar, Session, Value, sys,
};

/// Run a self-contained mobile VM smoke check covering stdlib config,
/// host callbacks, nested calls, `ref` write-back, 64-bit integers,
/// explicit `exit(13)`, and clean session close/recreate.
pub fn run_mobile_smoke(stdlib_dir: Option<&str>) -> Result<i64, String> {
	let mut session = Session::new().map_err(|e| e.to_string())?;
	let mut config = Config::default();
	config.execution_backend = ExecutionBackend::Vm;
	if let Some(dir) = stdlib_dir.filter(|d| !d.is_empty()) {
		config.stdlib_search_paths.push(PathBuf::from(dir));
	}
	session.configure(&config).map_err(|e| e.to_string())?;

	session
		.register_function(
			"host_step",
			&NativeType::new(sys::VS_INTEROP_NATIVE_INT64),
			&[
				Parameter {
					name: "value".into(),
					ty: NativeType::new(sys::VS_INTEROP_NATIVE_INT64),
					passing: Passing::Ref,
				},
				Parameter::new("delta", NativeType::new(sys::VS_INTEROP_NATIVE_INT64)),
			],
			|ctx, out| {
				let current = ctx.argument(0)?.i64()?;
				let delta = ctx.argument(1)?.i64()?;
				let updated = current + delta;
				ctx.argument_mut(0)?.set(Scalar::I64(updated))?;
				let mut arg = Value::from_scalar(Scalar::I64(updated))?;
				let nested = ctx.invoke("script_double", std::slice::from_mut(&mut arg))?;
				out.set(Scalar::I64(nested.as_ref().i64()?))?;
				Ok(())
			},
		)
		.map_err(|e| e.to_string())?;

	let script = r#"
int64 counter = 9007199254740993i64;
int64 script_double(int64 x) { return x * 2; }
int64 bump(int64 delta) {
	int64 v = counter;
	int64 doubled = host_step(ref v, delta);
	counter = v;
	return doubled;
}
int main() { return 0; }
"#;
	session
		.load_source(script, "mobile-rust.vs")
		.map_err(|e| e.to_string())?;
	session
		.run(RunMode::Script)
		.map_err(|e| e.to_string())?;
	let mut delta = Value::from_scalar(Scalar::I64(5)).map_err(|e| e.to_string())?;
	let value = session
		.call("bump", std::slice::from_mut(&mut delta))
		.map_err(|e| e.to_string())?;
	let doubled = value.as_ref().i64().map_err(|e| e.to_string())?;
	drop(value);
	drop(session);

	// Recreate session and verify explicit exit(13).
	let mut exit_session = Session::new().map_err(|e| e.to_string())?;
	let mut exit_config = Config::default();
	exit_config.execution_backend = ExecutionBackend::Vm;
	exit_session
		.configure(&exit_config)
		.map_err(|e| e.to_string())?;
	exit_session
		.load_source("int main() { exit(13); return 0; }", "mobile-rust-exit.vs")
		.map_err(|e| e.to_string())?;
	let exit_run = exit_session
		.run(RunMode::Script)
		.map_err(|e| e.to_string())?;
	if !exit_run.exit_requested || exit_run.exit_code != 13 {
		return Err(format!(
			"expected exit(13), got exit_requested={} exit_code={}",
			exit_run.exit_requested, exit_run.exit_code
		));
	}
	Ok(doubled)
}

#[unsafe(no_mangle)]
pub extern "C" fn veroscript_mobile_rust_smoke(stdlib_dir: *const c_char) -> i64 {
	let dir = if stdlib_dir.is_null() {
		None
	}
	else
	{
		unsafe { CStr::from_ptr(stdlib_dir) }.to_str().ok()
	};
	run_mobile_smoke(dir).unwrap_or(-1)
}
