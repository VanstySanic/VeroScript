// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use std::{
	fs, io,
	path::{Path, PathBuf},
	sync::{
		Arc,
		atomic::{AtomicUsize, Ordering},
	},
};
use veroscript::{
	Annotation, CompileOptions, ExactNumberKind, HostMember, HostMemberKind, NativeType, Package,
	PackageKind, PackageMetadata, PackageOptions, Parameter, RunMode, Scalar, Session, Value, sys,
};

struct TestDirectory(PathBuf);

impl TestDirectory {
	fn new(name: &str) -> io::Result<Self> {
		let parent = std::env::var_os("CARGO_TARGET_DIR")
			.map(PathBuf::from)
			.unwrap_or_else(std::env::temp_dir);
		let path = parent.join(format!("veroscript-rust-{name}-{}", std::process::id()));
		fs::create_dir(&path)?;
		Ok(Self(path))
	}

	fn path(&self, name: &str) -> PathBuf {
		self.0.join(name)
	}

	fn source(path: &Path, source: &str) {
		fs::write(path, source).unwrap();
	}
}

impl Drop for TestDirectory {
	fn drop(&mut self) {
		let _ = fs::remove_dir_all(&self.0);
	}
}

#[test]
fn host_object_keeps_rust_payload_until_final_release() -> veroscript::Result<()> {
	struct Counter {
		tracked: Arc<AtomicUsize>,
		value: i32,
	}

	impl Drop for Counter {
		fn drop(&mut self) {
			self.tracked.fetch_add(1, Ordering::Relaxed);
		}
	}

	let drops = Arc::new(AtomicUsize::new(0));
	let mut session = Session::new()?;
	let class = session.register_class::<Counter>("Counter")?;
	let int = NativeType::new(sys::VS_INTEROP_NATIVE_INT32);
	let ctor = class.clone();
	let tracked = Arc::clone(&drops);
	class.register_member(
		&mut session,
		HostMember {
			name: "Counter",
			kind: HostMemberKind::Constructor,
			return_type: &class.native_type(),
			parameters: &[Parameter::new("initial", int.clone())],
			is_const: false,
		},
		move |ctx, out| {
			ctor.set_value(
				out,
				Counter {
					tracked: Arc::clone(&tracked),
					value: ctx.argument(0)?.i32()?,
				},
			)
		},
	)?;
	let read = class.clone();
	class.register_member(
		&mut session,
		HostMember {
			name: "read",
			kind: HostMemberKind::Method,
			return_type: &int,
			parameters: &[],
			is_const: true,
		},
		move |ctx, out| out.set(Scalar::I32(read.receiver(ctx)?.value)),
	)?;
	session.load_source(
		"Counter make(int n) { return Counter(n); } int read(Counter c) { return c.read(); }",
		"rust-host.vs",
	)?;
	let counter = session.call("make", &mut [Value::from_scalar(Scalar::I32(42))?])?;
	let retained = counter.try_clone()?;
	assert_eq!(session.call("read", &mut [counter])?.as_ref().i32()?, 42);
	assert_eq!(class.get(retained.as_ref())?.value, 42);
	drop(session);
	assert_eq!(drops.load(Ordering::Relaxed), 0);
	drop(retained);
	assert_eq!(drops.load(Ordering::Relaxed), 1);
	Ok(())
}

#[test]
fn package_round_trip_metadata_and_unicode_paths() -> veroscript::Result<()> {
	let dir = TestDirectory::new("package").unwrap();
	let source = dir.path("打包.vs");
	TestDirectory::source(&source, "int main() { return 42; }");
	let mut builder = Session::new()?;
	let metadata = PackageMetadata {
		key: "rust-fixture".to_owned(),
		value: vec![0, 1, 255],
	};
	let bytes = builder.build_package_file(
		&source,
		&PackageOptions {
			kind: PackageKind::Application,
			name: "rust-fixture".to_owned(),
			version: 3,
			host_metadata: vec![metadata.clone()],
			strip_debug_info: false,
		},
	)?;
	let mut package = Package::read(&bytes)?;
	assert_eq!(package.name()?, "rust-fixture");
	assert_eq!(package.version(), 3);
	assert_eq!(package.kind()?, PackageKind::Application);
	assert!(package.metadata()?.contains(&metadata));
	let mut session = Session::new()?;
	session.load_package(&mut package, source.to_str().unwrap())?;
	assert_eq!(session.run(RunMode::Script)?.exit_code, 42);
	assert!(Package::read(&[0; 8]).is_err());
	Ok(())
}

