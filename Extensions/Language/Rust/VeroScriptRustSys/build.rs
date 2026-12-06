// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use std::env;
use std::path::PathBuf;

fn main() {
	println!("cargo:rerun-if-env-changed=VEROSCRIPT_INTEROP_LIB_DIR");
	println!("cargo:rerun-if-env-changed=VEROSCRIPT_INTEROP_LINK_KIND");
	println!("cargo:rerun-if-env-changed=VEROSCRIPT_INTEROP_STATIC_ARCHIVE");

	let archive = env::var_os("VEROSCRIPT_INTEROP_STATIC_ARCHIVE").map(PathBuf::from);
	let ios = env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("ios");
	let apple = env::var("CARGO_CFG_TARGET_VENDOR").as_deref() == Ok("apple");

	if let Some(dir) = env::var_os("VEROSCRIPT_INTEROP_LIB_DIR").filter(|_| archive.is_none()) {
		let dir = PathBuf::from(dir);
		assert!(
			dir.is_absolute() && dir.is_dir(),
			"VEROSCRIPT_INTEROP_LIB_DIR must name an existing absolute directory: {}",
			dir.display()
		);
		println!("cargo:rustc-link-search=native={}", dir.display());
	}

	let default_kind = if ios || archive.is_some() {
		"static"
	}
	else
	{
		"dylib"
	};
	match env::var("VEROSCRIPT_INTEROP_LINK_KIND")
		.as_deref()
		.unwrap_or(default_kind)
	{
		"dylib" if archive.is_none() => println!("cargo:rustc-link-lib=dylib=VeroScriptInterop"),
		"dylib" => panic!("VEROSCRIPT_INTEROP_STATIC_ARCHIVE requires static linking"),
		"static" => {
			if let Some(archive) = archive {
				assert!(
					archive.is_absolute() && archive.is_file(),
					"VEROSCRIPT_INTEROP_STATIC_ARCHIVE must name an existing absolute file: {}",
					archive.display()
				);
				let file = archive
					.file_name()
					.and_then(|name| name.to_str())
					.expect("the static Interop archive filename must be Unicode");
				let parent = archive
					.parent()
					.expect("the archive has a parent directory");
				println!("cargo:rerun-if-changed={}", archive.display());
				println!("cargo:rustc-link-search=native={}", parent.display());
				// Resolve the exact archive while building the rlib. Apple's
				// final linker only accepts conventional names with -l.
				println!("cargo:rustc-link-lib=static:+bundle,+verbatim={file}");
			}
			else
			{
				println!("cargo:rustc-link-lib=static:-bundle=VeroScriptInterop");
			}
			if apple {
				println!("cargo:rustc-link-lib=dylib=c++");
			}
		}
		value => panic!("unsupported VEROSCRIPT_INTEROP_LINK_KIND: {value}"),
	}
}
