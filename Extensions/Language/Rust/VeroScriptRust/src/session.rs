// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	Config, Diagnostic, Error, Result, RunMode, Value,
	binding::{HostFunction, argument_ptrs, ffi_callback},
	error::{check, copy_display_text, copy_text, path_text, slice_ptr, view},
	package::Buffer,
	sys,
};
use std::{
	ffi::c_void,
	path::Path,
	ptr::{self, NonNull},
	sync::{
		Arc, Mutex, OnceLock,
		atomic::{AtomicBool, Ordering},
	},
};

#[derive(Debug)]
pub struct RuntimeInfo {
	pub abi_version: u32,
	pub version: String,
	pub platform: String,
	pub capabilities: u64,
	pub compile_capabilities: u64,
}

pub fn runtime_info() -> Result<&'static RuntimeInfo> {
	static INFO: OnceLock<RuntimeInfo> = OnceLock::new();
	if let Some(info) = INFO.get() {
		return Ok(info);
	}
	let abi = unsafe { sys::vs_interop_get_abi_version() };
	if abi != sys::VS_INTEROP_ABI_VERSION {
		return Err(Error::new(
			sys::VS_INTEROP_STATUS_UNSUPPORTED,
			format!(
				"Interop ABI mismatch: expected {}, received {abi}",
				sys::VS_INTEROP_ABI_VERSION
			),
		));
	}
	let version = unsafe { copy_text(sys::vs_interop_get_runtime_version()) }?;
	let mut components = version
		.split_ascii_whitespace()
		.next()
		.unwrap_or_default()
		.split('.');
	let numbers = [
		components.next().and_then(|part| part.parse::<u32>().ok()),
		components.next().and_then(|part| part.parse::<u32>().ok()),
		components.next().and_then(|part| part.parse::<u32>().ok()),
	];
	if !matches!(numbers, [Some(major), Some(minor), Some(patch)] if (major, minor, patch) >= (0, 3, 1))
		|| components.next().is_some()
	{
		return Err(Error::new(
			sys::VS_INTEROP_STATUS_UNSUPPORTED,
			format!(
				"Rust 0.3.1 requires a compatible VeroScript runtime >= 0.3.1; received {version:?}"
			),
		));
	}
	let info = RuntimeInfo {
		abi_version: abi,
		version,
		platform: unsafe { copy_text(sys::vs_interop_get_host_platform()) }?,
		capabilities: unsafe { sys::vs_interop_get_capabilities() },
		compile_capabilities: unsafe { sys::vs_interop_get_compile_capabilities() },
	};
	Ok(INFO.get_or_init(|| info))
}

pub type OutputCallback = dyn Fn(&[u8]) + Send + Sync;
pub type ConsoleWriteCallback = dyn Fn(&[u8]) -> bool + Send + Sync;

#[derive(Default)]
pub struct OutputCallbacks {
	pub print: Option<Box<OutputCallback>>,
	pub diagnostic: Option<Box<OutputCallback>>,
	pub write: Option<Box<ConsoleWriteCallback>>,
}

struct Output {
	callbacks: OutputCallbacks,
	panicked: AtomicBool,
}

impl Output {
	fn with_text<T: Copy>(
		&self,
		raw: sys::vs_interop_string_view,
		fallback: T,
		callback: impl FnOnce(&[u8]) -> T,
	) -> T {
		let Ok(len) = usize::try_from(raw.size) else {
			return fallback;
		};
		let bytes = if len == 0 {
			&[]
		}
		else if raw.data.is_null() || len > isize::MAX as usize
		{
			return fallback;
		}
		else
		{
			// The C host keeps the line alive throughout the callback.
			unsafe { std::slice::from_raw_parts(raw.data.cast(), len) }
		};
		match ffi_callback(|| callback(bytes)) {
			Ok(value) => value,
			Err(()) => {
				self.panicked.store(true, Ordering::Relaxed);
				fallback
			}
		}
	}

	unsafe extern "C" fn print(raw: sys::vs_interop_string_view, data: *mut c_void) {
		let output = unsafe { &*data.cast::<Self>() };
		if let Some(callback) = &output.callbacks.print {
			output.with_text(raw, (), callback);
		}
	}

	unsafe extern "C" fn diagnostic(raw: sys::vs_interop_string_view, data: *mut c_void) {
		let output = unsafe { &*data.cast::<Self>() };
		if let Some(callback) = &output.callbacks.diagnostic {
			output.with_text(raw, (), callback);
		}
	}

