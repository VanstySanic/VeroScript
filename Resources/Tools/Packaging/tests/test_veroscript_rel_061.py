# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Comprehensive regression tests for MOBILE-02 and REL-01..06."""
from __future__ import annotations

import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import struct
import sys
import tarfile
import tempfile
import unittest
import zipfile

TOOLS = Path(__file__).resolve().parents[1]
REPO = TOOLS.parents[2]
sys.path.insert(0, str(TOOLS))

from veroscript_business_release import publish_businesses, verify_collection
from veroscript_foundation import verify_unicode_notices
from veroscript_foundation_packages import verify_installable_foundation
from veroscript_mobile import (
	MOBILE_PYTHON_VERSIONS,
	mobile_python_minor_pattern,
	mobile_python_tag_pattern,
	mobile_python_tags,
	mobile_python_version_tuples,
)
from veroscript_mobile_release import load_tool
from veroscript_python_wheels import verify_matrix
from veroscript_release import native_identity, write_manifest
from test_veroscript_mobile import elf as android_note_elf, macho as ios_macho
from test_veroscript_release import CORE_BUILD_ID, elf as linux_elf


def _pe_with_exports(exports: list[str], machine: int = 0x8664) -> bytes:
	"""Construct a minimal PE32+ DLL with a real PE Export Directory."""
	# Layout:
	# 0x000: DOS header (e_lfanew = 0x80)
	# 0x080: PE signature + COFF header (24 bytes) + Optional header PE32+ (240 bytes) + 1 section header (40 bytes)
	# 0x200: .edata section (VirtualAddress = 0x2000, PointerToRawData = 0x200, size = 0x400)
	buf = bytearray(0x600)
	buf[0:2] = b'MZ'
	struct.pack_into('<I', buf, 60, 0x80)
	pe = 0x80
	buf[pe:pe + 4] = b'PE\0\0'
	struct.pack_into('<H', buf, pe + 4, machine)
	struct.pack_into('<H', buf, pe + 6, 1)      # NumberOfSections
	struct.pack_into('<H', buf, pe + 20, 240)   # SizeOfOptionalHeader
	opt = pe + 24
	struct.pack_into('<H', buf, opt, 0x20b)     # PE32+
	struct.pack_into('<II', buf, opt + 112, 0x2000, 0x400)  # Export Directory RVA, Size
	sec = opt + 240
	struct.pack_into('<IIII', buf, sec + 8, 0x400, 0x2000, 0x400, 0x200)
	# Export directory at raw 0x200 (RVA 0x2000), 40 bytes
	struct.pack_into('<I', buf, 0x200 + 24, len(exports))   # NumberOfNames
	names_rva = 0x2040
	struct.pack_into('<I', buf, 0x200 + 32, names_rva)      # AddressOfNames
	str_rva = 0x2040 + 4 * len(exports)
	for i, name in enumerate(exports):
		encoded = name.encode('ascii') + b'\0'
		struct.pack_into('<I', buf, 0x200 + (names_rva - 0x2000) + i * 4, str_rva)
		raw_str = 0x200 + (str_rva - 0x2000)
		buf[raw_str:raw_str + len(encoded)] = encoded
		str_rva += len(encoded)
	return bytes(buf)


def _elf_with_interp(interp: bytes, machine: int = 183) -> bytes:
	"""Construct a minimal 64-bit ELF with a PT_INTERP program header."""
	buf = bytearray(256)
	buf[:6] = b'\x7fELF\x02\x01'
	buf[6] = 1
	struct.pack_into('<HHI', buf, 16, 2, machine, 1)
	struct.pack_into('<Q', buf, 32, 64)    # e_phoff
	struct.pack_into('<HH', buf, 54, 56, 1)  # e_phentsize, e_phnum
	interp_off = 128
	data = interp + b'\0'
	buf[interp_off:interp_off + len(data)] = data
	# PT_INTERP = 3
	struct.pack_into('<IIQQQQQQ', buf, 64, 3, 4, interp_off, interp_off, interp_off, len(data), len(data), 1)
	return bytes(buf)


def _elf_with_dt_needed(needed: bytes, machine: int = 183) -> bytes:
	"""Construct a minimal 64-bit ELF with SHT_DYNAMIC + SHT_STRTAB containing DT_NEEDED."""
	buf = bytearray(512)
	buf[:6] = b'\x7fELF\x02\x01'
	buf[6] = 1
	struct.pack_into('<HHI', buf, 16, 3, machine, 1)
	shoff = 128
	struct.pack_into('<Q', buf, 40, shoff)
	struct.pack_into('<HH', buf, 58, 64, 3)  # null, .dynstr, .dynamic
	dynstr_off = 320
	dynstr = b'\0' + needed + b'\0'
	buf[dynstr_off:dynstr_off + len(dynstr)] = dynstr
	dynamic_off = 384
	struct.pack_into('<qQ', buf, dynamic_off, 1, 1)  # DT_NEEDED -> offset 1
	struct.pack_into('<qQ', buf, dynamic_off + 16, 0, 0)
	# Section 1: SHT_STRTAB (3)
	struct.pack_into('<IIQQQQIIQQ', buf, shoff + 64, 0, 3, 0, 0, dynstr_off, len(dynstr), 0, 0, 1, 0)
	# Section 2: SHT_DYNAMIC (6), sh_link = 1, sh_entsize = 16
	struct.pack_into('<IIQQQQIIQQ', buf, shoff + 128, 0, 6, 0, 0, dynamic_off, 32, 1, 0, 8, 16)
	return bytes(buf)


