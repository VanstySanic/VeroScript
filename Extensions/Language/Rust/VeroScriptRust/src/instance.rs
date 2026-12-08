// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	Error, Result, Session, Value, ValueMut, ValueRef,
	binding::ffi_callback,
	error::{check, copy_text, view},
	session::CancelHandle,
	sys,
};
use std::{ffi::c_void, marker::PhantomData, ptr, sync::Arc};

pub struct ScriptInstance {
	object: Value,
	owner: CancelHandle,
}

impl ScriptInstance {
	pub fn value(&self) -> &Value {
		&self.object
	}

	pub fn call(&self, session: &mut Session, name: &str, args: &mut [Value]) -> Result<Value> {
		self.check_owner(session)?;
		session.call_method(&self.object, name, args)
	}

	pub fn get(&self, session: &mut Session, name: &str) -> Result<Value> {
		self.check_owner(session)?;
		session.get_field(&self.object, name)
	}

	pub fn set(&self, session: &mut Session, name: &str, value: &Value) -> Result<()> {
		self.check_owner(session)?;
		session.set_field(&self.object, name, value)
	}

	fn check_owner(&self, session: &Session) -> Result<()> {
		if !self.owner.same_session(&session.cancel_handle()) {
			return Err(Error::invalid(
				"script instance belongs to a different session",
			));
		}
		Ok(())
	}
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct MethodTarget {
	pub generation: u64,
	pub module_identity: u64,
	pub declaring_type_identity: u64,
	pub method_identity: u64,
	pub function_index: u32,
	pub module_name: String,
	pub declaring_type: String,
	pub method: String,
	pub qualified_name: String,
	pub is_virtual: bool,
	pub is_const: bool,
	pub returns_void: bool,
}

pub struct MethodCall<'a> {
	raw: *mut sys::vs_interop_intercept_context,
	output: *mut sys::vs_interop_value,
	proceeded: Option<u32>,
	lifetime: PhantomData<&'a mut ()>,
}

impl MethodCall<'_> {
	pub fn target(&self) -> Result<MethodTarget> {
		let mut target = sys::vs_interop_resolved_method {
			struct_size: size_of::<sys::vs_interop_resolved_method>() as u32,
			..Default::default()
		};
		check(
			unsafe { sys::vs_interop_intercept_context_get_target_abi102(self.raw, &mut target) },
			"query intercepted method",
		)?;
		Ok(MethodTarget {
			generation: target.program_generation,
			module_identity: target.module_identity,
			declaring_type_identity: target.declaring_type_identity,
			method_identity: target.method_identity,
			function_index: target.function_index,
			module_name: unsafe { copy_text(target.module_name) }?,
			declaring_type: unsafe { copy_text(target.declaring_type_name) }?,
			method: unsafe { copy_text(target.method_name) }?,
			qualified_name: unsafe { copy_text(target.qualified_name) }?,
			is_virtual: target.is_virtual != 0,
			is_const: target.is_const != 0,
			returns_void: target.returns_void != 0,
		})
	}

	pub fn receiver(&self) -> Result<ValueRef<'_>> {
		unsafe { ValueRef::borrow(sys::vs_interop_intercept_context_receiver(self.raw)) }
	}

	pub fn argument_count(&self) -> u64 {
		unsafe { sys::vs_interop_intercept_context_argument_count(self.raw) }
	}

	pub fn argument(&self, index: u64) -> Result<ValueRef<'_>> {
		let mut value = ptr::null();
		check(
			unsafe { sys::vs_interop_intercept_context_get_argument(self.raw, index, &mut value) },
			"read intercepted argument",
		)?;
		unsafe { ValueRef::borrow(value) }
	}

	pub fn proceed(&mut self) -> Result<()> {
		if self.proceeded.is_some() {
			return Err(Error::invalid(
				"an intercepted method can proceed only once",
			));
		}
		let status = unsafe { sys::vs_interop_intercept_context_proceed(self.raw, self.output) };
		self.proceeded = Some(status);
		check(status, "execute original script method")
	}

	pub fn output(&mut self) -> Result<ValueMut<'_>> {
		unsafe { ValueMut::borrow(self.output) }
	}
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum MethodDecision {
	Pass,
	Handled,
}

pub type InstanceInterceptor =
	dyn for<'a> Fn(&mut MethodCall<'a>) -> Result<MethodDecision> + Send + Sync;

