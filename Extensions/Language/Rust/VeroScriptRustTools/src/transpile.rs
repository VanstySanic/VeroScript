// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{
	Borrow, Kind, Location, Signature, SourceFile, SourceResult,
	frontend::{kind_for_name, name, param_type, parameter_name, plain_path, public, signature},
};
use proc_macro2::Span;
use serde::Serialize;
use std::cell::RefCell;
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write as _;
use syn::{BinOp, Block, Expr, Item, Lit, Pat, Stmt, UnOp, spanned::Spanned};

pub struct Output {
	pub source: String,
	pub source_map: Vec<Mapping>,
}

#[derive(Debug, Serialize)]
pub struct Mapping {
	pub generated_line: usize,
	pub source: Location,
}

#[derive(Clone)]
struct Local {
	ty: Kind,
	output: String,
	mutable: bool,
}

struct Value {
	ty: Kind,
	code: String,
}

struct Record {
	fields: Vec<(String, Kind, Span)>,
	public: bool,
	location: Span,
}

pub fn generate(file: &SourceFile) -> SourceResult<Output> {
	file.check_attributes(&file.ast.attrs)?;
	reject_expression_attributes(file)?;
	let mut functions = BTreeMap::new();
	let mut records = BTreeMap::new();
	let mut symbols = BTreeSet::new();
	for item in &file.ast.items {
		let symbol = match item {
			Item::Fn(function) => {
				file.check_attributes(&function.attrs)?;
				if function.sig.constness.is_some() {
					return Err(file.error(
						function.span(),
						"const evaluation is outside the Rust transpiler profile",
					));
				}
				let sig = signature(file, &function.sig, None)?;
				functions.insert(sig.name.clone(), sig.clone());
				sig.name
			}
			Item::Struct(record) => {
				let symbol = name(file, &record.ident)?;
				records.insert(symbol.clone(), parse_record(file, record)?);
				symbol
			}
			_ => {
				return Err(file.error(
					item.span(),
					"expected a function or Copy record in the transpiler input",
				));
			}
		};
		if !symbols.insert(symbol) {
			return Err(file.error(item.span(), "duplicate Rust declaration"));
		}
	}
	if functions.is_empty() {
		return Err(file.error(Span::call_site(), "no Rust functions to transpile"));
	}
	let mut emitter = Emitter {
		file,
		functions,
		records,
		scopes: Vec::new(),
		serial: 0,
		indent: 0,
		loop_depth: 0,
		return_type: Kind::Unit,
		line: 1,
		source: String::new(),
		mappings: Vec::new(),
		unsigned_helpers: RefCell::new(BTreeMap::new()),
	};
	for item in &file.ast.items {
		if let Item::Fn(function) = item {
			emitter.check_signature(function)?;
		}
	}
	for item in &file.ast.items {
		if let Item::Struct(record) = item {
			emitter.record(&record.ident.to_string());
		}
	}
	for item in &file.ast.items {
		if let Item::Fn(function) = item {
			emitter.function(function)?;
		}
	}
	for (_, (declaration, at)) in emitter.unsigned_helpers.take() {
		emitter.emit(&declaration, at);
	}
	Ok(Output {
		source: emitter.source,
		source_map: emitter.mappings,
	})
}

fn reject_expression_attributes(file: &SourceFile) -> SourceResult<()> {
	struct AttributeCheck(Option<Span>);
	impl<'ast> syn::visit::Visit<'ast> for AttributeCheck {
		fn visit_attribute(&mut self, attr: &'ast syn::Attribute) {
			if !attr.path().is_ident("doc") && !attr.path().is_ident("derive") {
				self.0.get_or_insert(attr.span());
			}
		}
	}
	use syn::visit::Visit as _;
	let mut check = AttributeCheck(None);
	check.visit_file(&file.ast);
	if let Some(span) = check.0 {
		return Err(file.error(
			span,
			"conditional and transforming Rust attributes are unsupported",
		));
	}
	Ok(())
}

