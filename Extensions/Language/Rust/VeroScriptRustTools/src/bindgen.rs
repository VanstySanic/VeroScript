// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	Borrow, Diagnostic, Kind, Location, ParamType, Parameter, Signature, SourceFile, SourceResult,
	frontend::{inherent_owner, name, param_type, public, signature},
};
use proc_macro2::{Ident, Span, TokenStream};
use quote::{format_ident, quote};
use serde::Serialize;
use serde_json::{Value, json};
use std::collections::BTreeMap;
use syn::spanned::Spanned;

#[derive(Serialize)]
pub struct Class {
	pub name: String,
	pub fields: Vec<Parameter>,
	pub methods: Vec<Signature>,
	pub location: Location,
}

#[derive(Serialize)]
pub struct Surface {
	pub functions: Vec<Signature>,
	pub classes: BTreeMap<String, Class>,
}

pub struct Bindings {
	pub rust: String,
	pub catalog: String,
}

pub fn inspect(file: &SourceFile) -> SourceResult<Surface> {
	file.check_attributes(&file.ast.attrs)?;
	let mut surface = Surface {
		functions: Vec::new(),
		classes: BTreeMap::new(),
	};
	for item in &file.ast.items {
		match item {
			syn::Item::Struct(record) if public(&record.vis) => {
				let packed = record_packed(file, &record.attrs)?;
				let record_name = name(file, &record.ident)?;
				if !record.generics.params.is_empty() || record.generics.where_clause.is_some() {
					return Err(file.error(
						record.span(),
						"generic Rust records require an explicit adapter",
					));
				}
				let mut fields = Vec::new();
				for field in record.fields.iter().filter(|field| public(&field.vis)) {
					file.check_attributes(&field.attrs)?;
					let ident = field.ident.as_ref().ok_or_else(|| {
						file.error(field.span(), "exported tuple fields are unsupported")
					})?;
					let ty = param_type(file, &field.ty, None)?;
					if packed && ty.kind == Kind::String {
						return Err(file.error(
							field.span(),
							"packed Rust String fields require an explicit binding adapter",
						));
					}
					fields.push(Parameter {
						name: name(file, ident)?,
						ty,
						mutable_binding: true,
						location: file.location(field.span()),
					});
				}
				let class = Class {
					name: record_name.clone(),
					fields,
					methods: Vec::new(),
					location: file.location(record.span()),
				};
				if surface.classes.insert(record_name, class).is_some() {
					return Err(file.error(record.span(), "duplicate public Rust record"));
				}
			}
			syn::Item::Fn(function) if public(&function.vis) => {
				file.check_attributes(&function.attrs)?;
				let signature = signature(file, &function.sig, None)?;
				if surface
					.functions
					.iter()
					.any(|existing| existing.name == signature.name)
				{
					return Err(file.error(function.span(), "duplicate public Rust function"));
				}
				surface.functions.push(signature);
			}
			syn::Item::Enum(item) if public(&item.vis) => {
				return Err(file.error(
					item.span(),
					"public Rust enums require an explicit representation adapter",
				));
			}
			syn::Item::Mod(item) if public(&item.vis) => {
				return Err(file.error(
					item.span(),
					"read each Rust module as its own binding input",
				));
			}
			_ => {}
		}
	}

	for item in &file.ast.items {
		let syn::Item::Impl(implementation) = item else {
			continue;
		};
		if implementation.trait_.is_some() {
			continue;
		}
		let Ok(owner) = inherent_owner(file, implementation) else {
			if implementation
				.items
				.iter()
				.any(|item| matches!(item, syn::ImplItem::Fn(f) if public(&f.vis)))
			{
				return Err(file.error(
					implementation.span(),
					"public inherent methods require a non-generic local record",
				));
			}
			continue;
		};
		let Some(class) = surface.classes.get_mut(&owner.to_string()) else {
			continue;
		};
		file.check_attributes(&implementation.attrs)?;
		for item in &implementation.items {
			if let syn::ImplItem::Fn(method) = item {
				if !public(&method.vis) {
					continue;
				}
				file.check_attributes(&method.attrs)?;
				let signature = signature(file, &method.sig, Some(&class.name))?;
				if signature.name == "new" && !constructor(&signature, &class.name) {
					return Err(file.error(
						method.span(),
						"new must return an owned Self to bind as a constructor",
					));
				}
				if class
					.methods
					.iter()
					.any(|existing| existing.name == signature.name)
				{
					return Err(file.error(method.span(), "duplicate public Rust method"));
				}
				class.methods.push(signature);
			}
		}
	}
	validate_surface(&surface)?;
	Ok(surface)
}

