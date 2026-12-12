# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Exercise actual portable, deployed and single-file application artifacts."""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile


def run(*args, cwd, expected=0):
	result = subprocess.run([str(value) for value in args], cwd=cwd, capture_output=True,
							text=True, encoding="utf-8", errors="backslashreplace", timeout=120)
	if result.returncode != expected:
		raise AssertionError(f"command returned {result.returncode}, expected {expected}: {args}\n{result.stdout}\n{result.stderr}")
	return result.stdout


def artifacts(text):
	return {target["id"]: {item["output"]: Path(item["path"]) for item in target["artifacts"]}
			for target in json.loads(text)["targets"]}


def extended_windows_path(path):
	text = str(path)
	if text.startswith("\\\\?\\"):
		return path
	return Path("\\\\?\\UNC\\" + text[2:] if text.startswith("\\\\") else "\\\\?\\" + text)


def windows_path_width(path):
	text = str(path)
	if text.startswith("\\\\?\\UNC\\"):
		text = "\\\\" + text[8:]
	return len(text.removeprefix("\\\\?\\").encode("utf-16-le")) // 2


def windows_long_path_root():
	bases = [Path(tempfile.gettempdir())]
	if local := os.environ.get("LOCALAPPDATA"):
		bases.append(Path(local) / "Temp")
	# A deployed application adds two SHA-256 directories below the cache.
	sample = Path("vs-bp-xxxxxxxx") / "cache" / ("x" * 64) / ("x" * 64) / "content"
	for candidate in dict.fromkeys(bases):
		try:
			base = candidate.resolve(strict=True)
			if windows_path_width(base / sample) < 248:
				return Path(tempfile.mkdtemp(prefix="vs-bp-", dir=base))
		except OSError:
			continue
	raise RuntimeError("Windows long-path tests need a writable short system temporary directory")


def configuration_names(args, root):
	project = root / "自定义 configuration project"
	project.mkdir()
	(project / "main.vs").write_text("int main(){return 17;}", encoding="utf-8")
	(project / "veroscript-project.json").write_text(json.dumps({"format": "veroscript-project", "formatVersion": "0.1.1",
		"name": "configuration-project", "version": "0.1.1"}), encoding="utf-8")
	config = {"format": "veroscript-build", "formatVersion": "0.1.1", "platform": "portable", "defaultTargets": ["application"],
			  "targets": {"application": {"kind": "application", "entry": "main.vs", "packageName": "configuration.application", "output": "app.vsapp"}}}
	external = root / "configs/release custom.json"
	external.parent.mkdir()
	external.write_text(json.dumps(config), encoding="utf-8")
	output = artifacts(run(args.cli, "build", "--path", project, "--build-file", external.relative_to(root), "--json", cwd=root))
	application = output["application"]["main"]
	with zipfile.ZipFile(application) as archive:
		manifest = json.loads(archive.read("veroscript-app.json"))
		assert manifest["version"] == "0.1.1"
	schema = json.loads((args.repo / "VeroScriptApplication/Resources/Schemas/veroscript-app.schema.json").read_text(encoding="utf-8"))
	properties = schema["properties"]
	assert manifest["formatVersion"] == properties["formatVersion"]["const"]
	core_version = manifest["requirements"]["coreVersion"]
	assert core_version == run(args.cli, "--version", cwd=root).split()[1]
	assert re.fullmatch(properties["requirements"]["properties"]["coreVersion"]["pattern"], core_version)
	run(args.cli, application, cwd=root, expected=17)
	local = project / "自定义 build.json"
	local.write_text(json.dumps(config), encoding="utf-8")
	for selected in (local.relative_to(root), local):
		plan = json.loads(run(args.cli, "build", "--build-file", selected, "--plan", "--json", cwd=root))
		assert Path(plan["projectRoot"]).resolve() == project.resolve()
	output = artifacts(run(args.cli, "build", "--build-file", local.relative_to(root),
						   "--output-directory", root / "custom-release", "--json", cwd=root))
	run(args.cli, output["application"]["main"], cwd=root, expected=17)
	old = root / "old-default-only"
	old.mkdir()
	(old / "veroscript.build.json").write_text(json.dumps({"format": "veroscript-build", "formatVersion": "0.1.1",
		"defaultTargets": ["done"], "targets": {"done": {"kind": "group"}}}), encoding="utf-8")
	run(args.cli, "build", "--path", old, "--plan", cwd=root, expected=2)


