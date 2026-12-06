// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	Config, Error, Result, Session,
	config::{milliseconds, positive_limit},
	error::{check, path_text, slice_ptr, view},
	sys,
};
use std::{
	path::PathBuf,
	ptr::{self, NonNull},
	time::Duration,
};

#[derive(Debug, Clone)]
pub struct CompileExtensionRoot {
	pub path: PathBuf,
	pub registration_entry: String,
}

#[derive(Debug, Clone, Default)]
pub struct CompileOptions {
	pub allow_source_imports: bool,
	pub roots: Vec<CompileExtensionRoot>,
	pub configuration: Vec<(String, String)>,
	pub allowed_roots: Vec<PathBuf>,
	pub max_instructions: Option<u64>,
	pub timeout: Option<Duration>,
}

#[derive(Debug, Clone)]
pub struct AnnotationArgument {
	pub name: String,
	pub detail: String,
	pub documentation: String,
}

#[derive(Debug, Clone, Default)]
pub struct Annotation {
	pub name: String,
	pub detail: String,
	pub documentation: String,
	pub ignore_case: bool,
	pub arguments: Vec<AnnotationArgument>,
}

#[derive(Debug)]
pub struct ModuleEnvironment(NonNull<sys::vs_interop_module_environment>);

impl ModuleEnvironment {
	/// # Safety
	/// Supply a live, ABI-compatible handle and uphold the native providers'
	/// lifetime contracts, including any callback data they borrow.
	pub unsafe fn retain_raw(raw: *const sys::vs_interop_module_environment) -> Result<Self> {
		let mut retained = ptr::null_mut();
		check(
			unsafe { sys::vs_interop_module_environment_retain(raw, &mut retained) },
			"retain module environment",
		)?;
		NonNull::new(retained)
			.map(Self)
			.ok_or_else(|| Error::unexpected("Interop returned a null module environment"))
	}

	pub fn as_raw(&self) -> *const sys::vs_interop_module_environment {
		self.0.as_ptr()
	}
}

impl Drop for ModuleEnvironment {
	fn drop(&mut self) {
		unsafe { sys::vs_interop_module_environment_release(self.0.as_ptr()) }
	}
}

impl Session {
	pub fn configure_environment(
		&mut self,
		config: &Config,
		environment: Option<&ModuleEnvironment>,
	) -> Result<()> {
		let environment = environment.map_or(ptr::null(), ModuleEnvironment::as_raw);
		let status = config.with_native(|native| unsafe {
			sys::vs_interop_session_apply_config_with_environment(
				self.as_raw(),
				native,
				environment,
			)
		})?;
		self.check_status(status, "configure session module environment")
	}

	pub fn set_compile_options(&mut self, options: Option<&CompileOptions>) -> Result<()> {
		let status = match options {
			None => unsafe {
				sys::vs_interop_session_set_script_compile_options(self.as_raw(), ptr::null())
			},
			Some(options) => {
				let roots = options
					.roots
					.iter()
					.map(|root| {
						Ok(sys::vs_interop_compile_extension_root {
							path: view(path_text(&root.path)?),
							registration_entry: view(&root.registration_entry),
						})
					})
					.collect::<Result<Vec<_>>>()?;
				let configuration: Vec<_> = options
					.configuration
					.iter()
					.map(|(key, value)| sys::vs_interop_compile_configuration {
						key: view(key),
						value: view(value),
					})
					.collect();
				let allowed_roots = options
					.allowed_roots
					.iter()
					.map(|p| path_text(p).map(view))
					.collect::<Result<Vec<_>>>()?;
				let native = sys::vs_interop_script_compile_options {
					struct_size: size_of::<sys::vs_interop_script_compile_options>() as u32,
					allow_source_imports: options.allow_source_imports.into(),
					reserved: [0; 3],
					roots: slice_ptr(&roots),
					root_count: roots.len() as u64,
					configuration: slice_ptr(&configuration),
					configuration_count: configuration.len() as u64,
					max_instructions: positive_limit(options.max_instructions)?,
					timeout_milliseconds: milliseconds(options.timeout)?,
					allowed_roots: slice_ptr(&allowed_roots),
					allowed_root_count: allowed_roots.len() as u64,
				};
				unsafe {
					sys::vs_interop_session_set_script_compile_options(self.as_raw(), &native)
				}
			}
		};
		self.check_status(status, "configure script compile extensions")
	}

	pub fn register_annotation(&mut self, annotation: &Annotation) -> Result<()> {
		let args: Vec<_> = annotation
			.arguments
			.iter()
			.map(|arg| sys::vs_interop_annotation_argument_desc {
				struct_size: size_of::<sys::vs_interop_annotation_argument_desc>() as u32,
				name: view(&arg.name),
				detail: view(&arg.detail),
				documentation: view(&arg.documentation),
			})
			.collect();
		let native = sys::vs_interop_annotation_desc {
			struct_size: size_of::<sys::vs_interop_annotation_desc>() as u32,
			name: view(&annotation.name),
			detail: view(&annotation.detail),
			documentation: view(&annotation.documentation),
			arguments: slice_ptr(&args),
			argument_count: args.len() as u64,
			name_flags: if annotation.ignore_case {
				sys::VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE
			}
			else
			{
				0
			},
		};
		let status = unsafe { sys::vs_interop_session_register_annotation(self.as_raw(), &native) };
		self.check_status(status, "register annotation vocabulary")
	}

	pub fn register_type_alias(
		&mut self,
		name: &str,
		parameters: &[&str],
		target: &str,
	) -> Result<()> {
		let parameters: Vec<_> = parameters.iter().map(|param| view(param)).collect();
		let status = unsafe {
			sys::vs_interop_session_register_type_alias(
				self.as_raw(),
				view(name),
				crate::error::string_list(&parameters),
				view(target),
				view(""),
			)
		};
		self.check_status(status, "register host type alias")
	}
}
