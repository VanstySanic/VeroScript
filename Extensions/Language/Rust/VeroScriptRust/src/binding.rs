// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	Error, Result, Session, Value, ValueMut, ValueRef,
	error::{check, slice_ptr, string_list, view},
	session::CancelHandle,
	sys,
};
use std::{
	ffi::c_void,
	marker::PhantomData,
	panic::{AssertUnwindSafe, catch_unwind},
	ptr::{self, NonNull},
	sync::Arc,
};

pub(crate) fn ffi_callback<T>(f: impl FnOnce() -> T) -> std::result::Result<T, ()> {
	match catch_unwind(AssertUnwindSafe(f)) {
		Ok(value) => Ok(value),
		Err(payload) => {
			// A panic payload can itself have a panicking destructor.
			if let Err(second_panic) = catch_unwind(AssertUnwindSafe(|| drop(payload))) {
				std::mem::forget(second_panic);
			}
			Err(())
		}
	}
}

pub(crate) fn argument_ptrs(args: &mut [Value]) -> Vec<*mut sys::vs_interop_value> {
	args.iter_mut().map(Value::as_raw_mut).collect()
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct NativeType {
	pub kind: u32,
	pub name: String,
	pub arguments: Vec<NativeType>,
}

impl NativeType {
	pub fn new(kind: u32) -> Self {
		Self {
			kind,
			name: String::new(),
			arguments: Vec::new(),
		}
	}

	fn marshal(
		&self,
		storage: &mut Vec<Vec<sys::vs_interop_native_type_desc>>,
		depth: u32,
	) -> Result<sys::vs_interop_native_type_desc> {
		if depth >= 32 {
			return Err(Error::invalid(
				"native type descriptor exceeds maximum nesting",
			));
		}
		let args = self
			.arguments
			.iter()
			.map(|item| item.marshal(storage, depth + 1))
			.collect::<Result<Vec<_>>>()?;
		let raw = sys::vs_interop_native_type_desc {
			struct_size: size_of::<sys::vs_interop_native_type_desc>() as u32,
			type_: self.kind,
			name: view(&self.name),
			type_arguments: slice_ptr(&args),
			type_argument_count: args.len() as u64,
		};
		if !args.is_empty() {
			storage.push(args);
		}
		Ok(raw)
	}
}

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
#[repr(u32)]
pub enum Passing {
	#[default]
	Value = 0,
	Ref = sys::VS_INTEROP_PARAM_REF,
	ConstRef = sys::VS_INTEROP_PARAM_REF | sys::VS_INTEROP_PARAM_CONST_REF,
}

#[derive(Debug, Clone)]
pub struct Parameter {
	pub name: String,
	pub ty: NativeType,
	pub passing: Passing,
}

impl Parameter {
	pub fn new(name: impl Into<String>, ty: NativeType) -> Self {
		Self {
			name: name.into(),
			ty,
			passing: Passing::Value,
		}
	}
}

pub(crate) struct NativeSignature<'a> {
	pub(crate) return_type: sys::vs_interop_native_type_desc,
	pub(crate) parameters: Vec<sys::vs_interop_native_param_desc>,
	pub(crate) names: Vec<sys::vs_interop_string_view>,
	_argument_types: Vec<Vec<sys::vs_interop_native_type_desc>>,
	_borrow: PhantomData<(&'a NativeType, &'a [Parameter])>,
}

impl<'a> NativeSignature<'a> {
	pub(crate) fn new(return_type: &'a NativeType, parameters: &'a [Parameter]) -> Result<Self> {
		let mut argument_types = Vec::new();
		let return_type = return_type.marshal(&mut argument_types, 0)?;
		let names = parameters.iter().map(|p| view(&p.name)).collect();
		let parameters = parameters
			.iter()
			.map(|p| {
				Ok(sys::vs_interop_native_param_desc {
					struct_size: size_of::<sys::vs_interop_native_param_desc>() as u32,
					type_: p.ty.marshal(&mut argument_types, 0)?,
					flags: p.passing as u32,
				})
			})
			.collect::<Result<_>>()?;
		Ok(Self {
			return_type,
			parameters,
			names,
			_argument_types: argument_types,
			_borrow: PhantomData,
		})
	}
}

pub(crate) type NativeCallback =
	dyn for<'a> Fn(&mut CallContext<'a>, &mut ValueMut<'a>) -> Result<()> + Send + Sync;