def windows_long_paths(args, root):
	def long_name(parent, stem, suffix):
		count = 282 - windows_path_width(parent / (stem + suffix))
		assert windows_path_width(parent) < 248 and 0 < count < 240, parent
		return stem + "x" * count + suffix

	def application(entry, output, **extra):
		return {"kind": "application", "entry": entry, "packageName": "path.fixture",
				"options": {"version": "0.1.1"}, "output": output, **extra}

	def config(project, targets, default, platform="portable"):
		(project / "veroscript-build.json").write_text(json.dumps({
			"format": "veroscript-build", "formatVersion": "0.1.1", "platform": platform,
			"targets": targets, "defaultTargets": default}), encoding="utf-8")

	def build(project, *options):
		return run(args.cli, "build", "--path", project, "--json", *options, cwd=root)

	project = root / "长产物 project"
	project.mkdir()
	(project / "main.vs").write_text('int main(){print("long-build-ok");return 0;}', encoding="utf-8")
	release = project / "dist/release/portable"
	output = long_name(release / "app", "产物-", ".vsapp")
	custom = long_name(release / "custom", "生成-", ".txt")
	config(project, {"app": application("main.vs", output),
		"custom": {"kind": "custom", "provider": "process",
			"outputs": {"text": {"path": custom, "type": "file", "kind": "generic"}},
			"options": {"program": sys.executable, "arguments": ["-B", "-c",
				"from pathlib import Path; import sys; "
				"assert sys.argv[1].startswith('\\\\\\\\?\\\\'); "
				"Path(sys.argv[1]).write_text('provider-ok', encoding='utf-8')",
				{"output": "text"}]}}}, ["app"])
	image = artifacts(build(project))["app"]["main"]
	assert windows_path_width(image) == 282 and image.name == output and extended_windows_path(image).is_file()
	assert run(args.cli, image, cwd=root).strip() == "long-build-ok"
	target = json.loads(build(project))["targets"][0]
	assert target["cached"] and Path(target["artifacts"][0]["path"]) == image
	text = artifacts(build(project, "--allow-process", "--target", "custom"))["custom"]["text"]
	assert windows_path_width(text) == 282 and text.name == custom
	assert extended_windows_path(text).read_text(encoding="utf-8") == "provider-ok"

	source = root / "长入口 project"
	code = source / "src/源码"
	code.mkdir(parents=True)
	entry = code / long_name(code, "入口-", ".vs")
	assert windows_path_width(entry) == 282 and windows_path_width(source / "src") < 248
	extended_windows_path(entry).write_text('import "helper.vs"; int main(){print(marker()); return 0;}', encoding="utf-8")
	(code / "helper.vs").write_text('export int marker(){return 43;}', encoding="utf-8")
	config(source, {"app": application(entry.relative_to(source).as_posix(), "source.vsapp",
										mode="source", files=[{"from": "src", "to": "program"}])}, ["app"])
	image = artifacts(build(source))["app"]["main"]
	with zipfile.ZipFile(image) as archive:
		descriptor = json.loads(archive.read("veroscript-app.json"))
		assert descriptor["entry"]["path"] == "program/源码/" + entry.name
	assert run(args.cli, image, cwd=root).strip() == "43"

	# Importing a physical source can use the source loader. A library always
	# exercises the artifact reader's mapping from the deployment cache.
	library_dir = root / "long-path library"
	library_dir.mkdir()
	(library_dir / "math.vs").write_text('export int marker(){return 44;}', encoding="utf-8")
	config(library_dir, {"lib": {"kind": "library", "entry": "math.vs",
		"packageName": "path.library", "output": "math.vslib"}}, ["lib"])
	library = artifacts(build(library_dir))["lib"]["main"]
	vendor = root / "path vendor"
	vendor.mkdir()
	shutil.copyfile(library, vendor / "math.vslib")
	(vendor / "veroscript-package.json").write_text(json.dumps({
		"format": "veroscript-package", "formatVersion": "0.2.1", "name": "path-library",
		"version": "0.1.1", "entries": {"modules": {"fixture/math.vslib": "math.vslib"}}}), encoding="utf-8")
	bundle = root / "path bundle"
	bundle.mkdir()
	(bundle / "main.vs").write_text('import "fixture/math.vslib"; int main(){print(marker()); return 0;}', encoding="utf-8")
	run(args.cli, "install", "--path", bundle, "--offline", vendor, cwd=root)
	config(bundle, {"app": application("main.vs", "source.vsapp", mode="source"),
		"deployment": {"kind": "deployment", "usage": ["compile", "runtime"], "output": "environment"},
		"release": {"kind": "bundle", "application": {"target": "app", "output": "main"},
			"environment": {"mode": "bundled", "artifact": {"target": "deployment", "output": "main"}},
			"output": "release.vsapp"}}, ["release"], "host")
	image = artifacts(build(bundle))["release"]["main"]
	# Materialize uses two SHA-256 directory names and a final content directory.
	pad = max(0, 220 - windows_path_width(root / "cache" / ("x" * 64) / ("x" * 64) / "content"))
	cache = root / ("cache" + "x" * pad)
	assert run(args.runtime, image, "--application-cache", cache, cwd=root).strip() == "44"
	materialized, = extended_windows_path(cache).rglob("veroscript-deployment.json")
	imported, = materialized.parent.rglob("math.vslib")
	assert windows_path_width(materialized.parent) < 248 <= windows_path_width(imported)