fn parse_record(file: &SourceFile, record: &syn::ItemStruct) -> SourceResult<Record> {
	let mut copy = false;
	let mut clone = false;
	for attr in &record.attrs {
		if attr.path().is_ident("derive") {
			let derives = attr
				.parse_args_with(
					syn::punctuated::Punctuated::<syn::Path, syn::Token![,]>::parse_terminated,
				)
				.map_err(|error| file.error(error.span(), error.to_string()))?;
			for derive in &derives {
				if derive.is_ident("Copy") {
					copy = true;
				}
				else if derive.is_ident("Clone")
				{
					clone = true;
				}
				else
				{
					return Err(
						file.error(derive.span(), "only Clone and Copy derives are supported")
					);
				}
			}
		}
		else
		{
			file.check_attributes(std::slice::from_ref(attr))?;
		}
	}
	let syn::Fields::Named(fields) = &record.fields else {
		return Err(file.error(record.span(), "Copy records require named fields"));
	};
	if !copy
		|| !clone
		|| fields.named.is_empty()
		|| !record.generics.params.is_empty()
		|| record.generics.where_clause.is_some()
	{
		return Err(file.error(
			record.span(),
			"transpilation requires a nonempty non-generic Clone + Copy record",
		));
	}
	let mut names = BTreeSet::new();
	let mut result = Vec::new();
	for field in &fields.named {
		file.check_attributes(&field.attrs)?;
		if public(&record.vis) && !public(&field.vis) {
			return Err(file.error(field.span(), "exported Copy records require public fields"));
		}
		let field_name = name(file, field.ident.as_ref().expect("named field"))?;
		if !names.insert(field_name.clone()) {
			return Err(file.error(field.span(), "duplicate Rust record field"));
		}
		let ty = param_type(file, &field.ty, None)?;
		if ty.borrow != Borrow::Value || !primitive(&ty.kind) {
			return Err(file.error(
				field.span(),
				"Copy record fields require a supported primitive type",
			));
		}
		result.push((field_name, ty.kind, field.span()));
	}
	Ok(Record {
		fields: result,
		public: public(&record.vis),
		location: record.span(),
	})
}

fn primitive(ty: &Kind) -> bool {
	matches!(
		ty,
		Kind::Bool | Kind::I32 | Kind::U32 | Kind::I64 | Kind::U64 | Kind::F32 | Kind::F64
	)
}

struct Emitter<'a> {
	file: &'a SourceFile,
	functions: BTreeMap<String, Signature>,
	records: BTreeMap<String, Record>,
	scopes: Vec<BTreeMap<String, Local>>,
	serial: usize,
	indent: usize,
	loop_depth: usize,
	return_type: Kind,
	line: usize,
	source: String,
	mappings: Vec<Mapping>,
	unsigned_helpers: RefCell<BTreeMap<String, (String, Span)>>,
}

