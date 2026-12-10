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
from test_veroscript_mobile import elf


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
		meta = verify_react_native_mobile_package(tgz, pkg_version)
		self.assertEqual(meta['host'], 'react-native')
		self.assertEqual(set(meta['sharedLanguages']), {'JavaScript', 'TypeScript'})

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

		lua_zip = directory / f'VeroScriptLuaMobileSDK-{release_version}-{target}.zip'
		with zipfile.ZipFile(lua_zip, 'w') as archive:
			archive.writestr(f'VeroScriptLuaMobileSDK-{release_version}-{target}/LICENSE', 'MIT\n')
			archive.writestr(f'VeroScriptLuaMobileSDK-{release_version}-{target}/lib/libVeroScriptLuaMobile.a', b'!<arch>\n')
			archive.writestr(f'VeroScriptLuaMobileSDK-{release_version}-{target}/include/veroscript_lua_mobile.h', 'int vs_lua_mobile(void);\n')

		rust_zip = directory / f'VeroScriptRustSDK-{release_version}-any.zip'
		with zipfile.ZipFile(rust_zip, 'w') as archive:
			archive.writestr(f'VeroScriptRustSDK-{release_version}-any/LICENSE', 'MIT\n')
			archive.writestr(f'VeroScriptRustSDK-{release_version}-any/Cargo.toml', '[workspace]\nmembers = ["veroscript"]\n')
			archive.writestr(f'VeroScriptRustSDK-{release_version}-any/veroscript/src/lib.rs', 'pub fn answer() -> i32 { 42 }\n')
		rust_crates = []
		for crate_name in ('veroscript', 'veroscript-sys', 'veroscript-rust-tools'):
			crate = directory / f'{crate_name}-{release_version}.crate'
			with tarfile.open(crate, 'w:gz') as archive:
				cargo_toml = f'[package]\nname = "{crate_name}"\nversion = "{release_version}"\nlicense = "MIT"\n'.encode('utf-8')
				info = tarfile.TarInfo(f'{crate_name}-{release_version}/Cargo.toml')
				info.size = len(cargo_toml)
				archive.addfile(info, io.BytesIO(cargo_toml))
				lib_rs = b'pub fn ok() -> bool { true }\n'
				info_lib = tarfile.TarInfo(f'{crate_name}-{release_version}/src/lib.rs')
				info_lib.size = len(lib_rs)
				archive.addfile(info_lib, io.BytesIO(lib_rs))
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
			archive.writestr('LICENSE', 'MIT\n')
			for fw in frameworks:
				archive.writestr(f'lib/{fw}/VeroScriptVisualBasic.dll', managed)
		vb_snupkg = directory / f'VeroScript.VisualBasic.{release_version}.snupkg'
		with zipfile.ZipFile(vb_snupkg, 'w') as archive:
			archive.writestr('VeroScript.VisualBasic.nuspec', nuspec)
			archive.writestr('lib/net8.0/VeroScriptVisualBasic.pdb', b'BSJB')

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