pub(crate) struct Interceptor(pub(crate) Arc<InstanceInterceptor>);

impl Interceptor {
	unsafe extern "C" fn call(
		raw: *mut sys::vs_interop_intercept_context,
		output: *mut sys::vs_interop_value,
		data: *mut c_void,
	) -> u32 {
		let callback = unsafe { &*data.cast::<Self>() };
		let mut call = MethodCall {
			raw,
			output,
			proceeded: None,
			lifetime: PhantomData,
		};
		let result = ffi_callback(|| (callback.0)(&mut call));
		if call
			.proceeded
			.is_some_and(|status| status != sys::VS_INTEROP_STATUS_OK)
		{
			// Proceed has already supplied the Core failure and source location.
			return sys::VS_INTEROP_INTERCEPT_FAILED;
		}
		let message = match result {
			Ok(Ok(MethodDecision::Pass)) if call.proceeded.is_none() => {
				return sys::VS_INTEROP_INTERCEPT_UNHANDLED;
			}
			Ok(Ok(_)) => return sys::VS_INTEROP_INTERCEPT_HANDLED,
			Ok(Err(error)) => error.message,
			Err(()) => "Rust instance interceptor panicked".to_owned(),
		};
		unsafe { sys::vs_interop_intercept_context_set_error(raw, view(&message)) };
		sys::VS_INTEROP_INTERCEPT_FAILED
	}
}

pub struct Mutation<'a>(&'a sys::vs_interop_mutation_event);

impl Mutation<'_> {
	pub fn kind(&self) -> u32 {
		self.0.kind
	}
	pub fn field_index(&self) -> u32 {
		self.0.field_index
	}
	pub fn version(&self) -> u64 {
		self.0.object_mutation_version
	}
	pub fn object_type(&self) -> Result<String> {
		unsafe { copy_text(self.0.object_type_name) }
	}
	pub fn field(&self) -> Result<String> {
		unsafe { copy_text(self.0.field_name) }
	}
	pub fn object(&self) -> Option<ValueRef<'_>> {
		unsafe { ValueRef::borrow(self.0.object) }.ok()
	}
	pub fn value(&self) -> Option<ValueRef<'_>> {
		unsafe { ValueRef::borrow(self.0.value) }.ok()
	}
}

pub type MutationObserver = dyn for<'a> Fn(Mutation<'a>) + Send + Sync;

pub(crate) struct Observer(pub(crate) Arc<MutationObserver>);

impl Observer {
	unsafe extern "C" fn call(raw: *const sys::vs_interop_mutation_event, data: *mut c_void) {
		let observer = unsafe { &*data.cast::<Self>() };
		if let Some(event) = unsafe { raw.as_ref() } {
			let _ = ffi_callback(|| (observer.0)(Mutation(event)));
		}
	}
}

impl Session {
	pub fn construct_instance(&mut self, name: &str, args: &mut [Value]) -> Result<ScriptInstance> {
		let object = self.construct(name, args)?;
		Ok(ScriptInstance {
			object,
			owner: self.cancel_handle(),
		})
	}

	pub fn set_instance_interceptor(
		&mut self,
		callback: Option<Arc<InstanceInterceptor>>,
	) -> Result<()> {
		let next = callback.map(|callback| Arc::new(Interceptor(callback)));
		let status = unsafe {
			sys::vs_interop_session_set_instance_call_interceptor(
				self.as_raw(),
				next.as_ref().map(|_| Interceptor::call as _),
				next.as_ref().map_or(ptr::null_mut(), |value| {
					Arc::as_ptr(value).cast_mut().cast()
				}),
			)
		};
		self.check_status(status, "register script instance interceptor")?;
		self.interceptor = next;
		Ok(())
	}

	pub fn set_mutation_observer(&mut self, callback: Option<Arc<MutationObserver>>) -> Result<()> {
		let next = callback.map(|callback| Arc::new(Observer(callback)));
		let status = unsafe {
			sys::vs_interop_session_set_mutation_callback(
				self.as_raw(),
				next.as_ref().map(|_| Observer::call as _),
				next.as_ref().map_or(ptr::null_mut(), |value| {
					Arc::as_ptr(value).cast_mut().cast()
				}),
			)
		};
		self.check_status(status, "register script mutation observer")?;
		self.observer = next;
		Ok(())
	}
}