impl Emitter<'_> {
	fn emit(&mut self, text: &str, at: Span) {
		self.mappings.push(Mapping {
			generated_line: self.line,
			source: self.file.location(at),
		});
		writeln!(self.source, "{}{text}", "    ".repeat(self.indent)).expect("write to String");
		self.line += 1;
	}

	fn record(&mut self, name: &str) {
		let record = &self.records[name];
		let fields = record.fields.clone();
		let location = record.location;
		let export = if record.public {
			"export "
		}
		else
		{
			""
		};
		self.emit(&format!("{export}struct {name} {{"), location);
		self.indent += 1;
		for (name, ty, loc) in &fields {
			self.emit(&format!("{} {name};", ty.script_name()), *loc);
		}
		let params = fields
			.iter()
			.enumerate()
			.map(|(i, (_, ty, _))| format!("{} __vsrust_arg_{i}", ty.script_name()))
			.collect::<Vec<_>>()
			.join(", ");
		self.emit(&format!("{name}({params}) {{"), location);
		self.indent += 1;
		for (i, (field, _, at)) in fields.iter().enumerate() {
			self.emit(&format!("this.{field} = __vsrust_arg_{i};"), *at);
		}
		self.indent -= 1;
		self.emit("}", location);
		self.indent -= 1;
		self.emit("};", location);
	}

	fn check_signature(&self, function: &syn::ItemFn) -> SourceResult<()> {
		let sig = &self.functions[&function.sig.ident.to_string()];
		self.check_type(
			&sig.return_type.kind,
			sig.return_type.borrow,
			true,
			function.sig.output.span(),
		)?;
		for (arg, param) in function.sig.inputs.iter().zip(&sig.parameters) {
			self.check_type(&param.ty.kind, param.ty.borrow, false, arg.span())?;
		}
		Ok(())
	}

	fn function(&mut self, function: &syn::ItemFn) -> SourceResult<()> {
		let sig = self.functions[&function.sig.ident.to_string()].clone();
		self.return_type = sig.return_type.kind.clone();
		self.scopes.push(BTreeMap::new());
		let mut params = Vec::new();
		for param in &sig.parameters {
			let local = self.bind(
				param.name.clone(),
				param.ty.kind.clone(),
				param.mutable_binding,
			);
			params.push(format!("{} {local}", param.ty.kind.script_name()));
		}
		let export = if public(&function.vis) {
			"export "
		}
		else
		{
			""
		};
		self.emit(
			&format!(
				"{export}{} {}({}) {{",
				self.return_type.script_name(),
				sig.name,
				params.join(", ")
			),
			function.sig.span(),
		);
		self.indent += 1;
		let tail = self.return_type.clone();
		let returns = self.block(&function.block, Some(&tail))?;
		if tail != Kind::Unit && !returns {
			return Err(self.file.error(
				function.block.span(),
				"Rust function does not return a value on every supported path",
			));
		}
		self.indent -= 1;
		self.emit("}", function.block.span());
		self.scopes.pop();
		Ok(())
	}

	fn check_type(
		&self,
		ty: &Kind,
		borrow: Borrow,
		allow_unit: bool,
		span: Span,
	) -> SourceResult<()> {
		if borrow == Borrow::Value
			&& (primitive(ty)
				|| (*ty == Kind::Unit && allow_unit)
				|| matches!(ty, Kind::Record(name) if self.records.contains_key(name)))
		{
			Ok(())
		}
		else
		{
			Err(self.file.error(span, "transpilation supports owned bool, i32/u32/i64/u64, floats and declared Copy records"))
		}
	}

	fn bind(&mut self, name: String, ty: Kind, mutable: bool) -> String {
		let output = format!("__vsrust_local_{}", self.serial);
		self.serial += 1;
		self.scopes.last_mut().expect("active Rust scope").insert(
			name,
			Local {
				ty,
				output: output.clone(),
				mutable,
			},
		);
		output
	}

	fn local(&self, path: &syn::ExprPath) -> SourceResult<&Local> {
		let ident = plain_path(&path.path)
			.filter(|_| path.qself.is_none())
			.ok_or_else(|| {
				self.file
					.error(path.span(), "expected a local Rust binding")
			})?;
		self.scopes
			.iter()
			.rev()
			.find_map(|scope| scope.get(&ident.to_string()))
			.ok_or_else(|| {
				self.file
					.error(path.span(), format!("unknown Rust binding: {ident}"))
			})
	}

	fn block(&mut self, block: &Block, tail: Option<&Kind>) -> SourceResult<bool> {
		self.scopes.push(BTreeMap::new());
		let mut returns = false;
		for (index, stmt) in block.stmts.iter().enumerate() {
			if let Stmt::Local(local) = stmt {
				self.local_statement(local)?;
				continue;
			}
			let Stmt::Expr(expr, semicolon) = stmt else {
				return Err(self
					.file
					.error(stmt.span(), "nested items and macros are unsupported"));
			};
			let tail = if semicolon.is_some() {
				None
			}
			else if index + 1 == block.stmts.len()
			{
				tail
			}
			else
			{
				Some(&Kind::Unit)
			};
			returns |= self.statement(expr, tail)?;
		}
		self.scopes.pop();
		Ok(returns)
	}

	fn local_statement(&mut self, local: &syn::Local) -> SourceResult<()> {
		self.file.check_attributes(&local.attrs)?;
		let (pattern, ty) = match &local.pat {
			Pat::Type(typed) => {
				let ty = param_type(self.file, &typed.ty, None)?;
				self.check_type(&ty.kind, ty.borrow, false, typed.ty.span())?;
				(typed.pat.as_ref(), Some(ty.kind))
			}
			pattern => (pattern, None),
		};
		let (name, mutable) = parameter_name(self.file, pattern)?;
		let init = local
			.init
			.as_ref()
			.filter(|init| init.diverge.is_none())
			.ok_or_else(|| {
				self.file
					.error(local.span(), "Rust local requires a simple initializer")
			})?;
		let value = self.value(&init.expr, ty.as_ref())?;
		if value.ty == Kind::Unit {
			return Err(self
				.file
				.error(init.expr.span(), "unit is not a local storage type"));
		}
		let output = self.bind(name, value.ty.clone(), mutable);
		self.emit(
			&format!("{} {output} = {};", value.ty.script_name(), value.code),
			local.span(),
		);
		Ok(())
	}

	fn statement(&mut self, expr: &Expr, tail: Option<&Kind>) -> SourceResult<bool> {
		let value_tail = tail.filter(|kind| **kind != Kind::Unit);
		match expr {
			Expr::Paren(paren) => self.statement(&paren.expr, tail),
			Expr::Return(value) => {
				if let Some(expr) = &value.expr {
					let result = self.value(expr, Some(&self.return_type))?;
					if result.ty != Kind::Unit {
						self.emit(&format!("return {};", result.code), value.span());
						return Ok(true);
					}
					if !result.code.is_empty() {
						self.emit(&format!("{};", result.code), expr.span());
					}
				}
				else if self.return_type != Kind::Unit
				{
					return Err(self
						.file
						.error(value.span(), "Rust return does not match its declaration"));
				}
				self.emit("return;", value.span());
				Ok(true)
			}
			Expr::Block(block) if block.label.is_none() => {
				self.emit("{", block.span());
				self.indent += 1;
				let returns = self.block(&block.block, tail)?;
				self.indent -= 1;
				self.emit("}", block.span());
				Ok(returns)
			}
			Expr::If(branch) => {
				if tail.is_none() {
					if let Ok(value) = self.value(expr, None) {
						self.emit(&format!("{};", value.code), expr.span());
						return Ok(false);
					}
				}
				let cond = self.value(&branch.cond, Some(&Kind::Bool))?;
				self.emit(&format!("if ({}) {{", cond.code), branch.cond.span());
				self.indent += 1;
				let branch_tail = if branch.else_branch.is_none() {
					if value_tail.is_some() {
						return Err(self
							.file
							.error(branch.span(), "a value-producing if requires else"));
					}
					Some(&Kind::Unit)
				}
				else
				{
					tail.or(Some(&Kind::Unit))
				};
				let then_returns = self.block(&branch.then_branch, branch_tail)?;
				self.indent -= 1;
				self.emit("}", branch.then_branch.span());
				let Some((_, otherwise)) = &branch.else_branch else {
					return Ok(false);
				};
				self.emit("else {", otherwise.span());
				self.indent += 1;
				let else_returns = self.statement(otherwise, branch_tail)?;
				self.indent -= 1;
				self.emit("}", otherwise.span());
				if value_tail.is_some() && !(then_returns && else_returns) {
					return Err(self.file.error(
						branch.span(),
						"both value-producing branches must return a value",
					));
				}
				Ok(then_returns && else_returns)
			}
			Expr::While(loop_) if value_tail.is_none() && loop_.label.is_none() => {
				let cond = self.value(&loop_.cond, Some(&Kind::Bool))?;
				self.emit(&format!("while ({}) {{", cond.code), loop_.span());
				self.indent += 1;
				self.loop_depth += 1;
				self.block(&loop_.body, Some(&Kind::Unit))?;
				self.loop_depth -= 1;
				self.indent -= 1;
				self.emit("}", loop_.body.span());
				Ok(false)
			}
			Expr::ForLoop(loop_) if value_tail.is_none() && loop_.label.is_none() => {
				let Expr::Range(range) = loop_.expr.as_ref() else {
					return Err(self.file.error(
						loop_.expr.span(),
						"only bounded half-open integer ranges are supported",
					));
				};
				let (Some(start), Some(end), syn::RangeLimits::HalfOpen(_)) =
					(&range.start, &range.end, &range.limits)
				else {
					return Err(self.file.error(
						range.span(),
						"only bounded half-open integer ranges are supported",
					));
				};
				let (name, mutable) = parameter_name(self.file, &loop_.pat)?;
				if mutable {
					return Err(self
						.file
						.error(loop_.pat.span(), "a range variable must be immutable"));
				}
				let hint = self.hint(start).or_else(|| self.hint(end));
				let from = self.value(start, hint.as_ref())?;
				if !from.ty.integral() {
					return Err(self
						.file
						.error(range.span(), "a range requires integer endpoints"));
				}
				let to = self.value(end, Some(&from.ty))?;
				self.emit("{", loop_.span());
				self.indent += 1;
				self.scopes.push(BTreeMap::new());
				let lower = format!("__vsrust_lower_{}", self.serial);
				let upper = format!("__vsrust_upper_{}", self.serial);
				let local = self.bind(name, from.ty.clone(), false);
				let ty = from.ty.script_name();
				self.emit(&format!("{ty} {lower} = {};", from.code), start.span());
				self.emit(&format!("{ty} {upper} = {};", to.code), end.span());
				self.emit(&format!("for ({ty} {local} = {lower}; {local} < {upper}; {local} = {local} + {}) {{",
					integer_literal(1, &from.ty)), loop_.span());
				self.indent += 1;
				self.loop_depth += 1;
				self.block(&loop_.body, Some(&Kind::Unit))?;
				self.loop_depth -= 1;
				self.indent -= 1;
				self.emit("}", loop_.body.span());
				self.scopes.pop();
				self.indent -= 1;
				self.emit("}", loop_.span());
				Ok(false)
			}
			Expr::Break(value)
				if value_tail.is_none()
					&& self.loop_depth > 0
					&& value.label.is_none()
					&& value.expr.is_none() =>
			{
				self.emit("break;", value.span());
				Ok(false)
			}
			Expr::Continue(value)
				if value_tail.is_none() && self.loop_depth > 0 && value.label.is_none() =>
			{
				self.emit("continue;", value.span());
				Ok(false)
			}
			Expr::Assign(assign) if value_tail.is_none() => {
				// Rust assignment evaluates the right-hand side first. A supported
				// destination is only a local or a field of a local.
				let target = self.write_target(&assign.left)?;
				let value = self.value(&assign.right, Some(&target.ty))?;
				self.emit(&format!("{} = {};", target.code, value.code), assign.span());
				Ok(false)
			}
			Expr::Binary(binary) if value_tail.is_none() && compound(&binary.op).is_some() => {
				let target = self.write_target(&binary.left)?;
				let value = self.value(&binary.right, Some(&target.ty))?;
				if !target.ty.integral() && !target.ty.floating() {
					return Err(self.file.error(
						binary.span(),
						"compound assignment requires numeric operands",
					));
				}
				let op = compound(&binary.op).expect("recognized compound operator");
				if op == "/" && target.ty.floating() {
					return Err(self.file.error(
						binary.span(),
						"Rust IEEE division differs from VeroScript division checks",
					));
				}
				let result = self.arithmetic(&target, op, &value, binary.span());
				self.emit(&format!("{} = {result};", target.code), binary.span());
				Ok(false)
			}
			_ => {
				let value = self.value(expr, tail)?;
				if value_tail.is_some() {
					self.emit(&format!("return {};", value.code), expr.span());
					Ok(true)
				}
				else
				{
					if !value.code.is_empty() {
						self.emit(&format!("{};", value.code), expr.span());
					}
					Ok(false)
				}
			}
		}
	}

	fn write_target(&self, expr: &Expr) -> SourceResult<Value> {
		let path = match expr {
			Expr::Path(path) => Some(path),
			Expr::Field(field) => match field.base.as_ref() {
				Expr::Path(path) => Some(path),
				_ => None,
			},
			_ => None,
		};
		let path = path.ok_or_else(|| {
			self.file
				.error(expr.span(), "expected an assignable Rust local or field")
		})?;
		if !self.local(path)?.mutable {
			return Err(self
				.file
				.error(expr.span(), "assignment requires a mutable Rust local"));
		}
		self.value(expr, None)
	}

	fn hint(&self, expr: &Expr) -> Option<Kind> {
		match expr {
			Expr::Path(path) => self.local(path).ok().map(|local| local.ty.clone()),
			Expr::Lit(lit) => match &lit.lit {
				Lit::Int(value) => kind_for_name(value.suffix()),
				Lit::Float(value) => kind_for_name(value.suffix()),
				Lit::Bool(_) => Some(Kind::Bool),
				_ => None,
			},
			Expr::Paren(expr) => self.hint(&expr.expr),
			Expr::Unary(expr) => self.hint(&expr.expr),
			Expr::Binary(expr) if operator(&expr.op).is_some() => {
				let (_, compare, logical) = operator(&expr.op)?;
				if compare || logical {
					Some(Kind::Bool)
				}
				else
				{
					self.hint(&expr.left).or_else(|| self.hint(&expr.right))
				}
			}
			Expr::Call(call) => self
				.called(call)
				.ok()
				.map(|sig| sig.return_type.kind.clone()),
			Expr::Field(field) => self
				.value(&field.base, None)
				.ok()
				.and_then(|base| self.field_type(&base.ty, &field.member).ok())
				.cloned(),
			_ => None,
		}
	}

	fn called(&self, call: &syn::ExprCall) -> SourceResult<&Signature> {
		let Expr::Path(path) = call.func.as_ref() else {
			return Err(self.file.error(
				call.func.span(),
				"only direct Rust function calls are supported",
			));
		};
		let ident = plain_path(&path.path)
			.filter(|_| path.qself.is_none())
			.ok_or_else(|| {
				self.file
					.error(call.func.span(), "unknown or indirect Rust function")
			})?;
		let name = ident.to_string();
		if self.scopes.iter().any(|scope| scope.contains_key(&name)) {
			return Err(self.file.error(
				call.func.span(),
				"a local Rust binding shadows the called function",
			));
		}
		self.functions.get(&name).ok_or_else(|| {
			self.file
				.error(call.func.span(), "unknown or indirect Rust function")
		})
	}

	fn field_type(&self, ty: &Kind, member: &syn::Member) -> SourceResult<&Kind> {
		if let (Kind::Record(name), syn::Member::Named(member)) = (ty, member) {
			if let Some(record) = self.records.get(name) {
				if let Some((_, ty, _)) = record.fields.iter().find(|(field, _, _)| member == field)
				{
					return Ok(ty);
				}
			}
		}
		Err(self.file.error(member.span(), "unknown Rust record field"))
	}

	fn value(&self, expr: &Expr, expected: Option<&Kind>) -> SourceResult<Value> {
		let value = match expr {
			Expr::Lit(literal) => self.literal(&literal.lit, expected, false)?,
			Expr::Paren(paren) => self.value(&paren.expr, expected)?,
			Expr::Path(path) => {
				let binding = self.local(path)?;
				Value {
					ty: binding.ty.clone(),
					code: binding.output.clone(),
				}
			}
			Expr::Tuple(tuple) if tuple.elems.is_empty() => Value {
				ty: Kind::Unit,
				code: String::new(),
			},
			Expr::Unary(unary) => self.unary(unary, expected)?,
			Expr::Binary(binary) => self.binary(binary, expected)?,
			Expr::Call(call) => {
				let sig = self.called(call)?;
				if sig.parameters.len() != call.args.len() {
					return Err(self
						.file
						.error(call.span(), "wrong argument count in Rust function call"));
				}
				let args = call
					.args
					.iter()
					.zip(&sig.parameters)
					.map(|(arg, param)| {
						self.value(arg, Some(&param.ty.kind))
							.map(|value| value.code)
					})
					.collect::<SourceResult<Vec<_>>>()?;
				Value {
					ty: sig.return_type.kind.clone(),
					code: format!("{}({})", sig.name, args.join(", ")),
				}
			}
			Expr::Field(field) => {
				let base = self.value(&field.base, None)?;
				let ty = self.field_type(&base.ty, &field.member)?.clone();
				let syn::Member::Named(name) = &field.member else {
					unreachable!("validated named field")
				};
				Value {
					ty,
					code: format!("({}).{name}", base.code),
				}
			}
			Expr::Struct(record) => self.record_value(record)?,
			Expr::If(branch) => {
				let simple = |block: &Block| match block.stmts.as_slice() {
					[Stmt::Expr(expr, None)] => Some(expr.clone()),
					_ => None,
				};
				let then = simple(&branch.then_branch).ok_or_else(|| {
					self.file
						.error(branch.span(), "if expressions require single-value arms")
				})?;
				let Some((_, otherwise)) = &branch.else_branch else {
					return Err(self
						.file
						.error(branch.span(), "if expressions require else"));
				};
				let Expr::Block(otherwise) = otherwise.as_ref() else {
					return Err(self
						.file
						.error(otherwise.span(), "if expression requires a value block"));
				};
				let otherwise = simple(&otherwise.block).ok_or_else(|| {
					self.file
						.error(otherwise.span(), "if expressions require single-value arms")
				})?;
				let condition = self.value(&branch.cond, Some(&Kind::Bool))?;
				let hint = expected
					.cloned()
					.or_else(|| self.hint(&then))
					.or_else(|| self.hint(&otherwise));
				let then = self.value(&then, hint.as_ref())?;
				let otherwise = self.value(&otherwise, Some(&then.ty))?;
				if then.ty == Kind::Unit {
					return Err(self
						.file
						.error(branch.span(), "if value arms cannot have unit type"));
				}
				Value {
					ty: then.ty,
					code: format!("({} ? {} : {})", condition.code, then.code, otherwise.code),
				}
			}
			_ => return Err(self.file.error(expr.span(), "unsupported Rust expression")),
		};
		if expected.is_some_and(|expected| *expected != value.ty) {
			return Err(self.file.error(
				expr.span(),
				"Rust operand types differ; implicit numeric conversion is not allowed",
			));
		}
		Ok(value)
	}

	fn record_value(&self, record: &syn::ExprStruct) -> SourceResult<Value> {
		let ident = plain_path(&record.path)
			.filter(|_| record.qself.is_none() && record.rest.is_none())
			.ok_or_else(|| {
				self.file.error(
					record.span(),
					"Rust record updates and qualified literals are unsupported",
				)
			})?;
		let name = ident.to_string();
		let layout = self
			.records
			.get(&name)
			.ok_or_else(|| self.file.error(record.span(), "unknown Rust Copy record"))?;
		if record.fields.len() != layout.fields.len() {
			return Err(self.file.error(
				record.span(),
				"Rust record literal must initialize every field",
			));
		}
		let args = record
			.fields
			.iter()
			.zip(&layout.fields)
			.map(|(input, (name, ty, _))| {
				if !matches!(&input.member, syn::Member::Named(member) if member == name) {
					return Err(self.file.error(
						input.span(),
						"initialize fields in declaration order to preserve evaluation order",
					));
				}
				self.value(&input.expr, Some(ty)).map(|value| value.code)
			})
			.collect::<SourceResult<Vec<_>>>()?;
		Ok(Value {
			ty: Kind::Record(name.clone()),
			code: format!("{name}({})", args.join(", ")),
		})
	}

	fn unary(&self, expr: &syn::ExprUnary, expected: Option<&Kind>) -> SourceResult<Value> {
		if matches!(expr.op, UnOp::Neg(_)) {
			if let Expr::Lit(input) = expr.expr.as_ref() {
				if matches!(input.lit, Lit::Int(_)) {
					return self.literal(&input.lit, expected, true);
				}
			}
		}
		let inner = self.value(&expr.expr, expected)?;
		let op = match expr.op {
			UnOp::Not(_) if inner.ty == Kind::Bool => "!",
			UnOp::Not(_) if inner.ty.integral() => "~",
			UnOp::Neg(_) if matches!(inner.ty, Kind::I32 | Kind::I64 | Kind::F32 | Kind::F64) => {
				"-"
			}
			_ => {
				return Err(self
					.file
					.error(expr.span(), "unsupported Rust unary operation"));
			}
		};
		Ok(Value {
			ty: inner.ty,
			code: format!("({op}{})", inner.code),
		})
	}

	fn binary(&self, expr: &syn::ExprBinary, expected: Option<&Kind>) -> SourceResult<Value> {
		let (op, compare, logical) = operator(&expr.op).ok_or_else(|| {
			self.file
				.error(expr.op.span(), "unsupported Rust binary operator")
		})?;
		let hint = if logical {
			Some(Kind::Bool)
		}
		else if compare
		{
			None
		}
		else
		{
			expected.cloned()
		}
		.or_else(|| self.hint(&expr.left))
		.or_else(|| self.hint(&expr.right));
		let left = self.value(&expr.left, hint.as_ref())?;
		let right = self.value(&expr.right, Some(&left.ty))?;
		let numeric = left.ty.integral() || left.ty.floating();
		if !(logical || numeric || (matches!(op, "==" | "!=") && left.ty == Kind::Bool)) {
			return Err(self
				.file
				.error(expr.span(), "Rust operator has incompatible operands"));
		}
		if matches!(op, "/" | "%") && left.ty.floating() {
			return Err(self.file.error(
				expr.span(),
				"Rust IEEE division and remainder differ from VeroScript division checks",
			));
		}
		let code = self.arithmetic(&left, op, &right, expr.span());
		Ok(Value {
			ty: if compare || logical {
				Kind::Bool
			}
			else
			{
				left.ty
			},
			code,
		})
	}

	fn arithmetic(&self, lhs: &Value, op: &str, rhs: &Value, at: Span) -> String {
		let (kind, maximum, zero) = match lhs.ty {
			Kind::U32 => ("u32", "4294967295u", "0u"),
			Kind::U64 => ("u64", "18446744073709551615u64", "0u64"),
			_ => return format!("({} {op} {})", lhs.code, rhs.code),
		};
		let (operation, condition) = match op {
			"+" => ("add", format!("lhs <= {maximum} - rhs")),
			"-" => ("sub", "lhs >= rhs".to_owned()),
			"*" => ("mul", format!("rhs == {zero} || lhs <= {maximum} / rhs")),
			_ => return format!("({} {op} {})", lhs.code, rhs.code),
		};
		let helper = format!("vsrust_checked_{kind}_{operation}");
		let ty = lhs.ty.script_name();
		// VeroScript wraps unsigned arithmetic. Preserve checked Rust behavior
		// and evaluate each operand once, including calls with side effects.
		self.unsigned_helpers
			.borrow_mut()
			.entry(helper.clone())
			.or_insert_with(|| {
				(
					format!(
						"{ty} {helper}({ty} lhs, {ty} rhs) {{ assert({condition}, \"Rust integer overflow\"); return lhs {op} rhs; }}"
					),
					at,
				)
			});
		format!("{helper}({}, {})", lhs.code, rhs.code)
	}

	fn literal(&self, lit: &Lit, expected: Option<&Kind>, negative: bool) -> SourceResult<Value> {
		match lit {
			Lit::Bool(value) => Ok(Value {
				ty: Kind::Bool,
				code: value.value.to_string(),
			}),
			Lit::Int(value) => {
				let ty = if value.suffix().is_empty() {
					expected.cloned().unwrap_or(Kind::I32)
				}
				else
				{
					kind_for_name(value.suffix()).unwrap_or(Kind::Unit)
				};
				let max = match ty {
					Kind::I32 => i32::MAX as u64,
					Kind::I64 => i64::MAX as u64,
					Kind::U32 if !negative => u32::MAX as u64,
					Kind::U64 if !negative => u64::MAX,
					_ => {
						return Err(self
							.file
							.error(value.span(), "unsupported Rust integer literal type"));
					}
				};
				let magnitude = value
					.base10_parse::<u64>()
					.map_err(|error| self.file.error(error.span(), error.to_string()))?;
				if negative && magnitude == max + 1 {
					return Ok(Value {
						code: format!(
							"(-{} - {})",
							integer_literal(max, &ty),
							integer_literal(1, &ty)
						),
						ty,
					});
				}
				if magnitude > max {
					return Err(self
						.file
						.error(value.span(), "Rust integer literal exceeds its type"));
				}
				let code = integer_literal(magnitude, &ty);
				Ok(Value {
					ty,
					code: if negative {
						format!("(-{code})")
					}
					else
					{
						code
					},
				})
			}
			Lit::Float(value) => {
				let ty = if value.suffix().is_empty() {
					expected.cloned().unwrap_or(Kind::F64)
				}
				else
				{
					kind_for_name(value.suffix()).unwrap_or(Kind::Unit)
				};
				let finite = match ty {
					Kind::F32 => value.base10_parse::<f32>().is_ok_and(f32::is_finite),
					Kind::F64 => value.base10_parse::<f64>().is_ok_and(f64::is_finite),
					_ => false,
				};
				if !finite {
					return Err(self
						.file
						.error(value.span(), "invalid finite Rust floating literal"));
				}
				let mut text = value.base10_digits().to_owned();
				if !text.contains(['.', 'e', 'E']) {
					text.push_str(".0");
				}
				if ty == Kind::F32 {
					text.push('f');
				}
				Ok(Value { ty, code: text })
			}
			_ => Err(self.file.error(lit.span(), "unsupported Rust literal")),
		}
	}
}