pub(crate) struct HostFunction {
	pub(crate) callback: Box<NativeCallback>,
	pub(crate) receiver_offset: u64,
}

impl HostFunction {
	pub(crate) unsafe extern "C" fn call(
		raw: *mut sys::vs_interop_call_context,
		output: *mut sys::vs_interop_value,
		data: *mut c_void,
	) -> u32 {
		// Registration holds a stable HostFunction allocation until session
		// destruction has joined the VM workers.
		let function = unsafe { &*data.cast::<Self>() };
		match ffi_callback(|| {
			let mut context = CallContext {
				raw: NonNull::new(raw)
					.ok_or_else(|| Error::unexpected("missing native call context"))?,
				receiver_offset: function.receiver_offset,
				lifetime: PhantomData,
			};
			let mut output = unsafe { ValueMut::borrow(output) }?;
			(function.callback)(&mut context, &mut output)
		}) {
			Ok(Ok(())) => sys::VS_INTEROP_CALLBACK_OK,
			result => {
				let message = match &result {
					Ok(Err(error)) => error.message.as_str(),
					_ => "Rust host callback panicked",
				};
				unsafe { sys::vs_interop_call_context_set_error(raw, view(message)) };
				sys::VS_INTEROP_CALLBACK_ERROR
			}
		}
	}
}

pub struct CallContext<'a> {
	raw: NonNull<sys::vs_interop_call_context>,
	receiver_offset: u64,
	lifetime: PhantomData<&'a mut ()>,
}

impl CallContext<'_> {
	pub fn as_raw(&self) -> *mut sys::vs_interop_call_context {
		self.raw.as_ptr()
	}

	pub fn len(&self) -> u64 {
		(unsafe { sys::vs_interop_call_context_argument_count(self.as_raw()) })
			.saturating_sub(self.receiver_offset)
	}

	pub fn is_empty(&self) -> bool {
		self.len() == 0
	}

	pub fn program_generation(&self) -> u64 {
		unsafe { sys::vs_interop_call_context_program_generation(self.as_raw()) }
	}

	fn native_index(&self, index: u64) -> Result<u64> {
		if index >= self.len() {
			return Err(Error::invalid("native argument index is out of range"));
		}
		Ok(index + self.receiver_offset)
	}

	pub fn argument(&self, index: u64) -> Result<ValueRef<'_>> {
		let index = self.native_index(index)?;
		let mut raw = ptr::null();
		check(
			unsafe { sys::vs_interop_call_context_get_argument(self.as_raw(), index, &mut raw) },
			"borrow argument",
		)?;
		unsafe { ValueRef::borrow(raw) }
	}

	pub fn argument_mut(&mut self, index: u64) -> Result<ValueMut<'_>> {
		let index = self.native_index(index)?;
		let mut raw = ptr::null_mut();
		check(
			unsafe {
				sys::vs_interop_call_context_get_mutable_argument(self.as_raw(), index, &mut raw)
			},
			"borrow ref argument",
		)?;
		unsafe { ValueMut::borrow(raw) }
	}

	/// Invokes a script function. Explicit exit is reported by [`Error::exit_code`].
	pub fn invoke(&mut self, name: &str, args: &mut [Value]) -> Result<Value> {
		Self::invoke_nested(
			args,
			"invoke script function from native callback",
			|args, output, result| unsafe {
				sys::vs_interop_call_context_invoke_function_abi102(
					self.as_raw(),
					view(name),
					slice_ptr(args),
					args.len() as u64,
					output,
					result,
				)
			},
		)
	}

	/// Invokes a callable argument with the same exit behavior as [`Self::invoke`].
	pub fn invoke_argument(&mut self, index: u64, args: &mut [Value]) -> Result<Value> {
		let raw = self.argument(index)?.as_raw();
		self.invoke_callable(raw, args)
	}

	/// Invokes a callable value with the same exit behavior as [`Self::invoke`].
	pub fn invoke_function_value(
		&mut self,
		function: ValueRef<'_>,
		args: &mut [Value],
	) -> Result<Value> {
		self.invoke_callable(function.as_raw(), args)
	}

	fn invoke_callable(
		&mut self,
		function: *const sys::vs_interop_value,
		args: &mut [Value],
	) -> Result<Value> {
		Self::invoke_nested(
			args,
			"invoke script callable from native callback",
			|args, output, result| unsafe {
				sys::vs_interop_call_context_invoke_callable_abi102(
					self.as_raw(),
					function,
					slice_ptr(args),
					args.len() as u64,
					output,
					result,
				)
			},
		)
	}

	fn invoke_nested(
		args: &mut [Value],
		action: &str,
		invoke: impl FnOnce(
			&[*mut sys::vs_interop_value],
			*mut sys::vs_interop_value,
			*mut sys::vs_interop_nested_result,
		) -> sys::vs_interop_status,
	) -> Result<Value> {
		let args = argument_ptrs(args);
		let mut output = Value::new()?;
		let mut result = sys::vs_interop_nested_result {
			struct_size: size_of::<sys::vs_interop_nested_result>() as u32,
			outcome: sys::VS_INTEROP_NESTED_FAILED,
			..Default::default()
		};
		check(invoke(&args, output.as_raw_mut(), &mut result), action)?;
		match result.outcome {
			sys::VS_INTEROP_NESTED_RETURNED => Ok(output),
			sys::VS_INTEROP_NESTED_EXITED => Err(Error::script_exit(result.exit_code)),
			_ => Err(Error::unexpected("invalid nested script invocation outcome")),
		}
	}
}

