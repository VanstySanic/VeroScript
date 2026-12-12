# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT
"""Stage a Java SDK from an independently configured CMake build."""

from __future__ import annotations

import argparse
import hashlib
import io
import json
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile
import zipfile

REPO = Path(__file__).resolve().parents[6]
sys.path.insert(0, str(REPO / 'Resources/Tools/Packaging'))
from veroscript_release import TARGETS, digest, native_identity, open_archive_member  # noqa: E402


def interop_abi_version() -> str:
	header = (REPO / 'VeroScriptInterop/Public/VeroScriptInterop.h').read_text(encoding='utf-8')
	match = re.search(r'#define\s+VS_INTEROP_ABI_VERSION\s+UINT32_C\((0x[0-9A-Fa-f]+)\)', header)
	if not match:
		raise ValueError('Cannot determine VS_INTEROP_ABI_VERSION from VeroScriptInterop.h')
	return match.group(1)


def entries(path: Path) -> dict[str, bytes]:
	with zipfile.ZipFile(path) as archive:
		return {item.filename: archive.read(item) for item in archive.infolist() if not item.is_dir()}


def jar(path: Path, files: dict[str, bytes]) -> None:
	with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
		for name, data in sorted(files.items(), key=lambda item: (item[0] != 'META-INF/MANIFEST.MF', item[0])):
			info = zipfile.ZipInfo(name, date_time=(2000, 1, 1, 0, 0, 0))
			info.compress_type = zipfile.ZIP_DEFLATED
			info.external_attr = 0o100644 << 16
			archive.writestr(info, data)


def properties(data: bytes) -> dict[str, str]:
	return dict(line.split('=', 1) for line in data.decode('utf-8').splitlines() if '=' in line)


def load_published_interop(interop_root: Path, target: str, version: str, library_name: str) -> bytes:
	interop_root = interop_root.resolve(strict=True)
	manifest = json.loads((interop_root / 'release-manifest.json').read_text(encoding='utf-8'))
	items = [item for item in manifest['artifacts'] if item['role'] == 'sdks']
	if len(items) != 1 or manifest.get('target') != target or manifest.get('version') != version:
		raise ValueError(f'Missing matching published Interop SDK for {target} {version} in {interop_root}')
	sdk = interop_root / items[0]['path']
	if digest(sdk) != items[0]['sha256']:
		raise ValueError(f'Published Interop SDK checksum mismatch: {sdk}')
	stem = sdk.name.removesuffix('.zip').removesuffix('.tar.gz')
	directory = 'bin' if target.startswith('win-') else 'lib'
	with open_archive_member(sdk, f'{stem}/{directory}/{library_name}') as stream:
		return stream.read()


