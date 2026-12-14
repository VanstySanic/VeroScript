# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Automated consistency checks for the 6-layer VeroScript version and contract registry."""
from __future__ import annotations

import json
from pathlib import Path
import re
import shutil
import sys
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parents[1]
REPO = TOOLS.parents[2]
sys.path.insert(0, str(TOOLS))

from veroscript_business_release import load_versions
from veroscript_products import ALL_BUSINESSES, check_product_inventory

# All 11 official locales must stay synchronized with header VSIC / CompileInputProofVersion constants.
J6_DOC_LOCALES = (
	'en-US',
	'de-DE',
	'es-ES',
	'fr-FR',
	'it-IT',
	'ja-JP',
	'ko-KR',
	'pt-BR',
	'ru-RU',
	'zh-CN',
	'zh-TW',
)

J6_VSIC_DOC_TEMPLATES = (
	'VeroScript/Resources/Docs/Developer/{locale}/architecture-and-pipeline.md',
	'VeroScript/Resources/Docs/User/{locale}/language-reference/versioning.md',
	'Extensions/Language/Cpp/Resources/Docs/User/{locale}/embedding.md',
	'VeroScriptCli/Resources/Docs/User/{locale}/index.md',
	'VeroScriptTooling/Resources/Docs/User/{locale}/index.md',
	'VeroScriptTooling/Resources/Docs/Developer/{locale}/architecture-and-protocols.md',
	'Resources/Docs/Developer/{locale}/version-contracts.md',
)

J6_PROOF_DOC_TEMPLATES = (
	'VeroScript/Resources/Docs/Developer/{locale}/architecture-and-pipeline.md',
	'VeroScript/Resources/Docs/User/{locale}/language-reference/versioning.md',
	'VeroScriptTooling/Resources/Docs/Developer/{locale}/architecture-and-protocols.md',
	'VeroScriptBuild/Resources/Docs/User/{locale}/index.md',
	'Resources/Docs/Developer/{locale}/version-contracts.md',
)


def read_header_cache_contract_versions(repo_root: Path) -> tuple[int, int]:
	vsic_hdr = (repo_root / 'VeroScript/Private/Compiler/VeroScriptDiskIncrementalCache.h').read_text(encoding='utf-8')
	m_vsic = re.search(r'FormatVersion\s*=\s*(\d+)\s*;', vsic_hdr)
	if not m_vsic:
		raise AssertionError('Could not read FormatVersion from VeroScriptDiskIncrementalCache.h')

	inputs_hdr = (repo_root / 'VeroScript/Public/VeroScriptCompileInputs.h').read_text(encoding='utf-8')
	m_proof = re.search(r'CompileInputProofVersion\s*=\s*(\d+)\s*;', inputs_hdr)
	if not m_proof:
		raise AssertionError('Could not read CompileInputProofVersion from VeroScriptCompileInputs.h')

	return int(m_vsic.group(1)), int(m_proof.group(1))


def verify_j6_cache_docs(
	repo_root: Path,
	vsic_version: int,
	proof_version: int,
	locales: tuple[str, ...] = J6_DOC_LOCALES,
) -> None:
	expected_vsic_tag = f'VSIC v{vsic_version}'
	expected_proof_tag = f'CompileInputProofVersion = {proof_version}'
	expected_ver_tag = f'ver={proof_version}'

	for locale in locales:
		for tpl in J6_VSIC_DOC_TEMPLATES:
			rel = tpl.format(locale=locale)
			doc = repo_root / rel
			if not doc.is_file():
				raise AssertionError(f'Missing J6 VSIC doc: {rel}')
			text = doc.read_text(encoding='utf-8')
			if expected_vsic_tag not in text:
				raise AssertionError(f'{rel}: expected current disk cache tag "{expected_vsic_tag}"')
			if rel.endswith('architecture-and-pipeline.md') or rel.endswith('version-contracts.md'):
				if not re.search(rf'FormatVersion\s*=\s*{vsic_version}\b', text):
					raise AssertionError(f'{rel}: expected FormatVersion={vsic_version}')
			if rel.endswith('embedding.md') and expected_ver_tag not in text:
				raise AssertionError(f'{rel}: expected C++ proof sidecar tag "{expected_ver_tag}"')

		for tpl in J6_PROOF_DOC_TEMPLATES:
			rel = tpl.format(locale=locale)
			doc = repo_root / rel
			if not doc.is_file():
				raise AssertionError(f'Missing J6 proof doc: {rel}')
			text = doc.read_text(encoding='utf-8')
			if expected_proof_tag not in text:
				raise AssertionError(f'{rel}: expected current proof tag "{expected_proof_tag}"')