#[test]
fn reload_and_compile_configuration() -> veroscript::Result<()> {
	let dir = TestDirectory::new("reload").unwrap();
	let path = dir.path("script.vs");
	let mut session = Session::new()?;
	session.set_compile_options(Some(&CompileOptions::default()))?;
	session.register_annotation(&Annotation {
		name: "RustTest".into(),
		ignore_case: true,
		..Default::default()
	})?;
	session.set_hot_reload(true)?;
	TestDirectory::source(
		&path,
		"int state = 4; @rusttest int read() { return state; }",
	);
	session.load_file(&path)?;
	session.run(RunMode::EvalOnce)?;
	session.set_global("state", &Value::from_scalar(Scalar::I32(40))?)?;
	assert_eq!(session.call("read", &mut [])?.as_ref().i32()?, 40);
	TestDirectory::source(
		&path,
		"int state = 4; @RustTest int read() { return state + 2; }",
	);
	session.reload()?;
	assert_eq!(session.call("read", &mut [])?.as_ref().i32()?, 42);
	assert_eq!(
		session.reload_status()?.state,
		sys::VS_INTEROP_RELOAD_APPLIED
	);
	Ok(())
}

#[test]
fn variant_and_exact_number_round_trip() -> veroscript::Result<()> {
	let mut session = Session::new()?;
	let big = session.parse_exact_number(ExactNumberKind::BigInt, "18446744073709551617")?;
	assert_eq!(
		big.as_ref().exact_number_kind(),
		Some(ExactNumberKind::BigInt)
	);
	assert_eq!(
		session.exact_number_text(big.as_ref())?,
		"18446744073709551617"
	);

	let data = Value::from_scalar(Scalar::I32(42))?;
	let mut variant = session.variant("int", data.as_ref())?;
	assert_eq!(variant.as_ref().variant_get()?.unwrap().as_ref().i32()?, 42);
	variant.as_mut().clear_variant()?;
	assert!(!variant.as_ref().variant_has_value()?);
	Ok(())
}

#[test]
fn memory_reads_writes_and_slice_permissions() -> veroscript::Result<()> {
	use veroscript::ByteOrder;
	let mut session = Session::new()?;
	let data = session.memory_buffer(4)?;
	let number = Value::from_scalar(Scalar::U16(0x1234))?;
	session.memory_write(
		data.as_ref(),
		1,
		sys::VS_INTEROP_NATIVE_UINT16,
		ByteOrder::Big,
		number.as_ref(),
	)?;
	let view = session.memory_slice(data.as_ref(), 1, 2, true)?;
	assert_eq!(session.memory_size(view.as_ref())?, 2);
	assert_eq!(
		session
			.memory_read(
				view.as_ref(),
				0,
				sys::VS_INTEROP_NATIVE_UINT16,
				ByteOrder::Little
			)?
			.as_ref()
			.u16()?,
		0x3412
	);
	assert!(
		session
			.memory_write(
				view.as_ref(),
				0,
				sys::VS_INTEROP_NATIVE_UINT16,
				ByteOrder::Little,
				number.as_ref()
			)
			.is_err()
	);
	assert!(
		session
			.memory_read(
				data.as_ref(),
				3,
				sys::VS_INTEROP_NATIVE_UINT16,
				ByteOrder::Big
			)
			.is_err()
	);
	Ok(())
}

#[test]
fn script_compile_extension_generates_a_callable_declaration() -> veroscript::Result<()> {
	use veroscript::{CompileExtensionRoot, Config};
	let Some(stdlib) = std::env::var_os("VEROSCRIPT_STDLIB_DIR") else {
		return Ok(());
	};
	let dir = TestDirectory::new("compile-extension").unwrap();
	let extension = dir.path("extension.vs");
	TestDirectory::source(
		&extension,
		r#"
import "compiler.vs";
using callback = fn(std::compiler::context,std::compiler::output)->void;
callback make() {
    return [](std::compiler::context ctx, std::compiler::output out)->void {
        out.add_declaration(ctx.top_scope(), "int generated(){ return 17; }");
    };
}
export void register_extension(std::compiler::registration reg) {
    std::compiler::subscription sub = std::compiler::subscription();
    sub.event = std::compiler::event::module;
    std::compiler::processor_definition def = std::compiler::processor_definition();
    def.id = "rust.generated";
    def.version = "0.3.1";
    def.phases = array<std::compiler::phase>{std::compiler::phase::members};
    def.operations = array<std::compiler::operation>{std::compiler::operation::add_declaration};
    def.subscriptions = array<std::compiler::subscription>{sub};
    reg.register_processor(def, make);
}
"#,
	);
	let mut session = Session::new()?;
	session.configure(&Config {
		stdlib_search_paths: vec![stdlib.into()],
		..Default::default()
	})?;
	session.set_compile_options(Some(&CompileOptions {
		roots: vec![CompileExtensionRoot {
			path: extension,
			registration_entry: "register_extension".into(),
		}],
		..Default::default()
	}))?;
	let main = dir.path("main.vs");
	session.load_source("int main(){ return generated(); }", main.to_str().unwrap())?;
	assert_eq!(session.run(RunMode::Script)?.exit_code, 17);
	session.set_compile_options(None)?;
	Ok(())
}
