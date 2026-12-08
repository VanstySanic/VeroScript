# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Verify the offline Linux ARM64 SDK and loader dependencies of its native outputs."""

import os
import re
import shutil
import subprocess
import tarfile

from veroscript_release import binary_prefix, native_identity
from node_release_sdk import verify_node_release


def _elf_contract(path, readelf='readelf'):
	if native_identity(binary_prefix(path)) != ('linux', 'arm64'):
		raise ValueError(f'Expected an ELF64 AArch64 image: {path.name}')
	output = subprocess.check_output([readelf, '--wide', '--dyn-syms', '--dynamic', str(path)],
		text=True, encoding='utf-8', env={**os.environ, 'LC_ALL': 'C'})
	exports, imports = set(), set()
	for line in output.splitlines():
		fields = line.split()
		if len(fields) >= 8 and fields[0].endswith(':') and fields[0][:-1].isdigit():
			name = fields[7].split('@', 1)[0]
			if fields[6] == 'UND':
				imports.add(name)
			elif fields[4] in ('GLOBAL', 'WEAK') and fields[5] in ('DEFAULT', 'PROTECTED'):
				exports.add(name)
	tags = {'needed': [], 'soname': [], 'runpath': [], 'rpath': []}
	for tag, value in re.findall(r'\b(NEEDED|SONAME|RUNPATH|RPATH)\b[^\r\n]*?\[([^\]]+)\]', output):
		tags[tag.lower()].append(value)
	return exports, imports, tags


def verify_linux_arm64_sdk(release, checksum, headers, napi, engine_requirements, work, *, readelf='readelf'):
	version, module_abi, archive = verify_node_release(release, checksum, headers, 'linux-arm64',
		'tar.xz', napi, engine_requirements)
	node = work / 'node-linux-arm64'
	with tarfile.open(archive, 'r:xz') as bundle:
		entry = bundle.getmember(f'node-v{version}-linux-arm64/bin/node')
		if not entry.isfile() or entry.size > 128 * 1024 * 1024:
			raise ValueError('Invalid official Linux ARM64 Node executable')
		with bundle.extractfile(entry) as source, node.open('xb') as output:
			shutil.copyfileobj(source, output)
	symbols, _, _ = _elf_contract(node, readelf)
	if not {'napi_get_version', 'napi_check_object_type_tag', 'napi_type_tag_object'}.issubset(symbols):
		raise ValueError('Linux ARM64 Node SDK lacks required N-API exports')
	return version, module_abi, symbols


def verify_linux_arm64_addon(addon, interop, node_symbols):
	exports, imports, tags = _elf_contract(addon)
	interop_exports, _, interop_tags = _elf_contract(interop)
	interop_names = interop_tags['soname'] or [interop.name]
	node = {name for name in imports if name.startswith(('napi_', 'node_api_'))}
	binding = {name for name in imports if name.startswith('vs_interop_')}
	rpath = tags['runpath'] or tags['rpath']
	if (not node or not node <= node_symbols or not set(interop_names) <= set(tags['needed'])
		or 'vs_interop_get_abi_version' not in binding or not binding <= interop_exports
		or not {'napi_register_module_v1', 'node_api_module_get_api_version_v1'} <= exports
		or rpath != ['$ORIGIN']):
		raise ValueError('Linux ARM64 addon does not bind to the selected Node and adjacent Interop SDKs')
	return sorted(tags['needed'])


def verify_linux_arm64_aot(image):
	_, _, tags = _elf_contract(image)
	if any(name.startswith(('libnode.so', 'libVeroScriptInterop.so', 'libVeroScript.so')) for name in tags['needed']):
		raise ValueError('Linux ARM64 AOT tool must be a standalone executable')
	return sorted(tags['needed'])
