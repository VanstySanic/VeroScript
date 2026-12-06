# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import hashlib
import importlib.util
import io
import json
import plistlib
import sys
from pathlib import Path
import stat
import tarfile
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
from veroscript_installer import (EMPTY_APPHOST_DIAGNOSTIC, EXTERNAL_PAYLOAD_NAME, export_installer_maintenance,
	installer_bundle_property, linux_installer_publish_can_retry, package_unix_installer, signed_installer_inventory,
	verify_apphost, verify_installer_download, verify_linux_download)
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

	def test_maintenance_content_is_bound_to_installer(self):
		from test_veroscript_executable_icons import pe_with_icon
		icon = REPO / 'Resources/Assets/icons/veroscript-icon.ico'
		native = pe_with_icon(icon, 'x86')
		extracted = self.root / 'maintenance.exe'
		self.program.write_bytes(installer_apphost(native, self.payload, maintenance=native))
		self.assertEqual(verify_apphost(self.program, 'win-x86'), self.checksum)
		self.assertTrue(export_installer_maintenance(self.program, 'win-x86', extracted))
		self.assertEqual(extracted.read_bytes(), native)
		for content, checksum in ((native, 'a' * 64), (pe_with_icon(icon, 'arm64'), None)):
			self.program.write_bytes(installer_apphost(native, self.payload, maintenance=content, maintenance_checksum=checksum))
			with self.assertRaisesRegex(ValueError, 'maintenance executable checksum or architecture'):
				verify_apphost(self.program, 'win-x86')

	def test_desktop_cross_rechecks_both_final_windows_signatures(self):
		from test_veroscript_executable_icons import pe_with_icon
		script = REPO / 'Resources/Tools/Packaging/package-veroscript-desktop-cross.py'
		spec = importlib.util.spec_from_file_location('desktop_cross', script)
		cross = importlib.util.module_from_spec(spec)
		spec.loader.exec_module(cross)
		native = pe_with_icon(REPO / 'Resources/Assets/icons/veroscript-icon.ico', 'x86')
		release = object.__new__(cross.DesktopCrossRelease)
		release.work, release.target, release.require_signed_installers = self.root, 'win-x86', True
		checked = []

		def verify(executable, *, verify_only):
			self.assertTrue(verify_only)
			checked.append((executable, executable.read_bytes()))

		release.sign_windows_installer = verify
		outer_bytes = installer_apphost(native, self.payload, maintenance=native)
		self.program.write_bytes(outer_bytes)
		release.verify_windows_installer_signatures(self.program)
		self.assertEqual(checked[0], (self.program, outer_bytes))
		self.assertEqual(checked[1][0].name, 'VeroScriptInstaller.Maintenance.exe')
		self.assertEqual(checked[1][1], native)
		self.assertFalse(checked[1][0].exists())

		def fail_inner(executable, *, verify_only):
			verify(executable, verify_only=verify_only)
			if executable != self.program:
				raise RuntimeError('invalid inner signature')

		release.sign_windows_installer = fail_inner
		with self.assertRaisesRegex(RuntimeError, 'invalid inner signature'):
			release.verify_windows_installer_signatures(self.program)
		self.program.write_bytes(installer_apphost(native, self.payload))
		with self.assertRaisesRegex(ValueError, 'missing the maintenance executable'):
			release.verify_windows_installer_signatures(self.program)

	def test_signed_release_scope_preserves_history_and_rejects_omissions(self):
		from veroscript_products import installer_filename
		(self.root / 'release-index.json').touch()
		(self.root / 'indexes').mkdir()
		index = self.root / 'indexes' / 'win-x86.json'
		refs, files = [], []
		for version in ('0.2.1', '0.3.1'):
			leaf = self.root / 'Runtime' / 'win-x86' / version
			(leaf / 'installers').mkdir(parents=True)
			path = leaf / 'installers' / installer_filename('Runtime', version, 'win-x86')
			path.touch()
			manifest = leaf / 'release-manifest.json'
			manifest.write_text(json.dumps({'artifacts': [{'role': 'installers', 'path': path.relative_to(leaf).as_posix()}]}))
			refs.append({'target': 'win-x86', 'version': version, 'manifest': manifest.relative_to(self.root).as_posix()})
			files.append(path)
		index.write_text(json.dumps({'businesses': {'Runtime': {'manifests': refs}}}))
		self.assertEqual(signed_installer_inventory(self.root, 'win-x86', {'Runtime': '0.3.1'}), [files[1]])
		self.assertEqual(signed_installer_inventory(self.root, 'win-x86'), files)
		with self.assertRaisesRegex(ValueError, 'empty or incomplete'):
			signed_installer_inventory(self.root, 'win-x86', {'Runtime': '0.3.1', 'CoreSDK': '0.3.1'})
		files[1].unlink()
		with self.assertRaisesRegex(ValueError, 'installer is missing'):
			signed_installer_inventory(self.root, 'win-x86', {'Runtime': '0.3.1'})

	def test_apphost_header_and_content_offsets_cross_two_gib_without_allocation(self):
		import struct
		from veroscript_installer import BUNDLE_SIGNATURE, _bundle_entries, _entry_chunks

		class SparseApphost:
			def __init__(self, regions, size):
				self.regions, self.size, self.position = regions, size, 0

			def seek(self, position, whence=0):
				self.position = position + (self.size if whence == 2 else 0)
				return self.position

			def tell(self):
				return self.position

			def read(self, count):
				end = min(self.position + count, self.size)
				result = bytearray(end - self.position)
				for offset, content in self.regions:
					start, stop = max(offset, self.position), min(offset + len(content), end)
					if start < stop:
						result[start - self.position:stop - self.position] = content[start - offset:stop - offset]
				self.position = end
				return bytes(result)

		for entry_pos in (2**31 - 1, 2**31, 2**31 + 1):
			with self.subTest(entry_pos=entry_pos):
				header_pos = entry_pos + 68
				host = elf() + struct.pack('<q', header_pos) + BUNDLE_SIGNATURE
				header = struct.pack('<IIi', 6, 0, 1) + b'\x07fixture' + bytes(40)
				header += struct.pack('<qqqB', entry_pos, 4, 0, 0) + b'\x05chunk'
				stream = SparseApphost([(0, host), (entry_pos, b'data'), (header_pos, header)], header_pos + len(header))
				entries = _bundle_entries(stream)
				self.assertEqual(entries['chunk'][0], entry_pos)
				self.assertEqual(b''.join(_entry_chunks(stream, entries['chunk'])), b'data')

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

	def test_linux_external_zip_is_bound_and_wrapped_with_the_apphost(self):
		payload = installer_payload('CoreSDK', '0.3.1', 'linux-x64')
		checksum = hashlib.sha256(payload).hexdigest()
		self.program.write_bytes(installer_apphost(elf(), payload, external=True))
		sidecar = self.root / EXTERNAL_PAYLOAD_NAME
		sidecar.write_bytes(payload)
		product = ('CoreSDK', '0.3.1')
		with self.assertRaisesRegex(ValueError, 'bundle layout'):
			verify_apphost(self.program, 'linux-x64')
		self.assertEqual(verify_apphost(self.program, 'linux-x64', checksum, product=product, external_payload=sidecar), checksum)
		with self.assertRaisesRegex(ValueError, 'manifest does not match'):
			verify_apphost(self.program, 'linux-x64', checksum, product=('CoreSDK', '0.3.0'), external_payload=sidecar)
		output = self.root / 'downloads'
		args = (REPO, self.program, output, *product, 'linux-x64', checksum)
		archive = package_unix_installer(*args, external_payload=sidecar)
		with tarfile.open(archive, 'r:gz') as wrapper:
			self.assertEqual([(entry.name, entry.mode) for entry in wrapper], [
				(archive.name.removesuffix('.tar.gz'), 0o755), (EXTERNAL_PAYLOAD_NAME, 0o644)])
		self.assertEqual(verify_linux_download(archive, 'linux-x64', checksum, product=product), checksum)
		previous = archive.read_bytes()
		sidecar.write_bytes(installer_payload('CoreSDK', '0.3.1', 'linux-x64', b'replaced'))
		with self.assertRaisesRegex(ValueError, 'verified bundle SHA-256'):
			package_unix_installer(*args, external_payload=sidecar)
		self.assertEqual(archive.read_bytes(), previous)

	def test_linux_external_tar_requires_fixed_mode_and_only_two_regular_files(self):
		payload = installer_payload('Runtime', '0.3.1', 'linux-x64')
		host = installer_apphost(elf(), payload, external=True)
		path = self.root / 'Installer.tar.gz'
		for name, mode, extra, error in (
				('Wrong.zip', 0o644, False, 'ZIP member'),
				(EXTERNAL_PAYLOAD_NAME, 0o755, False, 'ZIP member'),
				(EXTERNAL_PAYLOAD_NAME, 0o644, True, 'Unexpected member')):
			with self.subTest(name=name, mode=mode, extra=extra), tarfile.open(path, 'w:gz') as wrapper:
				for filename, entry_mode, data in [('Installer', 0o755, host), (name, mode, payload)] + (
						[('Unexpected', 0o644, b'extra')] if extra else []):
					entry = tarfile.TarInfo(filename)
					entry.mode = entry_mode
					entry.size = len(data)
					wrapper.addfile(entry, io.BytesIO(data))
			with self.assertRaisesRegex(ValueError, error):
				verify_linux_download(path, 'linux-x64')

	def test_linux_external_selection_and_zero_apphost_retry_are_narrow(self):
		for size, expected in ((2**31 - 1, 'InstallerBundleArchive'), (2**31, 'InstallerExternalBundleArchive')):
			with patch('veroscript_installer.Path.stat', return_value=SimpleNamespace(st_size=size)):
				self.assertEqual(installer_bundle_property('a.zip', 'linux-x64'), f'-p:{expected}=a.zip')
				self.assertEqual(installer_bundle_property('a.zip', 'macos-x64'), '-p:InstallerBundleArchive=a.zip')
		self.assertEqual(installer_bundle_property('a.zip', 'linux-x64', force_external=True),
			'-p:InstallerExternalBundleArchive=a.zip')
		with self.assertRaisesRegex(ValueError, 'requires a Linux target'):
			installer_bundle_property('a.zip', 'win-x64', force_external=True)
		diagnostic = ('/root/VeroScriptInstaller/App/InstallerBundleContent.targets(110,3): error : '
			+ EMPTY_APPHOST_DIAGNOSTIC + ' [/root/VeroScriptInstaller/App/VeroScriptInstaller.csproj]')
		self.assertFalse(linux_installer_publish_can_retry('linux-x64', self.program, diagnostic))
		self.program.touch()
		self.assertTrue(linux_installer_publish_can_retry('linux-x64', self.program, diagnostic.encode()))
		self.assertFalse(linux_installer_publish_can_retry('win-x64', self.program, diagnostic))
		self.assertFalse(linux_installer_publish_can_retry('linux-x64', self.program,
			diagnostic + '\n/root/Other.cs(10,2): error CS1001: Other failure'))
		self.program.write_bytes(b'existing output')
		self.assertFalse(linux_installer_publish_can_retry('linux-x64', self.program, diagnostic))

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
