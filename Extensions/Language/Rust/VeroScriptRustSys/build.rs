// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use std::env;
use std::fs;
use std::path::{Path, PathBuf};

const MOBILE_STATIC_CLOSURE: &[&str] = &[
	"VeroScriptInterop",
	"VeroScriptCpp",
	"VeroScriptBytecodeVm",
	"VeroScript",
];

fn mobile_slice_name(target_os: &str, target_arch: &str, target_abi: &str) -> &'static str {
	match (target_os, target_arch, target_abi) {
		("android", "aarch64", _) => "android-arm64-v8a",
		("android", "x86_64", _) => "android-x86_64",
		("ios", "aarch64", "sim") => "ios-simulator-arm64",
		("ios", "aarch64", _) => "ios-arm64",
		("ios", "x86_64", _) => "ios-simulator-x64",
		("android", arch, _) => panic!(
			"Unsupported Android architecture '{arch}' for VeroScript mobile SDK; supported architectures are aarch64 (arm64-v8a) and x86_64."
		),
		("ios", arch, abi) => panic!(
			"Unsupported iOS target '{arch}' (abi='{abi}') for VeroScript mobile SDK; supported targets are aarch64-apple-ios, aarch64-apple-ios-sim, and x86_64-apple-ios."
		),
		_ => panic!("mobile_slice_name called for non-mobile target '{target_os}'"),
	}
}

fn resolve_mobile_lib_dir(sdk_root: &Path, target_os: &str, target_arch: &str, target_abi: &str) -> PathBuf {
	assert!(
		sdk_root.is_dir(),
		"VEROSCRIPT_MOBILE_SDK_DIR must name an existing directory: {}",
		sdk_root.display()
	);
	let slice = mobile_slice_name(target_os, target_arch, target_abi);
	let sliced = sdk_root.join("slices").join(slice).join("lib");
	if sliced.is_dir() {
		return sliced;
	}
	let direct_lib = sdk_root.join("lib");
	if direct_lib.join("libVeroScriptInterop.a").is_file() {
		return direct_lib;
	}
	if sdk_root.join("libVeroScriptInterop.a").is_file() {
		return sdk_root.to_path_buf();
	}
	let available: Vec<String> = fs::read_dir(sdk_root.join("slices"))
		.ok()
		.into_iter()
		.flatten()
		.filter_map(|entry| entry.ok())
		.map(|entry| entry.file_name().to_string_lossy().into_owned())
		.collect();
	if !available.is_empty() {
		panic!(
			"VeroScript mobile SDK at {} does not contain slice '{slice}' for target {target_os}/{target_arch} (available slices: {}).",
			sdk_root.display(),
			available.join(", ")
		);
	}
	panic!(
		"Could not locate slice '{slice}/lib/libVeroScriptInterop.a' under VEROSCRIPT_MOBILE_SDK_DIR={}.",
		sdk_root.display()
	);
}

fn first_archive_object(data: &[u8], path: &Path) -> Option<Vec<u8>> {
	if !data.starts_with(b"!<arch>\n") {
		panic!(
			"Expected a regular static archive (.a) at {}, not a thin archive or non-archive file.",
			path.display()
		);
	}
	let mut cursor = 8usize;
	while cursor + 60 <= data.len() {
		let header = &data[cursor..cursor + 60];
		if &header[58..60] != b"`\n" {
			panic!("Malformed static archive header in {}.", path.display());
		}
		let size_text = std::str::from_utf8(&header[48..58])
			.unwrap_or("")
			.trim();
		let size: usize = size_text
			.parse()
			.unwrap_or_else(|_| panic!("Invalid archive member size in {}.", path.display()));
		let body_start = cursor + 60;
		let body_end = body_start + size;
		if body_end > data.len() {
			panic!("Truncated static archive member in {}.", path.display());
		}
		let mut member = &data[body_start..body_end];
		let mut name = std::str::from_utf8(&header[0..16]).unwrap_or("").trim().to_string();
		if let Some(rest) = name.strip_prefix("#1/") {
			let len: usize = rest.trim().parse().unwrap_or(0);
			if len <= member.len() {
				name = String::from_utf8_lossy(&member[..len])
					.trim_end_matches('\0')
					.to_string();
				member = &member[len..];
			}
		}
		if name != "/" && name != "//" && name != "/SYM64/" && !name.starts_with("__.SYMDEF") {
			return Some(member.to_vec());
		}
		cursor = body_end + (size & 1);
	}
	None
}

