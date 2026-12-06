// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use std::sync::{
	Arc, Mutex,
	atomic::{AtomicUsize, Ordering},
};
use veroscript::{
	Config, HostMember, HostMemberKind, MethodDecision, NativeType, Result, Scalar, Session, Value,
	sys,
};

#[test]
fn existing_host_instance_preserves_shared_payload() -> Result<()> {
	let mut session = Session::new()?;
	let class = session.register_class::<Mutex<i32>>("Counter")?;
	let instance = Arc::new(Mutex::new(40));
	let value = class.shared_value(Arc::clone(&instance))?;
	let read_instance = class.clone();
	class.register_member(
		&mut session,
		HostMember {
			name: "read",
			kind: HostMemberKind::Method,
			return_type: &NativeType::new(sys::VS_INTEROP_NATIVE_INT32),
			parameters: &[],
			is_const: true,
		},
		move |call, output| output.set(Scalar::I32(*read_instance.receiver(call)?.lock().unwrap())),
	)?;
	session.load_source("int read(Counter c) { return c.read(); }", "shared.vs")?;
	*instance.lock().unwrap() += 2;
	assert_eq!(
		session
			.call("read", &mut [value.try_clone()?])?
			.as_ref()
			.i32()?,
		42
	);
	assert!(Arc::ptr_eq(&instance, &class.get(value.as_ref())?));
	let mut other = Session::new()?;
	let foreign = other.register_class::<Mutex<i32>>("Counter")?;
	assert!(foreign.get(value.as_ref()).is_err());
	Ok(())
}

#[test]
fn script_method_proceed_runs_once_and_watches_writes() -> Result<()> {
	let mut session = Session::new()?;
	session.configure(&Config::default())?;
	session.load_source(
		r#"
class Counter { public:
    int count = 0;
    int add(int amount) { count += amount; return count; }
    int broken() { throw 11; return count; }
};
"#,
		"instance.vs",
	)?;
	let target = session.construct_instance("Counter", &mut [])?;

	let calls = Arc::new(AtomicUsize::new(0));
	let watched = Arc::new(Mutex::new(Vec::new()));
	let observed = Arc::clone(&watched);
	session.set_mutation_observer(Some(Arc::new(move |event| {
		if let Ok(field) = event.field() {
			if field == "count" {
				observed.lock().unwrap().push(event.version());
			}
		}
	})))?;
	let intercepted = Arc::clone(&calls);
	session.set_instance_interceptor(Some(Arc::new(move |call| {
		let method = call.target()?;
		if method.method == "add" {
			assert_eq!(call.argument_count(), 1);
			assert!(call.receiver()?.type_name()?.ends_with("Counter"));
			intercepted.fetch_add(1, Ordering::Relaxed);
			call.proceed()?;
			assert!(call.proceed().is_err());
			let value = call.output()?.as_ref().i32()?;
			call.output()?.set(Scalar::I32(value + 2))?;
			return Ok(MethodDecision::Pass);
		}
		if method.method == "broken" {
			let _ = call.proceed();
			return Ok(MethodDecision::Handled);
		}
		Ok(MethodDecision::Pass)
	})))?;
	let result = target.call(
		&mut session,
		"add",
		&mut [Value::from_scalar(Scalar::I32(40))?],
	)?;
	assert_eq!(result.as_ref().i32()?, 42);
	assert_eq!(target.get(&mut session, "count")?.as_ref().i32()?, 40);
	assert_eq!(calls.load(Ordering::Relaxed), 1);
	assert_eq!(watched.lock().unwrap().len(), 1);
	assert!(target.call(&mut session, "broken", &mut []).is_err());

	let mut other = Session::new()?;
	assert!(target.get(&mut other, "count").is_err());
	session.set_mutation_observer(None)?;
	session.set_instance_interceptor(None)?;
	target.set(&mut session, "count", &Value::from_scalar(Scalar::I32(42))?)?;
	assert_eq!(watched.lock().unwrap().len(), 1);
	Ok(())
}
