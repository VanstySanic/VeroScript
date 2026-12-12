# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from foundation_fixtures import foundation_files
from test_veroscript_release import elf
from veroscript_foundation_packages import create_installable_foundation, verify_installable_foundation, ENTRY_IDS, native_path
from veroscript_module_packages import NATIVE_DEPENDENCIES, shared_files
from veroscript_products import FOUNDATION_BUSINESSES, FOUNDATION_PACKAGE_NAMES
from veroscript_release import archive_entries, archive_tree, digest


class FoundationInstallableTests(unittest.TestCase):
	def test_sdk_and_installable_products_have_separate_layouts_and_keep_runtime_contracts(self):
		self.check_installable_contract('0.2.1', gui_adapter=False)

	def test_gui_adapter_publishes_and_requires_its_complete_installed_contract(self):
		self.check_installable_contract('0.3.1', gui_adapter=True)

	def check_installable_contract(self, product_version, *, gui_adapter):
		with tempfile.TemporaryDirectory(prefix='vero foundation 包 ') as temporary:
			repo = Path(temporary)
			versions = dict.fromkeys(FOUNDATION_BUSINESSES, product_version)
			roots = {}
			context = {'os': 'linux', 'arch': 'x64', 'environment': 'desktop', 'core': product_version,
					   'coreBuild': 'b' * 64, 'abis': {'native-extension': 'matched-extension'}}
			gui_script = 'share/VeroScriptGui/Resources/Scripts/VeroScriptGui.vs'
			for business in FOUNDATION_BUSINESSES:
				sdk = repo / 'sdk' / (FOUNDATION_PACKAGE_NAMES[business] + f'-{product_version}-linux-x64')
				for name, data in foundation_files(business, versions, 'linux-x64', elf(), b'license').items():
					path = sdk / name
					path.parent.mkdir(parents=True, exist_ok=True)
					path.write_bytes(data)
				if business in ENTRY_IDS:
					path = sdk / native_path(business, 'linux-x64')
					path.parent.mkdir(parents=True, exist_ok=True)
					path.write_bytes(elf())
				if business == 'Gui' and gui_adapter:
					path = sdk / gui_script
					path.parent.mkdir(parents=True, exist_ok=True)
					path.write_text('namespace VS::Gui {}\n', encoding='utf-8')
				roots[business] = sdk
			def describe(command, **kwargs):
				if command[1] == 'target':
					return json.dumps(context)
				business = next(key for key, value in roots.items() if Path(command[2]).is_relative_to(value))
				catalog = {'version': 1}
				if business == 'Gui' and gui_adapter:
					roles = ['bindings', 'compiler', 'provider', 'cli']
					backends = [{'service': 'application-prepare', 'id': 'gui', 'module': 'veroscript-gui-tools'}]
					catalog['types'] = [{'name': 'VS.Gui.__NativeWidget', 'members': [{'name': 'Create'}]}]
				elif business == 'Gui':
					roles, backends = ['cli'], []
				else:
					roles = ['bindings', 'provider'] if business in {'Sdl3', 'FontBackend'} else ['provider']
					backends = [{'service': business.lower(), 'id': business.lower(), 'module': ENTRY_IDS[business]}]
				Path(command[5]).write_text(json.dumps(catalog), encoding='utf-8')
				return json.dumps({'id': ENTRY_IDS[business], 'componentVersion': product_version, 'target': context,
					'coreBuild': context['coreBuild'], 'abi': context['abis']['native-extension'], 'roles': roles,
					'backends': backends})
			def pack(command, *, check):
				stage = Path(command[3])
				output = Path(command[4].removeprefix('--output='))
				output.parent.mkdir(parents=True, exist_ok=True)
				with zipfile.ZipFile(output, 'w') as archive:
					for path in stage.rglob('*'):
						if path.is_file():
							archive.write(path, path.relative_to(stage).as_posix())
			with patch('veroscript_foundation_packages.subprocess.check_output', side_effect=describe), \
					patch('veroscript_foundation_packages.subprocess.run', side_effect=pack):
				create_installable_foundation(repo, roots, repo / 'out', versions, 'linux-x64', repo / 'tool')
			for business, sdk in roots.items():
				output = repo / 'out/modules' / (sdk.name + '.vspkg')
				entries = archive_entries(output)
				verify_installable_foundation(entries, business, product_version, 'linux-x64')
				self.assertIn('veroscript-package.json', entries)
				self.assertFalse((sdk / 'veroscript-package.json').exists())
				self.assertFalse(any(path.startswith('include/') for path in entries))
				manifest = json.loads(entries['veroscript-package.json'][0])
				self.assertNotIn('CoreSDK', manifest['dependencies'])
				if business in ENTRY_IDS or manifest['entries']['libraries']:
					self.assertEqual(manifest['target']['coreBuild'], context['coreBuild'])
					self.assertEqual(manifest['requires']['core'], context['core'])
				else:
					self.assertNotIn('coreBuild', manifest['target'])
					self.assertNotIn('requires', manifest)
				pins = manifest.get('extensions', {}).get(NATIVE_DEPENDENCIES, {})
				self.assertEqual(pins, {
					name: digest(repo / 'out/modules' / f'{name}-{product_version}-linux-x64.vspkg')
					for name in manifest['dependencies']})
				portable = repo / (sdk.name + '.tar.gz')
				archive_tree(sdk, portable)
				self.assertTrue(all(path.startswith(sdk.name + '/') for path in archive_entries(portable)))
				modified = dict(entries)
				modified['include/development.h'] = (b'header', 0)
				with self.assertRaisesRegex(ValueError, 'SDK-only'):
					verify_installable_foundation(modified, business, product_version, 'linux-x64')
				if business == 'Gui' and gui_adapter:
					self.assertEqual(manifest['entries']['modules'], {'VeroScriptGui.vs': gui_script})
					self.assertEqual(manifest['entries']['native'][0]['commandLine']['commands'],
									 ['gui-check', 'gui-compile', 'gui-preview'])
					self.assertEqual(manifest['entries']['backendOptions']['gui-backend'], 'gui')
					self.assertIs(manifest['entries']['native'][0]['analysisSafe'], True)
					metadata_only = json.loads(entries['veroscript-package.json'][0])
					metadata_only['entries']['native'][0].pop('analysisSafe')
					modified = dict(entries, **{
						'veroscript-package.json': (json.dumps(metadata_only).encode(), 0)})
					with self.assertRaisesRegex(ValueError, 'adapter declarations mismatch'):
						verify_installable_foundation(modified, business, product_version, 'linux-x64')
					for field in ('modules', 'backendOptions', 'backends'):
						with self.subTest(missing=field):
							bad = json.loads(entries['veroscript-package.json'][0])
							bad['entries'][field] = {}
							modified = dict(entries, **{'veroscript-package.json': (json.dumps(bad).encode(), 0)})
							with self.assertRaises(ValueError):
								verify_installable_foundation(modified, business, product_version, 'linux-x64')
					catalog = manifest['entries']['native'][0]['catalog']
					modified = dict(entries, **{catalog: (b'{"version":1}', 0)})
					with self.assertRaisesRegex(ValueError, 'nonempty GUI binding catalog'):
						verify_installable_foundation(modified, business, product_version, 'linux-x64')
					modified = dict(entries, **{gui_script: (b'', 0)})
					with self.assertRaisesRegex(ValueError, 'requires a public script module'):
						verify_installable_foundation(modified, business, product_version, 'linux-x64')
					manifest['entries']['native'][0]['roles'] = ['cli']
					modified = dict(entries, **{'veroscript-package.json': (json.dumps(manifest).encode(), 0)})
					with self.assertRaisesRegex(ValueError, 'native entry mismatch'):
						verify_installable_foundation(modified, business, product_version, 'linux-x64')

	def test_internal_soname_aliases_are_selected_and_external_library_links_are_rejected(self):
		with tempfile.TemporaryDirectory() as temporary:
			root = Path(temporary)
			sdk = root / 'sdk'
			sdk.mkdir()
			library = sdk / 'libSDL3.so.0.4.0'
			library.write_bytes(elf())
			try:
				(sdk / 'libSDL3.so.0').symlink_to(library.name)
			except OSError as error:
				self.skipTest(str(error))
			self.assertEqual(len(shared_files(sdk)), 1)
			self.assertEqual(len(shared_files(sdk, aliases=True)), 2)
			(root / 'outside.so').write_bytes(elf())
			(sdk / 'outside.so').symlink_to(root / 'outside.so')
			with self.assertRaisesRegex(ValueError, 'escapes'):
				shared_files(sdk)

	def test_cef_installable_supports_both_stub_and_full_sdk_runtime(self):
		from veroscript_foundation import payload_id
		with tempfile.TemporaryDirectory() as temporary:
			repo = Path(temporary)
			context = {'os': 'linux', 'arch': 'x64', 'environment': 'desktop', 'core': '0.6.1',
					   'coreBuild': 'b' * 64, 'abis': {'native-extension': 'matched-extension'}}
			def pack(command, *, check):
				stage = Path(command[3])
				output = Path(command[4].removeprefix('--output='))
				output.parent.mkdir(parents=True, exist_ok=True)
				with zipfile.ZipFile(output, 'w') as archive:
					for path in stage.rglob('*'):
						if path.is_file():
							archive.write(path, path.relative_to(stage).as_posix())
			for full_sdk in (False, True):
				with self.subTest(full_sdk=full_sdk):
					sdk = repo / f'cef-sdk-{full_sdk}'
					(sdk / 'licenses/CEF').mkdir(parents=True)
					(sdk / 'LICENSE').write_bytes(b'MIT')
					(sdk / 'licenses/CEF/NOTICE.txt').write_bytes(b'CEF notice')
					if full_sdk:
						(sdk / 'bin/locales').mkdir(parents=True)
						(sdk / 'bin/VeroScriptCefHelper').write_bytes(elf())
						(sdk / 'bin/libcef.so').write_bytes(elf())
						(sdk / 'bin/icudtl.dat').write_bytes(b'icu')
						(sdk / 'bin/resources.pak').write_bytes(b'pak')
						(sdk / 'bin/v8_context_snapshot.bin').write_bytes(b'v8')
						(sdk / 'bin/locales/en-US.pak').write_bytes(b'en')
					meta = {'schemaVersion': 1, 'business': 'CEF', 'name': 'vs-cef', 'version': '0.6.1',
							'target': 'linux-x64', 'profile': 'native-sdk', 'dependencies': {},
							'dependencyBuildIds': {}, 'payloadFiles': {'LICENSE': digest(sdk / 'LICENSE'),
							'licenses/CEF/NOTICE.txt': digest(sdk / 'licenses/CEF/NOTICE.txt')}}
					meta['payloadId'] = payload_id(meta)
					(sdk / 'veroscript-module.json').write_text(json.dumps(meta), encoding='utf-8')
					out = repo / f'out-{full_sdk}'
					with patch('veroscript_foundation_packages.subprocess.check_output', return_value=json.dumps(context)), \
							patch('veroscript_foundation_packages.subprocess.run', side_effect=pack):
						create_installable_foundation(repo, {'CEF': sdk}, out, {'CEF': '0.6.1'}, 'linux-x64', repo / 'tool')
					vspkg = out / 'modules/vs-cef-0.6.1-linux-x64.vspkg'
					entries = archive_entries(vspkg)
					verify_installable_foundation(entries, 'CEF', '0.6.1', 'linux-x64')
					if full_sdk:
						for expected in ('bin/VeroScriptCefHelper', 'bin/libcef.so', 'bin/icudtl.dat',
										 'bin/resources.pak', 'bin/v8_context_snapshot.bin', 'bin/locales/en-US.pak'):
							self.assertIn(expected, entries)
						missing_helper = {k: v for k, v in entries.items() if k != 'bin/VeroScriptCefHelper'}
						with self.assertRaisesRegex(ValueError, 'requires bin/VeroScriptCefHelper'):
							verify_installable_foundation(missing_helper, 'CEF', '0.6.1', 'linux-x64')
					else:
						self.assertNotIn('bin/VeroScriptCefHelper', entries)


if __name__ == '__main__':
	unittest.main()
