# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Verify .NET single-file installer payloads without executing the target apphost."""
from contextlib import ExitStack, nullcontext
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import stat
import struct
import tarfile
import tempfile
import threading
import zipfile
import zlib

from veroscript_products import NATIVE_TARGETS, installer_filename, verify_functional_payload

# Version 6 of the HostModel bundle format, shared by .NET 9 and .NET 10.
BUNDLE_SIGNATURE = bytes.fromhex('8b1202b96a612038727b930214d7a03213f5b9e6efae3318ee3b2dce24b36aae')
PART_PREFIX = 'VeroScriptInstaller.EmbeddedBundle.zip.'
EXTERNAL_PAYLOAD_NAME = 'VeroScriptInstaller.Payload.zip'
EXTERNAL_PAYLOAD_HASH_KEY = 'VeroScriptInstaller.ExternalBundleSha256'
EMPTY_APPHOST_DIAGNOSTIC = ('The single-file installer is missing or empty. Check the selected .NET 10 SDK '
                           'and single-file bundler, especially for outputs near or above 2 GiB.')
BLOCK = 1024 * 1024
PART_LIMIT = 1024 * BLOCK
# Mirror InstallerConstants and InstallerBundleArchive extraction limits.
MAX_PAYLOAD_FILES = 200_000
MAX_PAYLOAD_FILE_SIZE = 8 * 1024**3
MAX_PAYLOAD_SIZE = 32 * 1024**3
_VERIFIED_DOWNLOADS = set()
_VERIFIED_DOWNLOADS_LOCK = threading.Lock()


def linux_uses_external_installer_payload(archive, target):
	# A ZIP at the signed-32-bit boundary necessarily takes the current
	# .NET single-file writer beyond its supported completed output length.
	return target.startswith('linux-') and Path(archive).stat().st_size >= 2**31


def installer_bundle_property(archive, target, *, force_external=False):
	if force_external and not target.startswith('linux-'):
		raise ValueError('An external installer payload requires a Linux target')
	property_name = ('InstallerExternalBundleArchive'
					 if force_external or linux_uses_external_installer_payload(archive, target)
					 else 'InstallerBundleArchive')
	return f'-p:{property_name}={archive}'


def linux_installer_publish_can_retry(target, output_exe, publish_stdout, project=None):
	if not target.startswith('linux-'):
		return False
	output = Path(output_exe)
	if output.is_symlink() or not output.is_file() or output.stat().st_size != 0:
		return False
	project_name = Path(project).name if project is not None else 'VeroScriptInstaller.csproj'
	pattern = re.compile(
		r'^.*[/\\\\]InstallerBundleContent[.]targets[(][0-9]+,[0-9]+[)]: error *: '
		+ re.escape(EMPTY_APPHOST_DIAGNOSTIC) + r' \[.*[/\\\\]' + re.escape(project_name) + r'\]$')
	if isinstance(publish_stdout, bytes):
		publish_stdout = publish_stdout.decode('utf-8', errors='replace')
	errors = [line.strip() for line in (publish_stdout or '').splitlines()
			  if re.search(r'(?:^|\s)error(?: [A-Z0-9]+)? *:', line, re.IGNORECASE)]
	return bool(errors) and all(pattern.fullmatch(line) for line in errors)


def _read(stream, size):
	data = stream.read(size)
	if len(data) != size:
		raise ValueError('Truncated single-file installer bundle')
	return data


def _string(stream):
	length = 0
	for shift in range(0, 35, 7):
		value = _read(stream, 1)[0]
		length |= (value & 127) << shift
		if value < 128:
			if not 0 < length <= 32768:
				raise ValueError('Invalid .NET bundle string length')
			return _read(stream, length).decode('utf-8')
	raise ValueError('Invalid .NET bundle string encoding')


