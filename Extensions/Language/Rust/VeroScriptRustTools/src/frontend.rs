// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use proc_macro2::Span;
use serde::Serialize;
use std::{
	fmt,
	path::{Path, PathBuf},
};
use syn::{FnArg, Pat, ReturnType, Type, spanned::Spanned};

#[derive(Debug, Clone, Eq, PartialEq, Serialize)]
pub struct Location {
	pub path: PathBuf,
	pub line: usize,
	pub column: usize,
}

#[derive(Debug, Clone, Eq, PartialEq, Serialize)]
pub struct Diagnostic {
	pub location: Location,
	pub message: String,
}

impl fmt::Display for Diagnostic {
	fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
		write!(
			f,
			"{}:{}:{}: {}",
			self.location.path.display(),
			self.location.line,
			self.location.column,
			self.message
		)
	}
}

impl std::error::Error for Diagnostic {}

pub type SourceResult<T> = Result<T, Diagnostic>;

pub struct SourceFile {
	pub ast: syn::File,
	pub path: PathBuf,
}

impl SourceFile {
	pub fn parse(source: &str, path: impl AsRef<Path>) -> SourceResult<Self> {
		let path = path.as_ref().to_owned();
		let ast = syn::parse_file(source).map_err(|error| Diagnostic {
			location: location(&path, error.span()),
			message: error.to_string(),
		})?;
		Ok(Self { ast, path })
	}

	pub fn location(&self, span: Span) -> Location {
		location(&self.path, span)
	}

	pub fn error(&self, span: Span, message: impl Into<String>) -> Diagnostic {
		Diagnostic {
			location: self.location(span),
			message: message.into(),
		}
	}

	pub(crate) fn check_attributes(&self, attrs: &[syn::Attribute]) -> SourceResult<()> {
		for attr in attrs {
			if !attr.path().is_ident("doc") {
				return Err(self.error(
					attr.span(),
					"attributes that can change the Rust declaration are unsupported",
				));
			}
		}
		Ok(())
	}
}

fn location(path: &Path, span: Span) -> Location {
	let at = span.start();
	Location {
		path: path.to_owned(),
		line: at.line,
		column: at.column + 1,
	}
}

#[derive(Debug, Clone, Eq, PartialEq, Serialize)]
#[serde(rename_all = "snake_case")]
pub enum Kind {
	Unit,
	Bool,
	I8,
	U8,
	I16,
	U16,
	I32,
	U32,
	I64,
	U64,
	F32,
	F64,
	String,
	Str,
	Record(String),
}

impl Kind {
	pub fn script_name(&self) -> &str {
		match self {
			Self::Unit => "void",
			Self::Bool => "bool",
			Self::I8 => "int8",
			Self::U8 => "uint8",
			Self::I16 => "int16",
			Self::U16 => "uint16",
			Self::I32 => "int",
			Self::U32 => "unsigned int",
			Self::I64 => "int64",
			Self::U64 => "uint64",
			Self::F32 => "float",
			Self::F64 => "double",
			Self::String | Self::Str => "string",
			Self::Record(name) => name,
		}
	}

	pub(crate) fn integral(&self) -> bool {
		matches!(
			self,
			Self::I8
				| Self::U8
				| Self::I16
				| Self::U16
				| Self::I32
				| Self::U32
				| Self::I64
				| Self::U64
		)
	}

	pub(crate) fn floating(&self) -> bool {
		matches!(self, Self::F32 | Self::F64)
	}

	pub(crate) fn abi_name(&self) -> &str {
		match self {
			Self::Unit => "VOID",
			Self::Bool => "BOOL",
			Self::I8 => "INT8",
			Self::U8 => "UINT8",
			Self::I16 => "INT16",
			Self::U16 => "UINT16",
			Self::I32 => "INT32",
			Self::U32 => "UINT32",
			Self::I64 => "INT64",
			Self::U64 => "UINT64",
			Self::F32 => "FLOAT",
			Self::F64 => "DOUBLE",
			Self::String | Self::Str => "STRING",
			Self::Record(_) => "HOST_OBJECT",
		}
	}
}

#[derive(Debug, Clone, Copy, Eq, PartialEq, Serialize)]
#[serde(rename_all = "snake_case")]
pub enum Borrow {
	Value,
	Shared,
	Mutable,
}

#[derive(Debug, Clone, Eq, PartialEq, Serialize)]
pub struct ParamType {
	pub kind: Kind,
	pub borrow: Borrow,
}

#[derive(Debug, Clone, Serialize)]
pub struct Parameter {
	pub name: String,
	pub ty: ParamType,
	pub mutable_binding: bool,
	pub location: Location,
}

#[derive(Debug, Clone, Serialize)]
pub struct Signature {
	pub name: String,
	pub parameters: Vec<Parameter>,
	pub receiver: Option<Borrow>,
	pub return_type: ParamType,
	pub location: Location,
}

pub(crate) fn public(vis: &syn::Visibility) -> bool {
	matches!(vis, syn::Visibility::Public(_))
}

pub(crate) fn name(file: &SourceFile, ident: &syn::Ident) -> SourceResult<String> {
	let name = ident.to_string();
	let mut bytes = name.bytes();
	const RESERVED: &str = "alignas alignof as assert auto bool break case catch char class const constexpr continue default delete do double else enum export extern false final finally float for foreach friend goto handle if import in int int8 int16 int64 interface namespace new null nullptr operator override private protected public ref return shared short signed sizeof static string struct switch template this throw true try typedef typename uint8 uint16 uint64 union unsigned using var variant virtual void weak while wstring";
	if !bytes
		.next()
		.is_some_and(|c| c.is_ascii_alphabetic() || c == b'_')
		|| !bytes.all(|c| c.is_ascii_alphanumeric() || c == b'_')
		|| name.starts_with("__vsrust_")
		|| name.starts_with("vsrust_checked_")
		|| RESERVED.split_whitespace().any(|word| word == name)
	{
		return Err(file.error(
			ident.span(),
			format!("identifier {name:?} cannot be exported to VeroScript"),
		));
	}
	Ok(name)
}