def locked_provisioning_and_matrix(args, root, component):
	"""Verify all 4 Runtime x Dependency combos and first-run locked provisioning via CLI/Runtime/Launcher."""
	pkg_src = root / "locked-pkg-src"
	pkg_src.mkdir()
	(pkg_src / "math_mod.vs").write_text("export int locked_answer() { return 42; }\n", encoding="utf-8")
	(pkg_src / "veroscript-package.json").write_text(json.dumps({
		"format": "veroscript-package",
		"formatVersion": "0.2.1",
		"name": "cli-locked-math",
		"version": "1.0.0",
		"entries": {"modules": {"cli-locked-math": "math_mod.vs"}},
	}), encoding="utf-8")
	proj = root / "locked-cli-project"
	(proj / "vendor").mkdir(parents=True)
	archive = proj / "vendor" / "cli-locked-math.vspkg"
	run(args.cli, "pack", pkg_src, "--output", archive, cwd=root)
	(proj / "veroscript-project.json").write_text(json.dumps({
		"format": "veroscript-project",
		"formatVersion": "0.1.1",
		"name": "locked-cli-app",
		"version": "1.0.0",
	}), encoding="utf-8")
	run(args.cli, "install", "--path", proj, "--offline", "vendor/cli-locked-math.vspkg", cwd=proj)
	(proj / "main.vs").write_text(
		'import "cli-locked-math";\n'
		'int main(string[] args) { assert(locked_answer() == 42); print("locked=42"); for (int64 i = 0; i < len(args); ++i) print("a=" + args[i]); return 17; }\n',
		encoding="utf-8")
	suffix = ".exe" if sys.platform == "win32" else ""
	app_ref = {"target": "app", "output": "main"}
	dep_ref = {"target": "deploy", "output": "main"}
	build_cfg = {
		"format": "veroscript-build",
		"formatVersion": "0.1.1",
		"platform": "host",
		"defaultTargets": ["ext_ext_locked", "bundled_ext_locked", "bundled_bundled", "ext_bundled"],
		"targets": {
			"app": {"kind": "application", "entry": "main.vs", "packageName": "cli.locked.app",
					"options": {"version": "1.0.0"}, "output": "app.vsapp"},
			"deploy": {"kind": "deployment", "usage": ["runtime"], "output": "env"},
			# 1. External Runtime + External Locked Dependencies (.vsapp)
			"ext_ext_locked": {"kind": "bundle", "application": app_ref,
							   "runtime": {"mode": "external"},
							   "environment": {"mode": "external", "provision": "locked"},
							   "layout": "vsapp", "output": "ext-ext-locked.vsapp"},
			# 2. Bundled Runtime + External Locked Dependencies (directory + generated launcher)
			"bundled_ext_locked": {"kind": "bundle", "application": app_ref,
								   "runtime": {"mode": "bundled", "component": str(component)},
								   "environment": {"mode": "external", "provision": "locked"},
								   "launcher": {"mode": "generated", "output": "locked-launcher" + suffix},
								   "layout": "directory", "output": "BundledExtLocked"},
			# 3. Bundled Runtime + Bundled Dependencies (directory + generated launcher)
			"bundled_bundled": {"kind": "bundle", "application": app_ref,
								"runtime": {"mode": "bundled", "component": str(component)},
								"environment": {"mode": "bundled", "artifact": dep_ref},
								"launcher": {"mode": "generated", "output": "bb-launcher" + suffix},
								"layout": "directory", "output": "BundledBundled"},
			# 4. External Runtime + Bundled Dependencies (.vsapp)
			"ext_bundled": {"kind": "bundle", "application": app_ref,
							"runtime": {"mode": "external"},
							"environment": {"mode": "bundled", "artifact": dep_ref},
							"layout": "vsapp", "output": "ext-bundled.vsapp"},
		},
	}
	(proj / "veroscript-build.json").write_text(json.dumps(build_cfg), encoding="utf-8")
	built = artifacts(run(args.cli, "build", "--path", proj, "--json", cwd=root))
	stdlib = component / "stdlib"
	cache = root / "matrix-cache"
	data_root = root / "matrix-data-root"

	# Verify Bundled+Bundled and External+Bundled work completely offline with zero data_root writes.
	out_bb = run(built["bundled_bundled"]["main"] / ("bb-launcher" + suffix),
				 "--application-cache", cache, "--", "hello", cwd=root, expected=17)
	assert out_bb.splitlines() == ["locked=42", "a=hello"], out_bb
	out_eb = run(args.runtime, "--stdlib-path", stdlib, "--application-cache", cache,
				 built["ext_bundled"]["main"], "--", "world", cwd=root, expected=17)
	assert out_eb.splitlines() == ["locked=42", "a=world"], out_eb

	# Verify read-only --check and --no-install NEVER write to data_root on unprovisioned locked app.
	ext_locked = built["ext_ext_locked"]["main"]
	run(args.runtime, "--check", "--offline", "--application-data-root", data_root,
		"--stdlib-path", stdlib, ext_locked, cwd=root, expected=2)
	assert not data_root.exists(), "--check must never write to data_root"
	run(args.runtime, "--no-install", "--offline", "--application-data-root", data_root,
		"--stdlib-path", stdlib, ext_locked, cwd=root, expected=2)
	assert not data_root.exists(), "--no-install must never write to data_root"

	# Cold offline launch via bundled launcher + bundled Runtime (with verified lockedProvisioning capability).
	alt_cwd = root / "alt cwd"
	alt_cwd.mkdir()
	launcher_dir = built["bundled_ext_locked"]["main"]
	relocated_dir = root / "搬移 launcher dir"
	shutil.copytree(launcher_dir, relocated_dir)
	out_cold = run(relocated_dir / ("locked-launcher" + suffix), "--offline",
				   "--application-cache", cache, "--application-data-root", data_root,
				   "--", "arg1", "中文", cwd=alt_cwd, expected=17)
	assert out_cold.splitlines() == ["locked=42", "a=arg1", "a=中文"], out_cold

	# Warm launch via external Runtime on relocated .vsapp reuses the exact same provisioned environment.
	relocated_vsapp = root / "搬移容器" / "moved.vsapp"
	relocated_vsapp.parent.mkdir(parents=True)
	shutil.copy2(ext_locked, relocated_vsapp)
	out_warm = run(args.runtime, "--offline", "--no-install", "--application-data-root", data_root,
				   "--stdlib-path", stdlib, relocated_vsapp, "--", "warm", cwd=alt_cwd, expected=17)
	assert out_warm.splitlines() == ["locked=42", "a=warm"], out_warm

	# Read-only --check succeeds once provisioned!
	run(args.runtime, "--check", "--offline", "--application-data-root", data_root,
		"--stdlib-path", stdlib, relocated_vsapp, cwd=alt_cwd, expected=0)

	# Manual recovery: --export-dependencies -> veroscript install --locked --offline -> --path <dir>.
	exported = root / "manual-recovery-dir"
	run(args.runtime, "--export-dependencies", exported, relocated_vsapp, cwd=root, expected=0)
	assert (exported / "veroscript-project.json").is_file() and (exported / "veroscript.lock").is_file()
	run(args.cli, "install", "--path", exported, "--locked", "--offline", cwd=root)
	out_manual = run(args.runtime, "--path", exported, "--stdlib-path", stdlib,
					 relocated_vsapp, "--", "manual", cwd=alt_cwd, expected=17)
	assert out_manual.splitlines() == ["locked=42", "a=manual"], out_manual


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--cli", required=True, type=Path)
	parser.add_argument("--runtime", required=True, type=Path)
	parser.add_argument("--repo", required=True, type=Path)
	parser.add_argument("--work", required=True, type=Path)
	parser.add_argument("--sodium", type=Path)
	args = parser.parse_args()
	args.cli, args.runtime, args.repo, args.work = (p.resolve() for p in (args.cli, args.runtime, args.repo, args.work))
	if args.sodium:
		args.sodium = args.sodium.resolve()
	args.work.mkdir(parents=True, exist_ok=True)
	sys.path.insert(0, str(args.repo / "Resources/Tools/Packaging"))
	from veroscript_applications import stage_application_runtime
	# Retain the owned test directory on failure for diagnostics.
	root = Path(tempfile.mkdtemp(prefix="应用 build-", dir=args.work.resolve()))
	(root / "veroscript-project.json").write_text("unrelated startup-directory configuration", encoding="utf-8")
	configuration_names(args, root)
	if sys.platform == "win32":
		path_root = windows_long_path_root()
		windows_long_paths(args, path_root)
		owned_path_root = path_root.resolve(strict=True)
		if owned_path_root != path_root or not owned_path_root.name.startswith("vs-bp-"):
			raise AssertionError("long-path test cleanup escaped its exclusively created directory")
		shutil.rmtree(extended_windows_path(owned_path_root))
	project = root / "project with spaces"
	shutil.copytree(args.repo / "VeroScriptBuild/Resources/Examples/hello", project)
	# Keep construction side effects intact through library relocation and both
	# source/compiled application images, including raw fixed-array slot opcodes.
	(project / "src/library.vs").write_text('''
int constructed = 0;
int initial() { constructed += 1; return 21; }
export struct Item { public: int value = initial(); };
export struct Record { public: Item items[2]; };
export int answer() {
    constructed = 0;
    Record record = Record();
    assert(constructed == 2);
    Item values[2];
    assert(constructed == 4);
    return record.items[0].value + values[1].value;
}
''', encoding="utf-8")
	plan = json.loads(run(args.cli, "build", "--path", project, "--plan", "--json", cwd=root))
	assert plan["format"] == "veroscript-build-plan" and not (project / "dist").exists()
	output = artifacts(run(args.cli, "build", "--path", project, "--json", cwd=root))
	for target in ("application", "source", "directory", "zip"):
		assert "42" in run(args.cli, output[target]["main"], cwd=root)
	# Runtime defaults and explicit standard-library paths may identify the same
	# directory. External project environments must accept this for both image kinds.
	stdlib = args.cli.parent / "stdlib"
	if not stdlib.is_dir():
		stdlib = args.repo / "VeroScript/Resources/Scripts/stdlib"
	search = ("--backend=vm", "--stdlib-path", stdlib,
			  "--stdlib-path", stdlib / ".." / "stdlib", "--path", project)
	(project / "check-only.vs").write_text("int main() { return 23; }", encoding="utf-8")
	run(args.cli, *search, "--check", project / "check-only.vs", cwd=root)
	for target in ("application", "source", "directory", "zip"):
		run(args.cli, "--check", output[target]["main"], cwd=root)
		run(args.cli, *search, "--check", output[target]["main"], cwd=root)
		assert "42" in run(args.cli, *search, output[target]["main"], cwd=root)
	with zipfile.ZipFile(output["distribution"]["main"]) as archive:
		assert "veroscript-package.json" in archive.namelist()
	generated = root / "generated project"
	shutil.copytree(args.repo / "VeroScriptBuild/Resources/Examples/generated", generated)
	generated_output = artifacts(run(args.cli, "build", "--path", generated, "--allow-script", "--json", cwd=root))
	assert "generated application" in run(args.cli, generated_output["application"]["main"], cwd=root)
	component = root / "runtime component"
	shutil.copytree(args.repo / "VeroScript/Resources/Scripts/stdlib", component / "stdlib")
	if sys.platform == "win32":
		from veroscript_modules import build_cache
		build_root = next(path for path in args.cli.parents if (path / 'CMakeCache.txt').is_file())
		run(build_cache(build_root)['CMAKE_COMMAND'], '--install', build_root, '--config', 'Release',
			'--component', 'VeroScriptWindowsRuntime', '--prefix', component, cwd=root)
	assert stage_application_runtime(args.repo, args.runtime.parent, component)
	if sys.platform == "win32":
		from veroscript_release import verify_windows_runtime
		descriptor = json.loads((component / 'veroscript-runtime.json').read_text(encoding='utf-8'))
		verify_windows_runtime({item['path']: ((component / item['path']).read_bytes(), 0)
								for item in descriptor['files']}, ('windows', descriptor['target']['arch']))
	native = root / "native project"
	native.mkdir()
	(native / "main.vs").write_text(
		'int main(string[] args) { print("native application"); for (int64 i = 0; i < len(args); ++i) print("arg=" + args[i]); return 23; }',
		encoding="utf-8")
	reference = {"target": "application", "output": "main"}
	suffix = ".exe" if sys.platform == "win32" else ""
	single_file_supported = sys.platform != "darwin"
	config = {"format": "veroscript-build", "formatVersion": "0.1.1", "defaultTargets": ["directory", "single", "zip"],
			  "targets": {
				  "application": {"kind": "application", "entry": "main.vs", "packageName": "native.integration",
								  "options": {"version": "0.1.1"}, "output": "native.vsapp"},
				  "directory": {"kind": "bundle", "application": reference, "layout": "directory", "output": "App",
								"runtime": {"mode": "bundled", "component": str(component)}, "launcher": {"mode": "generated", "output": "app" + suffix}},
				  "single": {"kind": "bundle", "application": reference, "layout": "single-file", "output": "app" + suffix,
							 "runtime": {"mode": "bundled", "component": str(component)}, "launcher": {"mode": "generated"}},
				  "zip": {"kind": "bundle", "application": reference, "layout": "zip", "output": "App.zip",
						  "runtime": {"mode": "bundled", "component": str(component)},
						  "launcher": {"mode": "generated", "output": "app" + suffix}}}}
	if not single_file_supported:
		# The current envelope provider accepts PE/ELF, not Mach-O bootstraps.
		config["defaultTargets"] = ["directory", "zip"]
	(native / "veroscript-build.json").write_text(json.dumps(config), encoding="utf-8")
	built = artifacts(run(args.cli, "build", "--path", native, "--json", cwd=root))
	if sys.platform == "win32":
		directory = built['directory']['main']
		verify_windows_runtime({file.relative_to(directory).as_posix(): (file.read_bytes(), 0)
								for file in directory.rglob('*') if file.is_file()},
							   ('windows', descriptor['target']['arch']))
		for item in descriptor['files']:
			assert (directory / 'runtime' / item['path']).read_bytes() == (component / item['path']).read_bytes()
		with zipfile.ZipFile(built['zip']['main']) as archive:
			verify_windows_runtime({name: (archive.read(name), 0) for name in archive.namelist()},
								   ('windows', descriptor['target']['arch']))
	launcher = built["directory"]["main"] / ("app" + suffix)
	app = built["application"]["main"]
	standard_library, cache = component / "stdlib", root / "native cache"
	host = ("--stdlib-path", standard_library, "--application-cache", cache, "--fixture-backend=none")
	tail = ("--fixture-backend", "脚本 参数", "--stdlib-path", "path with spaces")
	expected_args = ["arg=" + token for token in tail]
	for executable, tokens in (
		(args.runtime, (*host, "--application-file", app)),
		(args.runtime, (app, *host)),
		(launcher, host),
	):
		output = run(executable, *tokens, "--", *tail, cwd=root, expected=23)
		assert output.splitlines() == ["native application", *expected_args], output
	output = run(launcher, *host, "positional", "--fixture-backend=missing", cwd=root, expected=23)
	assert output.splitlines() == ["native application", "arg=positional", "arg=--fixture-backend=missing"], output
	if sys.platform == "win32":
		def capture(executable, *tokens):
			env = {**os.environ, "VERO_LANG": "en-US"}
			return subprocess.run([str(executable), *map(str, tokens)], cwd=root, env=env, capture_output=True, timeout=120)

		direct = capture(args.runtime, "--application-file", app, *host, "--", *tail)
		forwarded = capture(launcher, *host, "--", *tail)
		assert direct.returncode == forwarded.returncode == 23
		assert forwarded.stdout == direct.stdout, (forwarded.stdout, direct.stdout)
		assert not forwarded.stderr and not direct.stderr

		missing = (*host[:-1], "--fixture-backend=missing")
		direct = capture(args.runtime, "--application-file", app, *missing)
		forwarded = capture(launcher, *missing)
		assert direct.returncode == forwarded.returncode == 2
		assert not forwarded.stdout and not direct.stdout
		assert b"application backend is unavailable: fixture=missing" in direct.stderr, direct.stderr
		assert forwarded.stderr == direct.stderr, (forwarded.stderr, direct.stderr)
	run(args.runtime, "--fixture-backend", "--", "--application-file", app, cwd=root, expected=2)
	run(args.runtime, "--unknown-required-option", app, cwd=root, expected=2)
	if single_file_supported:
		assert "native application" in run(built["single"]["main"], "--application-cache", root / "native-cache", cwd=root, expected=23)
		assert "native application" not in run(built["single"]["main"], "--check", "--application-cache", root / "native-cache", cwd=root)
	else:
		rejected = subprocess.run([str(args.cli), "build", "--path", str(native), "--target", "single"],
			cwd=root, capture_output=True, text=True, encoding="utf-8", timeout=120)
		assert rejected.returncode == 2 and "executable-platform" in rejected.stderr, rejected.stderr
	if sys.platform == "win32":
		previous = (directory / 'msvcp140.dll').read_bytes()
		conflicting = native / 'conflicting.dll'
		conflicting.write_bytes(b'different runtime dependency')
		config['targets']['directory']['files'] = [{'from': str(conflicting), 'to': 'msvcp140.dll'}]
		(native / 'veroscript-build.json').write_text(json.dumps(config), encoding='utf-8')
		failed = subprocess.run([str(args.cli), 'build', '--path', str(native), '--target', 'directory'],
								cwd=root, capture_output=True, text=True, encoding='utf-8', timeout=120)
		assert failed.returncode == 2 and 'launcher-runtime-conflict' in failed.stderr, failed.stderr
		assert (directory / 'msvcp140.dll').read_bytes() == previous
	dependencies = root / "dependency project"
	shutil.copytree(args.repo / "VeroScriptPackageManager/Resources/Examples/Local", dependencies)
	application = dependencies / "app"
	package = dependencies / "library" / "veroscript-package.json"
	manifest = json.loads(package.read_text(encoding="utf-8"))
	manifest["entries"]["backendOptions"] = {"choose-compute": "fixture", "choose-compute-backend": "fixture"}
	package.write_text(json.dumps(manifest), encoding="utf-8")
	(application / "main.vs").write_text(
		'import "example/math.vs"; int main(string[] args) { print(answer()); '
		'for (int64 i = 0; i < len(args); ++i) print("arg=" + args[i]); return 0; }', encoding="utf-8")
	run(args.cli, "install", "--path", application, cwd=root)
	config = {"format": "veroscript-build", "formatVersion": "0.1.1", "defaultTargets": ["release", "source-release"], "targets": {
		"application": {"kind": "application", "entry": "main.vs", "packageName": "dependency.application", "options": {"version": "0.1.1"}, "output": "application.vsapp"},
		"source": {"kind": "application", "mode": "source", "entry": "main.vs", "packageName": "dependency.source", "options": {"version": "0.1.1"}, "output": "source.vsapp"},
		"deployment": {"kind": "deployment", "usage": ["runtime", "compile"], "output": "environment"},
		"release": {"kind": "bundle", "application": {"target": "application", "output": "main"}, "environment": {"mode": "bundled", "artifact": {"target": "deployment", "output": "main"}}, "output": "release.vsapp"},
		"source-release": {"kind": "bundle", "application": {"target": "source", "output": "main"}, "environment": {"mode": "bundled", "artifact": {"target": "deployment", "output": "main"}}, "output": "source-release.vsapp"}}}
	(application / "veroscript-build.json").write_text(json.dumps(config), encoding="utf-8")
	deployed = artifacts(run(args.cli, "build", "--path", application, "--json", cwd=root))
	for name in ("application", "source"):
		run(args.cli, "--stdlib-path", stdlib, "--stdlib-path", stdlib / ".." / "stdlib",
			"--path", application, "--check", deployed[name]["main"], cwd=root)
		assert "42" in run(args.cli, "--stdlib-path", stdlib, "--path", application,
						   deployed[name]["main"], cwd=root)
	for name in ("release", "source-release"):
		assert "42" in run(args.runtime, deployed[name]["main"], "--application-cache", root / "dependency-cache", cwd=root)
	external = deployed["application"]["main"]
	bundled = deployed["release"]["main"]
	alias = ("--choose-compute", "none")
	app_host = ("--stdlib-path", stdlib, "--application-cache", root / "alias-cache")
	for executable, tokens in (
		(args.runtime, (*alias, "--path", application, external)),
		(args.runtime, (external, *alias, "--path", application)),
		(args.runtime, (*alias, external)),
		(args.runtime, ("--choose-compute-backend=none", external)),
		(args.runtime, (bundled, *alias)),
		(args.runtime, ("--choose-compute=none", bundled)),
		(launcher, (*alias, "--path", application, "--runtime", component, "--application-file", external)),
		(launcher, (*alias, "--runtime", component, "--application-file", external)),
		(launcher, (*alias, "--runtime", component, "--application-file", bundled)),
	):
		result = run(executable, *tokens, *app_host, "--", *alias, "脚本 参数", cwd=root)
		assert result.splitlines() == ["42", "arg=--choose-compute", "arg=none", "arg=脚本 参数"], result
	run(args.runtime, bundled, "--choose-compute", "--", cwd=root, expected=2)
	untrusted = ("--unrecognized", "literal", "--path", root / "absent", "--crypto-library",
				 root / "absent-native-library", *alias)
	expected = ["42", *["arg=" + str(token) for token in untrusted]]
	result = run(args.runtime, *app_host, bundled, *untrusted, cwd=root)
	assert result.splitlines() == expected, result
	result = run(launcher, *app_host, "--runtime", component, "--application-file", bundled,
				 "positional", *untrusted, cwd=root)
	assert result.splitlines() == ["42", "arg=positional", *expected[1:]], result
	if args.sodium:
		seed = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
		public = bytes.fromhex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a")
		encoded = lambda value: base64.b64encode(value).decode("ascii")
		# Published RFC test keys, never production credentials.
		keys = {"format": "veroscript-keyring", "formatVersion": "0.1.1", "keys": [
			{"id": "content", "version": "1", "secret": encoded(bytes(range(32))), "purposes": ["encrypt", "decrypt"]},
			{"id": "release", "version": "1", "secret": encoded(seed + public), "public": encoded(public), "purposes": ["sign", "verify"], "trusted": True}]}
		keyring = root / "test-keyring.json"
		keyring.write_text(json.dumps(keys), encoding="utf-8")
		protected = json.loads((project / "veroscript-build.json").read_text())
		signature = {"algorithm": "ed25519", "keyRef": "release", "keyVersion": "1", "scope": "content"}
		protected["targets"]["application"]["protection"] = {"signature": signature,
			"encryption": {"algorithm": "xchacha20poly1305-ietf", "keyRef": "content", "keyVersion": "1"}}
		(project / "veroscript-build.json").write_text(json.dumps(protected), encoding="utf-8")
		output = artifacts(run(args.cli, "build", "--path", project, "--target", "application", "--crypto-library", args.sodium,
							   "--keyring", keyring, "--json", cwd=root))
		options = root / "host-options.json"
		options.write_text(json.dumps({"cryptoLibrary": str(args.sodium), "keyring": str(keyring), "requireSignature": True}), encoding="utf-8")
		assert "42" in run(args.cli, "--application-options", options, output["application"]["main"], cwd=root)
		assert "42" in run(args.runtime, "--crypto-library", args.sodium, "--keyring", keyring, "--require-signature", output["application"]["main"], cwd=root)
		run(args.cli, "build", "--path", project, "--target", "zip", "--crypto-library", args.sodium, "--keyring", keyring, "--json", cwd=root, expected=2)
		protected["targets"]["zip"]["protection"] = {"signature": signature}
		(project / "veroscript-build.json").write_text(json.dumps(protected), encoding="utf-8")
		output = artifacts(run(args.cli, "build", "--path", project, "--target", "zip", "--crypto-library", args.sodium, "--keyring", keyring, "--json", cwd=root))
		assert "42" in run(args.runtime, "--crypto-library", args.sodium, "--keyring", keyring, "--require-signature", output["zip"]["main"], cwd=root)
		resource = root / "signed resource.txt"
		resource.write_text("resource payload", encoding="utf-8")
		resource_signature = dict(signature, scope="artifact")
		mapping = {"from": str(resource), "to": "resources/value.txt", "protection": {"signature": resource_signature}}
		protected["targets"]["application"]["files"] = [mapping]

		def build_resource(expected=0):
			(project / "veroscript-build.json").write_text(json.dumps(protected), encoding="utf-8")
			result = run(args.cli, "build", "--path", project, "--target", "application", "--crypto-library", args.sodium,
						 "--keyring", keyring, "--json", cwd=root, expected=expected)
			return artifacts(result)["application"]["main"] if expected == 0 else None

		with zipfile.ZipFile(build_resource()) as archive:
			original_signature = archive.read("resources/value.txt.sig.json")
		resource.with_suffix(resource.suffix + ".sig.json").write_bytes(original_signature)
		del mapping["protection"]
		with zipfile.ZipFile(build_resource()) as archive:
			assert archive.read("resources/value.txt") == b"resource payload"
			assert archive.read("resources/value.txt.sig.json") == original_signature
		mapping["protection"] = {"signature": resource_signature}
		with zipfile.ZipFile(build_resource()) as archive:
			assert archive.read("resources/value.txt.sig.json") == original_signature
		mapping["protection"]["encryption"] = {"algorithm": "xchacha20poly1305-ietf", "keyRef": "content", "keyVersion": "1"}
		with zipfile.ZipFile(build_resource()) as archive:
			stored = archive.read("resources/value.txt")
			updated_signature = archive.read("resources/value.txt.sig.json")
		assert stored.startswith(b"VSAE") and updated_signature != original_signature
		subject = json.loads(updated_signature)[0]
		assert subject["kind"] == "resource" and subject["sha256"] == hashlib.sha256(stored).hexdigest()
		assert subject["bytes"] == str(len(stored))
		resource.write_bytes(stored)
		resource.with_suffix(resource.suffix + ".sig.json").write_bytes(updated_signature)
		repacked = build_resource()
		with zipfile.ZipFile(repacked) as archive:
			stored = archive.read("resources/value.txt")
			updated_signature = archive.read("resources/value.txt.sig.json")
		header_size = int.from_bytes(stored[4:8], "little")
		assert json.loads(stored[8:8 + header_size])["plaintextBytes"] == str(len(b"resource payload"))
		subject = json.loads(updated_signature)[0]
		assert subject["sha256"] == hashlib.sha256(stored).hexdigest()
		release_digest = hashlib.sha256(repacked.read_bytes()).hexdigest()
		del mapping["protection"]["signature"]
		build_resource(expected=2)
		assert hashlib.sha256(repacked.read_bytes()).hexdigest() == release_digest
		mapping["protection"]["signature"] = dict(resource_signature, scope="content")
		build_resource(expected=2)
		mapping["protection"]["signature"] = resource_signature
		resource.write_bytes(b"tampered resource")
		build_resource(expected=2)
		assert hashlib.sha256(repacked.read_bytes()).hexdigest() == release_digest
	locked_provisioning_and_matrix(args, root, component)
	owned = root.resolve()
	if owned.parent != args.work or not owned.name.startswith("应用 build-"):
		raise AssertionError("test cleanup escaped its exclusively created directory")
	shutil.rmtree(owned)
	if single_file_supported:
		print("Portable, source, generated, deployed, runtime bootstrap, single-file and optional protection integration passed.")
	else:
		print("Portable, source, generated, deployed, directory/ZIP runtime and Mach-O single-file rejection integration passed.")


if __name__ == "__main__":
	main()
