// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use std::{
	env,
	error::Error,
	ffi::OsString,
	fs,
	io::{self, Read},
	path::{Path, PathBuf},
	process::{Command, ExitCode},
};
use veroscript_rust_tools::{SourceFile, bindgen, transpile};

type Result<T> = std::result::Result<T, Box<dyn Error>>;

const LIMIT: u64 = 16 * 1024 * 1024;
const USAGE: &str = "veroscript-rust inspect <input.rs>\n\
veroscript-rust bindgen <input.rs> <new-directory> [--module crate::module]\n\
veroscript-rust transpile <input.rs> <new-directory> [--check <veroscript-executable>]\n\
veroscript-rust aot <input.rs|input.vs> <new-directory> --target <platform> --generator <executable> [--factory <identifier>] [--require-native]";

fn main() -> ExitCode {
	match run(env::args_os().skip(1).collect()) {
		Ok(()) => ExitCode::SUCCESS,
		Err(error) => {
			eprintln!("{error}");
			ExitCode::FAILURE
		}
	}
}

fn run(mut args: Vec<OsString>) -> Result<()> {
	let Some(command) = args.first().and_then(|arg| arg.to_str()) else {
		return Err(USAGE.into());
	};
	if args.len() == 1 {
		match command {
			"--version" => {
				println!("veroscript-rust {}", env!("CARGO_PKG_VERSION"));
				return Ok(());
			}
			"--help" | "-h" => {
				println!("{USAGE}");
				return Ok(());
			}
			_ => return Err(USAGE.into()),
		}
	}
	match command {
		"inspect" if args.len() == 2 => {
			let file = parse(Path::new(&args[1]))?;
			println!(
				"{}",
				serde_json::to_string_pretty(&bindgen::inspect(&file)?)?
			);
		}
		"bindgen" | "transpile" | "aot" if args.len() >= 3 => {
			let options = args.split_off(3);
			let input = Path::new(&args[1]);
			let output = Path::new(&args[2]);
			match args[0].to_str() {
				Some("bindgen") => {
					let opts = Options::parse(options, &["--module"], &[])?;
					let module: syn::Path =
						syn::parse_str(opts.text("--module")?.unwrap_or("crate"))?;
					let result = bindgen::generate(&parse(input)?, &module)?;
					let out = OutputDir::new(output)?;
					fs::write(out.path("bindings.rs"), result.rust)?;
					fs::write(out.path("bindings.json"), result.catalog)?;
					out.finish();
				}
				Some("transpile") => {
					let opts = Options::parse(options, &["--check"], &[])?;
					let result = transpile::generate(&parse(input)?)?;
					let out = OutputDir::new(output)?;
					fs::write(out.path("module.vs"), result.source)?;
					fs::write(
						out.path("module.vs.map.json"),
						serde_json::to_vec_pretty(&result.source_map)?,
					)?;
					if let Some(executable) = opts.value("--check") {
						let mut command = Command::new(executable);
						command.arg("--check").arg(out.path("module.vs"));
						run_child(&mut command, "validate generated VeroScript source")?;
					}
					out.finish();
				}
				Some("aot") => aot(input, output, options)?,
				_ => unreachable!("validated CLI command"),
			}
		}
		_ => return Err(USAGE.into()),
	}
	Ok(())
}

fn parse(path: &Path) -> Result<SourceFile> {
	let mut source = Vec::new();
	fs::File::open(path)?
		.take(LIMIT + 1)
		.read_to_end(&mut source)?;
	if source.len() as u64 > LIMIT {
		return Err(format!("{} exceeds the 16 MiB Rust source budget", path.display()).into());
	}
	Ok(SourceFile::parse(&String::from_utf8(source)?, path)?)
}

