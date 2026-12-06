#!/usr/bin/env python3
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Validate explicit desktop CPython headers/ABI without executing a target interpreter."""
import argparse
import json
from pathlib import Path
import re
import struct


def verify_windows_import_library(library, minor, architecture):
	data = library.read_bytes()
	if not data.startswith(b'!<arch>\n'):
		raise ValueError('Invalid target CPython import library archive')

	machine = {'x86': 0x014C, 'x64': 0x8664, 'arm64': 0xAA64}[architecture]
	dll_name = f'python3{minor}.dll'.encode('ascii')
	imports = set()
	offset = 8
	while offset < len(data):
		header = data[offset:offset + 60]
		size_field = header[48:58].strip()
		if header[58:60] != b'`\n' or not size_field.isdigit():
			raise ValueError('Invalid member in target CPython import library')
		size = int(size_field)
		start = offset + 60
		end = start + size
		if end > len(data):
			raise ValueError('Truncated member in target CPython import library')
		member = data[start:end]
		# CPython's Windows SDK uses COFF short import objects. The DLL
		# name follows the symbol name in each object's string data.
		if member.startswith(b'\0\0\xff\xff\0\0'):
			if len(member) < 20:
				raise ValueError('Truncated COFF import object in target CPython SDK')
			_, _, _, import_machine, _, string_size, _, _ = struct.unpack_from('<HHHHIIHH', member)
			strings = member[20:20 + string_size].split(b'\0', 2)
			if string_size > len(member) - 20 or len(strings) != 3 or not strings[0] or not strings[1]:
				raise ValueError('Invalid name in target CPython import library')
			imports.add((import_machine, strings[1].lower()))
		offset = end + (size & 1)

	if imports != {(machine, dll_name)}:
		raise ValueError(f'Target CPython import library must import {dll_name.decode()} for {architecture}')


def validate_sdk(path, system, architecture, pointer_size):
	data = json.loads(Path(path).read_text(encoding='utf-8-sig'))
	systems = {'Windows': 'windows', 'Linux': 'linux', 'Darwin': 'macos'}
	arches = {'aarch64': 'arm64', 'ARM64': 'arm64', 'arm64': 'arm64', 'x86_64': 'x64',
		'AMD64': 'x64', 'x64': 'x64', 'x86': 'x86', 'i686': 'x86'}
	if (data.get('schemaVersion') != 1 or data.get('platform') != systems.get(system)
		or data.get('architecture') != arches.get(architecture)
		or data.get('pointerSize') != int(pointer_size)
		or int(pointer_size) != (4 if data.get('architecture') == 'x86' else 8)):
		raise ValueError('Target CPython platform, CPU or pointer size disagrees with the compiler')
	version = data.get('pythonVersion', '')
	if not re.fullmatch(r'3\.(11|12|13|14|15)\.\d+', version):
		raise ValueError('Desktop CPython must be 3.11–3.15')
	include = Path(data['includeDirectory']).resolve()
	if not (include / 'Python.h').is_file() or not (include / 'pyconfig.h').is_file():
		raise ValueError('Missing target Python.h/pyconfig.h')
	defines = (include / 'patchlevel.h').read_text(encoding='utf-8')
	for name, value in zip(('MAJOR', 'MINOR', 'MICRO'), version.split('.')):
		if not re.search(r'^#define\s+PY_' + name + r'_VERSION\s+' + value + r'\s*$', defines, re.M):
			raise ValueError('CPython headers and declared version disagree')
	minor = version.split('.')[1]
	suffix = data.get('extensionSuffix', '')
	expected = (f'.cp3{minor}-' + {'x64': 'win_amd64', 'arm64': 'win_arm64', 'x86': 'win32'}[data['architecture']] + '.pyd'
		if system == 'Windows' else f'.cpython-3{minor}-darwin.so' if system == 'Darwin'
		else f'.cpython-3{minor}-' + {'x64': 'x86_64', 'arm64': 'aarch64', 'x86': 'i386'}[data['architecture']] + '-linux-gnu.so')
	if suffix != expected:
		raise ValueError('Extension suffix does not identify the target CPython ABI')
	if system == 'Windows':
		library = Path(data.get('importLibrary', '')).resolve()
		if not library.is_file():
			raise ValueError('Missing target CPython import library')
		verify_windows_import_library(library, minor, data['architecture'])
		data['importLibrary'] = str(library)
	data['includeDirectory'] = str(include)
	return data


if __name__ == '__main__':
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--sdk', type=Path, required=True)
	parser.add_argument('--system', choices=('Windows', 'Linux', 'Darwin'), required=True)
	parser.add_argument('--architecture', required=True)
	parser.add_argument('--pointer-size', type=int, required=True)
	args = parser.parse_args()
	try:
		print(json.dumps(validate_sdk(args.sdk, args.system, args.architecture, args.pointer_size)))
	except (ValueError, KeyError, OSError) as error:
		parser.error(str(error))