def _bundle_header(stream):
	stream.seek(0)
	overlap = b''
	while chunk := stream.read(BLOCK):
		data = overlap + chunk
		marker = data.find(BUNDLE_SIGNATURE)
		if marker >= 8:
			return (struct.unpack_from('<q', data, marker - 8)[0],
				stream.tell() - len(data) + marker + len(BUNDLE_SIGNATURE))
		overlap = data[-(len(BUNDLE_SIGNATURE) + 7):]
	raise ValueError('Missing .NET single-file installer bundle')


def _bundle_entries(stream):
	from veroscript_release import safe_member
	header, host_end = _bundle_header(stream)
	file_size = stream.seek(0, os.SEEK_END)
	if not host_end <= header <= file_size - 12:
		raise ValueError('Invalid .NET bundle header offset')
	stream.seek(header)
	major, minor, count = struct.unpack('<IIi', _read(stream, 12))
	if (major, minor) != (6, 0) or not 1 <= count <= min(65536, (file_size - header) // 26):
		raise ValueError('Unsupported .NET installer bundle format')
	_string(stream)  # Extraction ID.
	_read(stream, 40)  # Deps/runtime configuration locations and flags.
	entries, aliases, ranges = {}, set(), []
	for _ in range(count):
		offset, size, compressed, kind = struct.unpack('<qqqB', _read(stream, 25))
		name = _string(stream)
		end = offset + (compressed or size)
		if (safe_member(name) != name or name.casefold() in aliases or not host_end <= offset <= end <= header
				or size < 0 or not 0 <= compressed <= size or kind > 5):
			raise ValueError(f'Invalid .NET installer bundle entry: {name}')
		entries[name] = (offset, size, compressed)
		aliases.add(name.casefold())
		if end > offset:
			ranges.append((offset, end))
	ranges.sort()
	if any(left[1] > right[0] for left, right in zip(ranges, ranges[1:])):
		raise ValueError('Overlapping .NET installer bundle entries')
	return entries


def _entry_chunks(stream, entry):
	offset, size, compressed = entry
	stream.seek(offset)
	remaining, expanded = compressed or size, 0
	inflater = zlib.decompressobj(-15) if compressed else None
	while remaining:
		chunk = _read(stream, min(BLOCK, remaining))
		remaining -= len(chunk)
		if inflater is None:
			expanded += len(chunk)
			yield chunk
			continue
		while chunk:
			data = inflater.decompress(chunk, min(BLOCK, size - expanded + 1))
			expanded += len(data)
			if expanded > size or inflater.unused_data:
				raise ValueError('Invalid compressed installer content')
			yield data
			chunk = inflater.unconsumed_tail
	if expanded != size or (inflater is not None and not inflater.eof):
		raise ValueError('Truncated installer content')


def _assembly_metadata(assembly, key, *, required=True):
	# ECMA-335 attribute prolog, two length-prefixed UTF-8 strings, no named arguments.
	encoded = key.encode('ascii')
	prefix = b'\x01\x00' + bytes([len(encoded)]) + encoded
	positions = [match.end() for match in re.finditer(re.escape(prefix), assembly)]
	if not positions and not required:
		return None
	if len(positions) != 1 or positions[0] >= len(assembly):
		raise ValueError(f'Missing/ambiguous installer assembly metadata: {key}')
	start = positions[0] + 1
	length = assembly[start - 1]
	end = start + length
	if not 0 < length < 128 or assembly[end:end + 2] != b'\x00\x00':
		raise ValueError(f'Invalid installer assembly metadata: {key}')
	return assembly[start:end].decode('ascii')


class _BundlePayload(io.RawIOBase):
	"""Read the ZIP from uncompressed apphost parts without copying it to disk."""

	def __init__(self, stream, parts):
		super().__init__()
		self.stream = stream
		self.parts = parts
		self.size = sum(size for _, size, _ in parts)
		self.position = 0

	def readable(self):
		return True

	def seekable(self):
		return True

	def tell(self):
		return self.position

	def seek(self, offset, whence=os.SEEK_SET):
		start = {os.SEEK_SET: 0, os.SEEK_CUR: self.position, os.SEEK_END: self.size}[whence]
		if start + offset < 0:
			raise OSError('Invalid installer ZIP seek')
		self.position = start + offset
		return self.position

	def readinto(self, buffer):
		written, start = 0, 0
		for offset, size, _ in self.parts:
			end = start + size
			if self.position < end:
				length = min(len(buffer) - written, end - self.position)
				self.stream.seek(offset + self.position - start)
				buffer[written:written + length] = _read(self.stream, length)
				self.position += length
				written += length
				if written == len(buffer):
					break
			start = end
		return written


def _payload_members(archive):
	from veroscript_business_release import portable_path
	entries = archive.infolist()
	if not 0 < len(entries) <= MAX_PAYLOAD_FILES + 1024:
		raise ValueError('Invalid embedded installer entry count')
	files, aliases = {}, set()
	total_size = 0
	for entry in entries:
		directory = entry.is_dir()
		name = portable_path(entry.orig_filename.removesuffix('/') if directory else entry.orig_filename)
		alias = name.casefold()
		mode = stat.S_IFMT(entry.external_attr >> 16)
		if (entry.orig_filename != entry.filename or alias in aliases
				or mode not in (0, stat.S_IFDIR if directory else stat.S_IFREG)
				or entry.external_attr & stat.FILE_ATTRIBUTE_REPARSE_POINT):
			raise ValueError(f'Duplicate, linked or invalid installer ZIP entry: {name}')
		aliases.add(alias)
		if directory:
			if entry.file_size:
				raise ValueError(f'Nonempty directory entry in installer ZIP: {name}')
			continue
		if entry.file_size > MAX_PAYLOAD_FILE_SIZE:
			raise ValueError(f'Installer ZIP entry exceeds its size limit: {name}')
		total_size += entry.file_size
		files[name] = entry
	if total_size > MAX_PAYLOAD_SIZE:
		raise ValueError('Installer ZIP exceeds its expanded size limit')
	file_aliases = {name.casefold() for name in files}
	for name in aliases:
		if any(parent.as_posix() in file_aliases for parent in Path(name).parents):
			raise ValueError(f'Installer ZIP uses a file as a directory: {name}')
	return files


def _verify_payload_files(archive, manifest, entries):
	from veroscript_business_release import portable_path
	components = manifest.get('components')
	if not isinstance(components, list) or not components:
		raise ValueError('Embedded installer manifest has no components')
	declared = {}
	for component in components:
		if (not isinstance(component, dict) or not isinstance(component.get('payloadDirectory'), str)
				or not isinstance(component.get('files'), list) or not component['files']):
			raise ValueError('Invalid embedded installer component inventory')
		prefix = portable_path(component['payloadDirectory'])
		for item in component['files']:
			if (not isinstance(item, dict) or not isinstance(item.get('path'), str)
					or type(item.get('size')) is not int or not isinstance(item.get('sha256'), str)
					or not re.fullmatch(r'[0-9a-fA-F]{64}', item['sha256'])):
				raise ValueError('Invalid embedded installer file record')
			name = prefix + '/' + portable_path(item['path'])
			if name in declared:
				raise ValueError(f'Duplicate embedded installer file record: {name}')
			declared[name] = item
	if len(declared) > MAX_PAYLOAD_FILES or declared.keys() != entries.keys():
		raise ValueError('Embedded installer manifest and ZIP file inventories differ')
	verify_functional_payload(declared)
	for name, item in declared.items():
		entry = entries[name]
		if entry.file_size != item['size']:
			raise ValueError(f'Embedded installer file size mismatch: {name}')
		with archive.open(entry) as source:
			checksum = hashlib.file_digest(source, 'sha256').hexdigest()
		if checksum != item['sha256'].lower():
			raise ValueError(f'Embedded installer file SHA-256 mismatch: {name}')


def _verify_payload_manifest(stream, target, business, version, native_version=None):
	platform, architecture = NATIVE_TARGETS[target]
	profile, product = {'CoreSDK': ('core-sdk', 'sdk'), 'WebAssembly': ('web', 'web')}.get(
		business, (business.lower(), business.lower()))
	expected = {'profileId': profile, 'productId': 'dev.veroscript.' + product,
		'productVersion': version, 'platform': platform, 'architecture': architecture}
	try:
		with zipfile.ZipFile(stream) as archive:
			entries = _payload_members(archive)
			metadata = entries.pop('manifest.json', None)
			if metadata is None or not 0 < metadata.file_size <= 64 * BLOCK:
				raise ValueError('Missing or invalid embedded installer manifest')
			manifest = json.loads(archive.read(metadata))
			if not isinstance(manifest, dict) or type(manifest.get('schemaVersion')) is not int or manifest['schemaVersion'] != 1:
				raise ValueError('Unsupported embedded installer manifest schema')
			if any(manifest.get(key) != value for key, value in expected.items()):
				raise ValueError(f'Embedded installer manifest does not match {business} {version} for {target}')
			_verify_payload_files(archive, manifest, entries)
			if business == 'Cpp':
				from veroscript_cpp_host import contains_cpp_host, verify_cpp_host_payload
				if contains_cpp_host(entries):
					directories = [component['payloadDirectory'] + '/' for component in manifest['components']
								   if component.get('id') == 'cpp-runtime']
					if len(directories) != 1:
						raise ValueError('C++ shared host installer is missing its runtime component')
					prefix = directories[0]
					runtime = {}
					for name, entry in entries.items():
						if name.startswith(prefix):
							with archive.open(entry) as file:
								runtime[name[len(prefix):]] = (file.read(BLOCK), entry.external_attr >> 16)
					if not verify_cpp_host_payload(runtime, (platform, architecture), native_version=native_version):
						raise ValueError('C++ shared host installer is missing its runtime payload')
	except (zipfile.BadZipFile, UnicodeError, json.JSONDecodeError) as error:
		raise ValueError('Invalid embedded installer ZIP or manifest') from error


def _verify_maintenance(stream, entries, assembly, target, destination=None):
	from veroscript_release import native_identity
	name = 'VeroScriptInstaller.Maintenance.exe'
	key = b'VeroScriptInstaller.MaintenanceSha256'
	entry = entries.get(name)
	if not entry and key not in assembly:
		return False
	if not target.startswith('win-') or not entry or entry[1] <= 0:
		raise ValueError('Invalid installer maintenance executable entry')
	checksum = hashlib.sha256()
	sample = bytearray()
	output = Path(destination).open('xb') if destination is not None else nullcontext()
	with output as extracted:
		for part in _entry_chunks(stream, entry):
			checksum.update(part)
			sample.extend(part[:max(0, 4096 - len(sample))])
			if extracted is not None:
				extracted.write(part)
	if (checksum.hexdigest() != _assembly_metadata(assembly, key.decode()).lower()
			or native_identity(bytes(sample)) != NATIVE_TARGETS[target]):
		raise ValueError('Installer maintenance executable checksum or architecture mismatch')
	return True


def export_installer_maintenance(path, target, destination):
	with Path(path).open('rb') as stream:
		entries = _bundle_entries(stream)
		entry = entries.get('VeroScriptInstaller.dll')
		if not entry or not 0 < entry[1] <= 64 * BLOCK:
			raise ValueError('Missing/invalid VeroScript installer assembly')
		assembly = b''.join(_entry_chunks(stream, entry))
		return _verify_maintenance(stream, entries, assembly, target, destination)


def _verify_external_payload(payload, declared, expected_payload, target, product):
	if not re.fullmatch(r'[0-9a-fA-F]{64}', declared):
		raise ValueError('Invalid installer assembly external bundle SHA-256')
	if not 0 < payload.seek(0, os.SEEK_END) <= MAX_PAYLOAD_SIZE:
		raise ValueError('External installer bundle size is invalid')
	payload.seek(0)
	actual = hashlib.file_digest(payload, 'sha256').hexdigest()
	if actual != declared.lower() or (expected_payload is not None and actual != expected_payload):
		raise ValueError('External installer payload differs from its verified bundle SHA-256')
	if product:
		_verify_payload_manifest(payload, target, *product)
	return actual


def _verify_apphost(stream, target, expected_payload, product=None, *, scratch=None, external_payload=None):
	from veroscript_release import native_identity
	stream.seek(0)
	if native_identity(stream.read(4096)) != NATIVE_TARGETS[target]:
		raise ValueError('Installer architecture mismatch')
	entries = _bundle_entries(stream)
	names = sorted(name for name in entries if name.casefold().startswith(PART_PREFIX.casefold()))
	entry = entries.get('VeroScriptInstaller.dll')
	if not entry or not 0 < entry[1] <= 64 * BLOCK:
		raise ValueError('Missing/invalid VeroScript installer assembly')
	assembly = b''.join(_entry_chunks(stream, entry))
	_verify_maintenance(stream, entries, assembly, target)
	external_hash = _assembly_metadata(assembly, EXTERNAL_PAYLOAD_HASH_KEY, required=False)
	if external_hash is not None or external_payload is not None:
		if (not target.startswith('linux-') or external_hash is None or external_payload is None
				or names or _assembly_metadata(assembly, 'VeroScriptInstaller.BundleSha256', required=False)
				or _assembly_metadata(assembly, 'VeroScriptInstaller.BundlePartCount', required=False)):
			raise ValueError('External installer archive does not match the Linux apphost bundle layout')
		return _verify_external_payload(external_payload, external_hash, expected_payload, target, product)
	if (not 1 <= len(names) <= 32 or names != [f'{PART_PREFIX}{index:04d}' for index in range(len(names))]
			or any(not 0 < entries[name][1] <= PART_LIMIT for name in names)):
		raise ValueError('Invalid installer bundle content parts')
	if _assembly_metadata(assembly, 'VeroScriptInstaller.BundlePartCount') != str(len(names)):
		raise ValueError('Installer assembly content part count mismatch')
	declared = _assembly_metadata(assembly, 'VeroScriptInstaller.BundleSha256').lower()
	parts = [entries[name] for name in names]
	# Compressed apphost parts need a seekable ZIP copy. Published content
	# parts are normally stored as-is, allowing a direct read in that case.
	temporary = tempfile.TemporaryFile(dir=scratch) if product and any(part[2] for part in parts) else nullcontext()
	with temporary as expanded:
		checksum = hashlib.sha256()
		for part in parts:
			for data in _entry_chunks(stream, part):
				checksum.update(data)
				if expanded is not None:
					expanded.write(data)
		actual = checksum.hexdigest()
		if actual != declared or (expected_payload is not None and actual != expected_payload):
			raise ValueError('Embedded installer payload differs from its verified bundle SHA-256')
		if product:
			if expanded is not None:
				_verify_payload_manifest(expanded, target, *product)
			else:
				with io.BufferedReader(_BundlePayload(stream, parts)) as payload:
					_verify_payload_manifest(payload, target, *product)
		return actual


def verify_apphost(path, target, expected_payload=None, *, product=None, scratch=None, external_payload=None):
	with ExitStack() as stack:
		stream = stack.enter_context(Path(path).open('rb'))
		payload = None
		if external_payload is not None:
			external = Path(external_payload)
			if not external.is_file() or external.is_symlink():
				raise ValueError('External installer payload must be a regular file')
			payload = stack.enter_context(external.open('rb'))
		return _verify_apphost(stream, target, expected_payload, product, scratch=scratch, external_payload=payload)


def verify_linux_download(path, target, expected_payload=None, *, product=None, scratch=None):
	executable = path.name.removesuffix('.tar.gz')
	with gzip.open(path, 'rb') as compressed, tarfile.open(fileobj=compressed, mode='r|') as archive, ExitStack() as stack:
		member = archive.next()
		if member is None or not member.isfile() or member.name != executable or not member.mode & 0o111:
			raise ValueError('Installer download archive identity/permissions mismatch')
		program = stack.enter_context(tempfile.TemporaryFile(dir=scratch))
		with archive.extractfile(member) as source:
			shutil.copyfileobj(source, program, BLOCK)
		payload = None
		if (member := archive.next()) is not None:
			if (not member.isfile() or member.name != EXTERNAL_PAYLOAD_NAME or member.mode & 0o7777 != 0o644
					or not 0 < member.size <= MAX_PAYLOAD_SIZE):
				raise ValueError('Invalid external installer ZIP member')
			payload = stack.enter_context(tempfile.TemporaryFile(dir=scratch))
			with archive.extractfile(member) as source:
				shutil.copyfileobj(source, payload, BLOCK)
			if archive.next() is not None:
				raise ValueError('Unexpected member after the external installer ZIP')
		# Consume tar padding and the gzip trailer after the last member.
		while chunk := archive.fileobj.read(BLOCK):
			if chunk.strip(b'\x00'):
				raise ValueError('Unexpected data after the installer download archive')
		return _verify_apphost(program, target, expected_payload, product, scratch=scratch, external_payload=payload)


def verify_installer_download(path, business, version, target, checksum, repo=None, *, native_version=None):
	if path.name != installer_filename(business, version, target):
		raise ValueError('Installer download filename differs from the target contract')
	if target.startswith('macos-'):
		from veroscript_macos_installer import verify_disk_image
		verify_disk_image(path, business, version, target, repo, native_version=native_version, file_digest=checksum)
		return
	if repo is not None and target.startswith('win-'):
		from veroscript_icons import verify_windows_executable_icon
		with path.open('rb') as stream:
			verify_windows_executable_icon(repo, stream, path)
	# The candidate verifier has already hashed the outer artifact. Reuse the
	# payload audit when publication materializes the exact same artifact again.
	key = (checksum.lower(), target, path.name, native_version)
	with _VERIFIED_DOWNLOADS_LOCK:
		already_verified = key in _VERIFIED_DOWNLOADS
	if not already_verified:
		from veroscript_release import scratch_directory
		scratch = scratch_directory(repo) if repo is not None else None
		product = (business, version, native_version)
		if target.startswith('linux-'):
			verify_linux_download(path, target, product=product, scratch=scratch)
		else:
			verify_apphost(path, target, product=product, scratch=scratch)
		with _VERIFIED_DOWNLOADS_LOCK:
			_VERIFIED_DOWNLOADS.add(key)


def package_unix_installer(repo, program, output, business, version, target, expected_payload, *, external_payload=None):
	if external_payload is not None:
		external_payload = Path(external_payload)
		if (not target.startswith('linux-') or external_payload.is_symlink() or not external_payload.is_file()
				or not 0 < external_payload.stat().st_size <= MAX_PAYLOAD_SIZE):
			raise ValueError('External installer payload requires a regular bounded Linux ZIP')
	filename = installer_filename(business, version, target)
	output.mkdir(parents=True, exist_ok=True)
	with tempfile.TemporaryDirectory(prefix='veroscript-installer-', dir=output) as temporary:
		stage = Path(temporary) / filename
		if target.startswith('macos-'):
			from veroscript_macos_installer import build_disk_image
			build_disk_image(repo, program, stage, business, version, target, expected_payload=expected_payload)
		elif target.startswith('linux-'):
			with tarfile.open(stage, 'w:gz') as archive, program.open('rb') as source:
				entry = archive.gettarinfo(program, arcname=filename.removesuffix('.tar.gz'))
				entry.mode = 0o755
				archive.addfile(entry, source)
				if external_payload is not None:
					with external_payload.open('rb') as payload:
						entry = archive.gettarinfo(external_payload, arcname=EXTERNAL_PAYLOAD_NAME)
						entry.mode = 0o644
						archive.addfile(entry, payload)
			verify_linux_download(stage, target, expected_payload, product=(business, version), scratch=stage.parent)
		else:
			raise ValueError('A Unix installer download requires a Linux or macOS target')
		os.replace(stage, output / filename)
	return output / filename


def signed_installer_inventory(root, target, selection=None):
	from veroscript_products import INSTALLER_BUSINESSES
	root = Path(root)
	if not target.startswith('win-'):
		raise ValueError('Authenticode verification requires a Windows target')
	if selection and selection.keys() - set(INSTALLER_BUSINESSES):
		raise ValueError('Signing selection contains an unknown Windows installer business')
	items = {}
	if (root / 'release-index.json').is_file():
		index = json.loads((root / 'indexes' / (target + '.json')).read_text(encoding='utf-8-sig'))
		for business, entry in index['businesses'].items():
			if business not in INSTALLER_BUSINESSES or selection and business not in selection:
				continue
			for ref in entry['manifests']:
				version = ref['version']
				if ref['target'] != target or selection and version != selection[business]:
					continue
				manifest = root / ref['manifest']
				record = json.loads(manifest.read_text(encoding='utf-8-sig'))
				name = 'installers/' + installer_filename(business, version, target)
				if sum(item['path'] == name and item['role'] == 'installers' for item in record['artifacts']) != 1:
					raise ValueError(f'Missing expected Windows installer: {business} {version} {target}')
				items[business, version] = manifest.parent / name
	else:
		manifest = json.loads((root / 'release-manifest.json').read_text(encoding='utf-8-sig'))
		versions = manifest.get('businessVersions') or dict.fromkeys(INSTALLER_BUSINESSES, manifest.get('version'))
		businesses = manifest.get('selectedBusinesses') or versions.keys()
		files = {item['path'] for item in manifest['artifacts']}
		for business in businesses:
			if business not in INSTALLER_BUSINESSES or selection and business not in selection:
				continue
			version = versions[business]
			if selection and version != selection[business]:
				continue
			name = 'installer/' + installer_filename(business, version, target)
			if name not in files:
				raise ValueError(f'Missing expected Windows installer: {business} {version} {target}')
			items[business, version] = root / name
	if not items or selection and items.keys() != set(selection.items()):
		raise ValueError(f'Windows installer signing selection is empty or incomplete: {target}')
	if any(not path.is_file() for path in items.values()):
		raise ValueError(f'A selected Windows installer is missing: {target}')
	return list(items.values())


if __name__ == '__main__':
	import sys
	if len(sys.argv) > 1 and sys.argv[1] == 'signed-inventory':
		import base64
		if len(sys.argv) != 5:
			raise SystemExit('Usage: signed-inventory <release-root> <target> <base64 business-version JSON>')
		print(json.dumps([str(path) for path in signed_installer_inventory(sys.argv[2], sys.argv[3], json.loads(base64.b64decode(sys.argv[4], validate=True)))]))
		raise SystemExit(0)
	import argparse
	parser = argparse.ArgumentParser(description='Extract the verified Windows maintenance executable')
	parser.add_argument('installer', type=Path)
	parser.add_argument('target', choices=('win-x64', 'win-x86', 'win-arm64'))
	parser.add_argument('destination', type=Path)
	parser.add_argument('--required', action='store_true')
	args = parser.parse_args()
	if not export_installer_maintenance(args.installer, args.target, args.destination) and args.required:
		parser.error('Installer does not contain a maintenance executable')