pub(crate) fn plain_path(path: &syn::Path) -> Option<&syn::Ident> {
	let segment = path.segments.first()?;
	(path.leading_colon.is_none()
		&& path.segments.len() == 1
		&& matches!(segment.arguments, syn::PathArguments::None))
	.then_some(&segment.ident)
}

pub(crate) fn kind_for_name(name: &str) -> Option<Kind> {
	Some(match name {
		"bool" => Kind::Bool,
		"i8" => Kind::I8,
		"u8" => Kind::U8,
		"i16" => Kind::I16,
		"u16" => Kind::U16,
		"i32" => Kind::I32,
		"u32" => Kind::U32,
		"i64" => Kind::I64,
		"u64" => Kind::U64,
		"f32" => Kind::F32,
		"f64" => Kind::F64,
		"String" => Kind::String,
		"str" => Kind::Str,
		_ => return None,
	})
}

pub(crate) fn param_type(
	file: &SourceFile,
	ty: &Type,
	owner: Option<&str>,
) -> SourceResult<ParamType> {
	let (base, borrow) = match ty {
		Type::Reference(reference) if reference.lifetime.is_none() => (
			reference.elem.as_ref(),
			if reference.mutability.is_some() {
				Borrow::Mutable
			}
			else
			{
				Borrow::Shared
			},
		),
		_ => (ty, Borrow::Value),
	};
	let kind = match base {
		Type::Tuple(tuple) if tuple.elems.is_empty() => Kind::Unit,
		Type::Path(path) if path.qself.is_none() => {
			let ident = plain_path(&path.path).ok_or_else(|| {
				file.error(
					path.span(),
					"use a fixed-width primitive or an unqualified record name",
				)
			})?;
			match ident.to_string().as_str() {
				"Self" => Kind::Record(
					owner
						.ok_or_else(|| file.error(ident.span(), "Self requires a record"))?
						.to_owned(),
				),
				spelling => match kind_for_name(spelling) {
					Some(kind) => kind,
					None => Kind::Record(name(file, ident)?),
				},
			}
		}
		_ => return Err(file.error(ty.span(), "unsupported Rust type or lifetime")),
	};
	Ok(ParamType { kind, borrow })
}

pub(crate) fn parameter_name(file: &SourceFile, pat: &Pat) -> SourceResult<(String, bool)> {
	match pat {
		Pat::Ident(pat) if pat.by_ref.is_none() && pat.subpat.is_none() => {
			Ok((name(file, &pat.ident)?, pat.mutability.is_some()))
		}
		_ => Err(file.error(pat.span(), "expected a named Rust parameter or local")),
	}
}

pub(crate) fn signature(
	file: &SourceFile,
	sig: &syn::Signature,
	owner: Option<&str>,
) -> SourceResult<Signature> {
	if sig.asyncness.is_some()
		|| sig.unsafety.is_some()
		|| sig.abi.is_some()
		|| sig.variadic.is_some()
		|| !sig.generics.params.is_empty()
		|| sig.generics.where_clause.is_some()
	{
		return Err(file.error(
			sig.span(),
			"async, unsafe, foreign, variadic and generic functions require an explicit adapter",
		));
	}
	let mut parameters = Vec::new();
	let mut receiver = None;
	for argument in &sig.inputs {
		match argument {
			FnArg::Receiver(value) if owner.is_some() && value.colon_token.is_none() => {
				file.check_attributes(&value.attrs)?;
				if !matches!(value.reference, Some((_, None))) {
					return Err(
						file.error(value.span(), "a host method requires &self or &mut self")
					);
				}
				receiver = Some(if value.mutability.is_some() {
					Borrow::Mutable
				}
				else
				{
					Borrow::Shared
				});
			}
			FnArg::Typed(value) => {
				file.check_attributes(&value.attrs)?;
				let (name, mutable_binding) = parameter_name(file, &value.pat)?;
				if parameters
					.iter()
					.any(|param: &Parameter| param.name == name)
				{
					return Err(file.error(value.span(), "duplicate parameter name"));
				}
				parameters.push(Parameter {
					name,
					ty: param_type(file, &value.ty, owner)?,
					mutable_binding,
					location: file.location(value.span()),
				});
			}
			_ => return Err(file.error(argument.span(), "unsupported receiver")),
		}
	}
	let return_type = match &sig.output {
		ReturnType::Default => ParamType {
			kind: Kind::Unit,
			borrow: Borrow::Value,
		},
		ReturnType::Type(_, ty) => param_type(file, ty, owner)?,
	};
	Ok(Signature {
		name: if owner.is_some() && sig.ident == "new" {
			"new".to_owned()
		}
		else
		{
			name(file, &sig.ident)?
		},
		parameters,
		receiver,
		return_type,
		location: file.location(sig.ident.span()),
	})
}

pub(crate) fn inherent_owner<'a>(
	file: &SourceFile,
	item: &'a syn::ItemImpl,
) -> SourceResult<&'a syn::Ident> {
	if item.trait_.is_none()
		&& item.generics.params.is_empty()
		&& item.generics.where_clause.is_none()
	{
		if let Type::Path(ty) = item.self_ty.as_ref() {
			if ty.qself.is_none() {
				if let Some(ident) = plain_path(&ty.path) {
					return Ok(ident);
				}
			}
		}
	}
	Err(file.error(
		item.span(),
		"expected a non-generic inherent impl of an unqualified record",
	))
}
