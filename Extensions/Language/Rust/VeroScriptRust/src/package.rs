// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	Error, ModuleEnvironment, Result, RunResult, Session,
	error::{check, copy_bytes, copy_text, path_text, slice_ptr, view},
	runtime_info, sys,
};
use std::{
	path::Path,
	ptr::{self, NonNull},
};

pub(crate) struct Buffer(NonNull<sys::vs_interop_buffer>);

impl Buffer {
	// Caller transfers ownership of a native out buffer, which may be null.
	pub(crate) unsafe fn from_raw(raw: *mut sys::vs_interop_buffer) -> Option<Self> {
		NonNull::new(raw).map(Self)
	}

	pub(crate) fn bytes(&self) -> Result<Vec<u8>> {
		let view = unsafe { sys::vs_interop_buffer_view(self.0.as_ptr()) };
		unsafe { copy_bytes(view.data, view.size) }
	}

	pub(crate) fn text(&self) -> Result<String> {
		String::from_utf8(self.bytes()?)
			.map_err(|_| Error::unexpected("Interop returned non-UTF-8 text"))
	}
}

impl Drop for Buffer {
	fn drop(&mut self) {
		unsafe { sys::vs_interop_buffer_destroy(self.0.as_ptr()) }
	}
}

fn byte_view(bytes: &[u8]) -> sys::vs_interop_byte_view {
	sys::vs_interop_byte_view {
		data: slice_ptr(bytes),
		size: bytes.len() as u64,
	}
}

fn check_buffered(status: u32, action: &str, error: Option<Buffer>) -> Result<()> {
	if status == sys::VS_INTEROP_STATUS_OK {
		return Ok(());
	}
	let message = error
		.and_then(|buffer| buffer.text().ok())
		.filter(|message| !message.is_empty());
	Err(Error::new(
		status,
		message.unwrap_or_else(|| action.to_owned()),
	))
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(u32)]
pub enum PackageKind {
	Application = sys::VS_INTEROP_PACKAGE_APPLICATION,
	Library = sys::VS_INTEROP_PACKAGE_LIBRARY,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PackageMetadata {
	pub key: String,
	pub value: Vec<u8>,
}

#[derive(Debug, Clone)]
pub struct PackageOptions {
	pub kind: PackageKind,
	pub name: String,
	pub version: u64,
	pub host_metadata: Vec<PackageMetadata>,
	pub strip_debug_info: bool,
}

#[derive(Debug)]
pub struct Package(NonNull<sys::vs_interop_package>);

impl Package {
	pub fn read(bytes: &[u8]) -> Result<Self> {
		runtime_info()?;
		let (mut raw, mut error) = (ptr::null_mut(), ptr::null_mut());
		let status =
			unsafe { sys::vs_interop_package_read(byte_view(bytes), &mut raw, &mut error) };
		Self::finish(raw, error, status, "read compiled script package")
	}

	fn finish(
		raw: *mut sys::vs_interop_package,
		error: *mut sys::vs_interop_buffer,
		status: u32,
		action: &str,
	) -> Result<Self> {
		let package = NonNull::new(raw).map(Self);
		check_buffered(status, action, unsafe { Buffer::from_raw(error) })?;
		package.ok_or_else(|| Error::unexpected("Interop returned a null package"))
	}

	pub fn as_raw(&mut self) -> *mut sys::vs_interop_package {
		self.0.as_ptr()
	}

	pub fn kind(&self) -> Result<PackageKind> {
		match unsafe { sys::vs_interop_package_get_kind(self.0.as_ptr()) } {
			sys::VS_INTEROP_PACKAGE_APPLICATION => Ok(PackageKind::Application),
			sys::VS_INTEROP_PACKAGE_LIBRARY => Ok(PackageKind::Library),
			_ => Err(Error::unexpected(
				"Interop returned an unknown package kind",
			)),
		}
	}

	pub fn name(&self) -> Result<String> {
		unsafe { copy_text(sys::vs_interop_package_get_name(self.0.as_ptr())) }
	}

	pub fn version(&self) -> u64 {
		unsafe { sys::vs_interop_package_get_version(self.0.as_ptr()) }
	}

