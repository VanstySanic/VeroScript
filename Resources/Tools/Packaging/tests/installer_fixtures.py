# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import hashlib
import io
import json
import struct
import zipfile
import zlib

from veroscript_installer import BUNDLE_SIGNATURE, EXTERNAL_PAYLOAD_HASH_KEY, PART_PREFIX
from veroscript_products import NATIVE_TARGETS


def installer_payload(business, version, target, data=b'fixture installer data'):
	platform, architecture = NATIVE_TARGETS[target]
	profile = {'CoreSDK': 'core-sdk', 'WebAssembly': 'web'}.get(business, business.lower())
	product = 'sdk' if business == 'CoreSDK' else profile
	stream = io.BytesIO()
	with zipfile.ZipFile(stream, 'w') as archive:
		archive.writestr(zipfile.ZipInfo('manifest.json'), json.dumps({
			'schemaVersion': 1, 'profileId': profile, 'productId': 'dev.veroscript.' + product,
			'productVersion': version, 'platform': platform, 'architecture': architecture,
			'components': [{'payloadDirectory': 'payload', 'files': [
				{'path': 'fixture.txt', 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()},
			]}]}))
		archive.writestr(zipfile.ZipInfo('payload/fixture.txt'), data)
	return stream.getvalue()


def installer_apphost(native, payload=b'fixture installer payload', *, parts=1, compress=False, checksum=None, maintenance=None, maintenance_checksum=None,
					  external=False):
	def string(value):
		data = value.encode('ascii')
		return bytes([len(data)]) + data

	checksum = checksum or hashlib.sha256(payload).hexdigest()
	metadata = ((EXTERNAL_PAYLOAD_HASH_KEY, checksum),) if external else (
		('VeroScriptInstaller.BundlePartCount', str(parts)), ('VeroScriptInstaller.BundleSha256', checksum))
	assembly = b''.join(b'\x01\x00' + string(key) + string(value) + b'\x00\x00' for key, value in metadata)
	if maintenance is not None:
		declared = maintenance_checksum or hashlib.sha256(maintenance).hexdigest()
		assembly += b'\x01\x00' + string('VeroScriptInstaller.MaintenanceSha256') + string(declared) + b'\x00\x00'
	files = [('VeroScriptInstaller.dll', assembly, 1)]
	if maintenance is not None:
		files.append(('VeroScriptInstaller.Maintenance.exe', maintenance, 0))
	for index in range(0 if external else parts):
		files.append((f'{PART_PREFIX}{index:04d}', payload[len(payload) * index // parts:len(payload) * (index + 1) // parts], 0))
	offset = len(native) + 8 + len(BUNDLE_SIGNATURE)
	body, entries = [], []
	for name, data, kind in files:
		if compress:
			encoder = zlib.compressobj(wbits=-15)
			encoded = encoder.compress(data) + encoder.flush()
		else:
			encoded = data
		stored = encoded if len(encoded) < len(data) else data
		entries.append(struct.pack('<qqqB', offset, len(data), len(stored) if stored != data else 0, kind) + string(name))
		body.append(stored)
		offset += len(stored)
	manifest = struct.pack('<IIi', 6, 0, len(entries)) + string('fixture') + bytes(40) + b''.join(entries)
	return native + struct.pack('<q', offset) + BUNDLE_SIGNATURE + b''.join(body) + manifest
