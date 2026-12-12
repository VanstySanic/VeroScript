# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Tests for 5-language mobile embedding release planning, registry, and Android 16 KiB alignment."""
from __future__ import annotations

import io
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import unittest
import zipfile

TOOLS = Path(__file__).resolve().parents[1]
REPO = TOOLS.parents[2]
sys.path.insert(0, str(TOOLS))

from veroscript_products import (
	ALL_BUSINESSES,
	LANGUAGE_DISTRIBUTIONS,
	MOBILE_LANGUAGE_BUSINESSES,
	check_product_inventory,
	mobile_coverage,
	target_businesses,
)
from veroscript_mobile_release import (
	artifact_names,
	mobile_language_contract,
	verify_android_zip_alignment,
	verify_react_native_mobile_package,
	verify_visualbasic_mobile_package,
)
from test_veroscript_mobile import elf, macho


def _minimal_managed_pe() -> bytes:
	"""Construct a minimal PE image carrying a valid CLR header + BSJB metadata signature."""
	data = bytearray(1024)
	data[0:2] = b'MZ'
	struct.pack_into('<I', data, 60, 0x80)
	pe = 0x80
	data[pe:pe + 4] = b'PE\0\0'
	struct.pack_into('<H', data, pe + 6, 1)    # NumberOfSections
	struct.pack_into('<H', data, pe + 20, 240) # SizeOfOptionalHeader (PE32+)
	opt = pe + 24
	struct.pack_into('<H', data, opt, 0x20b)   # PE32+
	# Data directory 14 (CLR Runtime Header) at opt + 112 + 14*8
	struct.pack_into('<II', data, opt + 112 + 14 * 8, 0x2000, 72)
	sec = opt + 240
	# VirtualSize=0x200, VirtualAddress=0x2000, RawSize=0x200, PointerToRawData=0x200
	struct.pack_into('<IIII', data, sec + 8, 0x200, 0x2000, 0x200, 0x200)
	# CLR header at raw 0x200 (RVA 0x2000)
	struct.pack_into('<I', data, 0x200, 72)
	struct.pack_into('<II', data, 0x208, 0x2080, 16)
	# BSJB metadata at raw 0x280 (RVA 0x2080)
	data[0x280:0x284] = b'BSJB'
	return bytes(data)


def _write_aligned_apk(path: Path, entries: dict[str, bytes], *, align_stored: int = 16384) -> None:
	with zipfile.ZipFile(path, 'w') as archive:
		for name, payload in entries.items():
			info = zipfile.ZipInfo(name)
			if name.endswith('.so') and align_stored > 0:
				info.compress_type = zipfile.ZIP_STORED
				# Compute padding needed in extra field so data starts on align_stored boundary.
				base = archive.fp.tell() + 30 + len(name.encode('utf-8'))
				rem = base % align_stored
				pad = (align_stored - rem) % align_stored
				if pad:
					info.extra = b'\0' * pad
				archive.writestr(info, payload, compress_type=zipfile.ZIP_STORED)
			else:
				archive.writestr(info, payload, compress_type=zipfile.ZIP_DEFLATED)


def _minimal_ar(member_name: str, payload: bytes) -> bytes:
	"""Construct a valid GNU ar archive with one relocatable object member."""
	header = (
		f'{member_name}/'.ljust(16)[:16].encode('ascii')
		+ b'0'.ljust(12)
		+ b'0'.ljust(6)
		+ b'0'.ljust(6)
		+ b'100644'.ljust(8)
		+ str(len(payload)).ljust(10).encode('ascii')
		+ b'`\n'
	)
	pad = b'\n' if len(payload) & 1 else b''
	return b'!<arch>\n' + header + payload + pad


def _relocatable_object(target: str, *, abi: str = 'arm64-v8a', arch: str = 'arm64', simulator: bool = False) -> bytes:
	if target == 'android':
		machine = {'arm64-v8a': 183, 'x86_64': 62}[abi]
		data = bytearray(64)
		data[:7] = b'\x7fELF\x02\x01\x01'
		struct.pack_into('<HHI', data, 16, 1, machine, 1)
		return bytes(data)
	cpu = {'arm64': 0x0100000c, 'x64': 0x01000007}[arch]
	return macho(cpu=cpu, platform=7 if simulator else 2, minimum=15 << 16, sdk=18 << 16)


def _add_tar_bytes(archive: tarfile.TarFile, name: str, data: bytes) -> None:
	info = tarfile.TarInfo(name)
	info.size = len(data)
	archive.addfile(info, io.BytesIO(data))