fn record_packed(file: &SourceFile, attrs: &[syn::Attribute]) -> SourceResult<bool> {
	use syn::{Meta, Token, punctuated::Punctuated};
	let mut packed = false;
	for attr in attrs {
		if attr.path().is_ident("repr") {
			let repr = attr
				.parse_args_with(Punctuated::<Meta, Token![,]>::parse_terminated)
				.map_err(|error| file.error(error.span(), error.to_string()))?;
			packed |= repr.iter().any(|item| item.path().is_ident("packed"));
		}
		else if !attr.path().is_ident("derive")
		{
			file.check_attributes(std::slice::from_ref(attr))?;
		}
	}
	Ok(packed)
}

fn unsupported(location: &Location, message: &str) -> Diagnostic {
	Diagnostic {
		location: location.clone(),
		message: message.to_owned(),
	}
}

fn validate_surface(surface: &Surface) -> SourceResult<()> {
	for class in surface.classes.values() {
		for field in &class.fields {
			if field.ty.borrow != Borrow::Value
				|| matches!(field.ty.kind, Kind::Record(_) | Kind::Str | Kind::Unit)
			{
				return Err(unsupported(
					&field.location,
					"public fields must be owned primitives or String",
				));
			}
			if class.methods.iter().any(|method| method.name == field.name) {
				return Err(unsupported(
					&field.location,
					"field and method share a VeroScript member name",
				));
			}
		}
	}
	for function in surface
		.functions
		.iter()
		.chain(surface.classes.values().flat_map(|class| &class.methods))
	{
		let result = &function.return_type;
		if result.borrow == Borrow::Mutable
			|| (result.borrow != Borrow::Value
				&& matches!(result.kind, Kind::Record(_) | Kind::Unit))
			|| (result.kind == Kind::Str && result.borrow != Borrow::Shared)
			|| matches!(&result.kind, Kind::Record(name) if !surface.classes.contains_key(name))
		{
			return Err(unsupported(
				&function.location,
				"unsupported Rust return type for native binding",
			));
		}
		let mut scalar_writebacks = 0usize;
		for param in &function.parameters {
			let ty = &param.ty;
			let supported = match &ty.kind {
				Kind::Unit => false,
				Kind::Record(name) => {
					surface.classes.contains_key(name) && ty.borrow != Borrow::Value
				}
				Kind::Str => ty.borrow == Borrow::Shared,
				_ => true,
			};
			if !supported {
				return Err(unsupported(
					&param.location,
					"unsupported parameter; host records require & or &mut",
				));
			}
			if ty.borrow == Borrow::Mutable && !matches!(ty.kind, Kind::Record(_)) {
				scalar_writebacks += 1;
				if scalar_writebacks > 1 {
					return Err(unsupported(
						&param.location,
						"multiple scalar ref arguments require an explicit aliasing adapter",
					));
				}
			}
		}
	}
	Ok(())
}

