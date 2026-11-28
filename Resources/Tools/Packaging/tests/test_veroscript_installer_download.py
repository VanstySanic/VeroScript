# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import hashlib
import io
import json
import plistlib
import sys
from pathlib import Path
import stat
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock, patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from installer_fixtures import installer_apphost, installer_payload
from test_veroscript_release import elf
from test_veroscript_mobile import macho
from veroscript_business_release import load_versions
from veroscript_installer import package_unix_installer, verify_apphost, verify_linux_download, verify_installer_download
import veroscript_macos_installer as macos
from veroscript_release import verify_release, write_manifest, digest
from veroscript_release_plan import release_plan

REPO = Path(__file__).resolve().parents[4]


class InstallerDownloadTests(unittest.TestCase):
	def setUp(self):
		work = tempfile.TemporaryDirectory()
		self.addCleanup(work.cleanup)
		self.root = Path(work.name).resolve()
		self.program = self.root / 'VeroScriptInstaller'
		self.payload = b'content' * (1024 * 384)
		self.checksum = hashlib.sha256(self.payload).hexdigest()

	def test_portable_audit_reads_multiple_compressed_parts(self):
		self.program.write_bytes(installer_apphost(elf('arm64'), self.payload, parts=2, compress=True))
		self.assertEqual(verify_apphost(self.program, 'linux-arm64', self.checksum), self.checksum)
		with self.assertRaisesRegex(ValueError, 'architecture mismatch'):
			verify_apphost(self.program, 'linux-x64', self.checksum)
		with self.assertRaisesRegex(ValueError, 'verified bundle SHA-256'):
			verify_apphost(self.program, 'linux-arm64', 'b' * 64)

	def test_tampered_content_does_not_match_assembly_metadata(self):
		self.program.write_bytes(installer_apphost(elf(), b'changed payload', checksum=self.checksum))
		with self.assertRaisesRegex(ValueError, 'verified bundle SHA-256'):
			verify_apphost(self.program, 'linux-x64')

	def test_source_audit_checks_the_windows_icon_even_after_a_cached_payload_audit(self):
		from test_veroscript_executable_icons import pe_with_icon
		program = self.root / 'VeroScriptRuntimeInstaller-0.1.1-win-arm64.exe'
		official = REPO / 'Resources/Assets/icons/veroscript-icon.ico'
		stale = REPO / 'Resources/Assets/file-associations/icons/veroscript-source.ico'
		payload = installer_payload('Runtime', '0.1.1', 'win-arm64')
		program.write_bytes(installer_apphost(pe_with_icon(official, 'arm64'), payload))
		verify_installer_download(program, 'Runtime', '0.1.1', 'win-arm64', digest(program), REPO)
		program.write_bytes(installer_apphost(pe_with_icon(stale, 'arm64'), payload))
		verify_installer_download(program, 'Runtime', '0.1.1', 'win-arm64', digest(program))
		with self.assertRaisesRegex(ValueError, 'Missing/stale Windows executable icon'):
			verify_installer_download(program, 'Runtime', '0.1.1', 'win-arm64', digest(program), REPO)

	def test_linux_wrap_preserves_permission_and_does_not_publish_a_failed_replacement(self):
		payload = installer_payload('Runtime', '0.1.1', 'linux-x64', self.payload)
		checksum = hashlib.sha256(payload).hexdigest()
		self.program.write_bytes(installer_apphost(elf(), payload))
		output = self.root / 'downloads'
		arguments = (REPO, self.program, output, 'Runtime', '0.1.1', 'linux-x64')
		archive = package_unix_installer(*arguments, checksum)
		self.assertEqual(list(output.iterdir()), [archive])
		self.assertEqual(verify_linux_download(archive, 'linux-x64'), checksum)
		previous = archive.read_bytes()
		self.program.write_bytes(installer_apphost(elf(), b'changed payload'))
		with self.assertRaisesRegex(ValueError, 'verified bundle SHA-256'):
			package_unix_installer(*arguments, checksum)
		self.assertEqual(list(output.iterdir()), [archive])
		self.assertEqual(archive.read_bytes(), previous)

	def test_apphost_reads_manifest_across_parts_and_rejects_relabeling(self):
		for compress in (False, True):
			with self.subTest(compress=compress):
				payload = installer_payload('CoreSDK', '0.1.2', 'linux-x64', self.payload)
				self.program.write_bytes(installer_apphost(elf(), payload, parts=3, compress=compress))
				checksum = hashlib.sha256(payload).hexdigest()
				self.assertEqual(verify_apphost(self.program, 'linux-x64', checksum, product=('CoreSDK', '0.1.2')), checksum)
				for product in (('Runtime', '0.1.2'), ('CoreSDK', '0.1.1')):
					with self.assertRaisesRegex(ValueError, 'manifest does not match'):
						verify_apphost(self.program, 'linux-x64', checksum, product=product)
		payload = installer_payload('CoreSDK', '0.1.2', 'linux-arm64')
		self.program.write_bytes(installer_apphost(elf(), payload))
		with self.assertRaisesRegex(ValueError, 'manifest does not match'):
			verify_apphost(self.program, 'linux-x64', product=('CoreSDK', '0.1.2'))

	def test_apphost_rejects_invalid_payload_even_when_bundle_hash_matches(self):
		data = b'fixture file'
		with zipfile.ZipFile(io.BytesIO(installer_payload('Runtime', '0.1.2', 'linux-x64', data))) as archive:
			manifest = archive.read('manifest.json')
		linked = zipfile.ZipInfo('payload/fixture.txt')
		linked.external_attr = (stat.S_IFLNK | 0o777) << 16
		for files, error in (
				([('payload/fixture.txt', b'changed file')], 'file SHA-256 mismatch'),
				([('payload/fixture.txt', b'short')], 'file size mismatch'),
				([('payload/fixture.txt', data), ('payload/extra.txt', data)], 'inventories differ'),
				([(linked, data)], 'linked or invalid installer ZIP entry')):
			with self.subTest(error=error):
				output = io.BytesIO()
				with zipfile.ZipFile(output, 'w') as archive:
					archive.writestr('manifest.json', manifest)
					for name, content in files:
						archive.writestr(name, content)
				payload = output.getvalue()
				self.program.write_bytes(installer_apphost(elf(), payload))
				with self.assertRaisesRegex(ValueError, error):
					verify_apphost(self.program, 'linux-x64', hashlib.sha256(payload).hexdigest(), product=('Runtime', '0.1.2'))

	def test_macos_static_audit_never_runs_the_contained_installer(self):
		volume = self.root / 'volume'
		app = volume / macos.application_name('Runtime')
		program = app / 'Contents/MacOS/VeroScriptInstaller'
		icon = app / 'Contents/Resources/VeroScript.icns'
		program.parent.mkdir(parents=True)
		icon.parent.mkdir()
		target, version = 'macos-x64', '0.1.2'
		payload = installer_payload('Runtime', version, target)
		program.write_bytes(installer_apphost(macho(cpu=0x1000007, platform=1), payload))
		icon.write_bytes(b'fixture icon')
		plist = app / 'Contents/Info.plist'
		plist.write_bytes(plistlib.dumps(macos.bundle_info('Runtime', version, program.name)))
		(volume / 'installer-distribution.json').write_text(json.dumps({
			'schemaVersion': 1, 'business': 'Runtime', 'version': version, 'target': target,
			'executableSha256': digest(program), 'iconSha256': digest(icon),
			'signing': 'ad-hoc', 'notarized': False,
		}), encoding='utf-8')
		image = self.root / 'download.dmg'
		image.write_bytes(b'koly' + bytes(508))
		mounted = MagicMock()
		mounted.return_value.__enter__.return_value = volume
		plain_entry = macos._plain_entry
		def entry(path):
			return SimpleNamespace(st_mode=stat.S_IFREG | 0o755) if path == program else plain_entry(path)
		with (patch.object(macos, 'sys', SimpleNamespace(platform='darwin')),
				patch.object(macos, '_VERIFIED_IMAGES', {}),
				patch.object(macos, 'mounted_contents', mounted),
				patch.object(macos, '_plain_entry', side_effect=entry),
				patch.object(macos.subprocess, 'run') as run):
			macos.verify_disk_image(image, 'Runtime', version, target)
		run.assert_called_once_with(['/usr/bin/codesign', '--verify', '--deep', '--strict', str(app)],
			check=True, stdout=macos.subprocess.DEVNULL)

	def test_macos_archive_preflight_rejects_links_before_extraction(self):
		for details in ('Mode = lrwxrwxrwx', 'Hard Link = fixture.txt', 'Mode = prw-r--r--'):
			with self.subTest(details=details):
				listing = '\n----------\nPath = fixture\nSize = 0\n' + details + '\n'
				with (patch.object(macos, '_sevenzip', return_value='7z'),
						patch.object(macos.subprocess, 'check_output', return_value=listing),
						patch.object(macos.subprocess, 'run') as extract):
					with self.assertRaisesRegex(ValueError, 'Links and special files'):
						macos._extract_with_7zip(self.root / 'download.dmg', self.root / 'output')
				extract.assert_not_called()

	def test_macos_plan_and_verifier_require_dmg_on_both_architectures(self):
		targets = ['macos-x64', 'macos-arm64']
		config = load_versions(REPO)
		version = config['businesses']['Runtime']
		plan = release_plan(REPO, config, targets, ['Runtime'])['directories']['Release']['Runtime']
		for target in targets:
			with self.subTest(target=target):
				name = f'VeroScriptRuntimeInstaller-{version}-{target}'
				self.assertEqual(list(plan[target][version]['installers']), [name + '.dmg'])
				candidate = self.root / target
				(candidate / 'installer').mkdir(parents=True)
				(candidate / 'installer' / (name + '.tar.gz')).write_bytes(b'wrong container')
				write_manifest(candidate, version, target, '0' * 64)
				with self.assertRaisesRegex(ValueError, 'Unexpected/missing release products'):
					verify_release(candidate, businesses={'Runtime'}, partial_businesses={'Runtime'})