def package(build: Path, output: Path, target: str, config: str, cmake: str, version: str | None = None,
	interop_root: Path | None = None) -> None:
	build = build.resolve(strict=True)
	output = output.absolute()
	if config not in {'Release', 'RelWithDebInfo', 'MinSizeRel'}:
		raise ValueError('Distributable Java SDKs require a release configuration')
	if output.exists():
		raise ValueError('Output must not exist; refusing to replace existing files')
	if target not in TARGETS or target not in {'win-x86', 'win-x64', 'win-arm64', 'linux-x64', 'linux-arm64', 'macos-x64', 'macos-arm64'}:
		raise ValueError(f'Unsupported desktop Java target: {target}')
	abi_version = interop_abi_version()
	output.parent.mkdir(parents=True, exist_ok=True)
	with tempfile.TemporaryDirectory(prefix='java-package-', dir=output.parent) as temporary:
		work = Path(temporary)
		stage = work / 'sdk'
		for component in ('VeroScriptJava', 'VeroScriptInterop', 'VeroScriptExecutionContract'):
			subprocess.run([cmake, '--install', str(build), '--config', config, '--prefix', str(stage), '--component', component], check=True)
		if version is None:
			candidates = sorted(path for path in (stage / 'java').glob('veroscript-java-*.jar')
				if '-tools-' not in path.name and re.fullmatch(r'veroscript-java-[0-9]+\.[0-9]+\.[0-9]+\.jar', path.name))
			if len(candidates) != 1:
				raise ValueError(f'Expected one common Java SDK JAR in {stage / "java"}, found: {[p.name for p in candidates]}')
			common = candidates[0]
			version = common.stem.removeprefix('veroscript-java-')
		else:
			common = stage / f'java/veroscript-java-{version}.jar'
		common_files = entries(common)
		build_properties = 'META-INF/veroscript/build.properties'
		# CMake emits host line endings. Keep the common artifact independent
		# of the OS that built the accompanying native classifier.
		common_files[build_properties] = common_files[build_properties].replace(b'\r\n', b'\n')
		identity = properties(common_files[build_properties])
		if identity.get('version') != version:
			raise ValueError(f'Java build version {identity.get("version")} differs from expected {version}')
		metadata = {'schemaVersion': '1', **identity, 'interopAbi': abi_version, 'bridgeAbi': '1'}
		encode = lambda values: ''.join(f'{key}={value}\n' for key, value in sorted(values.items())).encode('utf-8')
		common_files['META-INF/veroscript/sdk.properties'] = encode(metadata)
		license_text = (REPO / 'LICENSE').read_bytes()
		common_files['META-INF/LICENSE'] = license_text
		tools = stage / f'java/veroscript-java-tools-{version}.jar'
		tools_files = entries(tools)
		tools_files['META-INF/LICENSE'] = license_text
		jar(tools, tools_files)
		assets: dict[str, bytes] = {}
		for path in sorted((REPO / 'VeroScript/Resources/Scripts/stdlib').rglob('*')):
			if path.is_file() and path.suffix == '.vs':
				assets['stdlib/' + path.relative_to(REPO / 'VeroScript/Resources/Scripts/stdlib').as_posix()] = path.read_bytes()
		for module in ('VeroScript', 'VeroScriptInterop', 'VeroScriptApplication', 'VeroScriptPackageManager'):
			root = REPO / module / 'Resources/Localization'
			for path in sorted(root.rglob('*.json')):
				name = 'localization/' + path.relative_to(root).as_posix()
				data = path.read_bytes()
				if name in assets and assets[name] != data:
					raise ValueError(f'Conflicting localization asset: {name}')
				assets[name] = data
		asset_manifest = ''.join(f'{hashlib.sha256(data).hexdigest()} {name}\n' for name, data in sorted(assets.items())).encode('utf-8')
		common_files.update({'org/veroscript/assets/' + name: data for name, data in assets.items()})
		common_files['org/veroscript/assets/manifest.txt'] = asset_manifest
		jar(common, common_files)
		native_root = stage / 'java/native'
		libraries = sorted(path for path in native_root.iterdir() if path.is_file() and path.suffix.lower() in {'.dll', '.so', '.dylib'})
		if len([path for path in libraries if 'VeroScriptJava' in path.name]) != 1 or len([path for path in libraries if 'VeroScriptInterop' in path.name]) != 1:
			raise ValueError('Expected exactly one JNI bridge and one Interop library')
		if interop_root is not None:
			interop_path = next(path for path in libraries if 'VeroScriptInterop' in path.name)
			interop_path.write_bytes(load_published_interop(interop_root, target, version, interop_path.name))
		for path in libraries:
			with path.open('rb') as stream:
				if native_identity(stream.read(4096)) != TARGETS[target]:
					raise ValueError(f'Native architecture differs from {target}: {path.name}')
		def order(path: Path) -> tuple[int, str]:
			name = path.name.lower()
			return (3 if 'veroscriptjava' in name else 2 if 'veroscriptinterop' in name else 0 if name.startswith('vcruntime140.') else 1, name)
		libraries.sort(key=order)
		prefix = f'org/veroscript/natives/{target}/'
		native_files = {prefix + path.name: path.read_bytes() for path in libraries}
		native_files[prefix + 'native.properties'] = encode({**metadata, 'target': target})
		native_files[prefix + 'manifest.txt'] = ''.join(f'{hashlib.sha256(path.read_bytes()).hexdigest()} {path.name}\n' for path in libraries).encode('utf-8')
		native_files['META-INF/LICENSE'] = license_text
		for path in sorted((native_root / 'licenses').rglob('*')):
			if path.is_file():
				native_files['META-INF/licenses/' + path.relative_to(native_root / 'licenses').as_posix()] = path.read_bytes()
		jar(stage / f'java/veroscript-java-{version}-{target}.jar', native_files)
		tools_root = stage / 'java/tools'
		expected_tool = 'VeroScriptJavaAotGenerate.exe' if target.startswith('win-') else 'VeroScriptJavaAotGenerate'
		if not tools_root.is_dir() or not (tools_root / expected_tool).is_file():
			raise ValueError(f'Missing required Java AOT tool {expected_tool} in {tools_root}')
		tools_stem = f'VeroScriptJavaTools-{version}-{target}'
		tools_members: dict[str, tuple[bytes, int]] = {f'{tools_stem}/LICENSE': (license_text, 0o644)}
		for path in sorted(tools_root.rglob('*')):
			if not path.is_file():
				continue
			relative = path.relative_to(tools_root).as_posix()
			if relative.startswith('licenses/'):
				tools_members[f'{tools_stem}/{relative}'] = (path.read_bytes(), 0o644)
			else:
				mode = 0o755 if path.name in {'VeroScriptJavaAotGenerate', 'VeroScriptJavaAotGenerate.exe'} else 0o644
				tools_members[f'{tools_stem}/bin/{relative}'] = (path.read_bytes(), mode)
		if target.startswith('win-'):
			tools_archive = stage / f'java/{tools_stem}.zip'
			with zipfile.ZipFile(tools_archive, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
				for name, (data, mode) in sorted(tools_members.items()):
					info = zipfile.ZipInfo(name, date_time=(2000, 1, 1, 0, 0, 0))
					info.compress_type = zipfile.ZIP_DEFLATED
					info.external_attr = (0o100000 | mode) << 16
					archive.writestr(info, data)
		else:
			tools_archive = stage / f'java/{tools_stem}.tar.gz'
			with tarfile.open(tools_archive, 'w:gz', compresslevel=9) as archive:
				for name, (data, mode) in sorted(tools_members.items()):
					info = tarfile.TarInfo(name)
					info.size = len(data)
					info.mode = mode
					info.mtime = 946684800
					archive.addfile(info, io.BytesIO(data))
		# Maven files stay local; publishing is a separate, explicit operation.
		for name, artifact, description in (
			('java', 'veroscript-java', 'VeroScript Java runtime SDK'),
			('tools', 'veroscript-java-tools', 'VeroScript Java frontend, binding generator and transpiler')):
			dependency = '' if name == 'java' else f'<dependencies><dependency><groupId>org.veroscript</groupId><artifactId>veroscript-java</artifactId><version>{version}</version></dependency></dependencies>'
			(stage / f'java/{artifact}-{version}.pom').write_text(f'<?xml version="1.0" encoding="UTF-8"?>\n<project xmlns="http://maven.apache.org/POM/4.0.0"><modelVersion>4.0.0</modelVersion><groupId>org.veroscript</groupId><artifactId>{artifact}</artifactId><version>{version}</version><name>{description}</name><url>https://veroscript.org</url><licenses><license><name>MIT</name><url>https://opensource.org/license/mit</url></license></licenses>{dependency}</project>\n', encoding='utf-8')
		for path in sorted((stage / 'java').glob('*')):
			if path.suffix in {'.jar', '.pom', '.zip'} or path.name.endswith('.tar.gz'):
				path.with_name(path.name + '.sha256').write_text(hashlib.sha256(path.read_bytes()).hexdigest() + '\n', encoding='ascii')
		stage.rename(output)
	print(output)


def main() -> None:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--build', required=True, type=Path)
	parser.add_argument('--output', required=True, type=Path)
	parser.add_argument('--target', required=True)
	parser.add_argument('--config', default='Release')
	parser.add_argument('--cmake', default='cmake')
	parser.add_argument('--version', default=None)
	parser.add_argument('--interop', type=Path, default=None,
		help='Published Interop business version directory whose shared library is bundled verbatim')
	args = parser.parse_args()
	package(args.build, args.output, args.target, args.config, args.cmake, args.version, args.interop)


if __name__ == '__main__':
	main()
