// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::sys;
use std::{ffi::c_char, fmt, ptr, slice, str};

pub type Result<T> = std::result::Result<T, Error>;

#[derive(Debug, Clone)]
pub struct Error {
	pub status: u32,
	pub message: String,
	pub diagnostics: Vec<Diagnostic>,
	exit_code: Option<i32>,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Diagnostic {
	pub message: String,
	pub message_id: String,
	pub file: String,
	pub line: u32,
	pub column: u32,
	pub severity: u32,
}

impl Error {
	pub fn new(status: u32, message: impl Into<String>) -> Self {
		Self {
			status,
			message: message.into(),
			diagnostics: Vec::new(),
			exit_code: None,
		}
	}

	/// Returns the exact code when the script exited before returning a value.
	pub fn exit_code(&self) -> Option<i32> {
		self.exit_code
	}

	pub(crate) fn script_exit(code: i32) -> Self {
		Self {
			exit_code: Some(code),
			..Self::new(
				sys::VS_INTEROP_STATUS_ENGINE_ERROR,
				format!("script exited with code {code} before returning a value"),
			)
		}
	}

	pub(crate) fn invalid(message: impl Into<String>) -> Self {
		Self::new(sys::VS_INTEROP_STATUS_INVALID_ARGUMENT, message)
	}

	pub(crate) fn native(status: u32, action: &str) -> Self {
		Self::new(status, action)
	}

	pub(crate) fn unexpected(action: impl Into<String>) -> Self {
		Self::new(sys::VS_INTEROP_STATUS_INTERNAL_ERROR, action)
	}
}

impl fmt::Display for Error {
	fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
		write!(f, "{} (VeroScript status {})", self.message, self.status)
	}
}

impl std::error::Error for Error {}

pub(crate) fn check(status: u32, action: &str) -> Result<()> {
	match status {
		sys::VS_INTEROP_STATUS_OK => Ok(()),
		code => Err(Error::native(code, action)),
	}
}

pub(crate) fn view(text: &str) -> sys::vs_interop_string_view {
	view_bytes(text.as_bytes())
}

pub(crate) fn view_bytes(bytes: &[u8]) -> sys::vs_interop_string_view {
	sys::vs_interop_string_view {
		data: if bytes.is_empty() {
			ptr::null()
		}
		else
		{
			bytes.as_ptr().cast::<c_char>()
		},
		size: bytes.len() as u64,
	}
}

pub(crate) fn path_text(path: &std::path::Path) -> Result<&str> {
	path.to_str()
		.ok_or_else(|| Error::invalid("path must be representable as UTF-8"))
}

pub(crate) fn slice_ptr<T>(values: &[T]) -> *const T {
	if values.is_empty() {
		ptr::null()
	}
	else
	{
		values.as_ptr()
	}
}

pub(crate) fn string_list(values: &[sys::vs_interop_string_view]) -> sys::vs_interop_string_list {
	sys::vs_interop_string_list {
		values: slice_ptr(values),
		count: values.len() as u64,
	}
}

// Callers must keep the native view alive and immutable for the duration of the copy.
pub(crate) unsafe fn copy_bytes(data: *const u8, size: u64) -> Result<Vec<u8>> {
	if size == 0 {
		return Ok(Vec::new());
	}
	let len = usize::try_from(size).map_err(|_| Error::unexpected("invalid native view size"))?;
	if data.is_null() || len > isize::MAX as usize {
		return Err(Error::unexpected("invalid native view"));
	}
	Ok(unsafe { slice::from_raw_parts(data, len) }.to_vec())
}

pub(crate) unsafe fn copy_text(text: sys::vs_interop_string_view) -> Result<String> {
	String::from_utf8(unsafe { copy_bytes(text.data.cast(), text.size) }?)
		.map_err(|_| Error::new(sys::VS_INTEROP_STATUS_TYPE_MISMATCH, "invalid UTF-8 text"))
}

pub(crate) unsafe fn copy_display_text(text: sys::vs_interop_string_view) -> Result<String> {
	let bytes = unsafe { copy_bytes(text.data.cast(), text.size) }?;
	Ok(String::from_utf8_lossy(&bytes).into_owned())
}