class Release061RegressionTests(unittest.TestCase):
	def setUp(self):
		self.temp = tempfile.TemporaryDirectory(prefix='vero-rel-061-')
		self.addCleanup(self.temp.cleanup)
		self.root = Path(self.temp.name)

	# --- MOBILE-02 ---
	def test_mobile02_unified_python_registry_and_315_extensibility(self):
		self.assertEqual(MOBILE_PYTHON_VERSIONS, ('3.13', '3.14', '3.15'))
		self.assertEqual(mobile_python_version_tuples(('3.13', '3.14', '3.15')), ((3, 13), (3, 14), (3, 15)))
		self.assertEqual(mobile_python_tags(('3.13', '3.14', '3.15')), ('cp313', 'cp314', 'cp315'))
		self.assertIn('15', mobile_python_minor_pattern(('3.13', '3.14', '3.15')))
		self.assertIn('cp315', mobile_python_tag_pattern(('3.13', '3.14', '3.15')))
		verify_mobile = load_tool('Extensions/Language/Python/Resources/Tools/Mobile/verify_mobile.py', REPO)
		self.assertEqual(verify_mobile.MOBILE_PYTHON_VERSIONS, MOBILE_PYTHON_VERSIONS)
		self.assertEqual(verify_mobile.report_execution_environment({'executionEnvironment': 'device'}), 'device')
		self.assertEqual(verify_mobile.report_execution_environment({'executionEnvironment': 'emulator'}), 'emulator')
		self.assertEqual(verify_mobile.report_execution_environment({'executionEnvironment': 'device', 'isEmulator': True}), 'emulator')
		self.assertEqual(verify_mobile.report_execution_environment({'executionEnvironment': 'device', 'runtimeEnvironment': 'simulator'}), 'simulator')
		self.assertIsNone(verify_mobile.report_execution_environment({}))

	# --- REL-02 ---
	def test_rel02_unicode17_notices_present_in_source_and_enforced_in_packages(self):
		font_lic_dir = REPO / 'Modules/Multimedia/VeroScriptFont/Resources/Licenses'
		u_lic = (font_lic_dir / 'LICENSE.Unicode-3.0.txt').read_bytes()
		u_notice = (font_lic_dir / 'NOTICE.Unicode-17.0.0.txt').read_bytes()
		self.assertIn(b'UNICODE LICENSE V3', u_lic)
		self.assertIn(b'17.0.0', u_notice)
		self.assertIn(b'Unicode-3.0', u_notice)
		font_cmake = (REPO / 'Modules/Multimedia/VeroScriptFont/CMakeLists.txt').read_text(encoding='utf-8')
		rmlui_cmake = (REPO / 'Modules/Multimedia/Backend/VeroScriptRmlUi/CMakeLists.txt').read_text(encoding='utf-8')
		rmlui_notices = (REPO / 'Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Licenses/NOTICES.md').read_text(encoding='utf-8')
		self.assertIn('LICENSE.Unicode-3.0.txt', font_cmake)
		self.assertIn('NOTICE.Unicode-17.0.0.txt', font_cmake)
		self.assertIn('LICENSE.Unicode-3.0.txt', rmlui_cmake)
		self.assertIn('NOTICE.Unicode-17.0.0.txt', rmlui_cmake)
		self.assertIn('Unicode 17.0.0 UCD', rmlui_notices)

		good_entries = {
			'licenses/Unicode/LICENSE.Unicode-3.0.txt': (u_lic, 0o644),
			'licenses/Unicode/NOTICE.Unicode-17.0.0.txt': (u_notice, 0o644),
		}
		verify_unicode_notices(good_entries, label='test')
		with self.assertRaisesRegex(ValueError, 'Missing Unicode 17'):
			verify_unicode_notices({'licenses/Unicode/LICENSE.Unicode-3.0.txt': (u_lic, 0o644)})
		with self.assertRaisesRegex(ValueError, 'Invalid Unicode-3.0'):
			verify_unicode_notices({
				'licenses/Unicode/LICENSE.Unicode-3.0.txt': (b'not a unicode license', 0o644),
				'licenses/Unicode/NOTICE.Unicode-17.0.0.txt': (u_notice, 0o644),
			})

	# --- REL-04 ---
	def test_rel04_binary_platform_distinguishes_macos_ios_sim_linux_android(self):
		# Mach-O: macOS (LC_BUILD_VERSION=1), macOS (LC_VERSION_MIN_MACOSX=0x24), iOS device (=2), iOS sim (=7), LC_VERSION_MIN_IPHONEOS (0x25)
		macos_bv = struct.pack('<14I', 0xfeedfacf, 0x0100000c, 0, 6, 1, 24, 0, 0, 0x32, 24, 1, 14 << 16, 14 << 16, 0)
		macos_min = struct.pack('<12I', 0xfeedfacf, 0x01000007, 0, 6, 1, 16, 0, 0, 0x24, 16, 14 << 16, 14 << 16)
		ios_min = struct.pack('<12I', 0xfeedfacf, 0x0100000c, 0, 6, 1, 16, 0, 0, 0x25, 16, 15 << 16, 15 << 16)
		self.assertEqual(native_identity(macos_bv), ('macos', 'arm64'))
		self.assertEqual(native_identity(macos_min), ('macos', 'x64'))
		self.assertEqual(native_identity(ios_macho(platform=2)), ('ios', 'arm64'))
		self.assertEqual(native_identity(ios_macho(platform=7)), ('ios-simulator', 'arm64'))
		self.assertEqual(native_identity(ios_min), ('ios', 'arm64'))

		# ELF: Linux vs Android (PT_NOTE, PT_INTERP, DT_NEEDED)
		self.assertEqual(native_identity(linux_elf('arm64')), ('linux', 'arm64'))
		self.assertEqual(native_identity(_elf_with_interp(b'/lib/ld-linux-aarch64.so.1', machine=183)), ('linux', 'arm64'))
		self.assertEqual(native_identity(android_note_elf(machine=183)), ('android', 'arm64'))
		self.assertEqual(native_identity(_elf_with_interp(b'/system/bin/linker64', machine=183)), ('android', 'arm64'))
		self.assertEqual(native_identity(_elf_with_dt_needed(b'liblog.so', machine=183)), ('android', 'arm64'))

	# --- REL-05 ---
	def test_rel05_wheel_verifies_embedded_interop_abi_version_and_identity(self):
		license_text = (REPO / 'LICENSE').read_text(encoding='utf-8-sig')
		metadata = 'Name: veroscript\nVersion: 0.5.1\nRequires-Python: >=3.11,<3.16\n'
		good_dll = _pe_with_exports(['vs_interop_get_abi_version', 'vs_interop_session_create_abi102'])
		old_abi_dll = _pe_with_exports(['vs_interop_get_abi_version', 'vs_interop_session_create'])
		ext_pyd = _pe_with_exports([])
		crt_dll = _pe_with_exports([])

		def make_wheel(name: str, dll_bytes: bytes, identity_meta: dict | None = None) -> Path:
			whl = self.root / name
			with zipfile.ZipFile(whl, 'w') as archive:
				archive.writestr('veroscript-0.5.1.dist-info/METADATA', metadata)
				archive.writestr('veroscript-0.5.1.dist-info/WHEEL', 'Tag: cp314-cp314-win_amd64\n')
				archive.writestr('veroscript-0.5.1.dist-info/licenses/LICENSE', license_text)
				archive.writestr('veroscript/_veroscript.cp314-win_amd64.pyd', ext_pyd)
				archive.writestr('veroscript/VeroScriptInterop.dll', dll_bytes)
				if identity_meta is not None:
					archive.writestr('veroscript/interop-identity.json', json.dumps(identity_meta))
				for crt in ('msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll'):
					archive.writestr('veroscript/' + crt, crt_dll)
				archive.writestr('veroscript/licenses/MicrosoftVisualCpp/NOTICE.txt', 'notice')
			return whl

		good_sha = hashlib.sha256(good_dll).hexdigest()
		good_id = {'schemaVersion': 1, 'abiVersion': 0x102, 'nativeVersion': '0.5.1',
			'target': 'win-x64', 'buildId': CORE_BUILD_ID, 'interopSha256': good_sha}

		good_whl = make_wheel('veroscript-0.5.1-cp314-cp314-win_amd64.whl', good_dll, good_id)
		verify_matrix([good_whl], REPO, 'win-x64', '0.5.1', ('3.11', '3.12', '3.13', '3.14', '3.15'),
			require_complete=False, expected_native_version='0.5.1', expected_interop_sha256=good_sha,
			expected_build_id=CORE_BUILD_ID, require_interop_identity=True)

		# Reject old 0x101 ABI DLL even without metadata file.
		old_whl = make_wheel('veroscript-0.5.1-cp314-cp314-win_amd64.whl', old_abi_dll)
		with self.assertRaisesRegex(ValueError, 'incompatible Interop ABI'):
			verify_matrix([old_whl], REPO, 'win-x64', '0.5.1', ('3.11', '3.12', '3.13', '3.14', '3.15'),
				require_complete=False)

		# Reject wrong nativeVersion in metadata.
		bad_ver_whl = make_wheel('veroscript-0.5.1-cp314-cp314-win_amd64.whl', good_dll, {**good_id, 'nativeVersion': '0.2.1'})
		with self.assertRaisesRegex(ValueError, 'native version mismatch'):
			verify_matrix([bad_ver_whl], REPO, 'win-x64', '0.5.1', ('3.11', '3.12', '3.13', '3.14', '3.15'),
				require_complete=False, expected_native_version='0.5.1')

		# Reject wrong buildId in metadata.
		bad_build_whl = make_wheel('veroscript-0.5.1-cp314-cp314-win_amd64.whl', good_dll, {**good_id, 'buildId': 'b' * 64})
		with self.assertRaisesRegex(ValueError, 'build identity mismatch'):
			verify_matrix([bad_build_whl], REPO, 'win-x64', '0.5.1', ('3.11', '3.12', '3.13', '3.14', '3.15'),
				require_complete=False, expected_build_id=CORE_BUILD_ID)

		# Reject digest mismatch against published Interop SDK.
		with self.assertRaisesRegex(ValueError, 'digest differs'):
			verify_matrix([good_whl], REPO, 'win-x64', '0.5.1', ('3.11', '3.12', '3.13', '3.14', '3.15'),
				require_complete=False, expected_interop_sha256='0' * 64)

	# --- REL-06 ---
	def test_rel06_java_central_collection_derives_support_only_from_classifier_jars(self):
		ver = '0.5.1'
		license_bytes = (REPO / 'LICENSE').read_bytes()
		collection = REPO / '.tmp' / f'test-rel06-java-{os.getpid()}'
		if collection.exists():
			shutil.rmtree(collection)
		self.addCleanup(lambda: shutil.rmtree(collection, ignore_errors=True))

		# 1. Publish linux-x64 Interop SDK into collection.
		interop_cand = REPO / '.tmp' / f'test-rel06-interop-{os.getpid()}'
		if interop_cand.exists():
			shutil.rmtree(interop_cand)
		self.addCleanup(lambda: shutil.rmtree(interop_cand, ignore_errors=True))
		interop_bin = linux_elf('x64')
		prefix = f'VeroScriptInteropSDK-{ver}-linux-x64'
		(interop_cand / 'interop').mkdir(parents=True)
		interop_headers = [(f'include/VeroScript/{h.name}', h.read_bytes())
			for h in sorted((REPO / 'VeroScriptInterop/Public').glob('*.h'))]
		with tarfile.open(interop_cand / 'interop' / (prefix + '.tar.gz'), 'w:gz') as archive:
			for rel, data in (
				('LICENSE', license_bytes),
				('lib/libVeroScriptInterop.so', interop_bin),
				*interop_headers,
				('lib/cmake/VeroScriptInterop/VeroScriptInteropConfig.cmake', f'set(VeroScriptInterop_VERSION "{ver}")\n'.encode()),
				('lib/cmake/VeroScriptInterop/VeroScriptInteropConfigVersion.cmake', f'set(PACKAGE_VERSION "{ver}")\n'.encode()),
			):
				item = tarfile.TarInfo(prefix + '/' + rel)
				item.size, item.mode = len(data), 0o644
				archive.addfile(item, io.BytesIO(data))
		write_manifest(interop_cand, ver, 'linux-x64', CORE_BUILD_ID, business_versions={'Interop': ver})
		m = json.loads((interop_cand / 'release-manifest.json').read_bytes())
		m.update(selectedBusinesses=['Interop'], partialBusinesses=['Interop'])
		(interop_cand / 'release-manifest.json').write_text(json.dumps(m), encoding='utf-8')
		publish_businesses(REPO, interop_cand, collection)

		# 2. Publish Java with ONLY linux-x64 classifier + AOT tool.
		java_cand = REPO / '.tmp' / f'test-rel06-java-cand-{os.getpid()}'
		if java_cand.exists():
			shutil.rmtree(java_cand)
		self.addCleanup(lambda: shutil.rmtree(java_cand, ignore_errors=True))
		java_dir = java_cand / 'distributions/java'
		java_dir.mkdir(parents=True)
		props = f'schemaVersion=1\nversion={ver}\nsourceIdentity=src-rel06\ninteropAbi=0x00000102\nbridgeAbi=1\njniContract=1\n'
		with zipfile.ZipFile(java_dir / f'veroscript-java-{ver}.jar', 'w') as jar:
			jar.writestr('META-INF/LICENSE', license_bytes)
			jar.writestr('META-INF/veroscript/sdk.properties', props)
			jar.writestr('META-INF/veroscript/build.properties', f'version={ver}\njniContract=1\n')
			jar.writestr('org/veroscript/VeroScriptRuntime.class', b'class')
			jar.writestr('org/veroscript/assets/manifest.txt', b'hash stdlib/concurrent.vs\n')
			jar.writestr('org/veroscript/assets/stdlib/concurrent.vs', b'fixture')
			jar.writestr('org/veroscript/assets/localization/en-US/runtime.json', b'{}')
		with zipfile.ZipFile(java_dir / f'veroscript-java-tools-{ver}.jar', 'w') as jar:
			jar.writestr('META-INF/LICENSE', license_bytes)
			for cls in ('tools/JavaTools', 'frontend/JavaFrontend', 'bindgen/JavaBindGen', 'transpiler/JavaTranspiler'):
				jar.writestr(f'org/veroscript/{cls}.class', b'class')
		for aid, deps in (
			('veroscript-java', ''),
			('veroscript-java-tools', f'<dependencies><dependency><groupId>org.veroscript</groupId><artifactId>veroscript-java</artifactId><version>{ver}</version></dependency></dependencies>'),
		):
			(java_dir / f'{aid}-{ver}.pom').write_text(
				f'<?xml version="1.0" encoding="UTF-8"?><project><groupId>org.veroscript</groupId>'
				f'<artifactId>{aid}</artifactId><version>{ver}</version>'
				f'<licenses><license><name>MIT</name></license></licenses>{deps}</project>\n', encoding='utf-8')
		with zipfile.ZipFile(java_dir / f'veroscript-java-{ver}-linux-x64.jar', 'w') as jar:
			jar.writestr('META-INF/LICENSE', license_bytes)
			jar.writestr('org/veroscript/natives/linux-x64/native.properties', props + 'target=linux-x64\n')
			jar.writestr('org/veroscript/natives/linux-x64/manifest.txt', b'hash libVeroScriptInterop.so\n')
			jar.writestr('org/veroscript/natives/linux-x64/libVeroScriptJava.so', linux_elf('x64'))
			jar.writestr('org/veroscript/natives/linux-x64/libVeroScriptInterop.so', interop_bin)
		stem = f'VeroScriptJavaTools-{ver}-linux-x64'
		with tarfile.open(java_dir / f'{stem}.tar.gz', 'w:gz') as archive:
			for member, data, mode in ((f'{stem}/LICENSE', license_bytes, 0o644),
					(f'{stem}/bin/VeroScriptJavaAotGenerate', linux_elf('x64'), 0o755)):
				item = tarfile.TarInfo(member)
				item.size, item.mode = len(data), mode
				archive.addfile(item, io.BytesIO(data))
		write_manifest(java_cand, ver, 'linux-x64', CORE_BUILD_ID, business_versions={'Java': ver})
		m = json.loads((java_cand / 'release-manifest.json').read_bytes())
		m.update(selectedBusinesses=['Java'])
		(java_cand / 'release-manifest.json').write_text(json.dumps(m), encoding='utf-8')
		publish_businesses(REPO, java_cand, collection, shared_consumers=('linux-arm64',))

		idx_x64 = verify_collection(collection, 'linux-x64')
		self.assertIn('Java', idx_x64['businesses'])
		# linux-arm64 must NOT receive Java because there is no linux-arm64 JNI classifier!
		idx_arm64 = verify_collection(collection, 'linux-arm64')
		self.assertNotIn('Java', idx_arm64['businesses'])
		java_manifest = json.loads((collection / f'Extensions/Language/Java/any/{ver}/release-manifest.json').read_text(encoding='utf-8'))
		self.assertEqual(java_manifest['supportedTargets'], ['linux-x64'])
		self.assertEqual(java_manifest['consumerTargets'], ['linux-x64'])

	# --- REL-02 Font installable package Unicode 17 gate ---
	def test_rel02_font_installable_package_enforces_unicode17_notices(self):
		from veroscript_package_format import package_manifest_format

		ver = '0.6.1'
		license_bytes = (REPO / 'LICENSE').read_bytes()
		font_lic_dir = REPO / 'Modules/Multimedia/VeroScriptFont/Resources/Licenses'
		u_lic = (font_lic_dir / 'LICENSE.Unicode-3.0.txt').read_bytes()
		u_notice = (font_lic_dir / 'NOTICE.Unicode-17.0.0.txt').read_bytes()
		pkg_manifest = {
			'format': 'veroscript-package',
			'formatVersion': package_manifest_format(),
			'name': 'vs-font',
			'version': ver,
			'licenseFile': 'LICENSE',
			'target': {'os': 'linux', 'arch': 'x64', 'environment': 'glibc'},
			'entries': {'libraries': []},
			'resources': {},
			'dependencies': {},
		}
		mod_meta = {
			'schemaVersion': 1,
			'business': 'Font',
			'name': 'vs-font',
			'version': ver,
			'target': 'linux-x64',
			'profile': 'native-data-sdk',
			'dependencies': {},
			'dependencyBuildIds': {},
			'payloadId': 'a' * 64,
			'payloadFiles': {},
		}
		base_entries = {
			'veroscript-package.json': (json.dumps(pkg_manifest).encode('utf-8'), 0o644),
			'veroscript-module.json': (json.dumps(mod_meta).encode('utf-8'), 0o644),
			'LICENSE': (license_bytes, 0o644),
		}
		with self.assertRaisesRegex(ValueError, 'Missing Unicode 17.*vs-font package'):
			verify_installable_foundation(dict(base_entries), 'Font', ver, 'linux-x64')

		complete_entries = {
			**base_entries,
			'licenses/Unicode/LICENSE.Unicode-3.0.txt': (u_lic, 0o644),
			'licenses/Unicode/NOTICE.Unicode-17.0.0.txt': (u_notice, 0o644),
		}
		verified = verify_installable_foundation(complete_entries, 'Font', ver, 'linux-x64')
		self.assertEqual(verified['business'], 'Font')

	# --- REL-05 Python wheel interop-identity.json emission ---
	def test_rel05_python_cmake_emits_interop_identity_compatible_with_verifier(self):
		cmake_text = (REPO / 'Extensions/Language/Python/VeroScriptPython/CMakeLists.txt').read_text(encoding='utf-8')
		self.assertIn('interop-identity.json', cmake_text)
		self.assertIn('VS_INTEROP_ABI_VERSION', cmake_text)
		self.assertIn('vs_read_native_version', cmake_text)
		self.assertIn('interopSha256', cmake_text)

		# Verify the exact JSON shape emitted by CMake passes verify_wheel_interop.
		from veroscript_python_wheels import verify_wheel_interop
		good_dll = _pe_with_exports(['vs_interop_get_abi_version', 'vs_interop_session_create_abi102'])
		good_sha = hashlib.sha256(good_dll).hexdigest()
		cmake_emitted = {
			'schemaVersion': 1,
			'abiVersion': '0x00000102',
			'nativeVersion': '0.6.1',
			'interopSha256': good_sha,
		}
		entries = {'veroscript/interop-identity.json': (json.dumps(cmake_emitted).encode('utf-8'), 0o644)}
		verify_wheel_interop(
			good_dll, entries, Path('veroscript-0.6.1-cp314-cp314-win_amd64.whl'), 'win-x64',
			repo=REPO, expected_native_version='0.6.1', expected_interop_sha256=good_sha, require_identity=True,
		)

	# --- 0.6.1 Optional Media/Browser Desktop Businesses Packaging Wiring ---
	def test_061_media_browser_businesses_wired_end_to_end(self):
		import subprocess
		from veroscript_business_release import artifact_business, load_versions
		from veroscript_foundation import (
			MEDIA_BROWSER_BUILD_OPTIONS,
			expand_optional_media_browser_businesses,
			foundation_dependencies,
			foundation_selection,
			payload_id,
			release_config,
			verify_foundation_entries,
		)
		from veroscript_modules import module_selection, module_version_options
		from veroscript_package_format import package_manifest_format
		from veroscript_products import (
			ALL_FOUNDATION_BUSINESSES,
			ALL_FOUNDATION_MODULE_DIRECTORIES,
			ALL_FOUNDATION_PACKAGE_NAMES,
			ALL_SDK_MODULE_BUSINESSES,
			DESKTOP_BUSINESSES,
			MEDIA_BROWSER_BUSINESSES,
			MEDIA_BROWSER_PACKAGE_NAMES,
			SDK_MODULE_BUSINESSES,
			SELECTABLE_DESKTOP_BUSINESSES,
		)
		from veroscript_release import verify_release

		# Default desktop & SDK module sets remain untouched (opt-in design).
		self.assertEqual(len(MEDIA_BROWSER_BUSINESSES), 8)
		self.assertFalse(set(MEDIA_BROWSER_BUSINESSES) & set(DESKTOP_BUSINESSES))
		self.assertFalse(set(MEDIA_BROWSER_BUSINESSES) & set(SDK_MODULE_BUSINESSES))
		self.assertTrue(set(MEDIA_BROWSER_BUSINESSES).issubset(SELECTABLE_DESKTOP_BUSINESSES))
		self.assertTrue(set(MEDIA_BROWSER_BUSINESSES).issubset(ALL_SDK_MODULE_BUSINESSES))
		self.assertTrue(set(MEDIA_BROWSER_BUSINESSES).issubset(ALL_FOUNDATION_BUSINESSES))
		self.assertEqual(set(MEDIA_BROWSER_BUILD_OPTIONS), set(MEDIA_BROWSER_BUSINESSES))

		versions = load_versions(REPO)['businesses']
		ver = versions['Media']
		self.assertEqual(set(module_version_options(versions, MEDIA_BROWSER_BUSINESSES)),
			{f'VS_VEROSCRIPT_{b.upper()}_VERSION' for b in MEDIA_BROWSER_BUSINESSES})

		# module_selection and foundation_selection accept all 8 and resolve transitive dependencies.
		self.assertEqual(module_selection(MEDIA_BROWSER_BUSINESSES), list(MEDIA_BROWSER_BUSINESSES))
		build_dir = self.root / 'cmake-build'
		build_dir.mkdir()
		(build_dir / 'CMakeCache.txt').write_text('CMAKE_BUILD_TYPE:STRING=Release\n', encoding='utf-8')
		builds = {b: build_dir for b in ALL_FOUNDATION_BUSINESSES}
		self.assertEqual(foundation_selection(['MediaGStreamer'], builds, True, 'linux-x64'), ['Media', 'MediaGStreamer'])
		self.assertEqual(foundation_selection(['WebViewBackend'], builds, True, 'linux-x64'), ['WebView', 'WebViewBackend'])
		self.assertEqual(
			foundation_selection(['GuiMedia'], builds, True, 'linux-x64'),
			['Platform', 'Graphics', 'Image', 'Font', 'Gui', 'Media', 'GuiMedia'],
		)

		# Verify SDK entries and installable .vspkg entries for all 8 media/browser businesses.
		license_bytes = (REPO / 'LICENSE').read_bytes()
		headers_map = {
			'Media': 'VeroScriptMedia.h', 'MediaGStreamer': 'VeroScriptMediaGStreamer.h',
			'CEF': 'VeroScriptCef.h', 'WebView': 'VeroScriptWebView.h',
			'WebViewBackend': 'VeroScriptWebViewBackend.h',
			'GuiMedia': 'VeroScriptGuiMedia.h', 'GuiCEF': 'VeroScriptGuiCef.h',
			'GuiWebView': 'VeroScriptGuiWebView.h',
		}
		target = 'linux-x64'
		dep_ids = {b: 'c' * 64 for b in ALL_FOUNDATION_BUSINESSES}
		for business in MEDIA_BROWSER_BUSINESSES:
			pkg_name = MEDIA_BROWSER_PACKAGE_NAMES[business]
			self.assertEqual(artifact_business(f'{pkg_name}-{ver}-{target}.tar.gz'), business)
			self.assertEqual(artifact_business(f'{pkg_name}-{ver}-{target}.vspkg'), business)
			base = 'VeroScript' + business
			deps = foundation_dependencies(business, {}, False)
			public_dir = REPO / ALL_FOUNDATION_MODULE_DIRECTORIES[business] / 'Public'
			files = {
				'LICENSE': license_bytes,
				f'lib/lib{base}.a': b'!<arch>\n',
				f'lib/cmake/{base}/{base}Config.cmake': b'# config\n',
				f'lib/cmake/{base}/{base}ConfigVersion.cmake': f'set(PACKAGE_VERSION "{ver}")\n'.encode('utf-8'),
				f'lib/cmake/{base}/{base}Targets.cmake': b'# targets\n',
			}
			for hdr in public_dir.glob('*.h'):
				files[f'include/{base}/{hdr.name}'] = hdr.read_bytes()
			self.assertIn(f'include/{base}/{headers_map[business]}', files)
			if business in {'GuiMedia', 'GuiCEF', 'GuiWebView'}:
				files[f'lib/lib{base}Module.so'] = linux_elf('x64')
			meta = {
				'schemaVersion': 1,
				'business': business,
				'name': pkg_name,
				'version': ver,
				'target': target,
				'profile': 'native-data-sdk',
				'dependencies': {d: ver for d in deps},
				'dependencyBuildIds': {d: dep_ids[d] for d in deps},
				'systemDependencies': [],
				'payloadFiles': {k: hashlib.sha256(v).hexdigest() for k, v in files.items()},
			}
			meta['payloadId'] = payload_id(meta)
			pin_path = f'lib/cmake/{base}/{base}Release.cmake'
			entries = {k: (v, 0o644) for k, v in files.items()}
			entries[pin_path] = (release_config(business, meta).encode('utf-8'), 0o644)
			entries['veroscript-module.json'] = (json.dumps(meta).encode('utf-8'), 0o644)
			verified = verify_foundation_entries(entries, business, ver, target, REPO)
			self.assertEqual(verified['business'], business)

			# Also verify installable .vspkg manifest contract.
			vspkg_libs = []
			vspkg_entries = {
				'LICENSE': (license_bytes, 0o644),
				'veroscript-module.json': (json.dumps(meta).encode('utf-8'), 0o644),
			}
			if business in {'GuiMedia', 'GuiCEF', 'GuiWebView'}:
				lib_rel = f'lib/lib{base}Module.so'
				vspkg_libs.append({'id': 'runtime-0', 'path': lib_rel, 'linkage': 'dynamic'})
				vspkg_entries[lib_rel] = (linux_elf('x64'), 0o755)
			pkg_manifest = {
				'format': 'veroscript-package',
				'formatVersion': package_manifest_format(),
				'name': pkg_name,
				'version': ver,
				'licenseFile': 'LICENSE',
				'target': {'os': 'linux', 'arch': 'x64', 'environment': 'glibc'},
				'entries': {'libraries': vspkg_libs},
				'resources': {},
				'dependencies': {ALL_FOUNDATION_PACKAGE_NAMES[d]: {'version': ver, 'usage': ['runtime', 'compile']} for d in deps},
			}
			if vspkg_libs:
				pkg_manifest['requires'] = {'core': ver}
				pkg_manifest['target']['coreBuild'] = CORE_BUILD_ID
			vspkg_entries['veroscript-package.json'] = (json.dumps(pkg_manifest).encode('utf-8'), 0o644)
			verified_pkg = verify_installable_foundation(vspkg_entries, business, ver, target)
			self.assertEqual(verified_pkg['business'], business)

		# Verify verify_release accepts a candidate containing an optional Media module SDK + .vspkg.
		cand = self.root / 'media-candidate'
		(cand / 'modules').mkdir(parents=True)
		media_prefix = f'vs-media-{ver}-{target}'
		media_hdr = (REPO / 'Modules/Multimedia/VeroScriptMedia/Public/VeroScriptMedia.h').read_bytes()
		media_files = {
			'LICENSE': license_bytes,
			'lib/libVeroScriptMedia.a': b'!<arch>\n',
			'include/VeroScriptMedia/VeroScriptMedia.h': media_hdr,
			'lib/cmake/VeroScriptMedia/VeroScriptMediaConfig.cmake': b'# config\n',
			'lib/cmake/VeroScriptMedia/VeroScriptMediaConfigVersion.cmake': f'set(PACKAGE_VERSION "{ver}")\n'.encode('utf-8'),
			'lib/cmake/VeroScriptMedia/VeroScriptMediaTargets.cmake': b'# targets\n',
		}
		media_meta = {
			'schemaVersion': 1, 'business': 'Media', 'name': 'vs-media', 'version': ver,
			'target': target, 'profile': 'native-data-sdk', 'dependencies': {}, 'dependencyBuildIds': {},
			'systemDependencies': [],
			'payloadFiles': {k: hashlib.sha256(v).hexdigest() for k, v in media_files.items()},
		}
		media_meta['payloadId'] = payload_id(media_meta)
		media_files['lib/cmake/VeroScriptMedia/VeroScriptMediaRelease.cmake'] = release_config('Media', media_meta).encode('utf-8')
		media_files['veroscript-module.json'] = json.dumps(media_meta).encode('utf-8')
		with tarfile.open(cand / 'modules' / f'{media_prefix}.tar.gz', 'w:gz') as archive:
			for rel, data in media_files.items():
				item = tarfile.TarInfo(f'{media_prefix}/{rel}')
				item.size, item.mode = len(data), 0o644
				archive.addfile(item, io.BytesIO(data))
		with zipfile.ZipFile(cand / 'modules' / f'{media_prefix}.vspkg', 'w') as zf:
			zf.writestr('LICENSE', license_bytes)
			zf.writestr('veroscript-module.json', json.dumps(media_meta))
			zf.writestr('veroscript-package.json', json.dumps({
				'format': 'veroscript-package', 'formatVersion': package_manifest_format(),
				'name': 'vs-media', 'version': ver, 'licenseFile': 'LICENSE',
				'target': {'os': 'linux', 'arch': 'x64', 'environment': 'glibc'},
				'entries': {'libraries': []}, 'resources': {}, 'dependencies': {},
			}))
		write_manifest(cand, ver, target, CORE_BUILD_ID, business_versions=versions, native_version=ver)
		rel_manifest = json.loads((cand / 'release-manifest.json').read_text(encoding='utf-8'))
		rel_manifest.update(
			selectedBusinesses=['Media'],
			businessBuildIds={'Media': media_meta['payloadId']},
			functionalPayloadBusinesses=['Media'],
			installableModuleBusinesses=['Media'],
		)
		(cand / 'release-manifest.json').write_text(json.dumps(rel_manifest, indent=2) + '\n', encoding='utf-8')
		verified_release = verify_release(cand, REPO, businesses={'Media'})
		self.assertEqual(verified_release['selectedBusinesses'], ['Media'])

		# CLI parsers for package-veroscript-modules.py and package-veroscript-all.py accept all 8 + SDK root flags.
		for script in ('package-veroscript-modules.py', 'package-veroscript-all.py'):
			help_out = subprocess.check_output([sys.executable, str(TOOLS / script), '--help'], text=True, encoding='utf-8')
			for business in MEDIA_BROWSER_BUSINESSES:
				self.assertIn(business, help_out, f'{script} --help missing {business}')
			for flag in ('--gstreamer-root', '--cef-root', '--webview2-root'):
				self.assertIn(flag, help_out, f'{script} --help missing {flag}')

		# FoundationSdk CMake release evidence includes all 8 optional components.
		sdk_cmake = (REPO / 'Resources/Tools/CMake/VeroScriptFoundationSdk.cmake').read_text(encoding='utf-8')
		for comp in (*MEDIA_BROWSER_BUSINESSES, 'GuiMediaModule', 'GuiCEFModule', 'GuiWebViewModule'):
			self.assertIn(comp, sdk_cmake)

		# Dependent optional businesses transitively expand their optional base modules in full packaging scripts.
		self.assertEqual(expand_optional_media_browser_businesses(['CoreSDK']), [])
		self.assertEqual(expand_optional_media_browser_businesses(['MediaGStreamer']), ['Media', 'MediaGStreamer'])
		self.assertEqual(expand_optional_media_browser_businesses(['WebViewBackend']), ['WebView', 'WebViewBackend'])
		self.assertEqual(expand_optional_media_browser_businesses(['GuiMedia']), ['Media', 'GuiMedia'])
		self.assertEqual(expand_optional_media_browser_businesses(['GuiCEF']), ['CEF', 'GuiCEF'])
		self.assertEqual(expand_optional_media_browser_businesses(['GuiWebView']), ['WebView', 'GuiWebView'])
		self.assertIn('expand_optional_media_browser_businesses', (TOOLS / 'package-veroscript-all.py').read_text(encoding='utf-8'))
		self.assertIn('$OptionalMediaDependencies', (TOOLS / 'package-veroscript-all.ps1').read_text(encoding='utf-8'))


if __name__ == '__main__':
	unittest.main()