	pub fn metadata(&self) -> Result<Vec<PackageMetadata>> {
		let mut items = Vec::new();
		for index in 0..unsafe { sys::vs_interop_package_metadata_count(self.0.as_ptr()) } {
			let mut item = sys::vs_interop_package_metadata::default();
			check(
				unsafe { sys::vs_interop_package_get_metadata(self.0.as_ptr(), index, &mut item) },
				"read package metadata",
			)?;
			items.push(PackageMetadata {
				key: unsafe { copy_text(item.key) }?,
				value: unsafe { copy_bytes(item.value.data, item.value.size) }?,
			});
		}
		Ok(items)
	}
}

impl Drop for Package {
	fn drop(&mut self) {
		unsafe { sys::vs_interop_package_destroy(self.0.as_ptr()) }
	}
}

#[derive(Debug)]
pub struct ApplicationServices(NonNull<sys::vs_interop_application_services>);

impl ApplicationServices {
	pub fn new(options_json: &str, environment: Option<&ModuleEnvironment>) -> Result<Self> {
		runtime_info()?;
		let (mut raw, mut error) = (ptr::null_mut(), ptr::null_mut());
		let status = unsafe {
			sys::vs_interop_application_services_create(
				view(options_json),
				environment.map_or(ptr::null(), ModuleEnvironment::as_raw),
				&mut raw,
				&mut error,
			)
		};
		let services = NonNull::new(raw).map(Self);
		check_buffered(status, "create application services", unsafe {
			Buffer::from_raw(error)
		})?;
		services.ok_or_else(|| Error::unexpected("Interop returned null application services"))
	}

	pub fn read(&self, bytes: &[u8], signatures_json: &str) -> Result<Package> {
		let (mut raw, mut error) = (ptr::null_mut(), ptr::null_mut());
		let status = unsafe {
			sys::vs_interop_application_read(
				byte_view(bytes),
				view(signatures_json),
				self.0.as_ptr(),
				&mut raw,
				&mut error,
			)
		};
		Package::finish(raw, error, status, "read VeroScript application")
	}
}

impl Drop for ApplicationServices {
	fn drop(&mut self) {
		unsafe { sys::vs_interop_application_services_destroy(self.0.as_ptr()) }
	}
}

impl Session {
	pub fn load_package(&mut self, package: &mut Package, logical_path: &str) -> Result<RunResult> {
		self.operation("load compiled script package", |session, result| unsafe {
			sys::vs_interop_session_load_package_abi102(
				session,
				package.as_raw(),
				view(logical_path),
				result,
			)
		})
	}

	pub fn reload_package(
		&mut self,
		package: &mut Package,
		logical_path: &str,
	) -> Result<RunResult> {
		self.operation("reload compiled script package", |session, result| unsafe {
			sys::vs_interop_session_reload_package_abi102(
				session,
				package.as_raw(),
				view(logical_path),
				result,
			)
		})
	}

	pub fn load_application(
		&mut self,
		path: impl AsRef<Path>,
		services: &ApplicationServices,
	) -> Result<RunResult> {
		let path = view(path_text(path.as_ref())?);
		self.operation("load VeroScript application", |session, result| unsafe {
			sys::vs_interop_session_load_application_abi102(session, path, services.0.as_ptr(), result)
		})
	}

	pub fn build_package_file(
		&mut self,
		path: impl AsRef<Path>,
		options: &PackageOptions,
	) -> Result<Vec<u8>> {
		let path = view(path_text(path.as_ref())?);
		let metadata: Vec<_> = options
			.host_metadata
			.iter()
			.map(|item| sys::vs_interop_package_metadata {
				key: view(&item.key),
				value: byte_view(&item.value),
			})
			.collect();
		let opts = sys::vs_interop_package_build_options {
			struct_size: size_of::<sys::vs_interop_package_build_options>() as u32,
			kind: options.kind as u32,
			package_name: view(&options.name),
			package_version: options.version,
			host_metadata: slice_ptr(&metadata),
			host_metadata_count: metadata.len() as u64,
			strip_debug_info: options.strip_debug_info.into(),
			reserved_u8: [0; 7],
		};
		let mut raw = ptr::null_mut();
		let result = self.operation("build compiled script package", |session, result| unsafe {
			sys::vs_interop_session_build_package_file_abi102(session, path, &opts, &mut raw, result)
		});
		let buffer = unsafe { Buffer::from_raw(raw) };
		result?;
		buffer
			.ok_or_else(|| Error::unexpected("Interop returned a null package buffer"))?
			.bytes()
	}
}
