// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	CallContext, Error, NativeType, Parameter, Result, Session, Value, ValueMut, ValueRef,
	binding::{HostFunction, NativeSignature, ffi_callback},
	error::{check, slice_ptr, string_list, view},
	session::CancelHandle,
	sys,
};
use std::{
	collections::HashMap,
	ffi::c_void,
	ptr,
	sync::{Arc, Mutex, Weak},
};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(u32)]
pub enum HostMemberKind {
	Constructor = sys::VS_INTEROP_HOST_CONSTRUCTOR,
	Method = sys::VS_INTEROP_HOST_METHOD,
	StaticMethod = sys::VS_INTEROP_HOST_STATIC_METHOD,
	PropertyGetter = sys::VS_INTEROP_HOST_PROPERTY_GETTER,
	PropertySetter = sys::VS_INTEROP_HOST_PROPERTY_SETTER,
	Field = sys::VS_INTEROP_HOST_FIELD,
	StaticConstant = sys::VS_INTEROP_HOST_STATIC_CONSTANT,
}

pub struct HostMember<'a> {
	pub name: &'a str,
	pub kind: HostMemberKind,
	pub return_type: &'a NativeType,
	pub parameters: &'a [Parameter],
	pub is_const: bool,
}

pub struct HostClass<T> {
	owner: CancelHandle,
	id: u32,
	name: Arc<str>,
	payloads: Arc<Payloads<T>>,
}

type Payloads<T> = Mutex<HashMap<usize, Weak<T>>>;

struct Payload<T> {
	payloads: Arc<Payloads<T>>,
	value: Arc<T>,
}

impl<T> Payload<T> {
	unsafe extern "C" fn release(raw: *mut c_void) {
		let _ = ffi_callback(|| {
			let payload = unsafe { Box::from_raw(raw.cast::<Payload<T>>()) };
			payload
				.payloads
				.lock()
				.unwrap_or_else(std::sync::PoisonError::into_inner)
				.remove(&raw.addr());
			drop(payload);
		});
	}
}

impl<T> Clone for HostClass<T> {
	fn clone(&self) -> Self {
		Self {
			owner: self.owner.clone(),
			id: self.id,
			name: Arc::clone(&self.name),
			payloads: Arc::clone(&self.payloads),
		}
	}
}

impl<T: Send + Sync + 'static> HostClass<T> {
	pub fn name(&self) -> &str {
		&self.name
	}

	pub fn native_type(&self) -> NativeType {
		NativeType {
			kind: sys::VS_INTEROP_NATIVE_HOST_OBJECT,
			name: self.name.to_string(),
			arguments: Vec::new(),
		}
	}

	pub fn value(&self, value: T) -> Result<Value> {
		self.shared_value(Arc::new(value))
	}

	pub fn shared_value(&self, value: Arc<T>) -> Result<Value> {
		let mut output = Value::new()?;
		self.set_shared_value(&mut output.as_mut(), value)?;
		Ok(output)
	}

	pub fn set_value(&self, target: &mut ValueMut<'_>, value: T) -> Result<()> {
		self.set_shared_value(target, Arc::new(value))
	}

	pub fn set_shared_value(&self, target: &mut ValueMut<'_>, value: Arc<T>) -> Result<()> {
		let payload = Box::new(Payload {
			payloads: Arc::clone(&self.payloads),
			value,
		});
		let weak = Arc::downgrade(&payload.value);
		let raw = Box::into_raw(payload).cast::<c_void>();
		self.payloads
			.lock()
			.unwrap_or_else(std::sync::PoisonError::into_inner)
			.insert(raw.addr(), weak);
		let status = unsafe {
			sys::vs_interop_value_set_host_object(
				target.as_raw(),
				self.id,
				view(&self.name),
				raw,
				Some(Payload::<T>::release),
			)
		};
		if status != sys::VS_INTEROP_STATUS_OK {
			// The C API consumes the payload only on success.
			unsafe { Payload::<T>::release(raw) };
		}
		check(status, "create Rust host object")
	}

	fn find_payload(&self, raw: *mut c_void) -> Result<Arc<T>> {
		// A host pointer may originate in another binding. Never cast it to a
		// Rust allocation until ownership has been established.
		self.payloads
			.lock()
			.unwrap_or_else(std::sync::PoisonError::into_inner)
			.get(&raw.addr())
			.and_then(Weak::upgrade)
			.ok_or_else(|| {
				Error::new(
					sys::VS_INTEROP_STATUS_TYPE_MISMATCH,
					"value does not contain an object owned by this Rust host class",
				)
			})
	}

	pub fn get(&self, value: ValueRef<'_>) -> Result<Arc<T>> {
		let mut id = 0;
		let mut name = sys::vs_interop_string_view::default();
		let mut raw = ptr::null_mut();
		check(
			unsafe {
				sys::vs_interop_value_get_host_object(value.as_raw(), &mut id, &mut name, &mut raw)
			},
			"read Rust host object",
		)?;
		self.find_payload(raw)
	}

	pub fn receiver(&self, context: &CallContext<'_>) -> Result<Arc<T>> {
		self.find_payload(unsafe { sys::vs_interop_call_context_host_this(context.as_raw()) })
	}

	pub fn register_member(
		&self,
		session: &mut Session,
		member: HostMember<'_>,
		callback: impl for<'a> Fn(&mut CallContext<'a>, &mut ValueMut<'a>) -> Result<()>
		+ Send
		+ Sync
		+ 'static,
	) -> Result<()> {
		if !self.owner.same_session(&session.cancel_handle()) {
			return Err(Error::invalid("host class belongs to a different session"));
		}

		let signature = NativeSignature::new(member.return_type, member.parameters)?;
		// Core exposes the implicit receiver as argument zero in its C ABI.
		let receiver_offset = u64::from(matches!(
			member.kind,
			HostMemberKind::Method
				| HostMemberKind::PropertyGetter
				| HostMemberKind::PropertySetter
				| HostMemberKind::Field
		));
		let function = Arc::new(HostFunction {
			callback: Box::new(callback),
			receiver_offset,
		});
		let desc = sys::vs_interop_host_member_desc {
			struct_size: size_of::<sys::vs_interop_host_member_desc>() as u32,
			kind: member.kind as u32,
			name: view(member.name),
			return_type: signature.return_type,
			parameters: slice_ptr(&signature.parameters),
			parameter_count: signature.parameters.len() as u64,
			callback: Some(HostFunction::call),
			user_data: Arc::as_ptr(&function).cast_mut().cast(),
			parameter_names: string_list(&signature.names),
			is_const_method: member.is_const.into(),
			..Default::default()
		};
		session.host_functions.reserve(1);
		let status = unsafe {
			sys::vs_interop_session_register_host_member(session.as_raw(), self.id, &desc)
		};
		session.check_status(status, "register Rust host member")?;
		session.host_functions.push(function);
		Ok(())
	}
}

impl Session {
	pub fn register_class<T: Send + Sync + 'static>(&mut self, name: &str) -> Result<HostClass<T>> {
		let desc = sys::vs_interop_host_type_desc {
			struct_size: size_of::<sys::vs_interop_host_type_desc>() as u32,
			name: view(name),
			kind: sys::VS_INTEROP_HOST_CLASS,
			..Default::default()
		};
		let mut id = 0;
		let status =
			unsafe { sys::vs_interop_session_register_host_type(self.as_raw(), &desc, &mut id) };
		self.check_status(status, "register Rust host class")?;
		Ok(HostClass {
			owner: self.cancel_handle(),
			id,
			name: name.into(),
			payloads: Arc::default(),
		})
	}
}
