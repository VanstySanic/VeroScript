// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use std::{
	path::PathBuf,
	sync::{
		Arc, Mutex,
		atomic::{AtomicUsize, Ordering},
	},
	time::Duration,
};
use veroscript::{
	Config, ExecutionBackend, ExecutionControl, MapKind, NativeType, OutputCallbacks, Parameter,
	Passing, Result, RunMode, Scalar, SequenceKind, Session, SetKind, Value, runtime_info, sys,
};

#[test]
fn runtime_and_source() -> Result<()> {
	let runtime = runtime_info()?;
	assert_eq!(runtime.abi_version, sys::VS_INTEROP_ABI_VERSION);
	assert!(!runtime.platform.is_empty());

	let lines = Arc::new(Mutex::new(Vec::new()));
	let captured = Arc::clone(&lines);
	let mut session = Session::create(OutputCallbacks {
		print: Some(Box::new(move |line| {
			captured.lock().unwrap().push(line.to_vec())
		})),
		..Default::default()
	})?;
	session.load_source(r#"int main() { print("你好"); return 42; }"#, "例子.vs")?;
	assert!(session.is_loaded());
	let result = session.run(RunMode::Script)?;
	assert_eq!(result.exit_code, 42);
	assert!(!result.exit_requested);
	assert_eq!(&*lines.lock().unwrap(), &["你好".as_bytes()]);

	let error = session
		.load_source("int main() { return undefined_name; }", "无效.vs")
		.unwrap_err();
	assert!(!error.diagnostics.is_empty());
	assert!(
		error
			.diagnostics
			.iter()
			.any(|item| item.file.ends_with("无效.vs"))
	);
	session.clear()?;
	assert!(!session.is_loaded());
	session.load_source("int main() { return 17; }", "valid.vs")?;
	assert_eq!(session.run(RunMode::Script)?.exit_code, 17);
	Ok(())
}

#[test]
fn primitive_and_container_values() -> Result<()> {
	let text = Value::from_scalar(Scalar::String("字\0符"))?;
	assert_eq!(text.as_ref().string()?, "字\0符");
	let wide = Value::from_scalar(Scalar::WideString(&[0x5b57, 0, 0xd800]))?;
	assert_eq!(wide.as_ref().wide_string()?, [0x5b57, 0, 0xd800]);
	assert_eq!(
		Value::from_scalar(Scalar::U64(u64::MAX))?.as_ref().u64()?,
		u64::MAX
	);
	assert!(Value::from_scalar(Scalar::Null)?.as_ref().is_null()?);

	let items = [
		Value::from_scalar(Scalar::I32(5))?,
		Value::from_scalar(Scalar::I32(8))?,
	];
	let array = Value::sequence(SequenceKind::Array, "int", &items)?;
	assert_eq!(array.as_ref().sequence_len()?, 2);
	assert_eq!(array.as_ref().sequence_get(1)?.as_ref().i32()?, 8);
	assert!(array.as_ref().sequence_get(2).is_err());

	let set = Value::set(SetKind::Set, "int", &items)?;
	assert_eq!(set.as_ref().set_len()?, 2);
	assert!(set.as_ref().set_contains(items[1].as_ref())?);

	let key = Value::from_scalar(Scalar::String("键"))?;
	let missing = Value::from_scalar(Scalar::String("missing"))?;
	let map = Value::map(
		MapKind::Ordered,
		"string",
		"int",
		&[(key.try_clone()?, items[0].try_clone()?)],
	)?;
	assert_eq!(map.as_ref().map_len()?, 1);
	assert_eq!(
		map.as_ref()
			.map_get(key.as_ref())?
			.unwrap()
			.as_ref()
			.i32()?,
		5
	);
	assert!(map.as_ref().map_get(missing.as_ref())?.is_none());
	Ok(())
}

#[test]
fn bound_host_overloads_and_ref_writeback() -> Result<()> {
	let mut session = Session::new()?;
	let integer = NativeType::new(sys::VS_INTEROP_NATIVE_INT32);
	let text = NativeType::new(sys::VS_INTEROP_NATIVE_STRING);
	let mut by_ref = Parameter::new("value", integer.clone());
	by_ref.passing = Passing::Ref;
	let calls = Arc::new(AtomicUsize::new(0));
	let observed = Arc::clone(&calls);
	session.register_function("host", &integer, &[by_ref], move |call, out| {
		observed.fetch_add(1, Ordering::Relaxed);
		let input = call.argument(0)?.i32()?;
		call.argument_mut(0)?.set(Scalar::I32(input + 1))?;
		let value = call.invoke("plus_two", &mut [Value::from_scalar(Scalar::I32(input))?])?;
		out.assign(value.as_ref())
	})?;
	session.register_function(
		"host",
		&integer,
		&[Parameter::new("value", text)],
		|call, out| out.set(Scalar::I32(call.argument(0)?.string()?.len() as i32)),
	)?;
	session.load_source(
		r#"
int plus_two(int value) { return value + 2; }
int relay(ref int value) { return host(ref value); }
int main() { return host("abc"); }
"#,
		"callbacks.vs",
	)?;
	assert_eq!(session.run(RunMode::Script)?.exit_code, 3);
	let mut arguments = [Value::from_scalar(Scalar::I32(38))?];
	let result = session.call("relay", &mut arguments)?;
	assert_eq!(result.as_ref().i32()?, 40);
	assert_eq!(arguments[0].as_ref().i32()?, 39);
	assert_eq!(calls.load(Ordering::Relaxed), 1);
	assert!(session.bindings_json()?.contains("host"));
	Ok(())
}

#[test]
fn callback_error_and_panic_do_not_cross_the_abi() -> Result<()> {
	let mut session = Session::new()?;
	let integer = NativeType::new(sys::VS_INTEROP_NATIVE_INT32);
	session.register_function("rust_error", &integer, &[], |_, _| {
		Err(veroscript::Error::new(
			sys::VS_INTEROP_STATUS_CALLBACK_ERROR,
			"host error detail",
		))
	})?;
	session.register_function("rust_panic", &integer, &[], |_, _| {
		panic!("in test callback")
	})?;
	session.load_source(
		"int bad() { return rust_error(); } int panic_test() { return rust_panic(); } int good() { return 42; }",
		"callback-errors.vs",
	)?;
	assert!(
		session
			.call("bad", &mut [])
			.unwrap_err()
			.message
			.contains("host error detail")
	);
	assert!(
		session
			.call("panic_test", &mut [])
			.unwrap_err()
			.message
			.contains("Rust host callback panicked")
	);
	assert_eq!(session.call("good", &mut [])?.as_ref().i32()?, 42);
	Ok(())
}

#[test]
fn nested_callback_preserves_script_error() -> Result<()> {
	let mut session = Session::new()?;
	let integer = NativeType::new(sys::VS_INTEROP_NATIVE_INT32);
	session.register_function("relay_error", &integer, &[], |context, _| {
		context.invoke("fail", &mut [])?;
		Ok(())
	})?;
	session.load_source(
		r#"
int fail() { assert(false, "nested script error"); return 0; }
int relay() { return relay_error(); }
int good() { return 42; }
"#,
		"nested-callback.vs",
	)?;
	let error = session.call("relay", &mut []).unwrap_err();
	assert!(
		error.message.contains("nested script error")
			|| error.message == "diag.assertion_failed_with_message",
		"{error}"
	);
	assert_eq!(session.call("good", &mut [])?.as_ref().i32()?, 42);
	Ok(())
}

#[test]
fn nested_callback_distinguishes_return_exit_and_failure() -> Result<()> {
	#[derive(Clone, Copy, Debug, PartialEq, Eq)]
	enum Outcome {
		Returned(i32),
		Exited(i32),
		Failed(u32),
	}

	let cases = [
		("ReturnZero", Outcome::Returned(0)),
		("ExitZero", Outcome::Exited(0)),
		("ExitThirteen", Outcome::Exited(13)),
		("FailNested", Outcome::Failed(sys::VS_INTEROP_STATUS_ENGINE_ERROR)),
	];
	let integer = NativeType::new(sys::VS_INTEROP_NATIVE_INT32);
	let mut callable = NativeType::new(sys::VS_INTEROP_NATIVE_FUNCTION);
	callable.name = "fn(ref int)->int".into();
	let mut by_ref = Parameter::new("value", integer.clone());
	by_ref.passing = Passing::Ref;
	let params = [Parameter::new("target", callable), by_ref];

	for route in ["named", "argument", "value"] {
		for (name, expected) in cases {
			let mut session = Session::new()?;
			let observation = Arc::new(Mutex::new(None));
			let captured = Arc::clone(&observation);
			session.register_function("host_nested", &integer, &params, move |context, out| {
				context.argument_mut(1)?.set(Scalar::I32(25))?;
				let mut args = [Value::from_scalar(Scalar::I32(7))?];
				let nested = match route {
					"named" => context.invoke(name, &mut args),
					"argument" => context.invoke_argument(0, &mut args),
					_ => {
						let function = context.argument(0)?.to_owned()?;
						context.invoke_function_value(function.as_ref(), &mut args)
					}
				};
				let outcome = match &nested {
					Ok(value) => Outcome::Returned(value.as_ref().i32()?),
					Err(error) => error
						.exit_code()
						.map_or(Outcome::Failed(error.status), Outcome::Exited),
				};
				let pending = if matches!(outcome, Outcome::Exited(_)) {
					context
						.invoke("MustNotRun", &mut [])
						.err()
						.and_then(|error| error.exit_code())
				}
				else
				{
					None
				};
				*captured.lock().unwrap() = Some((outcome, args[0].as_ref().i32()?, pending));
				out.assign(nested?.as_ref())
			})?;
			session.load_source(
				&format!(
					r#"
int ReturnZero(ref int value) {{ value = 91; return 0; }}
int ExitZero(ref int value) {{ value = 91; exit(0); return 0; }}
int ExitThirteen(ref int value) {{ value = 91; exit(13); return 0; }}
int FailNested(ref int value) {{ value = 91; assert(value == 0); return 0; }}
int MustNotRun() {{ exit(99); return 0; }}
int Reuse() {{ return 42; }}
int dispatch(ref int value) {{
    function(ref int)->int f = {name};
    return host_nested(f, ref value);
}}
int main() {{ int value = 17; int result = dispatch(ref value); return value == 25 ? result : 123; }}
"#
				),
				"nested-completion.vs",
			)?;

			let expected_exit = match expected {
				Outcome::Exited(code) => Some(code),
				_ => None,
			};
			let returned = matches!(expected, Outcome::Returned(_));
			let nested_observation = Some((expected, if returned { 91 } else { 7 }, expected_exit));
			let run = session.run(RunMode::Script);
			assert_eq!(*observation.lock().unwrap(), nested_observation, "{route}:{name}");
			match expected {
				Outcome::Returned(value) => {
					let run = run?;
					assert!(!run.exit_requested);
					assert_eq!(run.exit_code, value);
				}
				Outcome::Exited(code) => {
					let run = run?;
					assert!(run.exit_requested);
					assert_eq!(run.exit_code, code);
				}
				Outcome::Failed(status) => {
					let error = run.unwrap_err();
					assert_eq!(error.status, status);
					assert_eq!(error.exit_code(), None);
				}
			}
			*observation.lock().unwrap() = None;
			let mut args = [Value::from_scalar(Scalar::I32(17))?];
			let call = session.call("dispatch", &mut args);
			assert_eq!(*observation.lock().unwrap(), nested_observation, "{route}:{name}");
			match expected {
				Outcome::Returned(value) => assert_eq!(call?.as_ref().i32()?, value),
				Outcome::Exited(code) => assert_eq!(call.unwrap_err().exit_code(), Some(code)),
				Outcome::Failed(status) => {
					let error = call.unwrap_err();
					assert_eq!(error.status, status);
					assert_eq!(error.exit_code(), None);
				}
			}
			assert_eq!(args[0].as_ref().i32()?, if returned { 25 } else { 17 });
			assert_eq!(session.call("Reuse", &mut [])?.as_ref().i32()?, 42);
		}
	}
	Ok(())
}

#[test]
fn script_objects_and_retained_callable_lifetime() -> Result<()> {
	let mut session = Session::new()?;
	session.set_hot_reload(true)?;
	session.load_source(
		r#"
class Item { public: int value = 7; int read() { return value; } };
function()->int adder() { return [n = 40]() { return n + 2; }; }
"#,
		"objects.vs",
	)?;
	session.run(RunMode::EvalOnce)?;
	let object = session.construct("Item", &mut [])?;
	assert_eq!(session.get_field(&object, "value")?.as_ref().i32()?, 7);
	session.set_field(&object, "value", &Value::from_scalar(Scalar::I32(9))?)?;
	assert_eq!(
		session
			.call_method(&object, "read", &mut [])?
			.as_ref()
			.i32()?,
		9
	);
	assert!(session.reflection_json()?.contains("Item"));

	let function = session.call("adder", &mut [])?;
	let mut callable = session.retain_callable(&function, false)?;
	assert!(callable.is_valid());
	assert_eq!(callable.invoke(&mut session, &mut [])?.as_ref().i32()?, 42);
	let mut other = Session::new()?;
	assert!(callable.invoke(&mut other, &mut []).is_err());
	drop(session);
	assert!(!callable.is_valid());
	assert!(object.as_ref().type_name().is_err());
	Ok(())
}

#[test]
fn cancellation_from_another_thread_recovers() -> Result<()> {
	let mut session = Session::new()?;
	let config = Config {
		execution: ExecutionControl {
			cancellable: true,
			timeout: Some(Duration::from_secs(5)),
			..Default::default()
		},
		..Default::default()
	};
	session.configure(&config)?;
	let cancel = session.cancel_handle();
	let worker_cancel = cancel.clone();
	let (ready, wait) = std::sync::mpsc::channel();
	session.register_function(
		"ready",
		&NativeType::new(sys::VS_INTEROP_NATIVE_VOID),
		&[],
		move |_, _| {
			ready.send(()).map_err(|error| {
				veroscript::Error::new(sys::VS_INTEROP_STATUS_CALLBACK_ERROR, error.to_string())
			})
		},
	)?;
	session.load_source(
		"void loop_forever() { ready(); while (true) {} } int good() { return 42; }",
		"cancel.vs",
	)?;
	let worker = std::thread::spawn(move || {
		wait.recv_timeout(Duration::from_secs(3)).unwrap();
		worker_cancel.cancel().unwrap();
	});
	let error = session.call("loop_forever", &mut []).unwrap_err();
	worker.join().unwrap();
	assert!(error.message.to_lowercase().contains("cancel"));
	session.configure(&config)?;
	assert_eq!(session.call("good", &mut [])?.as_ref().i32()?, 42);
	drop(session);
	assert_eq!(
		cancel.cancel().unwrap_err().status,
		sys::VS_INTEROP_STATUS_EXPIRED
	);
	Ok(())
}

#[test]
fn execution_backends() -> Result<()> {
	let assembly = std::env::var_os("VEROSCRIPT_TEST_JIT_BACKEND").map(PathBuf::from);
	let vm = std::env::var("VEROSCRIPT_TEST_VM_BACKEND").unwrap_or_else(|_| "auto".to_owned());
	let mut backends = vec![ExecutionBackend::Vm];
	if assembly.is_some() {
		backends.extend([ExecutionBackend::Mixed, ExecutionBackend::Jit]);
	}
	for execution_backend in backends {
		let mut session = Session::new()?;
		session.configure(&Config {
			execution_backend,
			..Default::default()
		})?;
		session.set_vm_backend(&vm)?;
		assert!(session.vm_backend()?.selected);
		if execution_backend != ExecutionBackend::Vm {
			let path = assembly.as_deref().unwrap().to_str().unwrap();
			session.set_jit_backend(path)?;
			assert!(session.jit_backend()?.native_code);
		}
		session.load_source(
			"int main() { int n = 0; for (int i = 0; i < 1000; ++i) { n += i; } return n; }",
			"backends.vs",
		)?;
		assert_eq!(session.run(RunMode::Script)?.exit_code, 499500);
		assert!(session.vm_backend()?.frozen);
		if execution_backend == ExecutionBackend::Jit {
			let stats = session.jit_stats()?;
			assert!(
				stats.native_leaf_executions
					+ stats.native_cfg_executions
					+ stats.native_typed_loop_executions
					> 0
			);
		}
	}
	Ok(())
}
