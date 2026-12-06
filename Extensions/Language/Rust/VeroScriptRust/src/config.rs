// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::error::{path_text, slice_ptr, string_list, view};
use crate::{Error, Result, sys};
use std::{path::PathBuf, time::Duration};

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
#[repr(u32)]
pub enum ExecutionBackend {
	#[default]
	Vm = sys::VS_INTEROP_BACKEND_VM,
	Mixed = sys::VS_INTEROP_BACKEND_MIXED,
	Jit = sys::VS_INTEROP_BACKEND_JIT,
}

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
#[repr(u32)]
pub enum RunMode {
	Eval = sys::VS_INTEROP_RUN_EVAL,
	#[default]
	Script = sys::VS_INTEROP_RUN_SCRIPT,
	EvalOnce = sys::VS_INTEROP_RUN_EVAL_ONCE,
}

#[derive(Debug, Clone, Default)]
pub struct PredefinedMacro {
	pub name: String,
	pub parameters: Vec<String>,
	pub body: String,
	pub source_name: String,
	pub variadic: bool,
}

#[derive(Debug, Clone, Default)]
pub struct ExecutionControl {
	pub cancellable: bool,
	pub max_instructions: Option<u64>,
	pub timeout: Option<Duration>,
	pub allowed_script_capabilities: Option<u32>,
}

#[derive(Debug, Clone, Default)]
pub struct Config {
	pub import_paths: Vec<PathBuf>,
	pub implicit_import_paths: Vec<PathBuf>,
	pub stdlib_search_paths: Vec<PathBuf>,
	pub script_args: Vec<String>,
	pub defines: Vec<String>,
	pub source_overlays: Vec<(PathBuf, String)>,
	pub predefined_macros: Vec<PredefinedMacro>,
	pub bytecode_cache_directory: Option<PathBuf>,
	pub use_bytecode_cache: bool,
	pub allow_circular_imports: bool,
	pub allow_project_wide_access: bool,
	pub max_call_depth: Option<u64>,
	pub execution_backend: ExecutionBackend,
	pub execution: ExecutionControl,
}

pub(crate) fn milliseconds(timeout: Option<Duration>) -> Result<u64> {
	timeout.map_or(Ok(0), |duration| {
		if duration.is_zero() {
			return Err(Error::invalid("a configured timeout must be positive"));
		}
		u64::try_from(duration.as_nanos().div_ceil(1_000_000))
			.map_err(|_| Error::invalid("timeout does not fit in milliseconds"))
	})
}

pub(crate) fn positive_limit(value: Option<u64>) -> Result<u64> {
	match value {
		Some(0) => Err(Error::invalid("a configured limit must be positive")),
		value => Ok(value.unwrap_or(0)),
	}
}

fn path_views(paths: &[PathBuf]) -> Result<Vec<sys::vs_interop_string_view>> {
	paths.iter().map(|path| path_text(path).map(view)).collect()
}

fn texts(values: &[String]) -> Vec<sys::vs_interop_string_view> {
	values.iter().map(|value| view(value)).collect()
}

impl Config {
	pub(crate) fn with_native<T>(&self, f: impl FnOnce(&sys::vs_interop_config) -> T) -> Result<T> {
		let import_paths = path_views(&self.import_paths)?;
		let implicit_import_paths = path_views(&self.implicit_import_paths)?;
		let stdlib_search_paths = path_views(&self.stdlib_search_paths)?;
		let script_args = texts(&self.script_args);
		let defines = texts(&self.defines);
		let source_overlays = self
			.source_overlays
			.iter()
			.map(|(path, source)| {
				Ok(sys::vs_interop_source_overlay {
					path: view(path_text(path)?),
					source: view(source),
				})
			})
			.collect::<Result<Vec<_>>>()?;
		let parameters: Vec<_> = self
			.predefined_macros
			.iter()
			.map(|item| texts(&item.parameters))
			.collect();
		let macros: Vec<_> = self
			.predefined_macros
			.iter()
			.zip(&parameters)
			.map(|(item, params)| sys::vs_interop_predefined_macro {
				struct_size: size_of::<sys::vs_interop_predefined_macro>() as u32,
				name: view(&item.name),
				parameters: string_list(params),
				body: view(&item.body),
				source_name: view(&item.source_name),
				variadic: u8::from(item.variadic),
				reserved_u8: [0; 7],
			})
			.collect();
		let cache = self
			.bytecode_cache_directory
			.as_deref()
			.map(path_text)
			.transpose()?
			.unwrap_or("");
		let native = sys::vs_interop_config {
			struct_size: size_of::<sys::vs_interop_config>() as u32,
			import_paths: string_list(&import_paths),
			implicit_import_paths: string_list(&implicit_import_paths),
			script_args: string_list(&script_args),
			defines: string_list(&defines),
			stdlib_search_paths: string_list(&stdlib_search_paths),
			source_overlays: slice_ptr(&source_overlays),
			source_overlay_count: source_overlays.len() as u64,
			bytecode_cache_directory: view(cache),
			max_call_depth: positive_limit(self.max_call_depth)?,
			execution_backend: self.execution_backend as u32,
			use_bytecode_cache: self.use_bytecode_cache.into(),
			allow_circular_imports: self.allow_circular_imports.into(),
			allow_project_wide_access: self.allow_project_wide_access.into(),
			reserved_u8: 0,
			predefined_macros: slice_ptr(&macros),
			predefined_macro_count: macros.len() as u64,
			max_instructions: positive_limit(self.execution.max_instructions)?,
			timeout_milliseconds: milliseconds(self.execution.timeout)?,
			allowed_script_capabilities: self.execution.allowed_script_capabilities.unwrap_or(0),
			enable_execution_control: self.execution.cancellable.into(),
			capability_policy_enabled: self.execution.allowed_script_capabilities.is_some().into(),
			reserved_u8_v2: [0; 2],
		};
		Ok(f(&native))
	}
}
