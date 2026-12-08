# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Verify Windows ARM64 Node release inputs and the native images they produce."""

import struct
import zipfile

from veroscript_release import native_identity
from node_release_sdk import verify_node_release


def _checked(data, offset, size):
	if offset < 0 or size < 0 or offset + size > len(data):
		raise ValueError('Truncated Windows ARM64 binary data')
	return data[offset:offset + size]


class _Arm64Image:
	def __init__(self, data):
		if native_identity(data) != ('windows', 'arm64'):
			raise ValueError('Expected a Windows ARM64 PE image')
		self.data = data
		pe, = struct.unpack_from('<I', data, 60)
		count, = struct.unpack('<H', _checked(data, pe + 6, 2))
		size, = struct.unpack('<H', _checked(data, pe + 20, 2))
		self.optional = _checked(data, pe + 24, size)
		if len(self.optional) < 128 or self.optional[:2] != b'\x0b\x02':
			raise ValueError('Expected a 64-bit PE optional header')
		self.sections = tuple(
			struct.unpack('<IIII', _checked(data, pe + 24 + size + i * 40 + 8, 16))
			for i in range(count))

	def _directory(self, index):
		count, = struct.unpack_from('<I', self.optional, 108)
		return struct.unpack('<II', _checked(self.optional, 112 + index * 8, 8)) if index < count else (0, 0)

	def _offset(self, rva, size):
		for _, address, raw_size, raw in self.sections:
			if address <= rva and rva + size <= address + raw_size:
				return raw + rva - address
		raise ValueError(f'Unmapped Windows ARM64 PE address {rva:#x}')

	def _bytes(self, rva, size):
		return _checked(self.data, self._offset(rva, size), size)

	def _name(self, rva):
		start = self._offset(rva, 1)
		end = self.data.find(b'\0', start, start + 4096)
		if end <= start:
			raise ValueError('Invalid Windows ARM64 PE symbol or module name')
		return self._bytes(rva, end - start + 1)[:-1].decode('ascii')

	def exports(self):
		address, size = self._directory(0)
		if not address or size < 40:
			raise ValueError('Missing Windows ARM64 PE export directory')
		count, = struct.unpack('<I', self._bytes(address + 24, 4))
		table, = struct.unpack('<I', self._bytes(address + 32, 4))
		return {self._name(name) for (name,) in struct.iter_unpack('<I', self._bytes(table, count * 4))}

	def imports(self):
		address, size = self._directory(1)
		if (address == 0) != (size == 0) or size % 20:
			raise ValueError('Invalid Windows ARM64 PE import directory')
		modules = {}
		for original, stamp, chain, name, initial in struct.iter_unpack(
			'<IIIII', self._bytes(address, size) if size else b''):
			if not (original or stamp or chain or name or initial):
				return modules
			module = self._name(name).lower()
			if module in modules:
				raise ValueError(f'Duplicate Windows ARM64 PE import module {module}')
			symbols = set()
			next_thunk = original or initial
			while True:
				target, = struct.unpack('<Q', self._bytes(next_thunk, 8))
				if not target:
					break
				symbols.add(f'#{target & 0xffff}' if target & (1 << 63) else self._name(target + 2))
				next_thunk += 8
			modules[module] = symbols
		if size:
			raise ValueError('Missing Windows ARM64 PE import terminator')
		return modules


def _node_imports(library):
	data = library.read_bytes()
	if data[:8] != b'!<arch>\n':
		raise ValueError('Expected the Windows ARM64 Node COFF import library')
	names = set()
	offset = 8
	while offset < len(data):
		header = _checked(data, offset, 60)
		if header[58:] != b'\x60\n' or not header[48:58].strip().isdigit():
			raise ValueError('Invalid Windows ARM64 Node COFF member')
		size = int(header[48:58])
		member = _checked(data, offset + 60, size)
		if member[:6] == b'\0\0\xff\xff\0\0':
			machine, = struct.unpack('<H', _checked(member, 6, 2))
			length, = struct.unpack('<I', _checked(member, 12, 4))
			fields = _checked(member, 20, length).split(b'\0', 2)
			if machine != 0xaa64 or len(fields) != 3 or not fields[0] or fields[1].lower() != b'node.exe':
				raise ValueError('Node COFF imports must target ARM64 node.exe')
			names.add(fields[0].decode('ascii'))
		offset += 60 + size + (size & 1)
	if not names:
		raise ValueError('No short COFF import members in the Windows ARM64 Node library')
	return names


def verify_windows_arm64_sdk(release, checksum, headers, library, napi, engine_requirements):
	version, module_abi, runtime_archive = verify_node_release(release, checksum, headers,
		'win-arm64', 'zip', napi, engine_requirements, extra_inputs=(('win-arm64/node.lib', library),))
	with zipfile.ZipFile(runtime_archive) as bundle:
		entry = bundle.getinfo(f'node-v{version}-win-arm64/node.exe')
		if entry.file_size > 128 * 1024 * 1024:
			raise ValueError('Windows ARM64 Node executable exceeds the expected size')
		exports = _Arm64Image(bundle.read(entry)).exports()
	symbols = exports & _node_imports(library)
	if not {'napi_get_version', 'napi_check_object_type_tag', 'napi_type_tag_object'}.issubset(symbols):
		raise ValueError('Windows ARM64 Node SDK lacks required N-API exports or imports')
	return version, module_abi, symbols


def verify_windows_arm64_addon(addon, interop, node_symbols):
	image = _Arm64Image(addon.read_bytes())
	imports = image.imports()
	node = imports.get('node.exe', set())
	binding = imports.get('veroscriptinterop.dll', set())
	interop_exports = _Arm64Image(interop.read_bytes()).exports()
	if (not node or not node <= node_symbols or 'vs_interop_get_abi_version' not in binding
		or not binding <= interop_exports
		or not {'napi_register_module_v1', 'node_api_module_get_api_version_v1'} <= image.exports()):
		raise ValueError('Windows ARM64 addon does not bind to the selected Node and Interop SDKs')
	return sorted(imports)


def verify_windows_arm64_aot(image):
	imports = _Arm64Image(image.read_bytes()).imports()
	if not imports or {'node.exe', 'veroscriptinterop.dll', 'veroscript.dll'} & imports.keys():
		raise ValueError('Windows ARM64 AOT tool must be a standalone executable')
	return sorted(imports)
