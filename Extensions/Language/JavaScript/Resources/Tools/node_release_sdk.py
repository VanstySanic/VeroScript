# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Check official Node release archives against the chosen target headers."""

from pathlib import Path
import re
import tarfile

from veroscript_release import digest


def _integer(header, name):
	match = re.search(r'^#\s*define\s+' + name + r'\s+(\d+)[ \t]*$', header, re.M)
	if not match:
		raise ValueError(f'Missing numeric Node header definition {name}')
	return int(match[1])


def _verify_headers(archive, directory, version):
	prefix = f'node-v{version}/include/node/'
	expected = set()
	with tarfile.open(archive, 'r:gz') as bundle:
		for member in bundle:
			if not member.name.startswith(prefix) or member.isdir():
				continue
			relative = Path(member.name.removeprefix(prefix))
			path = directory / relative
			if (not member.isfile() or relative.is_absolute() or '..' in relative.parts
				or path.resolve() != path or not path.is_file() or relative in expected
				or bundle.extractfile(member).read() != path.read_bytes()):
				raise ValueError(f'Node header differs from the official release: {relative}')
			expected.add(relative)
	actual = {path.relative_to(directory) for path in directory.rglob('*') if path.is_file()}
	if actual != expected or Path('node_api.h') not in expected or Path('node_version.h') not in expected:
		raise ValueError('Node include directory does not match the official header inventory')


def verify_node_release(release, checksum, headers, target, runtime_format, napi, engine_requirements, *,
	extra_inputs=()):
	manifest = release / 'SHASUMS256.txt'
	if not re.fullmatch(r'[a-fA-F0-9]{64}', checksum) or digest(manifest) != checksum.lower():
		raise ValueError('The official Node SHASUMS256.txt differs from the pinned digest')
	sums = dict((name, sha) for sha, name in (
		line.split() for line in manifest.read_text(encoding='utf-8').splitlines()))
	header = (headers / 'node_version.h').read_text(encoding='utf-8')
	components = tuple(_integer(header, f'NODE_{part}_VERSION') for part in ('MAJOR', 'MINOR', 'PATCH'))
	version = '.'.join(map(str, components))
	for requirement in engine_requirements:
		minimum = re.fullmatch(r'>=(\d+)(?:\.(\d+))?(?:\.(\d+))?', requirement)
		if not minimum or components < tuple(int(value or 0) for value in minimum.groups()):
			raise ValueError(f'Target Node {version} does not satisfy {requirement}')
	if not _integer(header, 'NODE_API_SUPPORTED_VERSION_MIN') <= napi <= _integer(header, 'NODE_API_SUPPORTED_VERSION_MAX'):
		raise ValueError(f'Target Node {version} does not support N-API {napi}')
	module_abi = _integer(header, 'NODE_MODULE_VERSION')
	header_archive = release / f'node-v{version}-headers.tar.gz'
	runtime_archive = release / f'node-v{version}-{target}.{runtime_format}'
	for name, path in (
		(header_archive.name, header_archive), (runtime_archive.name, runtime_archive), *extra_inputs):
		if not path.is_file() or sums.get(name) != digest(path):
			raise ValueError(f'Target Node {version} SDK input differs from the official release: {path.name}')
	_verify_headers(header_archive, headers, version)
	return version, module_abi, runtime_archive