fn describe_object_format(obj: &[u8]) -> String {
	if obj.len() >= 20 && &obj[0..4] == b"\x7fELF" {
		let class = if obj[4] == 2 { "ELF64" } else { "ELF32" };
		let machine = u16::from_le_bytes([obj[18], obj[19]]);
		let arch = match machine {
			183 => "aarch64",
			62 => "x86_64",
			40 => "arm",
			3 => "x86",
			_ => "unknown-elf-arch",
		};
		return format!("{class} ({arch}, e_machine={machine})");
	}
	if obj.len() >= 8 && &obj[0..4] == b"\xcf\xfa\xed\xfe" {
		let cpu = u32::from_le_bytes([obj[4], obj[5], obj[6], obj[7]]);
		let arch = match cpu {
			0x0100_000c => "arm64",
			0x0100_0007 => "x86_64",
			_ => "unknown-macho-cpu",
		};
		return format!("Mach-O 64-bit ({arch})");
	}
	if obj.len() >= 4 && (&obj[0..4] == b"\xca\xfe\xba\xbe" || &obj[0..4] == b"\xca\xfe\xba\xbf") {
		return "Mach-O universal binary".to_string();
	}
	"unknown object format".to_string()
}

fn verify_mobile_archive(path: &Path, target_os: &str, target_arch: &str, target_abi: &str) {
	let data = fs::read(path)
		.unwrap_or_else(|err| panic!("Failed to read static archive {}: {err}", path.display()));
	let obj = first_archive_object(&data, path)
		.unwrap_or_else(|| panic!("Static archive {} contains no object files.", path.display()));

	if target_os == "android" {
		let expected_machine: u16 = match target_arch {
			"aarch64" => 183,
			"x86_64" => 62,
			_ => unreachable!(),
		};
		if obj.len() < 24 || &obj[0..6] != b"\x7fELF\x02\x01" {
			panic!(
				"Wrong archive format/ABI for Android {target_arch} at {}: expected ELF64 relocatable object, found {}.",
				path.display(),
				describe_object_format(&obj)
			);
		}
		let e_type = u16::from_le_bytes([obj[16], obj[17]]);
		let e_machine = u16::from_le_bytes([obj[18], obj[19]]);
		if e_type != 1 || e_machine != expected_machine {
			panic!(
				"Wrong Android archive architecture at {}: target requires {target_arch} (e_machine={expected_machine}), but archive contains {}.",
				path.display(),
				describe_object_format(&obj)
			);
		}
	}
	else if target_os == "ios"
	{
		let expected_cpu: u32 = match target_arch {
			"aarch64" => 0x0100_000c,
			"x86_64" => 0x0100_0007,
			_ => unreachable!(),
		};
		let expected_platform: u32 = if target_arch == "x86_64" || target_abi == "sim" { 7 } else { 2 };
		if obj.len() < 32 || &obj[0..4] != b"\xcf\xfa\xed\xfe" {
			panic!(
				"Wrong archive format/ABI for iOS {target_arch} at {}: expected 64-bit Mach-O object, found {}.",
				path.display(),
				describe_object_format(&obj)
			);
		}
		let cpu = u32::from_le_bytes([obj[4], obj[5], obj[6], obj[7]]);
		if cpu != expected_cpu {
			panic!(
				"Wrong iOS archive architecture at {}: target requires {target_arch}, but archive contains {}.",
				path.display(),
				describe_object_format(&obj)
			);
		}
		let ncmds = u32::from_le_bytes([obj[16], obj[17], obj[18], obj[19]]);
		let sizeofcmds = u32::from_le_bytes([obj[20], obj[21], obj[22], obj[23]]) as usize;
		let end = 32usize.saturating_add(sizeofcmds).min(obj.len());
		let mut cursor = 32usize;
		let mut found_platform: Option<u32> = None;
		for _ in 0..ncmds {
			if cursor + 8 > end {
				break;
			}
			let cmd = u32::from_le_bytes([obj[cursor], obj[cursor + 1], obj[cursor + 2], obj[cursor + 3]]);
			let cmdsize = u32::from_le_bytes([obj[cursor + 4], obj[cursor + 5], obj[cursor + 6], obj[cursor + 7]]) as usize;
			if cmdsize < 8 || cursor + cmdsize > end {
				break;
			}
			if cmd == 0x32 && cmdsize >= 24 {
				found_platform = Some(u32::from_le_bytes([
					obj[cursor + 8],
					obj[cursor + 9],
					obj[cursor + 10],
					obj[cursor + 11],
				]));
				break;
			}
			cursor += cmdsize;
		}
		if let Some(platform) = found_platform {
			if platform != expected_platform {
				let expected_label = if expected_platform == 7 { "iOS simulator" } else { "iOS device" };
				let actual_label = match platform {
					1 => "macOS",
					2 => "iOS device",
					7 => "iOS simulator",
					_ => "other Apple platform",
				};
				panic!(
					"Wrong Apple platform in archive {}: target requires {expected_label} (platform={expected_platform}), but archive was built for {actual_label} (platform={platform}).",
					path.display()
				);
			}
		}
	}
}