class VersionContractsTests(unittest.TestCase):
	def test_layer1_product_versions_aligned(self):
		versions = load_versions(REPO)
		native = versions['nativeVersion']
		self.assertEqual(len(versions['businesses']), len(ALL_BUSINESSES))
		self.assertEqual(set(versions['businesses'].values()), {native})
		self.assertIn('Java', versions['businesses'])
		self.assertEqual(check_product_inventory(REPO)['businesses'], len(ALL_BUSINESSES))

		v_hdr = (REPO / 'VeroScript/Public/VeroScriptVersion.h').read_text(encoding='utf-8')
		m_ver = re.search(r'VEROSCRIPT_VERSION\s*=\s*\{(\d+),\s*(\d+),\s*(\d+)\}', v_hdr)
		self.assertIsNotNone(m_ver)
		self.assertEqual('.'.join(m_ver.groups()), native)

		gui_hdr = (REPO / 'Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h').read_text(encoding='utf-8')
		m_gui = re.search(r'Version\[\]\s*=\s*"([^"]+)"', gui_hdr)
		self.assertIsNotNone(m_gui)
		self.assertEqual(m_gui.group(1), native)

		pkg_hdr = (REPO / 'VeroScriptPackageManager/Public/VeroScriptPackageContracts.h').read_text(encoding='utf-8')
		m_cap = re.search(r'PackageManagerCapabilityVersion\[\]\s*=\s*"([^"]+)"', pkg_hdr)
		self.assertIsNotNone(m_cap)
		self.assertEqual(m_cap.group(1), native)

	def test_layer1_native_backend_descriptor_versions(self):
		versions = load_versions(REPO)['businesses']
		macro_backed = {
			'Modules/Network/Backend/VeroScriptBoost/Private/Binding/VeroScriptBoostModule.cpp': 'VEROSCRIPT_FEATURE_MODULE_VERSION',
			'Modules/Network/Backend/VeroScriptCurl/Private/Binding/VeroScriptCurlModule.cpp': 'VEROSCRIPT_FEATURE_MODULE_VERSION',
			'Modules/Network/Backend/VeroScriptDataChannel/Private/Binding/VeroScriptDataChannelModule.cpp': 'VEROSCRIPT_FEATURE_MODULE_VERSION',
			'Modules/Execution/VeroScriptAsmJit/Private/VeroScriptAsmJitModule.cpp': 'VEROSCRIPT_ASMJIT_MODULE_VERSION',
			'Modules/Execution/VeroScriptBytecodeVm/Private/VeroScriptBytecodeVmModule.cpp': 'VEROSCRIPT_VM_VERSION',
			'Modules/Multimedia/Backend/VeroScriptFontBackend/Private/Providers/VeroScriptFontBackendModule.cpp': 'VEROSCRIPT_FONT_BACKEND_MODULE_VERSION',
			'Modules/Multimedia/Backend/VeroScriptRmlUi/Private/VeroScriptRmlUiModule.cpp': 'VEROSCRIPT_RMLUI_MODULE_VERSION',
			'Modules/Multimedia/Backend/VeroScriptStb/Private/VeroScriptStbModule.cpp': 'VEROSCRIPT_STB_MODULE_VERSION',
		}
		for rel, macro in macro_backed.items():
			text = (REPO / rel).read_text(encoding='utf-8')
			self.assertRegex(
				text,
				r'std::memcpy\(\s*Descriptor\.Version\s*,\s*' + re.escape(macro) + r'\b',
				f'{rel} must populate Descriptor.Version from {macro} rather than a hardcoded literal',
			)
			self.assertNotRegex(
				text,
				r'std::memcpy\(\s*Descriptor\.Version\s*,\s*"[0-9]+\.[0-9]+\.[0-9]+"',
				f'{rel} must not hardcode Descriptor.Version',
			)

		sdl3_hdr = (REPO / 'Modules/Multimedia/Backend/VeroScriptSdl3/Public/VeroScriptSdl3.h').read_text(encoding='utf-8')
		m_sdl3 = re.search(r'ModuleVersion\[\]\s*=\s*"([^"]+)"', sdl3_hdr)
		self.assertIsNotNone(m_sdl3)
		self.assertEqual(m_sdl3.group(1), versions['Sdl3'])
		sdl3_mod = (REPO / 'Modules/Multimedia/Backend/VeroScriptSdl3/Private/VeroScriptSdl3Module.cpp').read_text(encoding='utf-8')
		self.assertRegex(sdl3_mod, r'std::memcpy\(\s*Descriptor\.Version\s*,\s*Sdl3::ModuleVersion\b')

		media_browser_cmakes = {
			'Media': 'Modules/Multimedia/VeroScriptMedia/CMakeLists.txt',
			'MediaGStreamer': 'Modules/Multimedia/Backend/VeroScriptMediaGStreamer/CMakeLists.txt',
			'CEF': 'Modules/Multimedia/VeroScriptCEF/CMakeLists.txt',
			'WebView': 'Modules/Multimedia/VeroScriptWebView/CMakeLists.txt',
			'WebViewBackend': 'Modules/Multimedia/Backend/VeroScriptWebViewBackend/CMakeLists.txt',
			'GuiMedia': 'Modules/Multimedia/VeroScriptGuiMedia/CMakeLists.txt',
			'GuiCEF': 'Modules/Multimedia/VeroScriptGuiCEF/CMakeLists.txt',
			'GuiWebView': 'Modules/Multimedia/VeroScriptGuiWebView/CMakeLists.txt',
		}
		for business, rel in media_browser_cmakes.items():
			cmake_text = (REPO / rel).read_text(encoding='utf-8')
			self.assertRegex(
				cmake_text,
				r'vs_read_product_version\(\s*"?' + re.escape(business) + r'"?\b',
				f'{rel} must read {business} version via vs_read_product_version',
			)
			self.assertNotRegex(cmake_text, r'set\(_vs_[a-z_]+_version\s+"0\.1\.0"\)', f'{rel} must not hardcode placeholder 0.1.0')

	def test_layer2_bytecode_magic_fixed_vsbc_and_version_separate(self):
		bc_hdr = (REPO / 'VeroScript/Public/VeroScriptBytecode.h').read_text(encoding='utf-8')
		m_magic = re.search(r'VEROSCRIPT_BC_MAGIC\s*=\s*(0x[0-9A-Fa-f]+)', bc_hdr)
		self.assertIsNotNone(m_magic)
		self.assertEqual(int(m_magic.group(1), 16), 0x43425356, 'VEROSCRIPT_BC_MAGIC must stay permanently fixed to "VSBC"')

		v_hdr = (REPO / 'VeroScript/Public/VeroScriptVersion.h').read_text(encoding='utf-8')
		m_bc = re.search(r'VEROSCRIPT_BC_VERSION\s*=\s*\{(\d+),\s*(\d+),\s*(\d+)\}', v_hdr)
		self.assertIsNotNone(m_bc)
		self.assertGreaterEqual(tuple(int(x) for x in m_bc.groups()), (0, 7, 1))

		io_hdr = (REPO / 'VeroScript/Public/VeroScriptBytecodeIO.h').read_text(encoding='utf-8')
		self.assertRegex(io_hdr, r'VEROSCRIPT_BYTECODE_LAYOUT\s*=\s*0x[0-9A-Fa-f]+ull')

		for rel in (
			'VeroScript/Public/VeroScriptBytecode.h',
			'VeroScript/Public/VeroScriptVersion.h',
			'VeroScript/Private/Tests/VeroScriptBytecodeIOTests.cpp',
			'VeroScript/Private/Tests/VeroScriptPackageTests.cpp',
			'VeroScriptInterop/Private/Tests/VeroScriptInteropExtendedTests.cpp',
			'VeroScriptTooling/Private/Tests/VeroScriptLspStdioTests.cpp',
		):
			text = (REPO / rel).read_text(encoding='utf-8')
			self.assertNotIn('VSB2', text, f'Stray VSB2 reference in {rel}')

	def test_layer3_package_format_vspk_1_1(self):
		pkg_hdr = (REPO / 'VeroScript/Public/VeroScriptPackage.h').read_text(encoding='utf-8')
		self.assertIn('VEROSCRIPT_PACKAGE_MAGIC = 0x4B505356u', pkg_hdr)
		self.assertIn('VEROSCRIPT_PACKAGE_FORMAT_MAJOR = 1;', pkg_hdr)
		self.assertIn('VEROSCRIPT_PACKAGE_FORMAT_MINOR = 1;', pkg_hdr)

	def test_layer4_c_interop_abi_parity(self):
		hdr = (REPO / 'VeroScriptInterop/Public/VeroScriptInterop.h').read_text(encoding='utf-8')
		m_abi = re.search(r'#define\s+VS_INTEROP_ABI_VERSION\s+UINT32_C\((0x[0-9A-Fa-f]+)\)', hdr)
		self.assertIsNotNone(m_abi)
		abi_hex = m_abi.group(1).lower()
		self.assertEqual(abi_hex, '0x00000102')

		java_rt = (REPO / 'Extensions/Language/Java/VeroScriptJava/src/main/java/org/veroscript/VeroScriptRuntime.java').read_text(encoding='utf-8')
		self.assertIn(abi_hex, java_rt.lower())

		def_lines = [
			line.strip()
			for line in (REPO / 'VeroScriptInterop/Private/VeroScriptInterop.def').read_text(encoding='utf-8').splitlines()
			if line.strip().startswith('vs_interop_')
		]
		c_test = (REPO / 'VeroScriptInterop/Private/Tests/VeroScriptInteropCHeaderTest.c').read_text(encoding='utf-8')
		self.assertTrue(len(def_lines) > 0)
		for sym in def_lines:
			self.assertIn(sym, hdr, f'Missing header declaration for {sym}')
			base_sym = re.sub(r'_abi\d+$', '', sym)
			self.assertTrue(sym in c_test or base_sym in c_test, f'Missing C header test parity for {sym}')

	def test_layer5_core_auto_hash_contracts_present(self):
		cmake = (REPO / 'VeroScript/CMakeLists.txt').read_text(encoding='utf-8')
		for macro in (
			'VEROSCRIPT_JIT_PUBLIC_ABI',
			'VEROSCRIPT_CORE_IMPLEMENTATION_ID',
			'VEROSCRIPT_NATIVE_EXTENSION_CONTRACT',
		):
			self.assertIn(macro, cmake)

	def test_layer6_manifests_schemas_and_registry_docs(self):
		contracts = (REPO / 'VeroScriptPackageManager/Public/VeroScriptPackageContracts.h').read_text(encoding='utf-8')
		m_lock = re.search(r'PackageLockFormatVersion\[\]\s*=\s*"([^"]+)"', contracts)
		self.assertIsNotNone(m_lock)

		expected_schemas = {
			'VeroScriptApplication/Resources/Schemas/veroscript-app.schema.json': '0.1.1',
			'VeroScriptApplication/Resources/Schemas/veroscript-app.files.schema.json': '0.1.1',
			'VeroScriptApplication/Resources/Schemas/veroscript-runtime.schema.json': '0.1.1',
			'VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json': '0.1.1',
			'VeroScriptPackageManager/Resources/Schemas/veroscript-lock.schema.json': m_lock.group(1),
		}
		for rel, expected_ver in expected_schemas.items():
			schema = json.loads((REPO / rel).read_text(encoding='utf-8'))
			self.assertEqual(schema['properties']['formatVersion']['const'], expected_ver, f'Schema mismatch in {rel}')

		inputs_hdr = (REPO / 'VeroScript/Public/VeroScriptCompileInputs.h').read_text(encoding='utf-8')
		m_proof = re.search(r'CompileInputProofVersion\s*=\s*(\d+)\s*;', inputs_hdr)
		self.assertIsNotNone(m_proof)
		self.assertEqual(int(m_proof.group(1)), 3)

		vsic_hdr = (REPO / 'VeroScript/Private/Compiler/VeroScriptDiskIncrementalCache.h').read_text(encoding='utf-8')
		self.assertIn("Magic[4] = {'V', 'S', 'I', 'C'}", vsic_hdr)
		m_vsic = re.search(r'FormatVersion\s*=\s*(\d+)\s*;', vsic_hdr)
		self.assertIsNotNone(m_vsic)
		self.assertEqual(int(m_vsic.group(1)), 3)

		emit_hdr = (REPO / 'VeroScript/Private/Compiler/VeroScriptEmissionCache.h').read_text(encoding='utf-8')
		m_emit_proof = re.search(r'EmissionProofFormatVersion\s*=\s*(\d+)\s*;', emit_hdr)
		self.assertIsNotNone(m_emit_proof)
		self.assertEqual(int(m_emit_proof.group(1)), 3)
		self.assertIn('EmissionProofDomain = "proof:v3"', emit_hdr)

		cli_src = (REPO / 'VeroScriptCli/Private/VeroScriptCli.cpp').read_text(encoding='utf-8')
		self.assertNotIn('VSIC v1', cli_src)
		self.assertNotIn('VSIC v2', cli_src)

		cpp_cache = (REPO / 'Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp').read_text(encoding='utf-8')
		self.assertIn('vs-env-proof-v1', cpp_cache)

		for locale in ('en-US', 'de-DE', 'es-ES', 'fr-FR', 'it-IT', 'ja-JP', 'ko-KR', 'pt-BR', 'ru-RU', 'zh-CN', 'zh-TW'):
			doc = REPO / f'Resources/Docs/Developer/{locale}/version-contracts.md'
			self.assertTrue(doc.is_file(), f'Missing centralized contract doc for {locale}')
			text = doc.read_text(encoding='utf-8')
			self.assertIn('VSBC', text)
			self.assertIn('0x00000102', text)
			self.assertIn('1.1', text)

	def test_j6_cache_and_proof_docs_aligned_with_headers(self):
		vsic_ver, proof_ver = read_header_cache_contract_versions(REPO)
		verify_j6_cache_docs(REPO, vsic_ver, proof_ver, locales=J6_DOC_LOCALES)

	def test_j6_cache_docs_drift_detected_on_temp_copy(self):
		vsic_ver, proof_ver = read_header_cache_contract_versions(REPO)
		all_templates = sorted(set(J6_VSIC_DOC_TEMPLATES) | set(J6_PROOF_DOC_TEMPLATES))

		with tempfile.TemporaryDirectory() as tmp:
			tmp_root = Path(tmp)
			for locale in J6_DOC_LOCALES:
				for tpl in all_templates:
					rel = tpl.format(locale=locale)
					dst = tmp_root / rel
					dst.parent.mkdir(parents=True, exist_ok=True)
					shutil.copy2(REPO / rel, dst)

			# Baseline temp copy passes.
			verify_j6_cache_docs(tmp_root, vsic_ver, proof_ver, locales=J6_DOC_LOCALES)

			# Corrupt VSIC version on CLI doc -> must fail naming the page and expected tag.
			cli_doc = tmp_root / 'VeroScriptCli/Resources/Docs/User/en-US/index.md'
			orig_cli = cli_doc.read_text(encoding='utf-8')
			cli_doc.write_text(orig_cli.replace(f'VSIC v{vsic_ver}', f'VSIC v{vsic_ver - 1}'), encoding='utf-8')
			with self.assertRaisesRegex(AssertionError, r'VeroScriptCli/Resources/Docs/User/en-US/index\.md'):
				verify_j6_cache_docs(tmp_root, vsic_ver, proof_ver, locales=J6_DOC_LOCALES)
			cli_doc.write_text(orig_cli, encoding='utf-8')

			# Corrupt CompileInputProofVersion on Build doc -> must fail naming the page.
			build_doc = tmp_root / 'VeroScriptBuild/Resources/Docs/User/zh-CN/index.md'
			orig_build = build_doc.read_text(encoding='utf-8')
			build_doc.write_text(
				orig_build.replace(f'CompileInputProofVersion = {proof_ver}', f'CompileInputProofVersion = {proof_ver - 1}'),
				encoding='utf-8',
			)
			with self.assertRaisesRegex(AssertionError, r'VeroScriptBuild/Resources/Docs/User/zh-CN/index\.md'):
				verify_j6_cache_docs(tmp_root, vsic_ver, proof_ver, locales=J6_DOC_LOCALES)


if __name__ == '__main__':
	unittest.main()
