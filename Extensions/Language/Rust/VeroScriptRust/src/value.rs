// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	Error, Result,
	error::{check, copy_bytes, copy_text, slice_ptr, view, view_bytes},
	runtime_info, sys,
};
use std::{
	marker::PhantomData,
	ptr::{self, NonNull},
	slice,
};

#[derive(Debug)]
pub struct Value(NonNull<sys::vs_interop_value>);

#[derive(Clone, Copy)]
pub struct ValueRef<'a>(NonNull<sys::vs_interop_value>, PhantomData<&'a Value>);

pub struct ValueMut<'a>(NonNull<sys::vs_interop_value>, PhantomData<&'a mut Value>);

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ValueKind(pub u32);

#[derive(Debug, Clone, Copy)]
pub enum Scalar<'a> {
	Null,
	Bool(bool),
	I8(i8),
	U8(u8),
	I16(i16),
	U16(u16),
	I32(i32),
	U32(u32),
	I64(i64),
	U64(u64),
	F32(f32),
	F64(f64),
	String(&'a str),
	StringBytes(&'a [u8]),
	WideString(&'a [u16]),
	Enum { name: &'a str, number: i64 },
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(u32)]
pub enum SequenceKind {
	Array = sys::VS_INTEROP_VALUE_ARRAY,
	Queue = sys::VS_INTEROP_VALUE_QUEUE,
	Stack = sys::VS_INTEROP_VALUE_STACK,
	Deque = sys::VS_INTEROP_VALUE_DEQUE,
	PriorityQueue = sys::VS_INTEROP_VALUE_PRIORITY_QUEUE,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(u32)]
pub enum MapKind {
	Map = sys::VS_INTEROP_VALUE_MAP,
	Ordered = sys::VS_INTEROP_VALUE_ORDERED_MAP,
	Multi = sys::VS_INTEROP_VALUE_MULTI_MAP,
	OrderedMulti = sys::VS_INTEROP_VALUE_ORDERED_MULTI_MAP,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(u32)]
pub enum SetKind {
	Set = sys::VS_INTEROP_VALUE_SET,
	Multi = sys::VS_INTEROP_VALUE_MULTI_SET,
	OrderedMulti = sys::VS_INTEROP_VALUE_ORDERED_MULTI_SET,
}

impl Value {
	pub fn new() -> Result<Self> {
		runtime_info()?;
		let mut raw = ptr::null_mut();
		check(
			unsafe { sys::vs_interop_value_create(&mut raw) },
			"create script value",
		)?;
		Self::from_owned(raw)
	}

	pub fn from_scalar(value: Scalar<'_>) -> Result<Self> {
		let mut result = Self::new()?;
		result.as_mut().set(value)?;
		Ok(result)
	}

	fn from_owned(raw: *mut sys::vs_interop_value) -> Result<Self> {
		NonNull::new(raw)
			.map(Self)
			.ok_or_else(|| Error::unexpected("Interop returned a null value"))
	}

	pub fn try_clone(&self) -> Result<Self> {
		self.as_ref().to_owned()
	}

	pub fn as_raw(&self) -> *const sys::vs_interop_value {
		self.0.as_ptr()
	}

	pub fn as_raw_mut(&mut self) -> *mut sys::vs_interop_value {
		self.0.as_ptr()
	}

	pub fn as_ref(&self) -> ValueRef<'_> {
		ValueRef(self.0, PhantomData)
	}

	pub fn as_mut(&mut self) -> ValueMut<'_> {
		ValueMut(self.0, PhantomData)
	}

	pub fn sequence(kind: SequenceKind, element_type: &str, elements: &[Value]) -> Result<Self> {
		let raw: Vec<_> = elements.iter().map(Value::as_raw).collect();
		let mut output = Self::new()?;
		check(
			unsafe {
				sys::vs_interop_value_create_sequence(
					output.as_raw_mut(),
					kind as u32,
					view(element_type),
					slice_ptr(&raw),
					raw.len() as u64,
				)
			},
			"construct script sequence",
		)?;
		Ok(output)
	}

	pub fn map(
		kind: MapKind,
		key_type: &str,
		value_type: &str,
		entries: &[(Value, Value)],
	) -> Result<Self> {
		let (keys, values): (Vec<_>, Vec<_>) = entries
			.iter()
			.map(|(k, v)| (k.as_raw(), v.as_raw()))
			.unzip();
		let mut output = Self::new()?;
		check(
			unsafe {
				sys::vs_interop_value_create_map_kind(
					output.as_raw_mut(),
					kind as u32,
					view(key_type),
					view(value_type),
					slice_ptr(&keys),
					slice_ptr(&values),
					entries.len() as u64,
				)
			},
			"construct script map",
		)?;
		Ok(output)
	}

	pub fn set(kind: SetKind, element_type: &str, elements: &[Value]) -> Result<Self> {
		let raw: Vec<_> = elements.iter().map(Value::as_raw).collect();
		let mut output = Self::new()?;
		check(
			unsafe {
				sys::vs_interop_value_create_set_kind(
					output.as_raw_mut(),
					kind as u32,
					view(element_type),
					slice_ptr(&raw),
					raw.len() as u64,
				)
			},
			"construct script set",
		)?;
		Ok(output)
	}

	pub fn channel(element_type: &str, capacity: Option<u64>) -> Result<Self> {
		let mut output = Self::new()?;
		let status = unsafe {
			match capacity {
				Some(capacity) => sys::vs_interop_value_create_bounded_channel(
					output.as_raw_mut(),
					view(element_type),
					capacity,
				),
				None => {
					sys::vs_interop_value_create_channel(output.as_raw_mut(), view(element_type))
				}
			}
		};
		check(status, "construct script channel")?;
		Ok(output)
	}
}

impl Drop for Value {
	fn drop(&mut self) {
		unsafe { sys::vs_interop_value_destroy(self.as_raw_mut()) }
	}
}

macro_rules! get_scalars {
	($(($name:ident, $ty:ty, $ffi:ident)),* $(,)?) => {$(
		pub fn $name(self) -> Result<$ty> {
			let mut result = <$ty>::default();
			check(unsafe { sys::$ffi(self.as_raw(), &mut result) }, concat!("read script ", stringify!($name)))?;
			Ok(result)
		}
	)*};
}

impl<'a> ValueRef<'a> {
	// Caller binds 'a to the owner or callback argument borrow.
	pub(crate) unsafe fn borrow(raw: *const sys::vs_interop_value) -> Result<Self> {
		NonNull::new(raw.cast_mut())
			.map(|raw| Self(raw, PhantomData))
			.ok_or_else(|| Error::unexpected("Interop returned a null borrowed value"))
	}

	pub fn as_raw(self) -> *const sys::vs_interop_value {
		self.0.as_ptr()
	}

	pub fn to_owned(self) -> Result<Value> {
		let mut raw = ptr::null_mut();
		check(
			unsafe { sys::vs_interop_value_clone(self.as_raw(), &mut raw) },
			"clone script value",
		)?;
		Value::from_owned(raw)
	}

	pub fn kind(self) -> ValueKind {
		ValueKind(unsafe { sys::vs_interop_value_get_kind(self.as_raw()) })
	}

	pub fn type_name(self) -> Result<String> {
		let mut raw = sys::vs_interop_string_view::default();
		check(
			unsafe { sys::vs_interop_value_get_type_name(self.as_raw(), &mut raw) },
			"read script type name",
		)?;
		unsafe { copy_text(raw) }
	}

	pub fn is_null(self) -> Result<bool> {
		let mut result = 0;
		check(
			unsafe { sys::vs_interop_value_is_null(self.as_raw(), &mut result) },
			"check whether script value is null",
		)?;
		Ok(result != 0)
	}

	get_scalars!(
		(i8, i8, vs_interop_value_get_int8),
		(u8, u8, vs_interop_value_get_uint8),
		(i16, i16, vs_interop_value_get_int16),
		(u16, u16, vs_interop_value_get_uint16),
		(i32, i32, vs_interop_value_get_int32),
		(u32, u32, vs_interop_value_get_uint32),
		(i64, i64, vs_interop_value_get_int64),
		(u64, u64, vs_interop_value_get_uint64),
		(f32, f32, vs_interop_value_get_float),
		(f64, f64, vs_interop_value_get_double),
	);

	pub fn boolean(self) -> Result<bool> {
		let mut result = 0;
		check(
			unsafe { sys::vs_interop_value_get_bool(self.as_raw(), &mut result) },
			"read script bool",
		)?;
		Ok(result != 0)
	}

	fn string_view(self) -> Result<sys::vs_interop_string_view> {
		let mut raw = sys::vs_interop_string_view::default();
		check(
			unsafe { sys::vs_interop_value_get_string(self.as_raw(), &mut raw) },
			"read script string",
		)?;
		Ok(raw)
	}

	pub fn string(self) -> Result<String> {
		unsafe { copy_text(self.string_view()?) }
	}

	pub fn string_bytes(self) -> Result<Vec<u8>> {
		let raw = self.string_view()?;
		unsafe { copy_bytes(raw.data.cast(), raw.size) }
	}

	pub fn wide_string(self) -> Result<Vec<u16>> {
		let (mut data, mut size) = (ptr::null(), 0);
		check(
			unsafe { sys::vs_interop_value_get_wstring(self.as_raw(), &mut data, &mut size) },
			"read script wstring",
		)?;
		if size == 0 {
			return Ok(Vec::new());
		}
		let size =
			usize::try_from(size).map_err(|_| Error::unexpected("invalid native wide string"))?;
		if data.is_null() || size > isize::MAX as usize / size_of::<u16>() {
			return Err(Error::unexpected("invalid native wide string"));
		}
		Ok(unsafe { slice::from_raw_parts(data, size) }.to_vec())
	}

	pub fn enum_value(self) -> Result<(String, i64)> {
		let mut raw = sys::vs_interop_string_view::default();
		let mut number = 0;
		check(
			unsafe { sys::vs_interop_value_get_enum(self.as_raw(), &mut raw, &mut number) },
			"read script enum",
		)?;
		Ok((unsafe { copy_text(raw) }?, number))
	}

	pub fn sequence_len(self) -> Result<u64> {
		let mut count = 0;
		check(
			unsafe { sys::vs_interop_value_sequence_count(self.as_raw(), &mut count) },
			"read sequence length",
		)?;
		Ok(count)
	}

	pub fn sequence_get(self, index: u64) -> Result<Value> {
		let mut output = Value::new()?;
		check(
			unsafe {
				sys::vs_interop_value_sequence_get(self.as_raw(), index, output.as_raw_mut())
			},
			"read sequence element",
		)?;
		Ok(output)
	}

	pub fn map_len(self) -> Result<u64> {
		let mut count = 0;
		check(
			unsafe { sys::vs_interop_value_map_count(self.as_raw(), &mut count) },
			"read map length",
		)?;
		Ok(count)
	}

	pub fn map_get(self, key: ValueRef<'_>) -> Result<Option<Value>> {
		let mut output = Value::new()?;
		let mut found = 0;
		check(
			unsafe {
				sys::vs_interop_value_map_get(
					self.as_raw(),
					key.as_raw(),
					output.as_raw_mut(),
					&mut found,
				)
			},
			"look up map entry",
		)?;
		Ok((found != 0).then_some(output))
	}

	pub fn set_len(self) -> Result<u64> {
		let mut count = 0;
		check(
			unsafe { sys::vs_interop_value_set_count(self.as_raw(), &mut count) },
			"read set length",
		)?;
		Ok(count)
	}

	pub fn set_contains(self, value: ValueRef<'_>) -> Result<bool> {
		let mut found = 0;
		check(
			unsafe {
				sys::vs_interop_value_set_contains(self.as_raw(), value.as_raw(), &mut found)
			},
			"look up set entry",
		)?;
		Ok(found != 0)
	}

	pub fn variant_has_value(self) -> Result<bool> {
		let mut present = 0;
		check(
			unsafe { sys::vs_interop_variant_has_value(self.as_raw(), &mut present) },
			"inspect variant",
		)?;
		Ok(present != 0)
	}

	pub fn variant_get(self) -> Result<Option<Value>> {
		if !self.variant_has_value()? {
			return Ok(None);
		}
		let mut output = Value::new()?;
		check(
			unsafe { sys::vs_interop_variant_get(self.as_raw(), output.as_raw_mut()) },
			"read variant value",
		)?;
		Ok(Some(output))
	}
}

impl<'a> ValueMut<'a> {
	// Caller binds 'a to a writable return/ref slot exposed by the C ABI.
	pub(crate) unsafe fn borrow(raw: *mut sys::vs_interop_value) -> Result<Self> {
		NonNull::new(raw)
			.map(|raw| Self(raw, PhantomData))
			.ok_or_else(|| Error::unexpected("Interop returned a null writable value"))
	}

	pub fn as_raw(&mut self) -> *mut sys::vs_interop_value {
		self.0.as_ptr()
	}

	pub fn as_ref(&self) -> ValueRef<'_> {
		ValueRef(self.0, PhantomData)
	}

	pub fn assign(&mut self, source: ValueRef<'_>) -> Result<()> {
		check(
			unsafe { sys::vs_interop_value_assign(self.as_raw(), source.as_raw()) },
			"assign script value",
		)
	}

	pub fn reset(&mut self) -> Result<()> {
		check(
			unsafe { sys::vs_interop_value_reset(self.as_raw()) },
			"reset script value",
		)
	}

	pub fn clear_variant(&mut self) -> Result<()> {
		check(
			unsafe { sys::vs_interop_value_set_variant_empty(self.as_raw()) },
			"clear variant",
		)
	}

	pub fn set(&mut self, value: Scalar<'_>) -> Result<()> {
		let raw = self.as_raw();
		let status = unsafe {
			match value {
				Scalar::Null => sys::vs_interop_value_set_null(raw),
				Scalar::Bool(value) => sys::vs_interop_value_set_bool(raw, value.into()),
				Scalar::I8(value) => sys::vs_interop_value_set_int8(raw, value),
				Scalar::U8(value) => sys::vs_interop_value_set_uint8(raw, value),
				Scalar::I16(value) => sys::vs_interop_value_set_int16(raw, value),
				Scalar::U16(value) => sys::vs_interop_value_set_uint16(raw, value),
				Scalar::I32(value) => sys::vs_interop_value_set_int32(raw, value),
				Scalar::U32(value) => sys::vs_interop_value_set_uint32(raw, value),
				Scalar::I64(value) => sys::vs_interop_value_set_int64(raw, value),
				Scalar::U64(value) => sys::vs_interop_value_set_uint64(raw, value),
				Scalar::F32(value) => sys::vs_interop_value_set_float(raw, value),
				Scalar::F64(value) => sys::vs_interop_value_set_double(raw, value),
				Scalar::String(value) => sys::vs_interop_value_set_string(raw, view(value)),
				Scalar::StringBytes(value) => {
					sys::vs_interop_value_set_string(raw, view_bytes(value))
				}
				Scalar::WideString(value) => {
					sys::vs_interop_value_set_wstring(raw, slice_ptr(value), value.len() as u64)
				}
				Scalar::Enum { name, number } => {
					sys::vs_interop_value_set_enum(raw, view(name), number)
				}
			}
		};
		check(status, "set script scalar")
	}
}