pub fn generate(file: &SourceFile, module: &syn::Path) -> SourceResult<Bindings> {
	if module
		.segments
		.iter()
		.any(|segment| !matches!(segment.arguments, syn::PathArguments::None))
	{
		return Err(file.error(module.span(), "the crate module path must be non-generic"));
	}
	let surface = inspect(file)?;
	if surface.functions.is_empty() && surface.classes.is_empty() {
		return Err(file.error(Span::call_site(), "no public functions or records to bind"));
	}
	let mut registrations = Vec::new();
	let mut handles = Vec::new();
	let mut accessors = Vec::new();
	let mut handle_names = Vec::new();

	for class in surface.classes.values() {
		let class_type = ident(&class.name);
		let class_local = class_handle(&class.name);
		let ty = quote!(::veroscript::HostClass<::std::sync::RwLock<#module::#class_type>>);
		handles.push(quote!(#class_local: #ty));
		handle_names.push(class_local.clone());
		accessors.push(quote! {
			#[allow(non_snake_case)]
			pub fn #class_type(&self) -> &#ty { &self.#class_local }
		});
		let class_name = &class.name;
		registrations.push(quote! {
			let #class_local = session.register_class::<::std::sync::RwLock<#module::#class_type>>(#class_name)?;
		});
	}
	for function in &surface.functions {
		registrations.push(function_registration(function, None, module));
	}
	for class in surface.classes.values() {
		for method in &class.methods {
			registrations.push(function_registration(method, Some(&class.name), module));
		}
		for field in &class.fields {
			registrations.extend(field_registrations(&class.name, field));
		}
	}

	let code = quote! {
		#[allow(non_snake_case)]
		pub struct Bindings { #(#handles,)* }
		impl Bindings { #(#accessors)* }
		#[allow(non_snake_case)]
		pub fn register(session: &mut ::veroscript::Session) -> ::veroscript::Result<Bindings> {
			#(#registrations)*
			Ok(Bindings { #(#handle_names,)* })
		}
		#[allow(dead_code)]
		fn borrow_error<T>(_: T) -> ::veroscript::Error {
			::veroscript::Error::new(::veroscript::sys::VS_INTEROP_STATUS_BUSY, "Rust host object is already borrowed or poisoned")
		}
	};
	Ok(Bindings {
		rust: prettyplease::unparse(
			&syn::parse2(code).map_err(|error| file.error(error.span(), error.to_string()))?,
		),
		catalog: serde_json::to_string_pretty(&catalog(&surface))
			.expect("serialize binding catalog")
			+ "\n",
	})
}

fn ident(value: &str) -> Ident {
	Ident::new(value, Span::call_site())
}
fn class_handle(class: &str) -> Ident {
	format_ident!("__vsrust_class_{}", class)
}

fn native_type(ty: &ParamType) -> TokenStream {
	let tag = format_ident!("VS_INTEROP_NATIVE_{}", ty.kind.abi_name());
	if let Kind::Record(name) = &ty.kind {
		quote!(::veroscript::NativeType { kind: ::veroscript::sys::#tag, name: #name.to_owned(), arguments: Vec::new() })
	}
	else
	{
		quote!(::veroscript::NativeType::new(::veroscript::sys::#tag))
	}
}

fn passing(ty: &ParamType) -> Borrow {
	if matches!(ty.kind, Kind::Record(_)) {
		Borrow::Value
	}
	else
	{
		ty.borrow
	}
}

fn parameter(param: &Parameter) -> TokenStream {
	let name = &param.name;
	let ty = native_type(&param.ty);
	let flag = match passing(&param.ty) {
		Borrow::Value => quote!(Value),
		Borrow::Shared => quote!(ConstRef),
		Borrow::Mutable => quote!(Ref),
	};
	quote!(::veroscript::Parameter { name: #name.to_owned(), ty: #ty, passing: ::veroscript::Passing::#flag })
}

fn getter(kind: &Kind) -> Ident {
	ident(match kind {
		Kind::Bool => "boolean",
		Kind::String | Kind::Str => "string",
		Kind::I8 => "i8",
		Kind::U8 => "u8",
		Kind::I16 => "i16",
		Kind::U16 => "u16",
		Kind::I32 => "i32",
		Kind::U32 => "u32",
		Kind::I64 => "i64",
		Kind::U64 => "u64",
		Kind::F32 => "f32",
		Kind::F64 => "f64",
		_ => unreachable!("validated primitive argument"),
	})
}

fn scalar(kind: &Kind, expression: TokenStream) -> TokenStream {
	let variant = match kind {
		Kind::Bool => "Bool",
		Kind::String | Kind::Str => "String",
		Kind::I8 => "I8",
		Kind::U8 => "U8",
		Kind::I16 => "I16",
		Kind::U16 => "U16",
		Kind::I32 => "I32",
		Kind::U32 => "U32",
		Kind::I64 => "I64",
		Kind::U64 => "U64",
		Kind::F32 => "F32",
		Kind::F64 => "F64",
		_ => unreachable!("validated scalar slot"),
	};
	let variant = ident(variant);
	quote!(::veroscript::Scalar::#variant(#expression))
}

fn read_param(param: &Parameter, index: usize) -> (TokenStream, TokenStream, TokenStream) {
	let local = format_ident!("arg_{index}");
	let index = index as u64;
	if let Kind::Record(name) = &param.ty.kind {
		let class = class_handle(name);
		let mutable = param.ty.borrow == Borrow::Mutable;
		let guard = if mutable {
			quote!(try_write)
		}
		else
		{
			quote!(try_read)
		};
		let binding = if mutable {
			quote!(mut)
		}
		else
		{
			quote!()
		};
		let arg = if mutable {
			quote!(&mut *#local)
		}
		else
		{
			quote!(&*#local)
		};
		(
			quote! {
				let #local = #class.get(ctx.argument(#index)?)?;
				let #binding #local = #local.#guard().map_err(borrow_error)?;
			},
			arg,
			quote!(),
		)
	}
	else
	{
		let getter = getter(&param.ty.kind);
		let mutable = param.ty.borrow == Borrow::Mutable;
		let binding = if mutable {
			quote!(mut)
		}
		else
		{
			quote!()
		};
		let check = if mutable {
			quote!(let _ = ctx.argument_mut(#index)?;)
		}
		else
		{
			quote!()
		};
		let arg = match (param.ty.borrow, &param.ty.kind) {
			(Borrow::Value, _) => quote!(#local),
			(Borrow::Shared, Kind::Str) => quote!(#local.as_str()),
			(Borrow::Shared, _) => quote!(&#local),
			(Borrow::Mutable, _) => quote!(&mut #local),
		};
		let writeback = if mutable {
			let value = scalar(
				&param.ty.kind,
				if param.ty.kind == Kind::String {
					quote!(#local.as_str())
				}
				else
				{
					quote!(#local)
				},
			);
			quote!(ctx.argument_mut(#index)?.set(#value)?;)
		}
		else
		{
			quote!()
		};
		(
			quote!(#check let #binding #local = ctx.argument(#index)?.#getter()?;),
			arg,
			writeback,
		)
	}
}

fn result_writer(ty: &ParamType) -> TokenStream {
	match &ty.kind {
		Kind::Unit => quote!(let () = result; Ok(())),
		Kind::Record(name) => {
			let class = class_handle(name);
			quote!(#class.set_value(output, ::std::sync::RwLock::new(result)))
		}
		Kind::String => quote!(output.set(::veroscript::Scalar::String(result.as_str()))),
		Kind::Str => quote!(output.set(::veroscript::Scalar::String(result))),
		kind => {
			let expression = if ty.borrow != Borrow::Value {
				quote!(*result)
			}
			else
			{
				quote!(result)
			};
			let value = scalar(kind, expression);
			quote!(output.set(#value))
		}
	}
}

fn constructor(sig: &Signature, owner: &str) -> bool {
	sig.receiver.is_none()
		&& sig.name == "new"
		&& sig.return_type.kind == Kind::Record(owner.to_owned())
}

fn function_registration(sig: &Signature, owner: Option<&str>, module: &syn::Path) -> TokenStream {
	let name = &sig.name;
	let rust_name = ident(name);
	let result = native_type(&sig.return_type);
	let params = sig.parameters.iter().map(parameter);
	let parts: Vec<_> = sig
		.parameters
		.iter()
		.enumerate()
		.map(|(i, param)| read_param(param, i))
		.collect();
	let reads = parts.iter().map(|part| &part.0);
	let args = parts.iter().map(|part| &part.1);
	let writes = parts.iter().map(|part| &part.2);
	let mut captures: Vec<_> = sig
		.parameters
		.iter()
		.filter_map(|param| match &param.ty.kind {
			Kind::Record(name) => Some(name.as_str()),
			_ => None,
		})
		.collect();
	if let Kind::Record(name) = &sig.return_type.kind {
		captures.push(name);
	}
	if sig.receiver.is_some() {
		captures.extend(owner);
	}
	captures.sort_unstable();
	captures.dedup();
	let captures = captures.into_iter().map(|class| {
		let handle = class_handle(class);
		quote!(let #handle = #handle.clone();)
	});
	let (receiver, invocation) = match (owner, sig.receiver) {
		(Some(class), Some(borrow)) => {
			let class = class_handle(class);
			let (binding, guard) = if borrow == Borrow::Mutable {
				(quote!(mut), quote!(try_write))
			}
			else
			{
				(quote!(), quote!(try_read))
			};
			(
				quote! {
					let instance = #class.receiver(ctx)?;
					let #binding instance = instance.#guard().map_err(borrow_error)?;
				},
				quote!(instance.#rust_name),
			)
		}
		(Some(class), None) => {
			let class = ident(class);
			(quote!(), quote!(#module::#class::#rust_name))
		}
		(None, _) => (quote!(), quote!(#module::#rust_name)),
	};
	let write_result = result_writer(&sig.return_type);
	let context = if !sig.parameters.is_empty() || sig.receiver.is_some() {
		quote!(ctx)
	}
	else
	{
		quote!(_ctx)
	};
	let output = if sig.return_type.kind == Kind::Unit {
		quote!(_output)
	}
	else
	{
		quote!(output)
	};
	let callback = quote!(move |#context, #output| {
		#(#reads)*
		#receiver
		let result = #invocation(#(#args),*);
		// Copy an exported borrowed result while its Rust arguments are still borrowed.
		let converted: ::veroscript::Result<()> = { #write_result };
		converted?;
		#(#writes)*
		Ok(())
	});
	if let Some(owner) = owner {
		let handle = class_handle(owner);
		let (script_name, kind) = if constructor(sig, owner) {
			(owner, quote!(Constructor))
		}
		else if sig.receiver.is_some()
		{
			(name.as_str(), quote!(Method))
		}
		else
		{
			(name.as_str(), quote!(StaticMethod))
		};
		let is_const = sig.receiver == Some(Borrow::Shared);
		quote!({
			let owner = #handle.clone();
			#(#captures)*
			owner.register_member(session, ::veroscript::HostMember {
				name: #script_name, kind: ::veroscript::HostMemberKind::#kind, return_type: &#result,
				parameters: &[#(#params),*], is_const: #is_const,
			}, #callback)?;
		})
	}
	else
	{
		quote!({
			#(#captures)*
			session.register_function(#name, &#result, &[#(#params),*], #callback)?;
		})
	}
}

fn field_registrations(owner: &str, field: &Parameter) -> [TokenStream; 2] {
	let class = class_handle(owner);
	let name = &field.name;
	let rust_name = ident(name);
	let native = native_type(&field.ty);
	let getter = getter(&field.ty.kind);
	let read = if field.ty.kind == Kind::String {
		quote!(obj.#rust_name.as_str())
	}
	else
	{
		quote!(obj.#rust_name)
	};
	let result = scalar(&field.ty.kind, read);
	[
		quote!({
			let owner = #class.clone();
			#class.register_member(session, ::veroscript::HostMember {
				name: #name, kind: ::veroscript::HostMemberKind::Field, return_type: &#native,
				parameters: &[], is_const: true,
			}, move |ctx, output| {
				let obj = owner.receiver(ctx)?;
				let obj = obj.try_read().map_err(borrow_error)?;
				output.set(#result)
			})?;
		}),
		quote!({
			let owner = #class.clone();
			#class.register_member(session, ::veroscript::HostMember {
				name: #name, kind: ::veroscript::HostMemberKind::PropertySetter,
				return_type: &::veroscript::NativeType::new(::veroscript::sys::VS_INTEROP_NATIVE_VOID),
				parameters: &[::veroscript::Parameter::new("value", #native)], is_const: false,
			}, move |ctx, _| {
				let value = ctx.argument(0)?.#getter()?;
				let obj = owner.receiver(ctx)?;
				obj.try_write().map_err(borrow_error)?.#rust_name = value;
				Ok(())
			})?;
		}),
	]
}

fn catalog_type(kind: &Kind) -> &str {
	if matches!(kind, Kind::Record(_)) {
		"object"
	}
	else
	{
		kind.script_name()
	}
}

fn catalog_host_type(kind: &Kind) -> &str {
	match kind {
		Kind::Record(name) => name,
		_ => "",
	}
}

fn catalog_signature(name: &str, sig: &Signature) -> Value {
	json!({
		"name": name, "returnType": catalog_type(&sig.return_type.kind),
		"returnHostTypeName": catalog_host_type(&sig.return_type.kind),
		"paramTypes": sig.parameters.iter().map(|p| catalog_type(&p.ty.kind)).collect::<Vec<_>>(),
		"paramHostTypeNames": sig.parameters.iter().map(|p| catalog_host_type(&p.ty.kind)).collect::<Vec<_>>(),
		"paramNames": sig.parameters.iter().map(|p| &p.name).collect::<Vec<_>>(),
		"paramFlags": sig.parameters.iter().map(|p| match passing(&p.ty) {
			Borrow::Value => 0, Borrow::Mutable => 1, Borrow::Shared => 3,
		}).collect::<Vec<_>>(),
	})
}

fn catalog(surface: &Surface) -> Value {
	let types = surface.classes.values().map(|class| {
		let mut members = Vec::new();
		for sig in &class.methods {
			let ctor = constructor(sig, &class.name);
			let mut member = catalog_signature(if ctor {
				&class.name
			}
			else
			{
				&sig.name
			}, sig);
			member["kind"] = json!(if ctor {
				"constructor"
			}
			else if sig.receiver.is_some()
			{
				"method"
			}
			else
			{
				"staticMethod"
			});
			member["constMethod"] = json!(sig.receiver == Some(Borrow::Shared));
			members.push(member);
		}
		for field in &class.fields {
			let ty = catalog_type(&field.ty.kind);
			members.push(json!({"kind": "field", "name": field.name, "returnType": ty, "constMethod": true, "paramTypes": []}));
			members.push(json!({"kind": "propertySetter", "name": field.name, "returnType": "void", "paramTypes": [ty], "paramNames": ["value"]}));
		}
		json!({"name": class.name, "kind": "class", "members": members})
	}).collect::<Vec<_>>();
	json!({"version": 1, "types": types,
		"functions": surface.functions.iter().map(|s| catalog_signature(&s.name, s)).collect::<Vec<_>>()})
}