fn integer_literal(value: u64, ty: &Kind) -> String {
	let suffix = match ty {
		Kind::U32 => "u",
		Kind::I64 => "L",
		Kind::U64 => "u64",
		_ => "",
	};
	format!("{value}{suffix}")
}

fn operator(op: &BinOp) -> Option<(&'static str, bool, bool)> {
	let (text, comparison, logical) = match op {
		BinOp::Add(_) => ("+", false, false),
		BinOp::Sub(_) => ("-", false, false),
		BinOp::Mul(_) => ("*", false, false),
		BinOp::Div(_) => ("/", false, false),
		BinOp::Rem(_) => ("%", false, false),
		BinOp::Eq(_) => ("==", true, false),
		BinOp::Ne(_) => ("!=", true, false),
		BinOp::Lt(_) => ("<", true, false),
		BinOp::Le(_) => ("<=", true, false),
		BinOp::Gt(_) => (">", true, false),
		BinOp::Ge(_) => (">=", true, false),
		BinOp::And(_) => ("&&", false, true),
		BinOp::Or(_) => ("||", false, true),
		_ => return None,
	};
	Some((text, comparison, logical))
}

fn compound(op: &BinOp) -> Option<&'static str> {
	match op {
		BinOp::AddAssign(_) => Some("+"),
		BinOp::SubAssign(_) => Some("-"),
		BinOp::MulAssign(_) => Some("*"),
		BinOp::DivAssign(_) => Some("/"),
		_ => None,
	}
}
