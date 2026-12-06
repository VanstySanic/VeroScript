# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import io
import json
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from veroscript_business_release import artifact_business, artifact_scope, destination_name
from veroscript_language_distributions import language_support, verify_language_artifact, verify_language_inventory


class LanguageDistributionTests(unittest.TestCase):
	def test_language_formats_are_classified_separately_from_python(self):
		for name, business, role in (
			('veroscript-0.3.1-win-x64.tgz', 'JavaScript', 'packages'),
			('veroscript-typescript-0.3.1.tgz', 'TypeScript', 'packages'),
			('VeroScriptTypeScriptTools-0.3.1-linux-x64.tar.gz', 'TypeScript', 'sdks'),
			('VeroScriptLuaSDK-0.3.1-macos-x64.tar.gz', 'Lua', 'sdks'),
			('veroscript-0.3.1.crate', 'Rust', 'packages'),
			('VeroScript.VisualBasic.0.3.1.snupkg', 'VisualBasic', 'symbols'),
		):
			with self.subTest(name=name):
				self.assertEqual(artifact_business(name), business)
				self.assertEqual(artifact_scope(name, business, 'win-x64'), 'any')
				self.assertEqual(destination_name(name, business), f'{role}/{name}')
		self.assertEqual(artifact_business('veroscript-0.3.1.tar.gz'), 'Python')
		self.assertEqual(language_support('veroscript-0.3.1-linux-x64.tgz', 'JavaScript', '0.3.1'), ('linux-x64',))
		with self.assertRaisesRegex(ValueError, 'filename/version'):
			language_support('veroscript-0.3.1-macos-x86.tgz', 'JavaScript', '0.3.1')

	def test_typescript_requires_the_portable_package_and_aot_tool(self):
		portable = 'veroscript-typescript-0.3.1.tgz'
		tool = 'VeroScriptTypeScriptTools-0.3.1-win-x64.zip'
		verify_language_inventory('TypeScript', '0.3.1', [portable, tool])
		with self.assertRaisesRegex(ValueError, 'native host download'):
			verify_language_inventory('TypeScript', '0.3.1', [portable])
		with self.assertRaisesRegex(ValueError, 'ecosystem downloads'):
			verify_language_inventory('TypeScript', '0.3.1', [tool])

	def test_type_script_tarball_reads_metadata_from_the_payload(self):
		with tempfile.TemporaryDirectory() as temporary:
			package = Path(temporary) / 'veroscript-typescript-0.3.1.tgz'
			meta = {'name': 'veroscript-typescript', 'version': '0.3.1', 'license': 'MIT',
				'main': 'index.cjs', 'types': 'index.d.cts', 'dependencies': {'typescript': '5.9.3'},
				'peerDependencies': {'veroscript': '0.3.1'}}

			def write():
				files = {'LICENSE': b'mit', 'package.json': json.dumps(meta).encode(),
					'index.cjs': b'exports.runtime = {}', 'index.d.cts': b'declare const runtime: object'}
				with tarfile.open(package, 'w:gz') as archive:
					for name, data in files.items():
						item = tarfile.TarInfo('package/' + name)
						item.size = len(data)
						archive.addfile(item, io.BytesIO(data))

			write()
			self.assertIn('linux-x64', verify_language_artifact(package, 'TypeScript', '0.3.1'))
			meta['version'] = '0.3.2'
			write()
			with self.assertRaisesRegex(ValueError, 'metadata'):
				verify_language_artifact(package, 'TypeScript', '0.3.1')