fn aot(input: &Path, output: &Path, args: Vec<OsString>) -> Result<()> {
	let opts = Options::parse(
		args,
		&["--target", "--generator", "--factory"],
		&["--require-native"],
	)?;
	let target = opts.text("--target")?.ok_or("AOT requires --target")?;
	let generator = opts
		.value("--generator")
		.ok_or("AOT requires --generator")?;
	let factory = opts
		.text("--factory")?
		.unwrap_or("CreateVeroScriptRustAotProgram");
	if factory.is_empty()
		|| !factory.as_bytes()[0].is_ascii_alphabetic()
		|| !factory
			.bytes()
			.all(|c| c.is_ascii_alphanumeric() || c == b'_')
	{
		return Err("AOT factory must be an ASCII native identifier".into());
	}
	let out = OutputDir::new(output)?;
	let source = match input.extension().and_then(|ext| ext.to_str()) {
		Some("rs") => {
			let result = transpile::generate(&parse(input)?)?;
			let path = out.path("module.vs");
			fs::write(&path, result.source)?;
			fs::write(
				out.path("module.vs.map.json"),
				serde_json::to_vec_pretty(&result.source_map)?,
			)?;
			path
		}
		Some("vs") => input.to_owned(),
		_ => return Err("AOT input must be a Rust or VeroScript source file".into()),
	};
	let mut command = Command::new(generator);
	command.arg(source).arg(target).arg(&out.path).arg(factory);
	if opts.has("--require-native") {
		command.arg("--require-native");
	}
	run_child(&mut command, "generate Core AOT bundle")?;
	for name in ["generated.cpp", "program.vsbc", "program.vsapp", "aot.json"] {
		if fs::metadata(out.path(name))?.len() == 0 {
			return Err(format!("Core AOT produced an empty {name}").into());
		}
	}
	let rust = format!(
		r#"unsafe extern "C" {{
    fn {factory}Interop(
        program: *mut *mut ::veroscript::sys::vs_interop_aot_program,
        error: *mut *mut ::veroscript::sys::vs_interop_buffer,
    ) -> u32;
}}

pub const PACKAGE: &[u8] = include_bytes!("program.vsapp");

pub fn program() -> ::veroscript::Result<::veroscript::AotProgram> {{
    // The matching generated archive is linked into this executable.
    unsafe {{ ::veroscript::AotProgram::from_static_factory({factory}Interop) }}
}}
"#
	);
	fs::write(out.path("program.rs"), rust)?;
	out.finish();
	Ok(())
}

fn run_child(command: &mut Command, action: &str) -> Result<()> {
	let status = command
		.status()
		.map_err(|error| format!("{action}: {error}"))?;
	if !status.success() {
		return Err(format!("{action}: child process ended with {status}").into());
	}
	Ok(())
}

struct Options(std::collections::BTreeMap<String, Option<OsString>>);

impl Options {
	fn parse(args: Vec<OsString>, values: &[&str], flags: &[&str]) -> Result<Self> {
		let mut args = args.into_iter();
		let mut parsed = std::collections::BTreeMap::new();
		while let Some(arg) = args.next() {
			let name = arg.into_string().map_err(|_| "option must be Unicode")?;
			let value = if values.contains(&name.as_str()) {
				Some(
					args.next()
						.ok_or_else(|| format!("{name} requires a value"))?,
				)
			}
			else if flags.contains(&name.as_str())
			{
				None
			}
			else
			{
				return Err(format!("unknown option {name}").into());
			};
			if parsed.insert(name.clone(), value).is_some() {
				return Err(format!("duplicate option {name}").into());
			}
		}
		Ok(Self(parsed))
	}

	fn value(&self, name: &str) -> Option<&OsString> {
		self.0.get(name).and_then(Option::as_ref)
	}

	fn text(&self, name: &str) -> Result<Option<&str>> {
		self.value(name)
			.map(|arg| {
				arg.to_str()
					.ok_or_else(|| format!("{name} requires UTF-8").into())
			})
			.transpose()
	}

	fn has(&self, name: &str) -> bool {
		self.0.contains_key(name)
	}
}

struct OutputDir {
	path: PathBuf,
	committed: bool,
}

impl OutputDir {
	fn new(path: &Path) -> io::Result<Self> {
		let path = std::path::absolute(path)?;
		fs::create_dir(&path)?;
		Ok(Self {
			path,
			committed: false,
		})
	}

	fn path(&self, name: &str) -> PathBuf {
		self.path.join(name)
	}
	fn finish(mut self) {
		self.committed = true;
	}
}

impl Drop for OutputDir {
	fn drop(&mut self) {
		if !self.committed {
			for file in [
				"bindings.rs",
				"bindings.json",
				"module.vs",
				"module.vs.map.json",
				"generated.cpp",
				"program.vsapp",
				"program.vsbc",
				"aot.json",
				"program.rs",
			] {
				let _ = fs::remove_file(self.path(file));
			}
			let _ = fs::remove_dir(&self.path);
		}
	}
}
