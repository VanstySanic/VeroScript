# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Module ownership, deployment boundaries and incremental catalog staging."""
import ast
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

REPO = Path(__file__).resolve().parents[4]
MODULE = Path(__file__).resolve().parents[4]
SCRIPT = MODULE / "Resources/Tools/CMake/VeroScriptLocalization.cmake"
sys.path.insert(0, str(MODULE / "Resources/Tools/Packaging"))
from veroscript_locale_registry import REGISTRY, load_locale_registry, official_catalog_files, parse_locale_registry

LOCALE_REGISTRY = load_locale_registry(REPO)
LOCALES = set(LOCALE_REGISTRY)
JETBRAINS_LOCALIZATION = MODULE / "Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Localization"
VSCODE_LOCALIZATION = MODULE / "Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Localization"


def read_unique(path):
	def object_pairs(pairs):
		result = {}
		for key, value in pairs:
			if key in result:
				raise ValueError(f"Duplicate message ID in {path}: {key}")
			result[key] = value
		return result
	return json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=object_pairs)


class LocalizationTests(unittest.TestCase):
	def test_locale_registry_requires_visible_display_labels(self):
		baseline = LOCALE_REGISTRY['en-US']
		for entry in ({**baseline, 'name': ''}, {**baseline, 'documentation': {**baseline['documentation'], 'language': ''}}):
			with self.assertRaisesRegex(ValueError, 'Invalid documentation labels'):
				parse_locale_registry(json.dumps({'schemaVersion': 1, 'locales': [entry]}).encode('utf-8'), REGISTRY)

	def test_json_network_literal_diagnostic_ids_have_catalog_entries(self):
		roots = (MODULE / 'Modules/Network/VeroScriptJson',
				 *(MODULE / 'Modules/Network' / ('VeroScript' + name) for name in ('Network', 'Http', 'WebSocket')))
		entries = {}
		files = []
		for root in roots:
			for path in (root / 'Resources/Localization/en-US').glob('*.json'):
				entries.update(read_unique(path))
			for scope in ('Private', 'Public', 'Internal'):
				files.extend(path for path in (root / scope).rglob('*') if path.suffix in {'.h', '.cpp', '.inl'})

		used = set()
		for path in files:
			used.update(re.findall(r'"((?:json|network|http|websocket)\.[a-z_.]+)"', path.read_text(encoding='utf-8')))
		self.assertTrue(used)
		self.assertFalse(used - entries.keys(), sorted(used - entries.keys()))

	def test_core_report_id_literal_diagnostic_ids_have_catalog_entries(self):
		root = MODULE / 'VeroScript'
		entries = {}
		for path in (root / 'Resources/Localization/en-US').glob('*.json'):
			entries.update(read_unique(path))

		pattern = re.compile(r'\bReport\w*Id\s*\(\s*"(diag\.[a-z0-9_.-]+)"')
		used = set()
		for path in (root / 'Private').rglob('*'):
			if path.suffix not in {'.h', '.hpp', '.cpp', '.inl'}:
				continue
			if 'Tests' in path.relative_to(root / 'Private').parts:
				continue
			used.update(pattern.findall(path.read_text(encoding='utf-8')))

		self.assertTrue(used)
		self.assertFalse(used - entries.keys(), sorted(used - entries.keys()))

	def test_owned_catalogs_have_matching_translations_and_no_duplicate_ids(self):
		# Discover module-owned diagnostics so adding an SDK or tool cannot
		# silently leave its translations outside this validation gate.
		roots = sorted(set(MODULE.glob("*/Resources/Localization"))
					   | set(MODULE.glob("Extensions/*/Resources/Localization"))
					   | set(MODULE.glob("Extensions/*/*/Resources/Localization"))
					   | set(MODULE.glob("Modules/*/Resources/Localization"))
					   | set(MODULE.glob("Modules/*/*/Resources/Localization")))
		self.assertTrue(roots)
		messages = {}
		for root in roots:
			# JetBrains UI uses Java resource bundles, validated separately below.
			if root in (JETBRAINS_LOCALIZATION,
						MODULE / "Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Localization"):
				continue
			uses_bundles = root in (VSCODE_LOCALIZATION,
				MODULE / "Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Localization")
			directories = LOCALES | {"Bundles"} if uses_bundles else LOCALES
			self.assertEqual(directories, {p.name for p in root.iterdir() if p.is_dir()}, root)
			english_files = {p.relative_to(root / "en-US") for p in (root / "en-US").rglob("*.json")}
			self.assertTrue(english_files, root)
			for culture in root.iterdir():
				if not culture.is_dir() or culture.name == "Bundles":
					continue
				self.assertEqual(english_files, {p.relative_to(culture) for p in culture.rglob("*.json")})
				# VS Code manifest keys belong to each installed extension.
				scope = root if uses_bundles else None
				owned = messages.setdefault((scope, culture.name), {})
				for relative in english_files:
					entries = read_unique(culture / relative)
					english = read_unique(root / "en-US" / relative)
					self.assertEqual(english.keys(), entries.keys())
					self.assertFalse(owned.keys() & entries.keys(), culture / relative)
					self.assertTrue(all(isinstance(value, str) and value for value in entries.values()))
					for key, value in entries.items():
						self.assertEqual(set(re.findall(r'\{(\d+)\}', english[key])),
										 set(re.findall(r'\{(\d+)\}', value)),
										 f"{culture / relative}: {key}")
					owned.update(entries)

	def test_jetbrains_bundles_have_all_languages_keys_and_format_arguments(self):
		for product, stem in (("VeroScriptJetBrains", "VeroScriptBundle"),
							  ("VeroScriptGuiJetBrains", "VeroScriptGuiBundle")):
			root = JETBRAINS_LOCALIZATION.parent.parent.parent / product / "Resources/Localization/messages"
			expected = {stem + ("" if locale == "en-US" else "_" + locale.replace("-", "_"))
						+ ".properties" for locale in LOCALES}
			self.assertEqual(expected, {p.name for p in root.iterdir()})
			bundles = {}
			for path in sorted(root.iterdir()):
				entries = {}
				for line in path.read_text(encoding="utf-8").splitlines():
					if not line.strip() or line.lstrip().startswith(("#", "!")):
						continue
					# Owned bundles use explicit, single-line key=value entries.
					key, separator, value = line.partition("=")
					self.assertTrue(separator and re.fullmatch(r"[\w.]+", key), path)
					self.assertNotIn(key, entries, path)
					self.assertTrue(value.strip() and not value.endswith("\\"), path)
					entries[key] = value
				self.assertTrue(entries, path)
				bundles[path.name] = entries
			english = bundles[stem + ".properties"]
			for name, entries in bundles.items():
				self.assertEqual(english.keys(), entries.keys(), name)
				for key, value in entries.items():
					self.assertEqual(set(re.findall(r"\{(\d+)\}", english[key])),
									 set(re.findall(r"\{(\d+)\}", value)), f"{name}: {key}")

	def test_jetbrains_ui_message_references_resolve_in_owned_bundle(self):
		english = (JETBRAINS_LOCALIZATION / "messages/VeroScriptBundle.properties").read_text(encoding="utf-8")
		keys = {line.partition("=")[0] for line in english.splitlines()
				if line.strip() and not line.lstrip().startswith(("#", "!"))}
		sources = JETBRAINS_LOCALIZATION.parent.parent / "src/main/kotlin"
		referenced = set()
		for path in sources.rglob("*.kt"):
			referenced.update(re.findall(r'\bmessage\("([\w.]+)"', path.read_text(encoding="utf-8")))
		self.assertTrue(referenced)
		self.assertFalse(referenced - keys, sorted(referenced - keys))

	def test_vscode_catalogs_have_all_languages_keys_and_format_arguments(self):
		catalogs = {"manifest.json", "messages.json"}
		for product in ("VeroScriptVSCode", "VeroScriptGuiVSCode"):
			root = VSCODE_LOCALIZATION.parent.parent.parent / product / "Resources/Localization"
			self.assertEqual(LOCALES, {path.name for path in root.iterdir()}, root)
			for tag in LOCALES:
				self.assertEqual(catalogs, {path.name for path in (root / tag).iterdir()}, root / tag)
			for catalog in sorted(catalogs):
				english = read_unique(root / "en-US" / catalog)
				self.assertTrue(english)
				for tag in LOCALES:
					path = root / tag / catalog
					entries = read_unique(path)
					self.assertEqual(english.keys(), entries.keys(), path)
					for key, value in entries.items():
						self.assertTrue(isinstance(value, str) and value.strip(), f"{path}: {key}")
						self.assertEqual(sorted(re.findall(r"\{(\d+)\}", english[key])),
										 sorted(re.findall(r"\{(\d+)\}", value)), f"{path}: {key}")

	def test_ui_catalogs_have_all_languages_keys_and_format_arguments(self):
		# GUI catalogs have separate identity spaces from the runtime and each other.
		for module in ("VeroScriptInstaller",):
			root = MODULE / module / "App/Resources/Localization"
			self.assertEqual(LOCALES, {p.name for p in root.iterdir() if p.is_dir()}, root)
			files = {p.relative_to(root / "en-US") for p in (root / "en-US").rglob("*.json")}
			self.assertTrue(files, root)
			for locale in sorted(LOCALES):
				seen = set()
				self.assertEqual(files, {p.relative_to(root / locale) for p in (root / locale).rglob("*.json")})
				for relative in files:
					english = read_unique(root / "en-US" / relative)
					actual = read_unique(root / locale / relative)
					self.assertEqual(english.keys(), actual.keys(), root / locale / relative)
					self.assertFalse(seen & actual.keys(), root / locale / relative)
					seen.update(actual)
					for key, value in actual.items():
						self.assertIsInstance(value, str)
						self.assertTrue(value.strip(), root / locale / relative)
						# Composite format permits escaped braces, alignment and formats.
						pattern = r'(?<!\{)\{(\d+)(?:[^{}]*)\}(?!\})'
						self.assertEqual(set(re.findall(pattern, english[key])), set(re.findall(pattern, value)),
										 f"{root / locale / relative}: {key}")

	def test_vscode_ui_and_manifest_references_resolve_in_owned_catalogs(self):
		root = VSCODE_LOCALIZATION.parent.parent
		english = read_unique(VSCODE_LOCALIZATION / "en-US/messages.json")
		referenced = set()
		literal = r"\bvscode\.l10n\.t\(\s*('(?:\\.|[^'\\])*'|\"(?:\\.|[^\"\\])*\")"
		for path in (root / "Private").glob("*.ts"):
			for value in re.findall(literal, path.read_text(encoding="utf-8")):
				referenced.add(ast.literal_eval(value))
		self.assertTrue(referenced)
		self.assertFalse(referenced - english.keys(), sorted(referenced - english.keys()))
		manifest = (root / "package.json").read_text(encoding="utf-8")
		keys = set(re.findall(r'"%([\w.-]+)%"', manifest))
		self.assertTrue(keys)
		owned = read_unique(VSCODE_LOCALIZATION / "en-US/manifest.json")
		self.assertFalse(keys - owned.keys(), sorted(keys - owned.keys()))

	def test_installer_ui_references_resolve_in_owned_catalogs(self):
		root = MODULE / "VeroScriptInstaller/App"
		owned = {key for path in (root / "Resources/Localization/en-US").glob("*.json")
				 for key in read_unique(path)}
		referenced = set()
		for path in root.rglob("*.cs"):
			if {"obj", "bin"} & set(path.relative_to(root).parts):
				continue
			source = path.read_text(encoding="utf-8")
			referenced.update(re.findall(r'\b_?localizer\["([\w.-]+)"\]', source))
			referenced.update(re.findall(r'new InstallerStatus\("([\w.-]+)"', source))
		self.assertTrue(referenced)
		self.assertFalse(referenced - owned, sorted(referenced - owned))

	def stage(self, output, profile, repo=REPO, check=True, *, cwd=None):
		return subprocess.run(["cmake", f"-DVEROSCRIPT_SOURCE_ROOT={repo}",
			f"-DVEROSCRIPT_LOCALIZATION_OUTPUT={output}",
			f"-DVEROSCRIPT_LOCALIZATION_PROFILE={profile}", "-P", str(SCRIPT)],
			cwd=cwd, capture_output=True, text=True, check=check)

	@unittest.skipUnless(shutil.which("cmake"), "CMake is required for deployment tests")
	def test_every_deployment_profile_contains_exact_owned_catalog_bytes(self):
		owners = {
			"core": ("VeroScript",),
			"cpp": ("VeroScript", "Extensions/Language/Cpp/VeroScriptCpp"),
			"interop": ("VeroScript", "Extensions/Language/Cpp/VeroScriptCpp", "VeroScriptInterop"),
			"tooling": ("VeroScript", "VeroScriptTooling"),
			"runtime": ("VeroScript", "Extensions/Language/Cpp/VeroScriptCpp", "VeroScriptInterop", "VeroScriptTooling"),
		}
		python_tools = ("Extensions/Language/Python", *(f"Extensions/Language/Python/VeroScriptPython{tool}"
						for tool in ("Frontend", "BindGen", "Transpiler", "Aot")))
		owners["python"] = (*owners["interop"], *python_tools)
		owners["python-tools"] = python_tools
		owners["mobile"] = (*owners["interop"], "Extensions/Platform/Mobile/VeroScriptMobile")
		owners["json"] = ("Modules/Network/VeroScriptJson",)
		owners["network"] = ("Modules/Network/VeroScriptNetwork",)
		owners["http"] = (*owners["network"], "Modules/Network/VeroScriptHttp")
		owners["websocket"] = (*owners["network"], "Modules/Network/VeroScriptWebSocket")
		owners["network-all"] = (*owners["http"], "Modules/Network/VeroScriptWebSocket")
		with tempfile.TemporaryDirectory(prefix="veroscript profiles ") as temporary:
			# Reuse the destination across profiles to also catch leaked catalogs.
			output = Path(temporary) / "profile output/localization"
			for profile, modules in owners.items():
				with self.subTest(profile=profile):
					expected = {}
					for module in modules:
						root = MODULE / module / "Resources/Localization"
						for path in root.rglob("*.json"):
							route = path.relative_to(root).as_posix()
							self.assertNotIn(route, expected)
							expected[route] = path.read_bytes()
					self.stage(output, profile)
					actual = {path.relative_to(output).as_posix(): path.read_bytes()
							  for path in output.rglob("*.json")}
					self.assertEqual(expected, actual)
					self.assertEqual(LOCALES, {path.name for path in output.iterdir() if path.is_dir()})

	@unittest.skipUnless(shutil.which("cmake"), "CMake is required for deployment tests")
	def test_profiles_and_incremental_updates_remove_unrelated_and_stale_catalogs(self):
		with tempfile.TemporaryDirectory(prefix="veroscript localization ") as temporary:
			output = Path(temporary) / "new parent" / "nested" / "localization"
			result = self.stage(output, "python")
			self.assertEqual("", result.stderr)
			self.assertTrue((output / "en-US/python-aot.json").is_file())
			self.assertTrue((output / "en-US/interop.json").is_file())
			self.assertFalse((output / "en-US/dap.json").exists())
			unchanged = output / "en-US/language.json"
			timestamp = unchanged.stat().st_mtime_ns
			(output / "sv-SE").mkdir()
			(output / "sv-SE/obsolete.json").write_text('{}')
			self.stage(output, "runtime")
			self.assertEqual(timestamp, unchanged.stat().st_mtime_ns)
			self.assertFalse((output / "sv-SE").exists())
			self.assertFalse((output / "en-US/python-aot.json").exists())
			self.assertFalse((output / "en-US/python-tools.json").exists())
			self.assertTrue((output / "en-US/dap.json").is_file())
			self.stage(output, "cpp")
			self.assertTrue((output / "en-US/embedding.json").is_file())
			self.assertFalse((output / "en-US/interop.json").exists())
			self.assertFalse((output / "en-US/tooling.json").exists())
			self.stage(output, "python-tools")
			self.assertFalse((output / "en-US/language.json").exists())
			self.assertTrue((output / "en-US/python-bindgen.json").is_file())

	@unittest.skipUnless(shutil.which("cmake"), "CMake is required for deployment tests")
	def test_registered_locale_requires_complete_catalogs_before_staging_or_installing(self):
		with tempfile.TemporaryDirectory(prefix="veroscript locale registry ") as temporary:
			repo = Path(temporary)
			registry = repo / REGISTRY
			registry.parent.mkdir()
			baseline = LOCALE_REGISTRY["en-US"]
			german = {**baseline, "tag": "de-DE", "name": "Deutsch"}
			registry.write_text(json.dumps({"schemaVersion": 1, "locales": [baseline, german]}), encoding="utf-8")
			root = repo / "VeroScript/Resources/Localization"
			(root / "en-US").mkdir(parents=True)
			(root / "en-US/probe.json").write_bytes(b'{"value":"original"}')
			output = repo / "staged/localization"
			output.mkdir(parents=True)
			sentinel = output / "previous.json"
			sentinel.write_bytes(b'{"value":"preserve"}')

			# The fixture emits CMake install rules without enabling any compiler.
			(repo / "readme.txt").write_text("previous manifest entry", encoding="utf-8")
			absolute_destination = repo / "absolute destination"
			script = SCRIPT.as_posix()
			(repo / "CMakeLists.txt").write_text(
				'cmake_minimum_required(VERSION 3.25)\nproject(LocaleFixture LANGUAGES NONE)\n'
				f'include("{script}")\n'
				'install(FILES readme.txt DESTINATION bin COMPONENT Catalogs)\n'
				'vs_install_localization("${CMAKE_SOURCE_DIR}" core bin/localization Catalogs)\n'
				f'vs_install_localization("${{CMAKE_SOURCE_DIR}}" core "{absolute_destination.as_posix()}" AbsoluteCatalogs)\n',
				encoding="utf-8")
			build = repo / "build"
			subprocess.run(["cmake", "-S", str(repo), "-B", str(build)], capture_output=True, check=True)
			destination = repo / "installed"
			install = ["cmake", "--install", str(build), "--prefix", str(destination), "--component", "Catalogs"]

			for result in (self.stage(output, "core", repo, check=False),
						   subprocess.run(install, capture_output=True, text=True)):
				self.assertNotEqual(0, result.returncode)
				self.assertIn("de-DE/probe.json", result.stderr)
			self.assertEqual(b'{"value":"preserve"}', sentinel.read_bytes())
			self.assertFalse((destination / "bin/localization").exists())

			(root / "de-DE").mkdir()
			(root / "de-DE/probe.json").write_bytes(b'{"value":"translation"}')
			(root / "de-DE/extra.json").write_bytes(b'{}')
			result = self.stage(output, "core", repo, check=False)
			self.assertNotEqual(0, result.returncode)
			self.assertIn("Unexpected: de-DE/extra.json", result.stderr)
			self.assertEqual(b'{"value":"preserve"}', sentinel.read_bytes())
			(root / "de-DE/extra.json").unlink()

			self.stage(output, "core", Path("."), cwd=repo)
			subprocess.run(install, capture_output=True, check=True)
			self.assertFalse(sentinel.exists())
			for directory in (output, destination / "bin/localization"):
				self.assertEqual({tag + "/probe.json" for tag in ("en-US", "de-DE")},
								 {p.relative_to(directory).as_posix() for p in directory.rglob("*.json")})
				self.assertEqual(b'{"value":"translation"}', (directory / "de-DE/probe.json").read_bytes())
			manifest = (build / "install_manifest_Catalogs.txt").read_text(encoding="utf-8").splitlines()
			self.assertCountEqual({destination / "bin/readme.txt",
								   destination / "bin/localization/en-US/probe.json",
								   destination / "bin/localization/de-DE/probe.json"},
								  [Path(path) for path in manifest])

			install_absolute = ["-DCMAKE_INSTALL_COMPONENT=AbsoluteCatalogs", "-P", str(build / "cmake_install.cmake")]
			result = subprocess.run(["cmake", "-DCMAKE_ERROR_ON_ABSOLUTE_INSTALL_DESTINATION=ON", *install_absolute],
									capture_output=True, text=True)
			self.assertNotEqual(0, result.returncode)
			self.assertIn("ABSOLUTE path INSTALL DESTINATION forbidden", result.stderr)
			self.assertFalse(absolute_destination.exists())

			result = subprocess.run(["cmake", "-DCMAKE_WARN_ON_ABSOLUTE_INSTALL_DESTINATION=ON", *install_absolute],
									capture_output=True, text=True, check=True)
			self.assertIn("ABSOLUTE path INSTALL DESTINATION", result.stderr)
			self.assertEqual(b'{"value":"translation"}', (absolute_destination / "de-DE/probe.json").read_bytes())

	@unittest.skipUnless(shutil.which("cmake"), "CMake is required for deployment tests")
	def test_native_staging_checks_registered_locale_tag_spelling(self):
		cases = (("fr-fr", False), ("zh-hant-TW", False), ("fr-FR-x-toolongsubtag", False),
				 ("zh-Hant-TW", True), ("es-419", True), ("en-GB-abc1", True))
		for tag, canonical in cases:
			with self.subTest(tag=tag), tempfile.TemporaryDirectory(prefix="veroscript locale spelling ") as temporary:
				repo = Path(temporary)
				registry = repo / REGISTRY
				registry.parent.mkdir()
				baseline = LOCALE_REGISTRY["en-US"]
				locale = {**baseline, "tag": tag}
				registry.write_text(json.dumps({"schemaVersion": 1, "locales": [baseline, locale]}), encoding="utf-8")
				root = repo / "VeroScript/Resources/Localization"
				for culture in ("en-US", tag):
					(root / culture).mkdir(parents=True)
					(root / culture / "probe.json").write_bytes(b'{}')
				output = repo / "staged/localization"
				result = self.stage(output, "core", repo, check=False)
				if canonical:
					self.assertEqual(0, result.returncode, result.stderr)
					self.assertEqual(b'{}', (output / tag / "probe.json").read_bytes())
				else:
					self.assertNotEqual(0, result.returncode)
					self.assertIn("Invalid or duplicate official locale: " + tag, result.stderr)
					self.assertFalse(output.exists())

	@unittest.skipUnless(shutil.which("cmake"), "CMake is required for deployment tests")
	def test_native_staging_and_packaging_reject_linked_catalogs(self):
		with tempfile.TemporaryDirectory(prefix="veroscript locale links ") as temporary:
			parent = Path(temporary)
			repo = parent / "checkout"
			registry = repo / REGISTRY
			registry.parent.mkdir(parents=True)
			registry.write_text(json.dumps({"schemaVersion": 1, "locales": [LOCALE_REGISTRY["en-US"]]}),
								encoding="utf-8")
			version = repo / 'VeroScript/Public/VeroScriptVersion.h'
			version.parent.mkdir(parents=True)
			version.touch()
			root = repo / "VeroScript/Resources/Localization"
			root.parent.mkdir(parents=True)
			external = parent / "other catalogs"
			(external / "en-US").mkdir(parents=True)
			(external / "en-US/probe.json").write_bytes(b'{}')
			try:
				if os.name == 'nt':
					from _winapi import CreateJunction
					CreateJunction(str(external), str(root))
				else:
					root.symlink_to(external, target_is_directory=True)
			except OSError as error:
				self.skipTest(f"Directory links are unavailable: {error}")
			with self.assertRaisesRegex(ValueError, 'Linked localization source'):
				official_catalog_files(repo, ['VeroScript'])
			output = parent / "output/localization"
			output.mkdir(parents=True)
			sentinel = output / "previous.json"
			sentinel.write_bytes(b'{"value":"preserve"}')
			result = self.stage(output, "core", repo, check=False)
			self.assertNotEqual(0, result.returncode)
			self.assertIn("Linked localization source", result.stderr)
			self.assertEqual([sentinel], list(output.iterdir()))
			self.assertEqual(b'{"value":"preserve"}', sentinel.read_bytes())

	@unittest.skipUnless(shutil.which("cmake"), "CMake is required for deployment tests")
	def test_conflicting_sources_and_source_overlap_preserve_existing_files(self):
		with tempfile.TemporaryDirectory() as temporary:
			repo = Path(temporary)
			core = repo / "Script/VeroScript/Resources/Localization"
			cpp = repo / "Script/Extensions/Language/Cpp/VeroScriptCpp/Resources/Localization"
			registry = repo / "Script" / REGISTRY
			registry.parent.mkdir(parents=True)
			registry.write_text(json.dumps({"schemaVersion": 1, "locales": [LOCALE_REGISTRY["en-US"]]}),
								encoding="utf-8")
			for root in (core, cpp):
				(root / "en-US").mkdir(parents=True)
				(root / "en-US/conflict.json").write_text('{"diag.test":"preserve"}')
			output = repo / "output/localization"
			output.mkdir(parents=True)
			sentinel = output / "previous.txt"
			sentinel.write_text("previous package")
			result = self.stage(output, "cpp", repo, check=False)
			self.assertNotEqual(0, result.returncode)
			self.assertIn("Conflicting localization file", result.stderr)
			self.assertEqual("previous package", sentinel.read_text())
			result = self.stage(core, "core", repo, check=False)
			self.assertNotEqual(0, result.returncode)
			self.assertIn("overlaps sources", result.stderr)
			self.assertEqual('{"diag.test":"preserve"}', (core / "en-US/conflict.json").read_text())
			result = self.stage(cpp, "core", repo, check=False)
			self.assertNotEqual(0, result.returncode)
			self.assertIn("overlaps sources", result.stderr)
			self.assertEqual('{"diag.test":"preserve"}', (cpp / "en-US/conflict.json").read_text())
			if os.name == "nt":
				result = self.stage(Path(str(core).lower()), "cpp", repo, check=False)
				self.assertNotEqual(0, result.returncode)
				self.assertIn("overlaps sources", result.stderr)
				self.assertEqual('{"diag.test":"preserve"}', (core / "en-US/conflict.json").read_text())
			linked_parent = repo / "linked parent"
			try:
				linked_parent.symlink_to(core, target_is_directory=True)
			except OSError:
				pass  # Windows may require privileges to create this fixture.
			else:
				result = self.stage(linked_parent / "new" / "localization", "core", repo, check=False)
				self.assertNotEqual(0, result.returncode)
				self.assertIn("overlaps sources", result.stderr)
				self.assertFalse((core / "new").exists())


if __name__ == "__main__":
	unittest.main()