#[derive(Debug)]
pub struct Callable {
	raw: NonNull<sys::vs_interop_callable>,
	owner: CancelHandle,
}

impl Callable {
	pub fn is_valid(&self) -> bool {
		unsafe { sys::vs_interop_callable_is_valid(self.raw.as_ptr()) != 0 }
	}

	pub fn invoke(&mut self, session: &mut Session, args: &mut [Value]) -> Result<Value> {
		if !self.owner.same_session(&session.cancel_handle()) {
			return Err(Error::invalid("callable belongs to a different session"));
		}
		let args = argument_ptrs(args);
		let mut output = Value::new()?;
		session
			.operation("invoke retained script callable", |_, result| unsafe {
				sys::vs_interop_callable_invoke_abi102(
					self.raw.as_ptr(),
					slice_ptr(&args),
					args.len() as u64,
					output.as_raw_mut(),
					result,
				)
			})?
			.require_return()?;
		Ok(output)
	}
}

impl Drop for Callable {
	fn drop(&mut self) {
		unsafe { sys::vs_interop_callable_destroy(self.raw.as_ptr()) }
	}
}

impl Session {
	pub fn register_function(
		&mut self,
		name: &str,
		return_type: &NativeType,
		parameters: &[Parameter],
		callback: impl for<'a> Fn(&mut CallContext<'a>, &mut ValueMut<'a>) -> Result<()>
		+ Send
		+ Sync
		+ 'static,
	) -> Result<()> {
		let signature = NativeSignature::new(return_type, parameters)?;

		let function = Arc::new(HostFunction {
			callback: Box::new(callback),
			receiver_offset: 0,
		});
		let desc = sys::vs_interop_host_function_desc {
			struct_size: size_of::<sys::vs_interop_host_function_desc>() as u32,
			name: view(name),
			return_type: signature.return_type,
			parameters: slice_ptr(&signature.parameters),
			parameter_count: signature.parameters.len() as u64,
			callback: Some(HostFunction::call),
			user_data: Arc::as_ptr(&function).cast_mut().cast(),
			parameter_names: string_list(&signature.names),
			..Default::default()
		};
		self.host_functions.reserve(1);
		let status =
			unsafe { sys::vs_interop_session_register_host_function(self.as_raw(), &desc) };
		self.check_status(status, "register host function")?;
		self.host_functions.push(function);
		Ok(())
	}

	pub fn retain_callable(&mut self, function: &Value, weak_receiver: bool) -> Result<Callable> {
		let mut raw = ptr::null_mut();
		let status = unsafe {
			sys::vs_interop_session_retain_callable(
				self.as_raw(),
				function.as_raw(),
				1,
				weak_receiver.into(),
				&mut raw,
			)
		};
		self.check_status(status, "retain script callable")?;
		let raw = NonNull::new(raw)
			.ok_or_else(|| Error::unexpected("Interop returned a null callable"))?;
		Ok(Callable {
			raw,
			owner: self.cancel_handle(),
		})
	}
}