class MobileFiveLanguageTests(unittest.TestCase):
	def setUp(self):
		self.temp = tempfile.TemporaryDirectory(prefix='vero-mobile-5lang-')
		self.addCleanup(self.temp.cleanup)
		self.root = Path(self.temp.name)

	def test_product_inventory_and_java_mobile_exclusion(self):
		self.assertIn('Java', LANGUAGE_DISTRIBUTIONS)
		summary = check_product_inventory(REPO)
		self.assertEqual(summary['businesses'], len(ALL_BUSINESSES))
		for target in ('android', 'ios'):
			coverage = mobile_coverage(target)
			self.assertEqual(coverage['Java']['status'], 'excluded')
			for lang in MOBILE_LANGUAGE_BUSINESSES:
				self.assertEqual(coverage[lang]['status'], 'optional-language-sdk')
				self.assertIn(lang, target_businesses(target, optional=True))

	def test_plan_accepts_all_ten_mobile_language_combinations(self):
		entry = TOOLS / 'package-veroscript-mobile-release.py'
		for target in ('android', 'ios'):
			for lang in ('JavaScript', 'TypeScript', 'Lua', 'Rust', 'VisualBasic'):
				with self.subTest(target=target, language=lang):
					result = subprocess.run(
						[sys.executable, '-B', str(entry), target, '--business', lang, '--plan'],
						capture_output=True, text=True, check=False,
					)
					self.assertEqual(result.returncode, 0, result.stderr)
					plan = json.loads(result.stdout)
					self.assertTrue(plan['previewOnly'])
					self.assertIn(lang, plan['mobileLanguageContracts'])
					self.assertEqual(plan['mobileCoverage'][lang]['status'], 'optional-language-sdk')
					if lang in ('JavaScript', 'TypeScript'):
						contract = plan['mobileLanguageContracts'][lang]
						self.assertTrue(contract['artifact'].startswith('veroscript-react-native-'))
						self.assertEqual(contract['desktopToolsSeparate'], lang == 'TypeScript')

	def test_js_and_ts_share_one_mobile_npm_artifact_identity(self):
		for target in ('android', 'ios'):
			js_names = artifact_names('JavaScript', target, '0.4.1')
			ts_names = artifact_names('TypeScript', target, '0.4.1')
			self.assertEqual(js_names, ['veroscript-react-native-0.4.1.tgz'])
			self.assertEqual(ts_names, js_names)
			self.assertEqual(
				mobile_language_contract('JavaScript', target, '0.4.1')['artifact'],
				mobile_language_contract('TypeScript', target, '0.4.1')['artifact'],
			)

	def test_android_16k_zip_and_elf_alignment_validator(self):
		aligned_apk = self.root / 'aligned.apk'
		_write_aligned_apk(aligned_apk, {
			'AndroidManifest.xml': b'manifest',
			'lib/arm64-v8a/libveroscript_react_native.so': elf(machine=183),
			'lib/x86_64/libveroscript_react_native.so': elf(machine=62),
		}, align_stored=16384)
		result = verify_android_zip_alignment(aligned_apk)
		self.assertEqual(result['lib/arm64-v8a/libveroscript_react_native.so']['pageAlignment'], 16384)
		self.assertEqual(result['lib/arm64-v8a/libveroscript_react_native.so']['zipStoredDataOffset'] % 16384, 0)

		misaligned_apk = self.root / 'misaligned.apk'
		with zipfile.ZipFile(misaligned_apk, 'w') as archive:
			archive.writestr('AndroidManifest.xml', b'manifest')
			archive.writestr('lib/arm64-v8a/libveroscript_react_native.so', elf(machine=183), compress_type=zipfile.ZIP_STORED)
		with self.assertRaisesRegex(ValueError, 'not 16 KiB aligned'):
			verify_android_zip_alignment(misaligned_apk)

		bad_elf_apk = self.root / 'bad-elf.apk'
		_write_aligned_apk(bad_elf_apk, {
			'lib/arm64-v8a/libveroscript_react_native.so': elf(machine=183, alignment=4096),
		}, align_stored=16384)
		with self.assertRaisesRegex(ValueError, '16 KB pages'):
			verify_android_zip_alignment(bad_elf_apk)

	def test_visualbasic_mobile_nuget_verifier(self):
		nupkg = self.root / 'VeroScript.VisualBasic.0.4.1.nupkg'
		managed = _minimal_managed_pe()
		frameworks = ('net8.0', 'net9.0', 'net10.0-android36.0', 'net10.0-ios26.0')
		groups_xml = ''.join(
			f'<group targetFramework="{fw}"><dependency id="VeroScript.CSharp" version="[0.4.1]" /></group>'
			for fw in frameworks
		)
		nuspec = f'<package><metadata><id>VeroScript.VisualBasic</id><version>0.4.1</version><dependencies>{groups_xml}</dependencies></metadata></package>'
		with zipfile.ZipFile(nupkg, 'w') as archive:
			archive.writestr('VeroScript.VisualBasic.nuspec', nuspec)
			archive.writestr('LICENSE', 'MIT')
			for fw in frameworks:
				archive.writestr(f'lib/{fw}/VeroScriptVisualBasic.dll', managed)
		self.assertEqual(set(verify_visualbasic_mobile_package(nupkg, '0.4.1')), set(frameworks))

		# Reject desktop-only package.
		desktop_only = self.root / 'VeroScript.VisualBasic.0.4.1.nupkg'
		with zipfile.ZipFile(desktop_only, 'w') as archive:
			archive.writestr('VeroScript.VisualBasic.nuspec', '<package><metadata><id>VeroScript.VisualBasic</id><version>0.4.1</version><dependencies><group targetFramework="net8.0"><dependency id="VeroScript.CSharp" version="[0.4.1]" /></group></dependencies></metadata></package>')
			archive.writestr('LICENSE', 'MIT')
			archive.writestr('lib/net8.0/VeroScriptVisualBasic.dll', managed)
		with self.assertRaisesRegex(ValueError, 'Android and iOS managed assemblies'):
			verify_visualbasic_mobile_package(desktop_only, '0.4.1')

	def test_react_native_mobile_package_verifier(self):
		pkg_dir = REPO / 'Extensions/Language/JavaScript/VeroScriptJavaScriptMobile'
		pkg_version = json.loads((pkg_dir / 'package.json').read_text(encoding='utf-8'))['version']
		tgz = self.root / f'veroscript-react-native-{pkg_version}.tgz'
		with tarfile.open(tgz, 'w:gz') as archive:
			for rel in (
				'package.json',
				'src/NativeVeroScript.ts',
				'src/index.ts',
				'cpp/VeroScriptMobileBridge.h',
				'cpp/VeroScriptMobileBridge.cpp',
				'android/CMakeLists.txt',
				'android/build.gradle',
				'VeroScriptReactNative.podspec',
				'ios/VeroScriptReactNative.mm',
			):
				archive.add(pkg_dir / rel, arcname='package/' + rel)
			archive.add(REPO / 'LICENSE', arcname='package/LICENSE')
			_add_tar_bytes(archive, 'package/dist/index.cjs', b'module.exports = {};\n')
			_add_tar_bytes(archive, 'package/dist/index.mjs', b'export default {};\n')
			_add_tar_bytes(archive, 'package/dist/index.d.ts', b'export declare const version: string;\n')
		meta = verify_react_native_mobile_package(tgz, pkg_version)
		self.assertEqual(meta['host'], 'react-native')
		self.assertEqual(set(meta['sharedLanguages']), {'JavaScript', 'TypeScript'})

		# Reject RN package missing dist/index.{cjs,mjs,d.ts}
		hollow_tgz = self.root / f'hollow-rn' / f'veroscript-react-native-{pkg_version}.tgz'
		hollow_tgz.parent.mkdir()
		with tarfile.open(hollow_tgz, 'w:gz') as archive:
			for rel in (
				'package.json', 'src/NativeVeroScript.ts', 'src/index.ts',
				'cpp/VeroScriptMobileBridge.h', 'cpp/VeroScriptMobileBridge.cpp',
				'android/CMakeLists.txt', 'android/build.gradle',
				'VeroScriptReactNative.podspec', 'ios/VeroScriptReactNative.mm',
			):
				archive.add(pkg_dir / rel, arcname='package/' + rel)
			archive.add(REPO / 'LICENSE', arcname='package/LICENSE')
		with self.assertRaisesRegex(ValueError, 'dist/index.cjs'):
			verify_react_native_mobile_package(hollow_tgz, pkg_version)

	def _build_mobile_language_fixtures(self, directory: Path, target: str, release_version: str) -> dict:
		"""Build minimal valid producer archives for all 5 mobile language businesses."""
		directory.mkdir(parents=True, exist_ok=True)
		pkg_dir = REPO / 'Extensions/Language/JavaScript/VeroScriptJavaScriptMobile'
		pkg_json = json.loads((pkg_dir / 'package.json').read_text(encoding='utf-8'))
		pkg_json['version'] = release_version
		tgz = directory / f'veroscript-react-native-{release_version}.tgz'
		with tarfile.open(tgz, 'w:gz') as archive:
			info = tarfile.TarInfo('package/package.json')
			encoded = (json.dumps(pkg_json, indent=2) + '\n').encode('utf-8')
			info.size = len(encoded)
			archive.addfile(info, io.BytesIO(encoded))
			for rel in (
				'src/NativeVeroScript.ts',
				'src/index.ts',
				'cpp/VeroScriptMobileBridge.h',
				'cpp/VeroScriptMobileBridge.cpp',
				'android/CMakeLists.txt',
				'android/build.gradle',
				'VeroScriptReactNative.podspec',
				'ios/VeroScriptReactNative.mm',
			):
				archive.add(pkg_dir / rel, arcname='package/' + rel)
			archive.add(REPO / 'LICENSE', arcname='package/LICENSE')
			_add_tar_bytes(archive, 'package/dist/index.cjs', b'module.exports = {};\n')
			_add_tar_bytes(archive, 'package/dist/index.mjs', b'export default {};\n')
			_add_tar_bytes(archive, 'package/dist/index.d.ts', b'export declare const version: string;\n')

		license_text = (REPO / 'LICENSE').read_text(encoding='utf-8-sig')
		lua_zip = directory / f'VeroScriptLuaMobileSDK-{release_version}-{target}.zip'
		with zipfile.ZipFile(lua_zip, 'w') as archive:
			prefix = f'VeroScriptLuaMobileSDK-{release_version}-{target}/'
			archive.writestr(prefix + 'LICENSE', license_text)
			archive.writestr(prefix + 'lib/libVeroScriptLua.a', _minimal_ar('lua_bridge.o', _relocatable_object(target)))
			archive.writestr(prefix + 'include/VeroScriptLua.h', '#pragma once\nint vs_lua_open(void);\n')
			archive.writestr(prefix + 'lib/cmake/VeroScriptLua/VeroScriptLuaConfig.cmake', 'include("${CMAKE_CURRENT_LIST_DIR}/VeroScriptLuaTargets.cmake")\n')
			archive.writestr(prefix + 'lib/cmake/VeroScriptLua/VeroScriptLuaTargets.cmake', 'add_library(VeroScript::Lua STATIC IMPORTED)\n')

		rust_zip = directory / f'VeroScriptRustSDK-{release_version}-any.zip'
		with zipfile.ZipFile(rust_zip, 'w') as archive:
			prefix = f'VeroScriptRustSDK-{release_version}-any/'
			archive.writestr(prefix + 'Cargo.toml', '[workspace]\nmembers = ["VeroScriptRust", "VeroScriptRustSys", "VeroScriptRustTools"]\n')
			archive.writestr(prefix + 'Cargo.lock', 'version = 3\n')
			archive.writestr(prefix + '.cargo/config.toml', '[source.crates-io]\nreplace-with = "vendored-sources"\n')
			archive.writestr(prefix + 'vendor/placeholder/Cargo.toml', '[package]\nname = "placeholder"\nversion = "0.1.0"\n')
			for proj in ('VeroScriptRust', 'VeroScriptRustSys', 'VeroScriptRustTools'):
				archive.writestr(f'{prefix}{proj}/Cargo.toml', f'[package]\nname = "{proj}"\nversion = "{release_version}"\n')
				archive.writestr(f'{prefix}{proj}/LICENSE', license_text)
		rust_crates = []
		for crate_name in ('veroscript', 'veroscript-sys', 'veroscript-rust-tools'):
			crate = directory / f'{crate_name}-{release_version}.crate'
			with tarfile.open(crate, 'w:gz') as archive:
				_add_tar_bytes(archive, f'{crate_name}-{release_version}/Cargo.toml',
					f'[package]\nname = "{crate_name}"\nversion = "{release_version}"\nlicense = "MIT"\n'.encode('utf-8'))
				_add_tar_bytes(archive, f'{crate_name}-{release_version}/LICENSE', license_text.encode('utf-8'))
				_add_tar_bytes(archive, f'{crate_name}-{release_version}/src/lib.rs', b'pub fn ok() -> bool { true }\n')
				if crate_name == 'veroscript-sys':
					_add_tar_bytes(archive, f'{crate_name}-{release_version}/build.rs', b'fn main() {}\n')
				if crate_name == 'veroscript-rust-tools':
					_add_tar_bytes(archive, f'{crate_name}-{release_version}/src/main.rs', b'fn main() {}\n')
			rust_crates.append(crate)

		managed = _minimal_managed_pe()
		frameworks = ('net8.0', 'net9.0', 'net10.0-android36.0', 'net10.0-ios26.0')
		groups_xml = ''.join(
			f'<group targetFramework="{fw}"><dependency id="VeroScript.CSharp" version="[{release_version}]" /></group>'
			for fw in frameworks
		)
		nuspec = f'<package><metadata><id>VeroScript.VisualBasic</id><version>{release_version}</version><dependencies>{groups_xml}</dependencies></metadata></package>'
		vb_nupkg = directory / f'VeroScript.VisualBasic.{release_version}.nupkg'
		with zipfile.ZipFile(vb_nupkg, 'w') as archive:
			archive.writestr('VeroScript.VisualBasic.nuspec', nuspec)
			archive.writestr('LICENSE', license_text)
			for fw in frameworks:
				archive.writestr(f'lib/{fw}/VeroScriptVisualBasic.dll', managed)
		vb_snupkg = directory / f'VeroScript.VisualBasic.{release_version}.snupkg'
		with zipfile.ZipFile(vb_snupkg, 'w') as archive:
			archive.writestr('VeroScript.VisualBasic.nuspec', nuspec)
			for fw in frameworks:
				archive.writestr(f'lib/{fw}/VeroScriptVisualBasic.pdb', b'BSJB')

		return {
			'react_native': tgz,
			'lua': lua_zip,
			'rust': [rust_zip, *rust_crates],
			'vb_nupkg': vb_nupkg,
			'vb_snupkg': vb_snupkg,
		}

	def test_mobile_language_candidate_collection_for_all_five_languages(self):
		entry = TOOLS / 'package-veroscript-mobile-release.py'
		versions = json.loads((TOOLS / 'ReleaseVersions.json').read_text(encoding='utf-8'))
		release_version = versions['businesses']['JavaScript']
		for target in ('android', 'ios'):
			fixtures = self._build_mobile_language_fixtures(self.root / ('inputs-' + target), target, release_version)
			candidate = REPO / '.tmp' / f'test-mobile-lang-candidate-{target}-{os.getpid()}'
			if candidate.exists():
				shutil.rmtree(candidate)
			try:
				cmd = [
					sys.executable, str(entry), target,
					'--repo-root', str(REPO),
					'--candidate-directory', str(candidate.relative_to(REPO)),
					'--business', 'JavaScript',
					'--business', 'TypeScript',
					'--business', 'Lua',
					'--business', 'Rust',
					'--business', 'VisualBasic',
					'--javascript-package', str(fixtures['react_native']),
					'--typescript-package', str(fixtures['react_native']),
					'--lua-sdk', str(fixtures['lua']),
					'--visualbasic-package', str(fixtures['vb_nupkg']),
					'--visualbasic-symbols', str(fixtures['vb_snupkg']),
				]
				for rust_item in fixtures['rust']:
					cmd += ['--rust-artifact', str(rust_item)]
				result = subprocess.run(cmd, capture_output=True, text=True)
				self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
				manifest = json.loads((candidate / 'release-manifest.json').read_text(encoding='utf-8'))
				self.assertEqual(set(manifest['selectedBusinesses']), set(MOBILE_LANGUAGE_BUSINESSES))
				self.assertEqual(manifest['businessBuildIds']['JavaScript'], manifest['businessBuildIds']['TypeScript'])
				paths = {item['path'] for item in manifest['artifacts']}
				self.assertIn(f'mobile/veroscript-react-native-{release_version}.tgz', paths)
				self.assertIn(f'mobile/VeroScriptLuaMobileSDK-{release_version}-{target}.zip', paths)
				self.assertIn(f'mobile/VeroScriptRustSDK-{release_version}-any.zip', paths)
				self.assertIn(f'mobile/VeroScript.VisualBasic.{release_version}.nupkg', paths)
				self.assertIn(f'mobile/VeroScript.VisualBasic.{release_version}.snupkg', paths)
			finally:
				if candidate.exists():
					shutil.rmtree(candidate)

	def test_rel01_release_plan_aligns_mobile_languages(self):
		from veroscript_business_release import load_versions
		from veroscript_release_plan import release_plan
		config = load_versions(REPO)
		for target in ('android', 'ios'):
			plan = release_plan(REPO, config, [target], list(MOBILE_LANGUAGE_BUSINESSES))
			for lang in MOBILE_LANGUAGE_BUSINESSES:
				self.assertIn(lang, plan['indexSelections'][target], f'Missing {lang} in {target} indexSelections')
			js_dir = plan['directories']['Release']['Extensions']['Language']['JavaScript'][target][config['businesses']['JavaScript']]['packages']
			ts_dir = plan['directories']['Release']['Extensions']['Language']['TypeScript'][target][config['businesses']['TypeScript']]['packages']
			self.assertIn(f"veroscript-react-native-{config['businesses']['JavaScript']}.tgz", js_dir)
			self.assertIn(f"veroscript-react-native-{config['businesses']['TypeScript']}.tgz", ts_dir)
			lua_dir = plan['directories']['Release']['Extensions']['Language']['Lua'][target][config['businesses']['Lua']]['sdks']
			self.assertIn(f"VeroScriptLuaMobileSDK-{config['businesses']['Lua']}-{target}.zip", lua_dir)

	def test_react_native_verifier_checks_nested_exports_minimum_ios_and_functional_payload(self):
		pkg_dir = REPO / 'Extensions/Language/JavaScript/VeroScriptJavaScriptMobile'
		base_pkg = json.loads((pkg_dir / 'package.json').read_text(encoding='utf-8'))
		pkg_version = base_pkg['version']

		def build_rn(dest: Path, pkg_data: dict, *, extra_files: dict[str, bytes] | None = None, skip_dist: set[str] = frozenset()):
			dest.parent.mkdir(parents=True, exist_ok=True)
			with tarfile.open(dest, 'w:gz') as archive:
				_add_tar_bytes(archive, 'package/package.json', (json.dumps(pkg_data, indent=2) + '\n').encode('utf-8'))
				for rel in (
					'src/NativeVeroScript.ts', 'src/index.ts',
					'cpp/VeroScriptMobileBridge.h', 'cpp/VeroScriptMobileBridge.cpp',
					'android/CMakeLists.txt', 'android/build.gradle',
					'VeroScriptReactNative.podspec', 'ios/VeroScriptReactNative.mm',
				):
					archive.add(pkg_dir / rel, arcname='package/' + rel)
				archive.add(REPO / 'LICENSE', arcname='package/LICENSE')
				for name, content in (
					('package/dist/index.cjs', b'module.exports = {};\n'),
					('package/dist/index.mjs', b'export default {};\n'),
					('package/dist/index.d.ts', b'export declare const version: string;\n'),
				):
					if name not in skip_dist:
						_add_tar_bytes(archive, name, content)
				for name, content in (extra_files or {}).items():
					_add_tar_bytes(archive, name, content)

		# Missing nested conditional export target must be rejected.
		nested_missing_pkg = json.loads(json.dumps(base_pkg))
		nested_missing_pkg['exports']['.']['import']['default'] = './dist/missing.mjs'
		nested_tgz = self.root / 'rn-nested' / f'veroscript-react-native-{pkg_version}.tgz'
		build_rn(nested_tgz, nested_missing_pkg)
		with self.assertRaisesRegex(ValueError, 'exports\\.import\\.default'):
			verify_react_native_mobile_package(nested_tgz, pkg_version)

		# Missing minimumIosVersion must be rejected.
		no_ios_pkg = json.loads(json.dumps(base_pkg))
		no_ios_pkg['veroscriptMobile'].pop('minimumIosVersion', None)
		no_ios_tgz = self.root / 'rn-no-ios' / f'veroscript-react-native-{pkg_version}.tgz'
		build_rn(no_ios_tgz, no_ios_pkg)
		with self.assertRaisesRegex(ValueError, 'veroscriptMobile'):
			verify_react_native_mobile_package(no_ios_tgz, pkg_version)

		# Auxiliary non-functional content (e.g. README.md) must be rejected by verify_functional_payload.
		readme_tgz = self.root / 'rn-readme' / f'veroscript-react-native-{pkg_version}.tgz'
		build_rn(readme_tgz, base_pkg, extra_files={'package/README.md': b'# readme\n'})
		with self.assertRaisesRegex(ValueError, 'Non-functional content'):
			verify_react_native_mobile_package(readme_tgz, pkg_version)

		# Path-traversal tar entry must be rejected by archive_entries().
		escape_tgz = self.root / 'rn-escape' / f'veroscript-react-native-{pkg_version}.tgz'
		build_rn(escape_tgz, base_pkg, extra_files={'../escape.txt': b'bad'})
		with self.assertRaisesRegex(ValueError, 'Unsafe|Invalid'):
			verify_react_native_mobile_package(escape_tgz, pkg_version)

	def test_rel01_lua_mobile_producer_plan_and_hollow_archive_rejection(self):
		from veroscript_mobile_release import verify_lua_mobile_sdk
		entry = TOOLS / 'package-veroscript-mobile-native.py'
		for target in ('android', 'ios'):
			result = subprocess.run(
				[sys.executable, '-B', str(entry), target, '--business', 'Lua', '--out-root', str(self.root / 'lua-out'), '--plan'],
				capture_output=True, text=True,
			)
			self.assertNotEqual(result.returncode, 0, 'package-veroscript-mobile-native.py must not accept broken Lua option')
		hollow = self.root / 'VeroScriptLuaMobileSDK-0.5.1-android.zip'
		with zipfile.ZipFile(hollow, 'w') as archive:
			archive.writestr('VeroScriptLuaMobileSDK-0.5.1-android/LICENSE', 'MIT\n')
			archive.writestr('VeroScriptLuaMobileSDK-0.5.1-android/lib/libVeroScriptLuaMobile.a', b'!<arch>\n')
			archive.writestr('VeroScriptLuaMobileSDK-0.5.1-android/include/veroscript_lua_mobile.h', 'int x;\n')
		with self.assertRaisesRegex(ValueError, 'VeroScriptLua.h'):
			verify_lua_mobile_sdk(hollow, 'android', '0.5.1')

	def test_rel04_lua_mobile_sdk_rejects_desktop_objects_debug_symbols_and_handles_large_archives(self):
		from veroscript_mobile_release import verify_lua_mobile_sdk

		def write_lua_sdk(dest: Path, target: str, version: str, lib_map: dict[str, bytes]) -> Path:
			dest.parent.mkdir(parents=True, exist_ok=True)
			prefix = f'VeroScriptLuaMobileSDK-{version}-{target}/'
			with zipfile.ZipFile(dest, 'w') as archive:
				archive.writestr(prefix + 'LICENSE', 'MIT\n')
				archive.writestr(prefix + 'include/VeroScriptLua/VeroScriptLua.h', '#pragma once\nint vs_lua_open(void);\n')
				archive.writestr(prefix + 'lib/cmake/VeroScriptLua/VeroScriptLuaConfig.cmake', '# config\n')
				archive.writestr(prefix + 'lib/cmake/VeroScriptLua/VeroScriptLuaTargets.cmake', '# targets\n')
				for rel, data in lib_map.items():
					archive.writestr(prefix + rel, data)
			return dest

		# Valid multi-slice Android and iOS SDKs pass.
		android_ok = write_lua_sdk(self.root / 'lua-ok' / 'VeroScriptLuaMobileSDK-0.6.1-android.zip', 'android', '0.6.1', {
			'slices/android-arm64-v8a/lib/libVeroScriptLua.a': _minimal_ar('lua.o', _relocatable_object('android', abi='arm64-v8a')),
			'slices/android-x86_64/lib/libVeroScriptLua.a': _minimal_ar('lua.o', _relocatable_object('android', abi='x86_64')),
		})
		self.assertEqual(verify_lua_mobile_sdk(android_ok, 'android', '0.6.1')['objects'], 2)

		ios_ok = write_lua_sdk(self.root / 'lua-ok' / 'VeroScriptLuaMobileSDK-0.6.1-ios.zip', 'ios', '0.6.1', {
			'slices/ios-arm64/lib/libVeroScriptLua.a': _minimal_ar('lua.o', _relocatable_object('ios', arch='arm64', simulator=False)),
			'slices/ios-simulator-arm64/lib/libVeroScriptLua.a': _minimal_ar('lua.o', _relocatable_object('ios', arch='arm64', simulator=True)),
			'slices/ios-simulator-x64/lib/libVeroScriptLua.a': _minimal_ar('lua.o', _relocatable_object('ios', arch='x64', simulator=True)),
		})
		self.assertEqual(verify_lua_mobile_sdk(ios_ok, 'ios', '0.6.1')['objects'], 3)

		# Desktop macOS Mach-O object (platform=1) in iOS Lua mobile SDK must be rejected!
		desktop_macos = macho(cpu=0x0100000c, platform=1, minimum=11 << 16, sdk=14 << 16)
		ios_bad = write_lua_sdk(self.root / 'lua-bad-macos' / 'VeroScriptLuaMobileSDK-0.6.1-ios.zip', 'ios', '0.6.1', {
			'slices/ios-arm64/lib/libVeroScriptLua.a': _minimal_ar('lua.o', desktop_macos),
		})
		with self.assertRaisesRegex(ValueError, 'Apple platform'):
			verify_lua_mobile_sdk(ios_bad, 'ios', '0.6.1')

		# Desktop Linux x86_64 ELF object in Android arm64-v8a slice must be rejected!
		desktop_linux_x64 = _relocatable_object('android', abi='x86_64')
		android_bad = write_lua_sdk(self.root / 'lua-bad-linux' / 'VeroScriptLuaMobileSDK-0.6.1-android.zip', 'android', '0.6.1', {
			'slices/android-arm64-v8a/lib/libVeroScriptLua.a': _minimal_ar('lua.o', desktop_linux_x64),
		})
		with self.assertRaisesRegex(ValueError, 'wrong-ABI|host'):
			verify_lua_mobile_sdk(android_bad, 'android', '0.6.1')

		# Android relocatable object with .debug_info section must be rejected!
		debug_obj = bytearray(512)
		debug_obj[:7] = b'\x7fELF\x02\x01\x01'
		struct.pack_into('<HHI', debug_obj, 16, 1, 183, 1)
		strings = b'\0.shstrtab\0.debug_info\0'
		debug_obj[64:64 + len(strings)] = strings
		struct.pack_into('<Q', debug_obj, 40, 256)
		struct.pack_into('<HHH', debug_obj, 58, 64, 3, 1)
		struct.pack_into('<IIQQQQIIQQ', debug_obj, 320, 1, 3, 0, 0, 64, len(strings), 0, 0, 1, 0)
		struct.pack_into('<IIQQQQIIQQ', debug_obj, 384, 11, 1, 0, 0, 128, 16, 0, 0, 1, 0)
		android_debug = write_lua_sdk(self.root / 'lua-debug' / 'VeroScriptLuaMobileSDK-0.6.1-android.zip', 'android', '0.6.1', {
			'slices/android-arm64-v8a/lib/libVeroScriptLua.a': _minimal_ar('lua.o', bytes(debug_obj)),
		})
		with self.assertRaisesRegex(ValueError, 'debug symbols'):
			verify_lua_mobile_sdk(android_debug, 'android', '0.6.1')

		# Static archive > 4 MiB must NOT be truncated during verification!
		large_obj = _relocatable_object('android', abi='arm64-v8a') + b'\0' * (4 * 1024 * 1024 + 64)
		android_large = write_lua_sdk(self.root / 'lua-large' / 'VeroScriptLuaMobileSDK-0.6.1-android.zip', 'android', '0.6.1', {
			'slices/android-arm64-v8a/lib/libVeroScriptLua.a': _minimal_ar('lua.o', large_obj),
		})
		self.assertEqual(verify_lua_mobile_sdk(android_large, 'android', '0.6.1')['objects'], 1)

	def test_rel01_rust_crate_rejects_missing_sources_and_vb_scope_detection(self):
		from veroscript_language_distributions import verify_language_artifact, visualbasic_package_targets
		from veroscript_products import NATIVE_TARGETS
		license_text = (REPO / 'LICENSE').read_text(encoding='utf-8-sig')
		hollow_crate = self.root / 'veroscript-sys-0.5.1.crate'
		with tarfile.open(hollow_crate, 'w:gz') as archive:
			_add_tar_bytes(archive, 'veroscript-sys-0.5.1/Cargo.toml',
				b'[package]\nname = "veroscript-sys"\nversion = "0.5.1"\nlicense = "MIT"\n')
			_add_tar_bytes(archive, 'veroscript-sys-0.5.1/LICENSE', license_text.encode('utf-8'))
		with self.assertRaisesRegex(ValueError, 'src/lib.rs'):
			verify_language_artifact(hollow_crate, 'Rust', '0.5.1', repo=REPO)

		managed = _minimal_managed_pe()
		desktop_vb = self.root / 'desktop-vb' / 'VeroScript.VisualBasic.0.5.1.nupkg'
		desktop_vb.parent.mkdir()
		groups = ''.join(f'<group targetFramework="{fw}"><dependency id="VeroScript.CSharp" version="[0.5.1]" /></group>' for fw in ('net8.0', 'net9.0'))
		with zipfile.ZipFile(desktop_vb, 'w') as archive:
			archive.writestr('VeroScript.VisualBasic.nuspec', f'<package><metadata><id>VeroScript.VisualBasic</id><version>0.5.1</version><dependencies>{groups}</dependencies></metadata></package>')
			archive.writestr('LICENSE', license_text)
			for fw in ('net8.0', 'net9.0'):
				archive.writestr(f'lib/{fw}/VeroScriptVisualBasic.dll', managed)
		self.assertEqual(set(verify_language_artifact(desktop_vb, 'VisualBasic', '0.5.1', repo=REPO)), set(NATIVE_TARGETS))
		self.assertNotIn('android', visualbasic_package_targets(desktop_vb))
		self.assertNotIn('ios', visualbasic_package_targets(desktop_vb))

		four_tfm_vb = self.root / 'mobile-vb' / 'VeroScript.VisualBasic.0.5.1.nupkg'
		four_tfm_vb.parent.mkdir()
		fws4 = ('net8.0', 'net9.0', 'net10.0-android36.0', 'net10.0-ios26.0')
		groups4 = ''.join(f'<group targetFramework="{fw}"><dependency id="VeroScript.CSharp" version="[0.5.1]" /></group>' for fw in fws4)
		with zipfile.ZipFile(four_tfm_vb, 'w') as archive:
			archive.writestr('VeroScript.VisualBasic.nuspec', f'<package><metadata><id>VeroScript.VisualBasic</id><version>0.5.1</version><dependencies>{groups4}</dependencies></metadata></package>')
			archive.writestr('LICENSE', license_text)
			for fw in fws4:
				archive.writestr(f'lib/{fw}/VeroScriptVisualBasic.dll', managed)
		support4 = set(verify_language_artifact(four_tfm_vb, 'VisualBasic', '0.5.1', repo=REPO))
		self.assertEqual(support4, set(NATIVE_TARGETS) | {'android', 'ios'})

	def test_rel01_central_collection_publishes_and_verifies_android_and_ios_languages(self):
		from veroscript_business_release import publish_businesses, verify_collection
		versions = json.loads((TOOLS / 'ReleaseVersions.json').read_text(encoding='utf-8'))
		release_version = versions['businesses']['JavaScript']
		entry = TOOLS / 'package-veroscript-mobile-release.py'
		collection = REPO / '.tmp' / f'test-rel01-collection-{os.getpid()}'
		if collection.exists():
			shutil.rmtree(collection)
		self.addCleanup(lambda: shutil.rmtree(collection, ignore_errors=True))
		shared_fixtures = self._build_mobile_language_fixtures(self.root / 'central-shared', 'android', release_version)
		for target in ('android', 'ios'):
			fixtures = shared_fixtures if target == 'android' else {
				**shared_fixtures,
				'lua': self._build_mobile_language_fixtures(self.root / ('central-' + target), target, release_version)['lua'],
			}
			candidate = REPO / '.tmp' / f'test-rel01-central-{target}-{os.getpid()}'
			if candidate.exists():
				shutil.rmtree(candidate)
			try:
				cmd = [
					sys.executable, str(entry), target, '--repo-root', str(REPO),
					'--candidate-directory', str(candidate.relative_to(REPO)),
					'--business', 'JavaScript', '--business', 'TypeScript', '--business', 'Lua',
					'--business', 'Rust', '--business', 'VisualBasic',
					'--javascript-package', str(fixtures['react_native']),
					'--typescript-package', str(fixtures['react_native']),
					'--lua-sdk', str(fixtures['lua']),
					'--visualbasic-package', str(fixtures['vb_nupkg']),
					'--visualbasic-symbols', str(fixtures['vb_snupkg']),
				]
				for rust_item in fixtures['rust']:
					cmd += ['--rust-artifact', str(rust_item)]
				result = subprocess.run(cmd, capture_output=True, text=True)
				self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
				publish_businesses(REPO, candidate, collection, list(MOBILE_LANGUAGE_BUSINESSES))
			finally:
				if candidate.exists():
					shutil.rmtree(candidate)
		for target in ('android', 'ios'):
			index = verify_collection(collection, target, REPO)
			self.assertEqual(set(index['businesses']), set(MOBILE_LANGUAGE_BUSINESSES))

	def test_mobile_language_cli_rejects_unselected_business_options(self):
		entry = TOOLS / 'package-veroscript-mobile-release.py'
		dummy = self.root / 'dummy.tgz'
		dummy.write_bytes(b'x')
		for flag in ('--javascript-package', '--typescript-package', '--lua-sdk', '--rust-artifact', '--visualbasic-package'):
			result = subprocess.run(
				[sys.executable, str(entry), 'android', '--repo-root', str(REPO), '--business', 'Android', '--plan', flag, str(dummy)],
				capture_output=True, text=True,
			)
			self.assertNotEqual(result.returncode, 0, f'Expected rejection for unselected {flag}')

	def test_desktop_businesses_configuration_excludes_language_distributions(self):
		from veroscript_products import DESKTOP_BUSINESSES, LANGUAGE_DISTRIBUTIONS
		result = subprocess.run(
			[sys.executable, str(TOOLS / 'veroscript_business_release.py'), 'configuration', '--repo-root', str(REPO)],
			capture_output=True, text=True, check=True,
		)
		config = json.loads(result.stdout)
		self.assertEqual(config['desktopBusinesses'], list(DESKTOP_BUSINESSES))
		for lang in LANGUAGE_DISTRIBUTIONS:
			self.assertNotIn(lang, config['desktopBusinesses'])
		ps1_text = (TOOLS / 'package-veroscript-all.ps1').read_text(encoding='utf-8')
		self.assertIn('$KnownBusinesses = @($ReleaseConfiguration.desktopBusinesses)', ps1_text)

	def test_unix_packager_macos_system_curl_fallback_and_cmake_arg(self):
		import importlib.util
		spec = importlib.util.spec_from_file_location('package_veroscript_all', TOOLS / 'package-veroscript-all.py')
		module = importlib.util.module_from_spec(spec)
		spec.loader.exec_module(module)
		missing = (self.root / 'no-openssl-a', self.root / 'no-openssl-b')
		existing = self.root / 'fake-openssl'
		existing.mkdir()
		# macOS without Homebrew OpenSSL falls back to system curl.
		self.assertEqual(
			module._extra_cmake_args('macos-arm64', [], env={}, openssl_prefixes=missing),
			['-DVEROSCRIPT_PACKAGE_MANAGER_USE_SYSTEM_CURL=ON'],
		)
		# macOS with Homebrew OpenSSL keeps default behavior.
		self.assertEqual(
			module._extra_cmake_args('macos-arm64', [], env={}, openssl_prefixes=(existing,)),
			[],
		)
		# Explicit override is respected without duplicating.
		self.assertEqual(
			module._extra_cmake_args('macos-arm64', ['-DVEROSCRIPT_PACKAGE_MANAGER_USE_SYSTEM_CURL=OFF'], env={}, openssl_prefixes=missing),
			['-DVEROSCRIPT_PACKAGE_MANAGER_USE_SYSTEM_CURL=OFF'],
		)
		# Linux never injects macOS fallback, but forwards --cmake-arg.
		self.assertEqual(
			module._extra_cmake_args('linux-x64', ['-DFOO=BAR'], env={}, openssl_prefixes=missing),
			['-DFOO=BAR'],
		)


if __name__ == '__main__':
	unittest.main()
