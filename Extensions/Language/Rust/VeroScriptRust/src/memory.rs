// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{Error, Result, Session, Value, ValueRef, sys};
use std::ptr;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(u32)]
pub enum ByteOrder {
	Little = sys::VS_INTEROP_MEMORY_LITTLE,
	Big = sys::VS_INTEROP_MEMORY_BIG,
}

fn native_size(value: u64) -> Result<i64> {
	i64::try_from(value).map_err(|_| Error::invalid("memory size or offset exceeds int64"))
}

impl Session {
	pub fn memory_buffer(&mut self, size: u64) -> Result<Value> {
		let mut value = Value::new()?;
		let status = unsafe {
			sys::vs_interop_memory_create_buffer(
				self.as_raw(),
				ptr::null(),
				native_size(size)?,
				value.as_raw_mut(),
			)
		};
		self.check_status(status, "create memory buffer")?;
		Ok(value)
	}

	pub fn memory_size(&mut self, region: ValueRef<'_>) -> Result<u64> {
		let mut size = 0;
		let status = unsafe {
			sys::vs_interop_memory_size(self.as_raw(), ptr::null(), region.as_raw(), &mut size)
		};
		self.check_status(status, "query memory region size")?;
		u64::try_from(size)
			.map_err(|_| Error::unexpected("Interop returned a negative region size"))
	}

	pub fn memory_slice(
		&mut self,
		region: ValueRef<'_>,
		offset: u64,
		count: u64,
		read_only: bool,
	) -> Result<Value> {
		let mut value = Value::new()?;
		let status = unsafe {
			sys::vs_interop_memory_slice(
				self.as_raw(),
				ptr::null(),
				region.as_raw(),
				native_size(offset)?,
				native_size(count)?,
				read_only.into(),
				value.as_raw_mut(),
			)
		};
		self.check_status(status, "slice memory region")?;
		Ok(value)
	}

	pub fn memory_read(
		&mut self,
		region: ValueRef<'_>,
		offset: u64,
		numeric_type: u32,
		order: ByteOrder,
	) -> Result<Value> {
		let mut value = Value::new()?;
		let status = unsafe {
			sys::vs_interop_memory_read(
				self.as_raw(),
				ptr::null(),
				region.as_raw(),
				native_size(offset)?,
				numeric_type,
				order as u32,
				value.as_raw_mut(),
			)
		};
		self.check_status(status, "read memory numeric value")?;
		Ok(value)
	}

	pub fn memory_write(
		&mut self,
		region: ValueRef<'_>,
		offset: u64,
		numeric_type: u32,
		order: ByteOrder,
		value: ValueRef<'_>,
	) -> Result<()> {
		let status = unsafe {
			sys::vs_interop_memory_write(
				self.as_raw(),
				ptr::null(),
				region.as_raw(),
				native_size(offset)?,
				numeric_type,
				order as u32,
				value.as_raw(),
			)
		};
		self.check_status(status, "write memory numeric value")
	}
}