fn link_mobile_static_closure(
	lib_dir: &Path,
	target_os: &str,
	target_arch: &str,
	target_abi: &str,
	require_full_closure: bool,
) {
	println!("cargo:rustc-link-search=native={}", lib_dir.display());
	for lib in MOBILE_STATIC_CLOSURE {
		let archive = lib_dir.join(format!("lib{lib}.a"));
		if archive.is_file() {
			println!("cargo:rerun-if-changed={}", archive.display());
			verify_mobile_archive(&archive, target_os, target_arch, target_abi);
			println!("cargo:rustc-link-lib=static:-bundle={lib}");
		}
		else if require_full_closure || *lib == "VeroScriptInterop"
		{
			panic!(
				"Missing required VeroScript mobile static archive '{}'. Expected all static closure archives ({}) under {}.",
				archive.display(),
				MOBILE_STATIC_CLOSURE.join(", "),
				lib_dir.display()
			);
		}
	}

	if target_os == "android" {
		let cpp_runtime = env::var("VEROSCRIPT_ANDROID_CPP_RUNTIME")
			.unwrap_or_else(|_| "c++_shared".to_string());
		match cpp_runtime.as_str() {
			"c++_shared" => {
				println!("cargo:rustc-link-lib=dylib=c++_shared");
			}
			"c++_static" => {
				println!("cargo:rustc-link-lib=static=c++_static");
				println!("cargo:rustc-link-lib=static=c++abi");
			}
			other => panic!(
				"Unsupported VEROSCRIPT_ANDROID_CPP_RUNTIME='{other}'; expected 'c++_shared' or 'c++_static'."
			),
		}
	}
	else if target_os == "ios"
	{
		println!("cargo:rustc-link-lib=dylib=c++");
	}
}