	unsafe extern "C" fn write(raw: sys::vs_interop_string_view, data: *mut c_void) -> u8 {
		let output = unsafe { &*data.cast::<Self>() };
		output
			.callbacks
			.write
			.as_ref()
			.is_some_and(|callback| output.with_text(raw, false, callback))
			.into()
	}
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RunResult {
	pub exit_code: i32,
	pub exit_requested: bool,
	pub diagnostic_count: u32,
}

impl RunResult {
	pub(crate) fn require_return(self) -> Result<()> {
		if self.exit_requested {
			return Err(Error::new(
				sys::VS_INTEROP_STATUS_ENGINE_ERROR,
				format!(
					"script exited with code {} before returning a value",
					self.exit_code
				),
			));
		}
		Ok(())
	}
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct VmBackendInfo {
	pub selected: bool,
	pub frozen: bool,
	pub id: String,
	pub version: String,
	pub target: String,
	pub library_path: String,
	pub capabilities: u64,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct JitBackendInfo {
	pub external: bool,
	pub id: String,
	pub target: String,
	pub capabilities: u64,
	pub native_code: bool,
}

#[derive(Debug)]
struct CancelTarget(NonNull<sys::vs_interop_session>);

// Only request_cancel can access this pointer on another thread. The lock
// serializes that access with detaching it before owner-thread destruction.
unsafe impl Send for CancelTarget {}

#[derive(Clone, Debug)]
pub struct CancelHandle(Arc<Mutex<Option<CancelTarget>>>);

impl CancelHandle {
	pub(crate) fn same_session(&self, other: &Self) -> bool {
		Arc::ptr_eq(&self.0, &other.0)
	}

	pub fn cancel(&self) -> Result<()> {
		let target = self
			.0
			.lock()
			.unwrap_or_else(std::sync::PoisonError::into_inner);
		let status = match target.as_ref() {
			Some(target) => unsafe { sys::vs_interop_session_request_cancel(target.0.as_ptr()) },
			None => sys::VS_INTEROP_STATUS_EXPIRED,
		};
		check(status, "request execution cancellation")
	}
}

// The session and values are thread-confined. The separate CancelHandle may be shared.
pub struct Session {
	raw: NonNull<sys::vs_interop_session>,
	cancel: CancelHandle,
	output: Option<Arc<Output>>,
	// The ABI retains each callback's address across vector growth.
	pub(crate) host_functions: Vec<Arc<HostFunction>>,
	pub(crate) interceptor: Option<Arc<crate::instance::Interceptor>>,
	pub(crate) observer: Option<Arc<crate::instance::Observer>>,
}

impl Session {
	pub fn new() -> Result<Self> {
		Self::create(OutputCallbacks::default())
	}

	pub fn create(callbacks: OutputCallbacks) -> Result<Self> {
		runtime_info()?;
		let output = (callbacks.print.is_some()
			|| callbacks.diagnostic.is_some()
			|| callbacks.write.is_some())
		.then(|| {
			Arc::new(Output {
				callbacks,
				panicked: AtomicBool::new(false),
			})
		});
		let opts = output
			.as_ref()
			.map(|output| sys::vs_interop_session_options {
				struct_size: size_of::<sys::vs_interop_session_options>() as u32,
				print_callback: output.callbacks.print.as_ref().map(|_| Output::print as _),
				diagnostic_callback: output
					.callbacks
					.diagnostic
					.as_ref()
					.map(|_| Output::diagnostic as _),
				console_write_callback: output.callbacks.write.as_ref().map(|_| Output::write as _),
				user_data: Arc::as_ptr(output).cast_mut().cast(),
				..Default::default()
			});
		let mut raw = ptr::null_mut();
		check(
			unsafe {
				sys::vs_interop_session_create(
					opts.as_ref().map_or(ptr::null(), ptr::from_ref),
					&mut raw,
				)
			},
			"create session",
		)?;
		let raw = NonNull::new(raw)
			.ok_or_else(|| Error::unexpected("Interop returned a null session"))?;
		Ok(Self {
			raw,
			cancel: CancelHandle(Arc::new(Mutex::new(Some(CancelTarget(raw))))),
			output,
			host_functions: Vec::new(),
			interceptor: None,
			observer: None,
		})
	}

	pub fn as_raw(&self) -> *mut sys::vs_interop_session {
		self.raw.as_ptr()
	}

	pub fn cancel_handle(&self) -> CancelHandle {
		self.cancel.clone()
	}

	pub fn take_output_callback_failure(&self) -> bool {
		self.output
			.as_ref()
			.is_some_and(|output| output.panicked.swap(false, Ordering::Relaxed))
	}

	pub fn configure(&mut self, config: &Config) -> Result<()> {
		let status = config.with_native(|native| unsafe {
			sys::vs_interop_session_apply_config(self.as_raw(), native)
		})?;
		self.check_status(status, "configure session")
	}

	pub fn set_vm_backend(&mut self, selection: &str) -> Result<()> {
		let status =
			unsafe { sys::vs_interop_session_set_vm_backend(self.as_raw(), view(selection)) };
		self.check_backend_status(status, "select VM backend")
	}

	pub fn vm_backend(&self) -> Result<VmBackendInfo> {
		let mut raw = sys::vs_interop_vm_backend_info {
			struct_size: size_of::<sys::vs_interop_vm_backend_info>() as u32,
			..Default::default()
		};
		check(
			unsafe { sys::vs_interop_session_get_vm_backend_info(self.as_raw(), &mut raw) },
			"query VM backend",
		)?;
		Ok(VmBackendInfo {
			selected: raw.flags & sys::VS_INTEROP_VM_SELECTED != 0,
			frozen: raw.flags & sys::VS_INTEROP_VM_FROZEN != 0,
			id: unsafe { copy_text(raw.id) }?,
			version: unsafe { copy_text(raw.version) }?,
			target: unsafe { copy_text(raw.target) }?,
			library_path: unsafe { copy_text(raw.library_path) }?,
			capabilities: raw.capabilities,
		})
	}

	pub fn set_jit_backend(&mut self, selection: &str) -> Result<()> {
		let status =
			unsafe { sys::vs_interop_session_set_jit_backend(self.as_raw(), view(selection)) };
		self.check_backend_status(status, "select JIT backend")
	}

	pub fn jit_backend(&self) -> Result<JitBackendInfo> {
		let mut raw = sys::vs_interop_jit_backend_info {
			struct_size: size_of::<sys::vs_interop_jit_backend_info>() as u32,
			..Default::default()
		};
		check(
			unsafe { sys::vs_interop_session_get_jit_backend_info(self.as_raw(), &mut raw) },
			"query JIT backend",
		)?;
		Ok(JitBackendInfo {
			external: raw.backend == sys::VS_INTEROP_JIT_BACKEND_EXTERNAL,
			id: unsafe { copy_text(raw.id) }?,
			target: unsafe { copy_text(raw.target) }?,
			capabilities: raw.capabilities,
			native_code: raw.native_code != 0,
		})
	}

	pub fn set_jit_policy(&mut self, policy: &sys::vs_interop_jit_policy) -> Result<()> {
		let native = sys::vs_interop_jit_policy {
			struct_size: size_of::<sys::vs_interop_jit_policy>() as u32,
			..*policy
		};
		let status = unsafe { sys::vs_interop_session_set_jit_policy(self.as_raw(), &native) };
		self.check_status(status, "set JIT policy")
	}

	pub fn jit_stats(&self) -> Result<sys::vs_interop_jit_stats> {
		let mut raw = sys::vs_interop_jit_stats {
			struct_size: size_of::<sys::vs_interop_jit_stats>() as u32,
			..Default::default()
		};
		check(
			unsafe { sys::vs_interop_session_get_last_jit_stats(self.as_raw(), &mut raw) },
			"query JIT statistics",
		)?;
		Ok(raw)
	}

	pub fn load_source(&mut self, source: &str, file_label: &str) -> Result<RunResult> {
		self.operation("load VeroScript source", |session, result| unsafe {
			sys::vs_interop_session_load_source(session, view(source), view(file_label), result)
		})
	}

	pub fn load_file(&mut self, path: impl AsRef<Path>) -> Result<RunResult> {
		let path = view(path_text(path.as_ref())?);
		self.operation("load VeroScript file", |session, result| unsafe {
			sys::vs_interop_session_load_file(session, path, result)
		})
	}

	pub fn run(&mut self, mode: RunMode) -> Result<RunResult> {
		self.operation("run VeroScript", |session, result| unsafe {
			sys::vs_interop_session_run(session, mode as u32, result)
		})
	}

	pub fn clear(&mut self) -> Result<()> {
		let status = unsafe { sys::vs_interop_session_clear(self.as_raw()) };
		self.check_status(status, "clear session")
	}

	pub fn is_loaded(&self) -> bool {
		unsafe { sys::vs_interop_session_is_loaded(self.as_raw()) != 0 }
	}

	pub fn set_input(&mut self, input: &str) -> Result<()> {
		let status = unsafe { sys::vs_interop_session_set_input(self.as_raw(), view(input)) };
		self.check_status(status, "set script input")
	}

	pub fn set_hot_reload(&mut self, enabled: bool) -> Result<()> {
		let status = unsafe {
			sys::vs_interop_session_set_hot_reload_enabled(self.as_raw(), enabled.into())
		};
		self.check_status(status, "configure hot reload")
	}

	pub fn hot_reload_enabled(&self) -> bool {
		unsafe { sys::vs_interop_session_is_hot_reload_enabled(self.as_raw()) != 0 }
	}

	pub fn reload(&mut self) -> Result<RunResult> {
		self.operation("reload VeroScript", |session, result| unsafe {
			sys::vs_interop_session_reload(session, result)
		})
	}

	pub fn reload_status(&self) -> Result<sys::vs_interop_reload_status> {
		let mut raw = sys::vs_interop_reload_status {
			struct_size: size_of::<sys::vs_interop_reload_status>() as u32,
			..Default::default()
		};
		check(
			unsafe { sys::vs_interop_session_get_reload_status(self.as_raw(), &mut raw) },
			"query reload status",
		)?;
		Ok(raw)
	}

	pub fn call(&mut self, name: &str, args: &mut [Value]) -> Result<Value> {
		let args = argument_ptrs(args);
		self.value_operation("call script function", |session, value, result| unsafe {
			sys::vs_interop_session_call_function(
				session,
				view(name),
				slice_ptr(&args),
				args.len() as u64,
				value,
				result,
			)
		})
	}

	pub fn call_method(
		&mut self,
		receiver: &Value,
		name: &str,
		args: &mut [Value],
	) -> Result<Value> {
		let args = argument_ptrs(args);
		self.value_operation("call script method", |session, value, result| unsafe {
			sys::vs_interop_session_call_method(
				session,
				receiver.as_raw(),
				view(name),
				slice_ptr(&args),
				args.len() as u64,
				value,
				result,
			)
		})
	}

	pub fn construct(&mut self, name: &str, args: &mut [Value]) -> Result<Value> {
		let args = argument_ptrs(args);
		self.value_operation("construct script object", |session, value, result| unsafe {
			sys::vs_interop_session_construct_object(
				session,
				view(name),
				slice_ptr(&args),
				args.len() as u64,
				value,
				result,
			)
		})
	}

	pub fn get_field(&mut self, receiver: &Value, name: &str) -> Result<Value> {
		self.value_operation("read script field", |session, value, result| unsafe {
			sys::vs_interop_session_get_field(session, receiver.as_raw(), view(name), value, result)
		})
	}

	pub fn set_field(&mut self, receiver: &Value, name: &str, value: &Value) -> Result<()> {
		self.operation("write script field", |session, result| unsafe {
			sys::vs_interop_session_set_field(
				session,
				receiver.as_raw(),
				view(name),
				value.as_raw(),
				result,
			)
		})
		.map(|_| ())
	}

	pub fn get_global(&mut self, name: &str) -> Result<Value> {
		self.value_operation("read script global", |session, value, result| unsafe {
			sys::vs_interop_session_get_global(session, view(name), value, result)
		})
	}

	pub fn set_global(&mut self, name: &str, value: &Value) -> Result<()> {
		self.operation("write script global", |session, result| unsafe {
			sys::vs_interop_session_set_global(session, view(name), value.as_raw(), result)
		})
		.map(|_| ())
	}

	pub fn reflection_json(&mut self) -> Result<String> {
		self.export_json(
			sys::vs_interop_session_export_reflection_json,
			"export reflection",
		)
	}

	pub fn bindings_json(&mut self) -> Result<String> {
		self.export_json(
			sys::vs_interop_session_export_bindings_json,
			"export host bindings",
		)
	}

	pub fn diagnostics(&self) -> Result<Vec<Diagnostic>> {
		let mut diagnostics = Vec::new();
		for index in 0..unsafe { sys::vs_interop_session_diagnostic_count(self.as_raw()) } {
			let mut raw = sys::vs_interop_diagnostic {
				struct_size: size_of::<sys::vs_interop_diagnostic>() as u32,
				..Default::default()
			};
			let mut severity = 0;
			check(
				unsafe { sys::vs_interop_session_get_diagnostic(self.as_raw(), index, &mut raw) },
				"read diagnostic",
			)?;
			check(
				unsafe {
					sys::vs_interop_session_get_diagnostic_severity(
						self.as_raw(),
						index,
						&mut severity,
					)
				},
				"read diagnostic severity",
			)?;
			diagnostics.push(Diagnostic {
				message: unsafe { copy_display_text(raw.message) }?,
				message_id: unsafe { copy_display_text(raw.message_id) }?,
				file: unsafe { copy_display_text(raw.file_label) }?,
				line: raw.line,
				column: raw.column,
				severity,
			});
		}
		Ok(diagnostics)
	}

	pub(crate) fn check_status(&self, status: u32, action: &str) -> Result<()> {
		if status == sys::VS_INTEROP_STATUS_OK {
			return Ok(());
		}
		let mut error = Error::native(status, action);
		if matches!(
			status,
			sys::VS_INTEROP_STATUS_ENGINE_ERROR | sys::VS_INTEROP_STATUS_CALLBACK_ERROR
		) {
			if let Some(message) = self.last_error() {
				error.message = message;
			}
			error.diagnostics = self.diagnostics().unwrap_or_default();
		}
		Err(error)
	}

	pub(crate) fn operation(
		&mut self,
		action: &str,
		operation: impl FnOnce(*mut sys::vs_interop_session, &mut sys::vs_interop_run_result) -> u32,
	) -> Result<RunResult> {
		let mut native = run_result();
		let status = operation(self.as_raw(), &mut native);
		self.check_status(status, action)?;
		finish_run(native, action)
	}

	fn value_operation(
		&mut self,
		action: &str,
		operation: impl FnOnce(
			*mut sys::vs_interop_session,
			*mut sys::vs_interop_value,
			&mut sys::vs_interop_run_result,
		) -> u32,
	) -> Result<Value> {
		let mut value = Value::new()?;
		self.operation(action, |session, result| {
			operation(session, value.as_raw_mut(), result)
		})?
		.require_return()?;
		Ok(value)
	}

	fn check_backend_status(&self, status: u32, action: &str) -> Result<()> {
		if status == sys::VS_INTEROP_STATUS_INVALID_ARGUMENT {
			if let Some(message) = self.last_error() {
				return Err(Error::new(status, message));
			}
		}
		self.check_status(status, action)
	}

	pub fn last_error(&self) -> Option<String> {
		let mut size = 0;
		let status = unsafe {
			sys::vs_interop_session_copy_last_error(self.as_raw(), ptr::null_mut(), 0, &mut size)
		};
		if !matches!(
			status,
			sys::VS_INTEROP_STATUS_OK | sys::VS_INTEROP_STATUS_BUFFER_TOO_SMALL
		) || size <= 1
		{
			return None;
		}
		let mut bytes = vec![0; usize::try_from(size).ok()?];
		let status = unsafe {
			sys::vs_interop_session_copy_last_error(
				self.as_raw(),
				bytes.as_mut_ptr().cast(),
				size,
				&mut size,
			)
		};
		if status != sys::VS_INTEROP_STATUS_OK {
			return None;
		}
		bytes.truncate(usize::try_from(size.checked_sub(1)?).ok()?);
		Some(String::from_utf8_lossy(&bytes).into_owned())
	}

	fn export_json(
		&mut self,
		func: unsafe extern "C" fn(
			*mut sys::vs_interop_session,
			*mut *mut sys::vs_interop_buffer,
		) -> u32,
		action: &str,
	) -> Result<String> {
		let mut raw = ptr::null_mut();
		let status = unsafe { func(self.as_raw(), &mut raw) };
		let buffer = unsafe { Buffer::from_raw(raw) };
		self.check_status(status, action)?;
		buffer
			.ok_or_else(|| Error::unexpected("Interop returned a null buffer"))?
			.text()
	}
}

impl Drop for Session {
	fn drop(&mut self) {
		self.cancel
			.0
			.lock()
			.unwrap_or_else(std::sync::PoisonError::into_inner)
			.take();
		// Safe operations neither reenter the owner APIs nor invoke on a foreign
		// thread. Callback state stays owned until native destruction completes.
		let status = unsafe { sys::vs_interop_session_destroy(self.as_raw()) };
		debug_assert_eq!(status, sys::VS_INTEROP_STATUS_OK);
	}
}

pub(crate) fn run_result() -> sys::vs_interop_run_result {
	sys::vs_interop_run_result {
		struct_size: size_of::<sys::vs_interop_run_result>() as u32,
		..Default::default()
	}
}

pub(crate) fn finish_run(raw: sys::vs_interop_run_result, action: &str) -> Result<RunResult> {
	if raw.success == 0 {
		return Err(Error::unexpected(format!(
			"Interop did not complete: {action}"
		)));
	}
	Ok(RunResult {
		exit_code: raw.exit_code,
		exit_requested: raw.exit_requested != 0,
		diagnostic_count: raw.diagnostic_count,
	})
}
