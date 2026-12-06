// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use veroscript_rust_tools::{Borrow, Kind, SourceFile, bindgen, transpile};

#[test]
fn rust_surface_generates_class_and_ref_bindings() {
	let source = SourceFile::parse(
		r#"
pub struct Item { pub amount: i32, hidden: Vec<usize> }
impl Item {
    pub fn new(amount: i32) -> Self { Self { amount, hidden: vec![] } }
    pub fn total(&self, n: i32) -> i32 { self.amount + n }
    pub fn set(&mut self, n: i32) { self.amount = n; }
}
pub fn swap_sign(n: &mut i32) { *n = -*n; }
"#,
		"types.rs",
	)
	.unwrap();
	let surface = bindgen::inspect(&source).unwrap();
	assert_eq!(surface.classes["Item"].fields.len(), 1);
	assert_eq!(
		surface.classes["Item"].methods[1].receiver,
		Some(Borrow::Shared)
	);
	assert_eq!(surface.functions[0].parameters[0].ty.kind, Kind::I32);
	let generated = bindgen::generate(&source, &syn::parse_str("crate::model").unwrap()).unwrap();
	syn::parse_file(&generated.rust).unwrap();
	let catalog: serde_json::Value = serde_json::from_str(&generated.catalog).unwrap();
	assert_eq!(catalog["types"][0]["members"][0]["kind"], "constructor");
	assert_eq!(catalog["types"][0]["members"][1]["constMethod"], true);
	assert_eq!(catalog["functions"][0]["paramFlags"][0], 1);
}

#[test]
fn binding_errors_keep_the_source_position() {
	let source = SourceFile::parse("\npub fn bad<T>(_: T) {}\n", "invalid.rs").unwrap();
	let error = bindgen::inspect(&source).err().unwrap();
	assert_eq!(error.location.line, 2);
	assert!(error.message.contains("generic"));

	let source =
		SourceFile::parse("#[cfg(feature = \"other\")] pub fn toggle() {}", "cfg.rs").unwrap();
	assert!(bindgen::inspect(&source).is_err());

	let source = SourceFile::parse(
		"#[repr(C, packed(2))]\npub struct Packed { pub text: String }",
		"packed.rs",
	)
	.unwrap();
	let error = bindgen::inspect(&source).err().unwrap();
	assert_eq!(error.location.line, 2);
	assert!(error.message.contains("packed Rust String"));
}

#[test]
fn transpiles_copy_records_range_loops_and_control_flow() {
	let source = SourceFile::parse(include_str!("fixtures/transpile.rs"), "roundtrip.rs").unwrap();
	let result = transpile::generate(&source).unwrap();
	assert!(result.source.contains("export struct Point"));
	assert!(result.source.contains("for (int "));
	assert!(result.source.contains("return twice("));
	assert_eq!(result.source_map.len(), result.source.lines().count());
	assert_eq!(result.source_map[0].generated_line, 1);
	assert!(
		result
			.source_map
			.iter()
			.all(|line| line.source.path.ends_with("roundtrip.rs"))
	);
}

#[test]
fn rejects_invalid_or_unrepresentable_source() {
	for (input, reason) in [
		("pub fn bad() -> i32 { let x = 1; x = 2; x }", "mutable"),
		("pub fn bad() -> i32 { 1u32 }", "types differ"),
		("pub fn bad() -> i32 { 2147483648 }", "exceeds"),
		("pub fn bad(n: &i32) -> i32 { *n }", "owned bool"),
		("pub fn bad() -> i32 { unknown(4) }", "unknown"),
		(
			"fn f() -> i32 { 4 } fn bad() -> i32 { let f = 3; f() }",
			"shadows",
		),
		("fn bad(n: f64) -> f64 { 1.0 / n }", "IEEE"),
		(
			"fn bad() -> i32 { if true { #[cfg(any())] 1 } else { 2 } }",
			"attributes",
		),
		("pub fn bad() -> i32 { macro_call!() }", "unsupported"),
		(
			"fn bad() -> i32 { later().field } fn later() -> Missing { 0 }",
			"declared Copy records",
		),
		(
			"fn number() -> i32 { 42 } fn bad() { number() }",
			"types differ",
		),
		(
			"fn bad() { while true { 42 } }",
			"unsupported Rust integer literal",
		),
		(
			"fn bad() { if true { () } else { false }; }",
			"types differ",
		),
	] {
		let source = SourceFile::parse(input, "unsupported.rs").unwrap();
		let error = transpile::generate(&source).err().unwrap();
		assert!(error.message.contains(reason), "{input}: {error}");
	}
}

#[test]
fn wide_literals_and_shadowed_locals_have_distinct_slots() {
	let source = SourceFile::parse(
		r#"
        fn a() -> i64 { -9223372036854775808i64 }
        fn b() -> u64 { 18446744073709551615u64 }
        fn c() -> i32 { let number = 3; let number = number + 4; number }
    "#,
		"numbers.rs",
	)
	.unwrap();
	let result = transpile::generate(&source).unwrap();
	assert!(result.source.contains("(-9223372036854775807L - 1L)"));
	assert!(result.source.contains("18446744073709551615u64"));
	assert!(
		result
			.source
			.contains("__vsrust_local_1 = (__vsrust_local_0 + 4)")
	);
}