fn main() {
	println!("cargo:rerun-if-env-changed=VEROSCRIPT_MOBILE_SDK_DIR");
	println!("cargo:rerun-if-env-changed=VEROSCRIPT_INTEROP_LIB_DIR");
	println!("cargo:rerun-if-env-changed=VEROSCRIPT_INTEROP_LINK_KIND");
	println!("cargo:rerun-if-env-changed=VEROSCRIPT_INTEROP_STATIC_ARCHIVE");
	println!("cargo:rerun-if-env-changed=VEROSCRIPT_ANDROID_CPP_RUNTIME");

	let target_os = env::var("CARGO_CFG_TARGET_OS").unwrap_or_default();
	let target_arch = env::var("CARGO_CFG_TARGET_ARCH").unwrap_or_default();
	let target_abi = env::var("CARGO_CFG_TARGET_ABI").unwrap_or_default();
	let apple = env::var("CARGO_CFG_TARGET_VENDOR").as_deref() == Ok("apple");
	let is_mobile = target_os == "android" || target_os == "ios";

	let mobile_sdk = env::var_os("VEROSCRIPT_MOBILE_SDK_DIR").map(PathBuf::from);
	let archive = env::var_os("VEROSCRIPT_INTEROP_STATIC_ARCHIVE").map(PathBuf::from);
	let explicit_lib_dir = env::var_os("VEROSCRIPT_INTEROP_LIB_DIR").map(PathBuf::from);

	if let Some(sdk_root) = mobile_sdk {
		assert!(
			is_mobile,
			"VEROSCRIPT_MOBILE_SDK_DIR is only for Android and iOS targets (current target OS: '{target_os}')."
		);
		let kind = env::var("VEROSCRIPT_INTEROP_LINK_KIND").unwrap_or_else(|_| "static".to_string());
		assert!(
			kind == "static",
			"VEROSCRIPT_MOBILE_SDK_DIR requires static linking (got VEROSCRIPT_INTEROP_LINK_KIND='{kind}')."
		);
		let lib_dir = resolve_mobile_lib_dir(&sdk_root, &target_os, &target_arch, &target_abi);
		link_mobile_static_closure(&lib_dir, &target_os, &target_arch, &target_abi, true);
		return;
	}

	if let Some(ref dir) = explicit_lib_dir.as_ref().filter(|_| archive.is_none()) {
		assert!(
			dir.is_absolute() && dir.is_dir(),
			"VEROSCRIPT_INTEROP_LIB_DIR must name an existing absolute directory: {}",
			dir.display()
		);
		println!("cargo:rustc-link-search=native={}", dir.display());
	}

	let default_kind = if is_mobile || archive.is_some() {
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
				if is_mobile {
					verify_mobile_archive(&archive, &target_os, &target_arch, &target_abi);
				}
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
				if apple {
					println!("cargo:rustc-link-lib=dylib=c++");
				}
				else if target_os == "android"
				{
					let cpp_runtime = env::var("VEROSCRIPT_ANDROID_CPP_RUNTIME")
						.unwrap_or_else(|_| "c++_shared".to_string());
					if cpp_runtime == "c++_shared" {
						println!("cargo:rustc-link-lib=dylib=c++_shared");
					}
					else if cpp_runtime == "c++_static"
					{
						println!("cargo:rustc-link-lib=static=c++_static");
						println!("cargo:rustc-link-lib=static=c++abi");
					}
				}
			}
			else if is_mobile
			{
				if let Some(dir) = explicit_lib_dir.as_deref() {
					let resolved = if dir.join("slices").is_dir() {
						resolve_mobile_lib_dir(dir, &target_os, &target_arch, &target_abi)
					}
					else
					{
						dir.to_path_buf()
					};
					link_mobile_static_closure(&resolved, &target_os, &target_arch, &target_abi, false);
				}
				else
				{
					for lib in MOBILE_STATIC_CLOSURE {
						println!("cargo:rustc-link-lib=static:-bundle={lib}");
					}
					if target_os == "android" {
						println!("cargo:rustc-link-lib=dylib=c++_shared");
					}
					else
					{
						println!("cargo:rustc-link-lib=dylib=c++");
					}
				}
			}
			else
			{
				println!("cargo:rustc-link-lib=static:-bundle=VeroScriptInterop");
				if apple {
					println!("cargo:rustc-link-lib=dylib=c++");
				}
			}
		}
		value => panic!("unsupported VEROSCRIPT_INTEROP_LINK_KIND: {value}"),
	}
}
