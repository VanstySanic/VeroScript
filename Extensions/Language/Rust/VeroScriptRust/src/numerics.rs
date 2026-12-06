// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	Result, Session, Value, ValueRef,
	error::{check, view},
	sys,
};
use std::ptr;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(u32)]
pub enum ExactNumberKind {
	BigInt = 1,
	Rational = 2,
}

impl ValueRef<'_> {
	pub fn exact_number_kind(self) -> Option<ExactNumberKind> {
		match unsafe { sys::vs_interop_value_numeric_kind(self.as_raw()) } {
			1 => Some(ExactNumberKind::BigInt),
			2 => Some(ExactNumberKind::Rational),
			_ => None,
		}
	}
}

impl Session {
	pub fn variant(&mut self, type_name: &str, payload: ValueRef<'_>) -> Result<Value> {
		let mut output = Value::new()?;
		let status = unsafe {
			sys::vs_interop_value_set_variant(
				self.as_raw(),
				output.as_raw_mut(),
				view(type_name),
				payload.as_raw(),
			)
		};
		self.check_status(status, "box variant value")?;
		Ok(output)
	}

	pub fn parse_exact_number(&mut self, kind: ExactNumberKind, text: &str) -> Result<Value> {
		let mut output = Value::new()?;
		let status = unsafe {
			sys::vs_interop_numeric_parse(
				self.as_raw(),
				ptr::null(),
				kind as u32,
				view(text),
				output.as_raw_mut(),
			)
		};
		self.check_status(status, "parse exact number")?;
		Ok(output)
	}

	pub fn exact_number_text(&mut self, number: ValueRef<'_>) -> Result<String> {
		let mut output = Value::new()?;
		let status = unsafe {
			sys::vs_interop_numeric_to_text(
				self.as_raw(),
				ptr::null(),
				number.as_raw(),
				output.as_raw_mut(),
			)
		};
		self.check_status(status, "format exact number")?;
		output.as_ref().string()
	}

	pub fn set_numeric_limits(&mut self, limits: &sys::vs_interop_numeric_limits) -> Result<()> {
		let native = sys::vs_interop_numeric_limits {
			struct_size: size_of::<sys::vs_interop_numeric_limits>() as u32,
			..*limits
		};
		check(
			unsafe { sys::vs_interop_session_set_numeric_limits(self.as_raw(), &native) },
			"configure numeric limits",
		)
	}
}
