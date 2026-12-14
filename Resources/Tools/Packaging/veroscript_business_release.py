# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Independent business versions and recoverable module Release publication."""
from __future__ import annotations
import argparse
import concurrent.futures
import functools
import inspect
import threading
import hashlib
from email.parser import BytesParser
import json
import os
import re
from pathlib import Path
import shutil
import sys
import tempfile
import time
import uuid
import xml.etree.ElementTree as ET

from veroscript_paths import module_root, repository_root

if __name__ == '__main__':
	sys.modules.setdefault('veroscript_business_release', sys.modules[__name__])

from veroscript_release import (TARGETS, RELEASE_TARGETS, MOBILE_TARGETS, _inode_key, default_verification_jobs,
	digest, host_target, linked_path, safe_member, safe_output, scratch_directory, version)

from veroscript_products import (ALL_FOUNDATION_BUSINESSES, ALL_SDK_MODULE_BUSINESSES, FEATURE_MODULE_BUSINESSES,
								 ASMJIT_PACKAGE_NAME, BYTECODE_VM_PACKAGE_NAME, MODULE_PACKAGE_NAMES, FOUNDATION_PACKAGE_NAMES,
								 FOUNDATION_BUSINESSES, MEDIA_BROWSER_BUSINESSES, MEDIA_BROWSER_PACKAGE_NAMES, BUSINESSES,
								 DESKTOP_BUSINESSES, SELECTABLE_DESKTOP_BUSINESSES, IDE_BUSINESSES, ALL_BUSINESSES,
								 MODULE_BUSINESSES, INSTALLABLE_PACKAGE_NAMES, INSTALLER_BUSINESSES, IDE_PRODUCTS,
								 check_product_inventory, business_route, installer_filename, target_businesses,
								 DISTRIBUTION_SCOPES, NATIVE_TARGETS, ARTIFACT_CATEGORIES, BUSINESS_ROUTES,
								 MOBILE_NATIVE_BUSINESSES, MOBILE_NATIVE_PREFIXES, SDK_MODULE_BUSINESSES, WINDOWS_WHEEL_TAGS)
from veroscript_products import LANGUAGE_DISTRIBUTIONS
from veroscript_language_distributions import (interop_member, language_artifact, language_source, language_support,
	verify_bound_interop, verify_language_artifact, verify_language_inventory)

PREFIXES = {'VeroScriptRuntime': 'Runtime', 'VeroScriptSDK': 'CoreSDK', 'VeroScriptSymbols': 'CoreSDK',
			'VeroScriptInteropSDK': 'Interop', 'VeroScriptCpp': 'Cpp', 'VeroScriptCSharp': 'CSharp',
			'VeroScriptPython': 'Python', 'VeroScriptWebAssemblySDK': 'WebAssembly', ASMJIT_PACKAGE_NAME: 'Jit', BYTECODE_VM_PACKAGE_NAME: 'Vm',
			**{info['artifact']: business for business, info in IDE_PRODUCTS.items()},
			**{name: business for business, name in {**MODULE_PACKAGE_NAMES, **FOUNDATION_PACKAGE_NAMES, **MEDIA_BROWSER_PACKAGE_NAMES}.items()},}
PREFIXES.update({'VeroScriptAndroidSDK': 'Android', 'VeroScriptIOSSDK': 'iOS', 'VeroScriptPythonMobile': 'Python'})
PREFIXES.update({prefix: business for business, prefix in MOBILE_NATIVE_PREFIXES.items()})


COLLECTION_SCHEMA = 1
INDEX_SCHEMA = 5
BUSINESS_SCHEMA = 3
COLLECTION_PRODUCT = 'VeroScript Release Set'
INDEX_PRODUCT = 'VeroScript Release Collection'
MANIFEST_PRODUCT = 'VeroScript Business Release'

PORTABLE_BUSINESSES = frozenset({'Resources', *IDE_BUSINESSES, *LANGUAGE_DISTRIBUTIONS})
_publication_owners = threading.local()
_verification_cache = threading.local()


def load_versions(repo: Path, path: Path | None = None, override: str | None = None,
				  businesses: list[str] | None = None) -> dict:
	path = path or module_root(repo) / 'Resources/Tools/Packaging/ReleaseVersions.json'
	config = json.loads(path.read_text(encoding='utf-8-sig'))
	if config.get('schemaVersion') != 1 or set(config.get('businesses', {})) != set(ALL_BUSINESSES):
		raise ValueError('ReleaseVersions must define every known business, without unknown keys')
	config['nativeVersion'] = version(config['nativeVersion'])
	for business, value in config['businesses'].items():
		config['businesses'][business] = version(value)
	selected = businesses or list(ALL_BUSINESSES)
	if len(selected) != len(set(selected)) or any(item not in ALL_BUSINESSES for item in selected):
		raise ValueError('Unknown or duplicate release business')
	if override:
		for business in selected:
			config['businesses'][business] = version(override)
	return config


def artifact_business(path: str) -> str:
	if path.startswith('Resources/'):
		return 'Resources'
	filename = Path(path).name
	if language := language_artifact(filename):
		return language
	if filename.startswith('veroscript-') and filename.endswith(('.whl', '.tar.gz')):
		return 'Python'
	if filename.startswith('VeroScript.CSharp') and filename.endswith(('.nupkg', '.snupkg')):
		return 'CSharp'
	if filename.startswith('VeroScriptDocs-'):
		return 'Resources'
	for business in BUSINESSES:
		if filename.startswith(f'VeroScript{business}Installer-'):
			return business
	# Prefer vs-font-backend over its shared vs-font prefix, independent of catalog order.
	for prefix in sorted(PREFIXES, key=len, reverse=True):
		if filename.startswith(prefix + '-'):
			return PREFIXES[prefix]
	raise ValueError(f'Unknown business artifact: {path}')


def _is_shared_react_native_artifact(path: str) -> bool:
	filename = Path(path).name
	return filename.startswith('veroscript-react-native-') and filename.endswith('.tgz')


def _artifact_matches_business(path: str, business: str) -> bool:
	if _is_shared_react_native_artifact(path) and business in ('JavaScript', 'TypeScript'):
		return True
	return artifact_business(path) == business


def distribution_identity(path: Path, *, entries: dict | None = None) -> tuple[str, str] | None:
	"""Read distribution versions from metadata, never from a renamed file."""
	from veroscript_release import archive_entries
	if path.name.startswith('veroscript-') and path.name.endswith(('.whl', '.tar.gz')):
		from veroscript_python_wheels import distribution_metadata
		if entries is None:
			entries = archive_entries(path, max_entry_bytes=1024 * 1024)
		message = BytesParser().parsebytes(distribution_metadata(path, entries))
		package_version = version(message['Version'])
		if message['Name'] != 'veroscript' or not path.name.startswith(f'veroscript-{package_version}-') and path.name != f'veroscript-{package_version}.tar.gz':
			raise ValueError(f'Python distribution filename/metadata mismatch: {path}')
		return 'Python', package_version
	if path.name.startswith('VeroScript.CSharp') and path.name.endswith(('.nupkg', '.snupkg')):
		entries = archive_entries(path, max_entry_bytes=1024 * 1024)
		nuspec = [data for name, (data, _) in entries.items() if name.endswith('.nuspec')]
		if len(nuspec) != 1:
			raise ValueError(f'Missing/ambiguous NuGet metadata: {path}')
		document = ET.fromstring(nuspec[0])
		values = {node.tag.split('}')[-1]: node.text for node in document.iter()}
		package_version = version(values['version'])
		if path.name != f"{values['id']}.{package_version}{path.suffix}":
			raise ValueError(f'NuGet distribution filename/metadata mismatch: {path}')
		return 'CSharp', package_version
	return None


def destination_name(source: str, business: str) -> str:
	if business == 'Resources' and not (source.startswith('Resources/VeroScriptDocs-') and source.endswith('.zip')):
		return source
	return artifact_category(source, business) + '/' + Path(source).name


def distribution_targets(path: Path, fallback: str) -> tuple[str, ...]:
	"""Route collected wheels by their platform tag, including a CI merge job."""
	if fallback not in RELEASE_TARGETS:
		raise ValueError('Distribution publication requires a native/mobile consuming target')
	if path.suffix != '.whl':
		manifest_name(fallback)
		return (fallback,)
	targets = set()
	windows = {tag: target for target, tag in WINDOWS_WHEEL_TAGS.items()}
	for tag in path.stem.rsplit('-', 1)[-1].split('.'):
		if tag in windows:
			targets.add(windows[tag])
		elif tag.startswith(('manylinux', 'musllinux', 'linux_')) and tag.endswith(('_x86_64', '_aarch64')):
			targets.add('linux-x64' if tag.endswith('_x86_64') else 'linux-arm64')
		elif tag.startswith('macosx_') and tag.endswith(('_x86_64', '_arm64', '_universal2')):
			if tag.endswith(('_x86_64', '_universal2')):
				targets.add('macos-x64')
			if tag.endswith(('_arm64', '_universal2')):
				targets.add('macos-arm64')
		elif tag == 'any':
			targets.add(fallback)
		else:
			raise ValueError(f'Unsupported distribution platform tag: {path.name}')
	for target in targets:
		manifest_name(target)
	return tuple(sorted(targets))


def manifest_name(target: str) -> str:
	from veroscript_products import DISTRIBUTION_SCOPES
	if target not in DISTRIBUTION_SCOPES:
		raise ValueError(f'Unknown target: {target}')
	return 'release-manifest.json'


def foundation_dependency_closure(manifests, read_dependency):
	"""Validate and retain indirect pins when a backend uses a historical SDK."""
	pending = [manifest for manifest in manifests if manifest['business'] in ALL_FOUNDATION_BUSINESSES]
	found = {}
	while pending:
		manifest = pending.pop()
		key = (manifest['business'], manifest['version'], manifest['buildId'])
		if key in found:
			continue
		found[key] = manifest
		for dependency, pin in manifest.get('dependencies', {}).items():
			owned = read_dependency(dependency, pin['version'])
			if owned['business'] != dependency or owned['buildId'] != pin['buildId']:
				raise ValueError('Foundation dependency build mismatch: ' + manifest['business'] + '/' + dependency)
			if dependency in ALL_FOUNDATION_BUSINESSES:
				pending.append(owned)
			else:
				found[(dependency, owned['version'], owned['buildId'])] = owned
	return list(found.values())


def move_directory(source: Path, destination: Path) -> None:
	for attempt in range(7):
		try:
			source.rename(destination)
			return
		except PermissionError:
			if os.name != 'nt' or attempt == 6:
				raise
			time.sleep(min(0.2 * 2 ** attempt, 2))


def guard_tree(path: Path) -> None:
	for current in (path, *path.parents):
		if linked_path(current):
			# Darwin's root-owned system aliases are ancestors of ordinary
			# tempfile paths. Links within a publication tree remain forbidden.
			expected = {'/tmp': '/private/tmp', '/var': '/private/var', '/etc': '/private/etc'}
			trusted = False
			if sys.platform == 'darwin' and current != path and current.as_posix() in expected:
				try:
					trusted = current.lstat().st_uid == 0 and current.resolve(strict=True) == Path(expected[current.as_posix()])
				except OSError:
					pass
			if not trusted:
				raise ValueError(f'Linked publication path: {current}')
		if current.exists() and not current.is_dir():
			raise ValueError(f'Publication has a file ancestor: {current}')
	if path.exists():
		for current in path.rglob('*'):
			if linked_path(current):
				raise ValueError(f'Linked publication entry: {current}')


def collection_root(repo: Path, root: Path) -> Path:
	repo = repo.resolve()
	root = Path(os.path.abspath(root))
	if not root.is_relative_to(repo) or root == repo:
		raise ValueError('Business collection must be below the repository')
	allowed = (module_root(repo) / 'Release', repo / '.tmp', repo / 'dist')
	if not (root == allowed[0] or any(root != parent and root.is_relative_to(parent) for parent in allowed[1:])):
		raise ValueError(f'Business collection must be {allowed[0]} or a dedicated .tmp/dist directory')
	for parent in root.relative_to(repo).parents:
		ancestor = repo / parent
		if any((ancestor / marker).exists() for marker in ('release-index.json', 'release-manifest.json', '.publication-lock')):
			raise ValueError(f'Business collection cannot be nested inside another release output: {ancestor}')
	if (root / '.publication-lock').exists() and str(root) not in getattr(_publication_owners, 'paths', set()):
		raise FileExistsError('Another publication owns the collection lock')
	if (root / 'release-index.json').is_file():
		_read_indexes(root)
	else:
		require_business_layout(root)
	return root





class _ThreadSafeCache:
	"""Thread-safe per-operation verification cache shared across worker threads."""

	def __init__(self):
		self.lock = threading.Lock()
		self._records = {}
		self.inode_digests = {}
		self.once = {}

	def __contains__(self, key):
		with self.lock:
			return key in self._records

	def __getitem__(self, key):
		with self.lock:
			return self._records[key]

	def __setitem__(self, key, value):
		with self.lock:
			self._records[key] = value

	def get(self, key, default=None):
		with self.lock:
			return self._records.get(key, default)

	def audit_context(self, executor=None) -> dict:
		return {
			'lock': self.lock,
			'inode_digests': self.inode_digests,
			'once': self.once,
			'executor': executor,
		}


def _digest_in_operation(path: Path, stat_info: os.stat_result | None = None) -> str:
	cache = getattr(_verification_cache, 'records', None)
	if isinstance(cache, _ThreadSafeCache):
		ikey = _inode_key(path, stat_info)
		if ikey is not None:
			with cache.lock:
				existing = cache.inode_digests.get(ikey)
			if existing is not None:
				return existing
			computed = digest(path)
			with cache.lock:
				cache.inode_digests[ikey] = computed
			return computed
	return digest(path)


def _run_with_cache(cache, owners, fn, *args, **kwargs):
	prev_cache = getattr(_verification_cache, 'records', None)
	prev_owners = getattr(_publication_owners, 'paths', None)
	_verification_cache.records = cache
	if owners is not None:
		_publication_owners.paths = owners
	try:
		return fn(*args, **kwargs)
	finally:
		_verification_cache.records = prev_cache
		if owners is not None:
			_publication_owners.paths = prev_owners


def verification_operation(function):
	@functools.wraps(function)
	def invoke(*args, **kwargs):
		outer = getattr(_verification_cache, 'records', None)
		if outer is None:
			_verification_cache.records = _ThreadSafeCache()
		try:
			return function(*args, **kwargs)
		finally:
			if outer is None:
				_verification_cache.records = None
	return invoke


def cache_business_verification(function):
	@functools.wraps(function)
	def invoke(root, target):
		cache = getattr(_verification_cache, 'records', None)
		if cache is None:
			return function(root, target)
		guard_tree(root)
		data = (root / manifest_name(target)).read_bytes()
		manifest = json.loads(data)
		identities = []
		for item in manifest.get('artifacts', []):
			file = root / portable_path(item['path'])
			info = file.stat()
			identities.append((item['path'], info.st_size, info.st_mtime_ns, info.st_ctime_ns, info.st_mode, info.st_ino))
		key = (str(root), target, hashlib.sha256(data).digest(), tuple(identities))
		if key not in cache:
			cache[key] = function(root, target)
		return cache[key]
	return invoke


def business_root(root: Path, business: str, target: str) -> Path:
	manifest_name(target)
	return root / business_route(business) / target


def collection_index(root: Path, target: str) -> Path:
	manifest_name(target)
	return root / 'indexes' / (target + '.json')


def acquire_collection_lock(repo: Path, root: Path, *, create_root: bool = False) -> tuple[Path, Path]:
	key = hashlib.sha256(os.fsencode(os.path.normcase(str(root)))).hexdigest()
	stable = scratch_directory(repo) / f'veroscript-collection-lock-{key}'
	try:
		descriptor = os.open(stable, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
	except FileExistsError as error:
		raise FileExistsError('Another publication owns the collection lock') from error
	os.close(descriptor)
	marker = root / '.publication-lock'
	try:
		if create_root:
			root.mkdir(parents=True, exist_ok=True)
		descriptor = os.open(marker, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
		os.close(descriptor)
	except BaseException:
		stable.unlink()
		raise
	_publication_owners.paths = getattr(_publication_owners, 'paths', set()) | {str(root)}
	return marker, stable


def release_collection_lock(lock: tuple[Path, Path]) -> None:
	marker, stable = lock
	_publication_owners.paths = getattr(_publication_owners, 'paths', set()) - {str(marker.parent)}
	try:
		marker.unlink(missing_ok=True)
	finally:
		stable.unlink()


def portable_path(name: str) -> str:
	canonical = safe_member(name)
	reserved = r'(?i)(con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\..*)?'
	if canonical != name or any(part.endswith((' ', '.')) or re.fullmatch(reserved, part) for part in Path(name).parts):
		raise ValueError('Non-portable release path: ' + name)
	return name


def artifact_category(source: str, business: str) -> str:
	name = Path(source).name
	if business == 'Resources' and source.startswith('Resources/') and not name.startswith('VeroScriptDocs-'):
		return 'Resources'
	if source.startswith('installer/') or 'Installer-' in name:
		if business not in INSTALLER_BUSINESSES:
			raise ValueError('Modules/mobile/editor businesses do not provide standalone installers')
		return 'installers'
	if source.startswith('symbols/') or name.endswith('.snupkg'):
		return 'symbols'
	if business in LANGUAGE_DISTRIBUTIONS and name.endswith(('.tgz', '.crate', '.nupkg', '.jar', '.pom')):
		return 'packages'
	if name.endswith(('.vspkg', '.vsix', '.whl', '.nupkg', '.aar')) or business == 'Python' and name.startswith('veroscript-') or business in IDE_PRODUCTS:
		return 'packages'
	if any(name.startswith(prefix + '-') for prefix in MOBILE_NATIVE_PREFIXES.values()):
		return 'sdks'
	return 'archives' if business in ('Runtime', 'Jit', 'Vm', 'Resources') else 'sdks'


def canonical_source(source: str, business: str) -> str:
	name = Path(source).name
	if business in LANGUAGE_DISTRIBUTIONS:
		return language_source(business, name)
	if business == 'CSharp' and name.endswith(('.nupkg', '.snupkg')):
		return 'distributions/csharp/' + name
	if business == 'Python' and name.startswith('veroscript-'):
		return 'distributions/python/' + name
	return source


def audit_source(item: dict, business: str, target: str) -> str:
	from veroscript_products import MOBILE_LANGUAGE_BUSINESSES
	if target in MOBILE_TARGETS and (business == 'CSharp' and item['path'].endswith(('.nupkg', '.snupkg'))
			or business in MOBILE_LANGUAGE_BUSINESSES):
		return 'mobile/' + Path(item['path']).name
	return item['sourcePath']


def artifact_scope(source: str, business: str, target: str) -> str:
	name = Path(source).name
	if business in LANGUAGE_DISTRIBUTIONS:
		if target in MOBILE_TARGETS and business != 'Rust':
			return target
		return 'any'
	if business == 'Resources' or business in IDE_PRODUCTS or business == 'CSharp' and name.endswith(('.nupkg', '.snupkg')):
		return 'any'
	if business == 'Python' and name.startswith('veroscript-'):
		if name.endswith('.tar.gz') or name.endswith('-any.whl') or name.endswith('_universal2.whl'):
			return 'any'
	if business == 'WebAssembly' and artifact_category(source, business) == 'sdks':
		return 'wasm32'
	return target


def artifact_support(path: Path, source: str, business: str, scope: str, *, product_version=None) -> tuple[list[str], list[str]]:
	if business in LANGUAGE_DISTRIBUTIONS:
		if business == 'VisualBasic':
			from veroscript_language_distributions import visualbasic_package_targets
			targets = list(visualbasic_package_targets(path))
			if scope in MOBILE_TARGETS:
				if scope not in targets:
					raise ValueError(f'Visual Basic mobile package does not support {scope}: {path.name}')
				return [scope], [scope]
			return targets, targets
		targets = list(language_support(path.name, business, product_version))
		if scope in MOBILE_TARGETS:
			if scope not in targets:
				raise ValueError(f'Mobile language package does not support {scope}: {path.name}')
			return [scope], [scope]
		return targets, targets
	if scope not in ('any', 'wasm32'):
		return [scope], [scope]
	if scope == 'wasm32':
		return ['wasm32'], sorted(NATIVE_TARGETS)
	if business == 'Resources':
		return sorted(RELEASE_TARGETS), sorted(RELEASE_TARGETS)
	if business == 'CSharp':
		from veroscript_release import archive_entries
		entries = archive_entries(path, max_entry_bytes=4096)
		frameworks = {name.split('/')[1] for name in entries if name.startswith('lib/') and len(name.split('/')) > 2}
		# DotnetTool packages (and their symbol packages) use tools/<tfm>/<rid>/,
		# rather than the lib/<tfm>/ layout of ordinary managed libraries.
		nuspec = [data for name, (data, _) in entries.items() if name.endswith('.nuspec')]
		if len(nuspec) == 1:
			document = ET.fromstring(nuspec[0])
			package_types = {node.get('name') for node in document.iter() if node.tag.split('}')[-1] == 'packageType'}
			if package_types & {'DotnetTool', 'SymbolsPackage'}:
				frameworks.update(name.split('/')[1] for name in entries
					if name.startswith('tools/') and len(name.split('/')) > 3 and name.split('/')[2] == 'any')
		targets = set(NATIVE_TARGETS) if any('android' not in name and 'ios' not in name for name in frameworks) else set()
		for mobile in ('android', 'ios'):
			if any(mobile in framework for framework in frameworks):
				targets.add(mobile)
		if not targets:
			raise ValueError('NuGet package has no declared supported framework: ' + path.name)
		return sorted(targets), sorted(targets)
	if path.suffix == '.whl' and not path.name.endswith('-any.whl'):
		targets = list(distribution_targets(path, 'macos-x64'))
		return targets, targets
	return sorted(NATIVE_TARGETS), sorted(NATIVE_TARGETS)


def require_business_layout(root: Path) -> None:
	guard_tree(root)
	if not root.exists():
		return
	if any(root.glob('release-index-*.json')) or any((root / target).exists() for target in RELEASE_TARGETS) or (root / 'Utils').exists():
		raise ValueError('Unsupported old release format; clean owned outputs and rebuild from source')
	entry = root / 'release-index.json'
	if not entry.is_file():
		if any(path.name != '.publication-lock' for path in root.iterdir()):
			raise ValueError('unmanaged/old collection without release-index.json; rebuild from source')
		return
	metadata = json.loads(entry.read_text(encoding='utf-8'))
	if type(metadata.get('schemaVersion')) is not int or metadata['schemaVersion'] != COLLECTION_SCHEMA or metadata.get('product') != COLLECTION_PRODUCT:
		raise ValueError('Unsupported collection format; rebuild from source')
	owned_roots = {route.split('/', 1)[0] for route in BUSINESS_ROUTES.values()}
	allowed = owned_roots | {'release-index.json', 'indexes', '.publication-lock'}
	unowned = sorted(path.name for path in root.iterdir() if path.name not in allowed)
	if unowned:
		raise ValueError('Collection contains unowned top-level entries: ' + ', '.join(unowned)
			+ '. Use a dedicated collection directory or preserve these entries outside Release.')


@cache_business_verification
def read_business(root: Path, target: str) -> dict:
	guard_tree(root)
	file = root / manifest_name(target)
	manifest = json.loads(file.read_text(encoding='utf-8'))
	business = manifest.get('business')
	if (type(manifest.get('schemaVersion')) is not int or manifest['schemaVersion'] != BUSINESS_SCHEMA
			or manifest.get('product') != MANIFEST_PRODUCT or business not in ALL_BUSINESSES
			or manifest.get('target') != target or root.name != version(manifest['version'])
			or tuple(root.parts[-(len(Path(business_route(business)).parts) + 2):-1]) != (*Path(business_route(business)).parts, target)):
		raise ValueError(f'Invalid/old business release identity: {file}')
	if not re.fullmatch('[0-9a-f]{64}', manifest.get('buildId', '')) or manifest.get('payloadPolicyVersion') != 1:
		raise ValueError('Invalid business build/payload identity')
	if target not in ('any', 'wasm32'):
		version(manifest['nativeVersion'])
	elif 'nativeVersion' in manifest:
		raise ValueError('A portable manifest cannot pin the publishing host native version')
	for key in ('supportedTargets', 'consumerTargets'):
		values = manifest.get(key)
		if not isinstance(values, list) or not values or values != sorted(set(values)) or not set(values).issubset(DISTRIBUTION_SCOPES):
			raise ValueError('Invalid business ' + key)
	if target not in ('any', 'wasm32') and (manifest['supportedTargets'] != [target] or manifest['consumerTargets'] != [target]
			or business not in target_businesses(target, optional=True)):
		raise ValueError('Business is not supported on its recorded target')
	if target == 'wasm32' and (business != 'WebAssembly' or manifest['supportedTargets'] != ['wasm32']):
		raise ValueError('Only the portable WebAssembly SDK belongs to wasm32')
	if 'pythonWheelVersions' in manifest:
		from veroscript_python_wheels import validate_versions
		if business != 'Python':
			raise ValueError('A wheel matrix belongs to Python only')
		validate_versions(manifest['pythonWheelVersions'])
	if target in MOBILE_TARGETS and business in MOBILE_NATIVE_BUSINESSES:
		if manifest.get('mobileNativeSdkPolicyVersion') != 1 or manifest.get('dependencies', {}) or 'modulePackagePolicyVersion' in manifest:
			raise ValueError('Mobile native SDKs require their self-contained static dependency contract')
	elif business == 'Cpp':
		pin = manifest.get('dependencies', {}).get('CoreSDK', {})
		if pin.get('buildId') != manifest['buildId']:
			raise ValueError('Invalid C++ dependency build identity')
		version(pin['version'])
	for dependency, pin in manifest.get('dependencies', {}).items():
		if dependency not in ALL_BUSINESSES or dependency == business or not re.fullmatch('[0-9a-f]{64}', pin.get('buildId', '')):
			raise ValueError('Invalid business dependency')
		version(pin['version'])
	if IDE_PRODUCTS.get(business, {}).get('base'):
		from veroscript_ide import verify_ide_dependencies
		verify_ide_dependencies({business: manifest.get('dependencies')}, {business}, {}, {})
	expected, sources, aliases, checksums = set(), set(), set(), []
	binding_contracts = set()
	binding_native_versions = set()
	if not manifest.get('artifacts'):
		raise ValueError('Business release cannot have an empty artifact inventory')
	for item in manifest['artifacts']:
		name, source = portable_path(item['path']), portable_path(item['sourcePath'])
		category = artifact_category(source, business)
		if (name != destination_name(source, business) or item.get('role') != category
				or name in expected or name.casefold() in aliases or source in sources or not _artifact_matches_business(source, business)
				or artifact_scope(source, business, target if target not in ('any', 'wasm32') else 'native') != target):
			raise ValueError('Invalid business artifact/role/scope: ' + name)
		if category == 'installers' and Path(name).name != installer_filename(business, manifest['version'], target):
			raise ValueError('Installer download filename differs from the target contract: ' + name)
		expected.add(name)
		sources.add(source)
		aliases.add(name.casefold())
		path = root / name
		if type(item.get('size')) is not int or item['size'] < 0 or not re.fullmatch('[0-9a-f]{64}', item.get('sha256', '')) or not path.is_file():
			raise ValueError('Missing/stale business artifact: ' + str(path))
		stat_info = path.stat()
		if stat_info.st_size != item['size'] or _digest_in_operation(path, stat_info) != item['sha256']:
			raise ValueError('Missing/stale business artifact: ' + str(path))
		if item.get('mode') not in (0o644, 0o755) or (os.name != 'nt' and item['mode'] != (stat_info.st_mode & 0o777)):
			raise ValueError('Business artifact permissions mismatch: ' + name)
		if business in LANGUAGE_DISTRIBUTIONS:
			verify_language_artifact(path, business, manifest['version'])
		if business in ('CSharp', 'Python') and (name.endswith(('.whl', '.nupkg', '.snupkg')) or Path(name).name.startswith('veroscript-')):
			if distribution_identity(path) != (business, manifest['version']):
				raise ValueError('Ecosystem metadata/business version mismatch')
		if category != 'symbols' and business in (*FEATURE_MODULE_BUSINESSES, *ALL_FOUNDATION_BUSINESSES) and target not in MOBILE_TARGETS:
			from veroscript_modules import read_module_metadata
			metadata = read_module_metadata(path)
			pins = {key: pin['version'] for key, pin in manifest.get('dependencies', {}).items()
				if business in ALL_FOUNDATION_BUSINESSES or key != 'CoreSDK'}
			if metadata['dependencies'] != pins or manifest.get('modulePackagePolicyVersion') == 1 and metadata['payloadId'] != manifest['buildId']:
				raise ValueError('Module package/business dependency identity mismatch')
			if business in ALL_FOUNDATION_BUSINESSES and (metadata['payloadId'] != manifest['buildId'] or metadata['dependencyBuildIds'] != {key: pin['buildId'] for key, pin in manifest.get('dependencies', {}).items()}):
				raise ValueError('Foundation package/business build mismatch')
			if business in FEATURE_MODULE_BUSINESSES and business != 'Json' and metadata.get('networkImplementationId') != manifest.get('networkImplementationId'):
				raise ValueError('Module Network foundation identity mismatch')
			if business in FEATURE_MODULE_BUSINESSES and 'bindingCoreNativeVersion' in metadata:
				binding_native_versions.add(version(metadata['bindingCoreNativeVersion']))
			if business in FEATURE_MODULE_BUSINESSES and category == 'sdks':
				contract = _feature_sdk_core_contract(path, business, item)
				if contract is not None:
					binding_contracts.add(contract)
		checksums.append(f"{item['sha256']}  {name}")
	if len(binding_contracts) > 1:
		raise ValueError('Feature SDK archives require different Core builds')
	if len(binding_native_versions) > 1:
		raise ValueError('Feature archives record different native Core versions')
	binding_version, binding_build = next(iter(binding_contracts), (None, None))
	binding_native = next(iter(binding_native_versions), None)
	for key, value, field in (('bindingCoreVersion', binding_version, 'version'), ('bindingCoreBuild', binding_build, 'build'),
			('bindingCoreNativeVersion', binding_native, 'native version')):
		if key in manifest and manifest[key] != value:
			raise ValueError(f'Feature SDK Core {field} differs from its business manifest')
		if value is not None:
			manifest[key] = value
	if binding_build is not None and manifest.get('dependencies', {}).get('CoreSDK', {}).get('version') != binding_version:
		raise ValueError('Feature SDK lacks its exact CoreSDK dependency')
	if business in LANGUAGE_DISTRIBUTIONS:
		verify_language_inventory(business, manifest['version'], (Path(source).name for source in sources), scope=target)
		if business == 'Java':
			from veroscript_language_distributions import verify_java_bundle
			verify_java_bundle([root / item['path'] for item in manifest['artifacts']], manifest['version'])
	actual_support, actual_consumers = set(), set()
	for item in manifest['artifacts']:
		supported, consumers = artifact_support(root / item['path'], item['sourcePath'], business, target,
			product_version=manifest['version'])
		actual_support.update(supported)
		actual_consumers.update(consumers)
	if manifest['supportedTargets'] != sorted(actual_support) or manifest['consumerTargets'] != sorted(actual_consumers):
		raise ValueError('Business support declaration differs from its actual artifacts')
	if manifest.get('modulePackagePolicyVersion') == 1 and not any(name.endswith('.vspkg') for name in expected):
		raise ValueError('Installable module business is missing its package')
	if (root / 'checksums.txt').read_text(encoding='utf-8').splitlines() != checksums:
		raise ValueError('Business checksum mismatch: ' + str(root))
	if business in IDE_PRODUCTS:
		if len(expected) != 1 or manifest['artifacts'][0]['sha256'] != manifest['buildId']:
			raise ValueError('IDE business artifact/build identity mismatch')
	return manifest


def verify_business_inventory(root: Path) -> dict:
	manifest = read_business(root, root.parent.name)
	owned = {item['path'] for item in manifest['artifacts']} | {'release-manifest.json', 'checksums.txt'}
	actual = {file.relative_to(root).as_posix() for file in root.rglob('*') if file.is_file()}
	allowed_dirs = {parent.as_posix() for name in owned for parent in Path(name).parents if parent != Path('.')}
	actual_dirs = {file.relative_to(root).as_posix() for file in root.rglob('*') if file.is_dir()}
	if actual != owned or not actual_dirs.issubset(allowed_dirs):
		raise ValueError('Business directory contains unowned files or directories: ' + str(root))
	return manifest


def verify_core_dependency(root: Path, target: str, expected: dict, *, implementation: str | None = None) -> dict:
	from veroscript_release import archive_member_digest, open_archive_member
	core = verify_business_inventory(root)
	if core['target'] != target or expected != {'version': core['version'], 'buildId': core['buildId']}:
		raise ValueError('CoreSDK dependency version or build mismatch')
	archives = [item for item in core['artifacts'] if item['sourcePath'].startswith('sdk/')]
	if len(archives) != 1:
		raise ValueError('CoreSDK dependency requires the published SDK archive')
	archive = root / archives[0]['path']
	prefix = archive.name.removesuffix('.tar.gz').removesuffix('.zip')
	library = 'lib/VeroScript.lib' if target.startswith('win-') else 'lib/libVeroScript.a'
	member = prefix + '/' + library
	# read_business has verified the full archive digest. Repeated pins to
	# the same bytes in this operation need only unpack the library once.
	cache = getattr(_verification_cache, 'records', None)
	key = ('core-library', archives[0]['sha256'], member)
	if cache is not None and key in cache:
		member_digest = cache[key]
	else:
		member_digest = archive_member_digest(archive, member)
		if cache is not None:
			cache[key] = member_digest
	if member_digest != expected['buildId']:
		raise ValueError('CoreSDK dependency Core library build identity mismatch')
	if implementation is not None:
		key = ('core-implementation', archives[0]['sha256'])
		if cache is None or key not in cache:
			with open_archive_member(archive, prefix + '/include/Script/VeroScriptJitBuild.h') as stream:
				header = stream.read(4097)
			builds = re.findall(rb'(?m)^#define VEROSCRIPT_CORE_IMPLEMENTATION_ID "([0-9a-f]{64})"\r?$', header)
			if len(header) > 4096 or len(builds) != 1:
				raise ValueError('Invalid CoreSDK dependency implementation identity')
			actual = builds[0].decode('ascii')
			if cache is not None:
				cache[key] = actual
		else:
			actual = cache[key]
		if actual != implementation:
			raise ValueError('Feature SDK requires a different CoreSDK implementation build')
	return core


def _read_indexes(root: Path) -> tuple[dict, dict]:
	require_business_layout(root)
	if (root / '.publication-lock').exists() and str(root) not in getattr(_publication_owners, 'paths', set()):
		raise ValueError('Publication in progress; retry collection verification')
	metadata = json.loads((root / 'release-index.json').read_text(encoding='utf-8'))
	if not re.fullmatch('[0-9a-f]{32}', metadata.get('generation', '')) or not isinstance(metadata.get('indexes'), dict):
		raise ValueError('Invalid release collection generation/index inventory')
	indexes = {}
	for target, ref in metadata['indexes'].items():
		file = collection_index(root, target)
		if ref.get('path') != file.relative_to(root).as_posix() or digest(file) != ref.get('sha256'):
			raise ValueError('Collection target index path/hash mismatch')
		index = json.loads(file.read_text(encoding='utf-8'))
		if type(index.get('schemaVersion')) is not int or index['schemaVersion'] != INDEX_SCHEMA or index.get('product') != INDEX_PRODUCT or index.get('target') != target or not isinstance(index.get('businesses'), dict):
			raise ValueError('Invalid/old release target index')
		required = list(target_businesses(target)) if target in RELEASE_TARGETS else []
		if index.get('requiredBusinesses') != required:
			raise ValueError(f'Target completeness uses a different product registry: {target}. Use a clean, dedicated release output and rebuild from source.')
		if 'qualificationStatus' in index or 'qualified' in index:
			from veroscript_qualification import target_qualification
			expected_qualification = target_qualification(index['businesses'], index.get('complete', False), target=target)
			if any(index.get(key) != value or type(index.get(key)) is not type(value) for key, value in expected_qualification.items()):
				raise ValueError('Target qualification rollup differs from its business records')
		indexes[target] = index
	actual = {file.name for file in (root / 'indexes').iterdir()}
	if actual != {target + '.json' for target in indexes}:
		raise ValueError('Unowned collection target index')
	return metadata, indexes


def manifest_references(root: Path, index: dict, overlay: dict | None = None, *, qualification_updates=None) -> dict:
	from veroscript_qualification import update_index_qualifications
	result = {}
	target = index['target']
	for business, entry in index['businesses'].items():
		if business not in ALL_BUSINESSES or not isinstance(entry.get('manifests'), list) or not entry['manifests']:
			raise ValueError('Unknown business or empty manifest references')
		seen = set()
		for ref in entry['manifests']:
			scope, release_version = ref['target'], version(ref['version'])
			logical = business_root(root, business, scope) / release_version
			leaf = (overlay or {}).get(logical, logical)
			file = leaf / manifest_name(scope)
			if scope in seen or ref.get('manifest') != (logical / manifest_name(scope)).relative_to(root).as_posix():
				raise ValueError('Invalid/duplicate business index path')
			seen.add(scope)
			manifest = read_business(leaf, scope)
			verify_business_inventory(leaf)
			if digest(file) != ref.get('sha256') or manifest['business'] != business:
				raise ValueError('Business manifest/index hash mismatch')
			if target not in ('any', 'wasm32') and target not in manifest['consumerTargets']:
				raise ValueError('Shared manifest does not support this consuming target')
			if target in ('any', 'wasm32') and scope != target:
				raise ValueError('Shared indexes must reference their own scope')
			if target not in ('any', 'wasm32') and business not in target_businesses(target, optional=True):
				raise ValueError('Business is not part of the selected target')
			result[(business, scope, release_version)] = (leaf, manifest)
	update_index_qualifications(index, result, updates=qualification_updates)
	return result


def composed_businesses(root: Path, index: dict) -> dict:
	references = manifest_references(root, index)
	result = {}
	for business, entry in index['businesses'].items():
		parts = [references[(business, ref['target'], ref['version'])] for ref in entry['manifests']]
		primary = next((manifest for leaf, manifest in parts if manifest['target'] == index['target']), parts[0][1])
		merged = {**primary, 'artifacts': [], 'partial': entry.get('partial', False) or any(m.get('partial', False) for leaf, m in parts)}
		if 'nativeVersion' in entry:
			if business != 'CSharp' or index['target'] not in RELEASE_TARGETS or primary.get('nativeVersion', entry['nativeVersion']) != entry['nativeVersion']:
				raise ValueError('Invalid consuming native-version context')
			merged['nativeVersion'] = version(entry['nativeVersion'])
		for leaf, manifest in parts:
			if manifest['version'] != entry['version']:
				raise ValueError('A composed business must retain matching ecosystem/product versions')
			merged['artifacts'].extend({**item, '_leaf': str(leaf)} for item in manifest['artifacts'])
		result[business] = merged
	return result


def _dependency_closure(root: Path, records: dict, overlay: dict | None = None, *, executor=None) -> dict:
	if executor is not None:
		cache = getattr(_verification_cache, 'records', None)
		owners = getattr(_publication_owners, 'paths', None)
		prewarm_core = {}
		prewarm_interop = {}
		for leaf, manifest in records.values():
			dependencies = manifest.get('dependencies', {})
			binding_version = manifest.get('bindingCoreVersion')
			if binding_version is not None and 'CoreSDK' not in dependencies:
				dependencies = {**dependencies, 'CoreSDK': {'version': binding_version}}
			for business, pin in dependencies.items():
				scope = 'any' if business in IDE_PRODUCTS else manifest['target']
				if business == 'CoreSDK' and scope not in MOBILE_TARGETS and (manifest['business'] == 'Cpp' or binding_version is not None):
					dependency = business_root(root, business, scope) / pin['version']
					dependency = (overlay or {}).get(dependency, dependency)
					if (dependency / manifest_name(scope)).is_file():
						key = (str(dependency), scope, pin.get('version'), pin.get('buildId'), manifest.get('bindingCoreBuild'))
						if key not in prewarm_core:
							prewarm_core[key] = (dependency, scope, pin, manifest.get('bindingCoreBuild'))
			if manifest['business'] in ('JavaScript', 'Lua', 'Java'):
				business, release_version = manifest['business'], manifest['version']
				for item in manifest['artifacts']:
					package = leaf / item['path']
					if interop_member(package.name, business, release_version) is None:
						continue
					try:
						scope, = language_support(package.name, business, release_version)
					except Exception:
						continue
					dependency = business_root(root, 'Interop', scope) / release_version
					dependency = (overlay or {}).get(dependency, dependency)
					mpath = dependency / manifest_name(scope)
					if mpath.is_file():
						key = (item['sha256'], str(dependency))
						if key not in prewarm_interop:
							prewarm_interop[key] = (package, business, release_version, dependency, item['sha256'], mpath)

		def _warm_core(dep, sc, pin_info, impl):
			try:
				actual = read_business(dep, sc)
				expected = pin_info if 'buildId' in pin_info else {**pin_info, 'buildId': actual['buildId']}
				verify_core_dependency(dep, sc, expected, implementation=impl)
			except Exception:
				pass

		def _warm_interop(pkg, b_name, rel_ver, dep, pkg_sha, mpath):
			try:
				proof = ('language-interop', pkg_sha, digest(mpath))
				if cache is not None and proof in cache:
					return
				verify_bound_interop(pkg, b_name, rel_ver, root, interop_root=dep)
				if cache is not None:
					cache[proof] = True
			except Exception:
				pass

		warm_futures = []
		for dep, sc, pin_info, impl in prewarm_core.values():
			warm_futures.append(executor.submit(_run_with_cache, cache, owners, _warm_core, dep, sc, pin_info, impl))
		for pkg, b_name, rel_ver, dep, pkg_sha, mpath in prewarm_interop.values():
			warm_futures.append(executor.submit(_run_with_cache, cache, owners, _warm_interop, pkg, b_name, rel_ver, dep, pkg_sha, mpath))
		for fut in warm_futures:
			fut.result()

	retained, visiting = {}, set()
	def visit(leaf, manifest):
		key = (manifest['business'], manifest['target'], manifest['version'])
		if key in visiting:
			raise ValueError('Business dependency cycle')
		if key in retained:
			return
		visiting.add(key)
		dependencies = manifest.get('dependencies', {})
		binding_version = manifest.get('bindingCoreVersion')
		if binding_version is not None:
			core_pin = dependencies.get('CoreSDK')
			if core_pin is not None and core_pin['version'] != binding_version:
				raise ValueError('Feature SDK Core version conflicts with its declared dependency')
			if core_pin is None:
				# A CMake version requirement by itself does not identify a particular build.
				dependencies = {**dependencies, 'CoreSDK': {'version': binding_version}}
		for business, pin in dependencies.items():
			scope = 'any' if business in IDE_PRODUCTS else manifest['target']
			dependency = business_root(root, business, scope) / pin['version']
			dependency = (overlay or {}).get(dependency, dependency)
			if not (dependency / manifest_name(scope)).is_file():
				label = 'C++/CoreSDK' if manifest['business'] == 'Cpp' else 'Business ' + business
				raise ValueError(label + ' dependency version/build is missing')
			actual = read_business(dependency, scope)
			verify_business_inventory(dependency)
			if 'buildId' in pin and actual['buildId'] != pin['buildId']:
				raise ValueError('Business dependency version/build mismatch: ' + business)
			if business == 'Network' and manifest.get('networkImplementationId') != actual.get('networkImplementationId'):
				raise ValueError('Module Network foundation implementation mismatch')
			if (business == 'CoreSDK' and scope not in MOBILE_TARGETS
					and (manifest['business'] == 'Cpp' or binding_version is not None)):
				# A partial release containing only symbols cannot supply the native SDK.
				expected = pin if 'buildId' in pin else {**pin, 'buildId': actual['buildId']}
				verify_core_dependency(dependency, scope, expected,
					implementation=manifest.get('bindingCoreBuild'))
				native = manifest.get('bindingCoreNativeVersion')
				if native is not None and native != actual['nativeVersion']:
					raise ValueError('Feature SDK requires a different native Core version')
			visit(dependency, actual)
		if manifest['business'] in ('JavaScript', 'Lua', 'Java'):
			business, release_version = manifest['business'], manifest['version']
			for item in manifest['artifacts']:
				package = leaf / item['path']
				if interop_member(package.name, business, release_version) is None:
					continue
				scope, = language_support(package.name, business, release_version)
				dependency = business_root(root, 'Interop', scope) / release_version
				dependency = (overlay or {}).get(dependency, dependency)
				if not (dependency / manifest_name(scope)).is_file():
					raise ValueError(f'{business} requires the published Interop SDK for {scope} ({release_version})')
				actual = read_business(dependency, scope)
				verify_business_inventory(dependency)
				if actual['business'] != 'Interop':
					raise ValueError('Language dependency is not an Interop SDK')
				cache = getattr(_verification_cache, 'records', None)
				proof = ('language-interop', item['sha256'], digest(dependency / manifest_name(scope)))
				if cache is None or proof not in cache:
					verify_bound_interop(package, business, release_version, root, interop_root=dependency)
					if cache is not None:
						cache[proof] = True
				visit(dependency, actual)
		visiting.remove(key)
		retained[key] = (leaf, manifest)
	for leaf, manifest in records.values():
		visit(leaf, manifest)
	return retained


def _installable_dependency_records(retained, target):
	from veroscript_module_packages import NATIVE_DEPENDENCIES, verify_installable_dependencies
	from veroscript_release import open_archive_member
	packages = {}
	cache = getattr(_verification_cache, 'records', None)
	for (business, scope, release_version), (leaf, record) in retained.items():
		if scope != target or business not in INSTALLABLE_PACKAGE_NAMES:
			continue
		artifact = next((item for item in record['artifacts'] if item['path'].endswith('.vspkg')), None)
		if artifact is None:
			continue
		key = ('installable-module-manifest', artifact['sha256'])
		if cache is None or key not in cache:
			with open_archive_member(leaf / artifact['path'], 'veroscript-package.json') as stream:
				data = stream.read(1024 * 1024 + 1)
			if len(data) > 1024 * 1024:
				raise ValueError('Module package manifest exceeds its size limit')
			package = json.loads(data)
			if cache is not None:
				cache[key] = package
		else:
			package = cache[key]
		if package.get('name') != INSTALLABLE_PACKAGE_NAMES[business] or package.get('version') != release_version:
			raise ValueError('Module package identity differs from its published version')
		packages[(business, scope, release_version)] = (package, artifact['sha256'])
	resolved = {}
	for key, (package, _) in packages.items():
		dependencies = {}
		for business, pin in retained[key][1].get('dependencies', {}).items():
			selected = packages.get((business, target, pin['version']))
			if selected is not None:
				dependencies[INSTALLABLE_PACKAGE_NAMES[business]] = selected
		pins = package.get('extensions', {}).get(NATIVE_DEPENDENCIES, {})
		if pins or any('sha256' in spec for spec in package.get('dependencies', {}).values()):
			verify_installable_dependencies(package, dependencies, complete=True)
		resolved[(package['name'], package['version'])] = dependencies
	return resolved


def _collection_inventory(root: Path, *, executor=None) -> dict:
	allowed_files = {'release-index.json', '.publication-lock'}
	allowed_dirs = {'indexes'}
	for route in BUSINESS_ROUTES.values():
		allowed_dirs.update(parent.as_posix() for parent in (Path(route), *Path(route).parents) if parent != Path('.'))
	leaf_entries = []
	for business in ALL_BUSINESSES:
		base = root / business_route(business)
		if not base.is_dir():
			continue
		for platform in base.iterdir():
			if not platform.is_dir() or platform.name not in DISTRIBUTION_SCOPES:
				raise ValueError('Unowned business platform entry: ' + str(platform))
			allowed_dirs.add(platform.relative_to(root).as_posix())
			for leaf in platform.iterdir():
				if not leaf.is_dir():
					raise ValueError('Unowned business version entry')
				version(leaf.name)
				leaf_entries.append((business, platform.name, leaf.name, leaf))
	leaves = {}
	if executor is not None and len(leaf_entries) > 1:
		cache = getattr(_verification_cache, 'records', None)
		owners = getattr(_publication_owners, 'paths', None)
		# Pre-hash all unique on-disk artifacts across all leaves in flat LPT order
		# so even multi-GiB files inside the same business leaf hash concurrently.
		if isinstance(cache, _ThreadSafeCache):
			to_hash = {}
			for _, scope, _, leaf in leaf_entries:
				mpath = leaf / manifest_name(scope)
				try:
					mdata = json.loads(mpath.read_text(encoding='utf-8'))
					items = mdata.get('artifacts') or []
				except Exception:
					continue
				for item in items:
					rel = item.get('path')
					if not isinstance(rel, str):
						continue
					fpath = leaf / rel
					try:
						if not fpath.is_file() or linked_path(fpath):
							continue
						st = fpath.stat()
					except OSError:
						continue
					ikey = _inode_key(fpath, st)
					if ikey is None:
						continue
					with cache.lock:
						known = ikey in cache.inode_digests
					if not known and ikey not in to_hash:
						to_hash[ikey] = (st.st_size, str(fpath), fpath)
			if to_hash:
				ordered_hash = sorted(to_hash.items(), key=lambda kv: (-kv[1][0], kv[1][1]))
				hash_futures = [(ikey, executor.submit(digest, fpath)) for ikey, (_, _, fpath) in ordered_hash]
				for ikey, fut in hash_futures:
					try:
						sha = fut.result()
					except OSError:
						continue
					with cache.lock:
						cache.inode_digests[ikey] = sha
		leaf_futures = [
			executor.submit(_run_with_cache, cache, owners, verify_business_inventory, leaf)
			for _, _, _, leaf in leaf_entries
		]
		for (business, scope, ver_name, leaf), fut in zip(leaf_entries, leaf_futures):
			manifest = fut.result()
			leaves[(business, scope, ver_name)] = (leaf, manifest)
	else:
		for business, scope, ver_name, leaf in leaf_entries:
			manifest = read_business(leaf, scope)
			verify_business_inventory(leaf)
			leaves[(business, scope, ver_name)] = (leaf, manifest)
	for (business, scope, ver_name), (leaf, manifest) in leaves.items():
		prefix = leaf.relative_to(root)
		allowed_dirs.add(prefix.as_posix())
		for item in manifest['artifacts']:
			allowed_files.add((prefix / item['path']).as_posix())
		allowed_files.update((prefix / name).as_posix() for name in ('release-manifest.json', 'checksums.txt'))
		allowed_dirs.update(path.relative_to(root).as_posix() for path in leaf.rglob('*') if path.is_dir())
	allowed_files.update(file.relative_to(root).as_posix() for file in (root / 'indexes').glob('*.json'))
	actual_files = {file.relative_to(root).as_posix() for file in root.rglob('*') if file.is_file()}
	actual_dirs = {file.relative_to(root).as_posix() for file in root.rglob('*') if file.is_dir()}
	if actual_files != allowed_files - ({'.publication-lock'} if not (root / '.publication-lock').exists() else set()) or not actual_dirs.issubset(allowed_dirs):
		raise ValueError('Collection contains unowned files or directories')
	identities = {}
	for leaf, manifest in leaves.values():
		for item in manifest['artifacts']:
			if item['path'].endswith(('.nupkg', '.snupkg', '.whl', '.tgz', '.crate')) or (manifest['business'] == 'Python'
					and Path(item['path']).name.startswith('veroscript-') and item['path'].endswith('.tar.gz')):
				name = Path(item['path']).name
				if name in identities and identities[name] != item['sha256']:
					raise ValueError('Conflicting ecosystem package identity: ' + name)
				identities[name] = item['sha256']
	return leaves


def materialize_businesses(root: Path, index: dict, stage: Path, *, businesses=None, runtime_only=False,
						   read_only_audit: bool = False) -> dict:
	from veroscript_release import verify_release, write_manifest
	manifests = composed_businesses(root, index)
	if runtime_only:
		modules = set(businesses or ()) - {'Runtime'}
		businesses = {'Runtime', *modules}
		if (index['target'] not in NATIVE_TARGETS or not modules
				or not modules.issubset(INSTALLABLE_PACKAGE_NAMES) or not businesses.issubset(manifests)
				or any(manifests[b].get('partial') for b in modules)
				or any(manifests[b].get('modulePackagePolicyVersion') != 1 for b in modules)):
			raise ValueError('Runtime-only materialization requires a published Runtime and selected installable module packages')
	if businesses is not None:
		manifests = {business: manifest for business, manifest in manifests.items() if business in businesses}
	staged_artifacts = {}
	for business, manifest in manifests.items():
		for item in manifest['artifacts']:
			source = audit_source(item, business, index['target'])
			if runtime_only and not (source.startswith('runtime/') if business == 'Runtime' else source.endswith('.vspkg')):
				continue
			rel_source = portable_path(source)
			output = stage / rel_source
			src_path = Path(item['_leaf']) / item['path']
			if output.exists():
				if _is_shared_react_native_artifact(source) and _digest_in_operation(output) == item['sha256'].lower():
					continue
				raise ValueError('Duplicate composed candidate path')
			output.parent.mkdir(parents=True, exist_ok=True)
			if read_only_audit:
				linked = False
				try:
					os.link(src_path, output)
					linked = True
				except OSError:
					shutil.copy2(src_path, output)
				st = output.stat()
				if linked and os.path.samefile(src_path, output) and st.st_size == item['size']:
					sha = item['sha256']
				else:
					sha = _digest_in_operation(output, st)
				staged_artifacts[rel_source] = {'path': rel_source, 'size': st.st_size, 'sha256': sha}
			else:
				shutil.copy2(src_path, output)
	identity = manifests.get('CoreSDK') or manifests.get('Runtime') or next(iter(manifests.values()))
	native_version = identity.get('nativeVersion', identity['version'])
	business_versions = {business: manifest['version'] for business, manifest in manifests.items()}
	if read_only_audit:
		artifacts = [staged_artifacts[key] for key in sorted(staged_artifacts)]
		audit = {
			'schemaVersion': 2,
			'product': 'VeroScript Release Candidate',
			'version': identity['version'],
			'platform': RELEASE_TARGETS[index['target']][0],
			'architecture': RELEASE_TARGETS[index['target']][1],
			'target': index['target'],
			'buildId': identity['buildId'],
			'artifacts': artifacts,
			'businessVersions': business_versions,
			'nativeVersion': version(native_version or identity['version']),
		}
		(stage / 'checksums.txt').write_text(''.join(f"{a['sha256']}  {a['path']}\n" for a in artifacts), encoding='utf-8')
	else:
		write_manifest(stage, identity['version'], index['target'], identity['buildId'],
			business_versions=business_versions, native_version=native_version)
		audit = json.loads((stage / 'release-manifest.json').read_text(encoding='utf-8'))
	file = stage / 'release-manifest.json'
	audit.update(selectedBusinesses=list(manifests),
		partialBusinesses=[b for b, m in manifests.items() if m.get('partial') and not runtime_only],
		businessBuildIds={b: m['buildId'] for b, m in manifests.items()},
		businessNativeVersions={b: m.get('nativeVersion', native_version) for b, m in manifests.items()},
		functionalPayloadBusinesses=list(manifests),
		installableModuleBusinesses=[b for b, m in manifests.items() if m.get('modulePackagePolicyVersion') == 1],
		ideDependencies={b: m['dependencies'] for b, m in manifests.items() if IDE_PRODUCTS.get(b, {}).get('base')})
	if manifests.get('Python', {}).get('pythonWheelVersions'):
		audit['pythonWheelVersions'] = manifests['Python']['pythonWheelVersions']
	file.write_text(json.dumps(audit, indent=2) + '\n', encoding='utf-8')
	if runtime_only:
		verify_release(stage, businesses=set(manifests), runtime_only=True)
	return audit


def _call_verify_release(verify_fn, stage, repo, *, businesses, partial_businesses, resolved_module_dependencies,
						 jobs: int, audit_context: dict | None):
	kwargs = {
		'businesses': businesses,
		'partial_businesses': partial_businesses,
		'allow_historical_module_dependencies': True,
		'allow_historical_ide_dependencies': True,
		'resolved_module_dependencies': resolved_module_dependencies,
	}
	try:
		params = inspect.signature(verify_fn).parameters
		if '_audit_context' in params:
			kwargs['jobs'] = jobs
			kwargs['_audit_context'] = audit_context
	except (TypeError, ValueError):
		pass
	return verify_fn(stage, repo, **kwargs)


@verification_operation
def verify_collection(root: Path, target: str, repo: Path | None = None, *, require_complete: bool = False,
					  required_businesses=None, include_optional: bool = False, require_qualified: bool = False,
					  jobs: int | None = None) -> dict:
	worker_count = default_verification_jobs(jobs)
	metadata, indexes = _read_indexes(root)
	if target not in indexes:
		raise ValueError('Target has no published index: ' + target)
	index = indexes[target]
	executor = concurrent.futures.ThreadPoolExecutor(max_workers=worker_count) if worker_count > 1 else None
	try:
		_collection_inventory(root, executor=executor)
		records = {}
		for scope, value in indexes.items():
			records.update(manifest_references(root, value))
			expected_state = _index_state(root, scope, value['businesses'])
			for field in ('requiredBusinesses', 'missingBusinesses', 'partialBusinesses', 'complete'):
				if value.get(field) != expected_state[field] or type(value.get(field)) is not type(expected_state[field]):
					raise ValueError('Target completeness differs from its actual business inventory: ' + scope)
		retained = _dependency_closure(root, records, executor=executor)
		manifests = composed_businesses(root, index)
		if require_complete or include_optional or required_businesses:
			if target not in RELEASE_TARGETS:
				raise ValueError('Incomplete publication: missing businesses for the selected target')
			if include_optional or required_businesses:
				from veroscript_products import locked_target_businesses
				expected_businesses = locked_target_businesses(target, include_optional=include_optional,
					extra_businesses=required_businesses or ())
			else:
				expected_businesses = target_businesses(target)
			missing_locked = sorted(set(expected_businesses) - set(manifests))
			if missing_locked:
				raise ValueError(f'Incomplete publication: missing businesses for {target}: {", ".join(missing_locked)}')
			if any(m.get('partial') for m in manifests.values()):
				raise ValueError('Incomplete publication: partial businesses')
		if require_qualified:
			if not index.get('qualified'):
				raise ValueError(f'Unqualified publication for {target}: {index.get("qualificationStatus")}')
		if target in RELEASE_TARGETS and manifests:
			from veroscript_release import verify_release
			# The lock protects artifact references throughout a multi-target publication.
			# Inventory and dependency checks above still apply to each generation.
			cache = _verification_cache.records
			locked = str(root) in getattr(_publication_owners, 'paths', set())
			proof = ('composition', str(root), target, metadata['indexes'][target]['sha256']) if locked and repo is None else None
			if proof is None or proof not in cache:
				businesses = set(manifests)
				# Resources and IDE payloads are independent of the native composition.
				# Recheck them when their references change, while retaining a proof
				# of the unchanged native packages under the same publication lock.
				native_references = {business: index['businesses'][business]
					for business in businesses - PORTABLE_BUSINESSES}
				native_proof = ('native-composition', str(root), target,
					json.dumps(native_references, sort_keys=True)) if proof is not None else None
				if native_proof is not None and native_proof in cache:
					businesses &= PORTABLE_BUSINESSES
				if businesses:
					audit_ctx = cache.audit_context(executor) if isinstance(cache, _ThreadSafeCache) else None
					with tempfile.TemporaryDirectory(prefix='veroscript-business-audit-', dir=scratch_directory(repo) if repo else None) as temporary:
						stage = Path(temporary).resolve()
						materialize_businesses(root, index, stage, businesses=businesses, read_only_audit=True)
						module_dependencies = _installable_dependency_records(retained, target) if target in NATIVE_TARGETS else None
						_call_verify_release(
							verify_release, stage, repo,
							businesses=businesses,
							partial_businesses={b for b in businesses if manifests[b].get('partial')},
							resolved_module_dependencies=module_dependencies,
							jobs=worker_count,
							audit_context=audit_ctx,
						)
				if proof is not None:
					cache[proof] = True
					cache[native_proof] = True
		if json.loads((root / 'release-index.json').read_text(encoding='utf-8')) != metadata:
			raise ValueError('Publication generation changed; retry verification')
		return index
	finally:
		if executor is not None:
			executor.shutdown(wait=True)


def obsolete_business_versions(root: Path, target: str, index: dict) -> list[Path]:
	_, indexes = _read_indexes(root)
	records = {key: record for value in indexes.values() for key, record in manifest_references(root, value).items()}
	retained = _dependency_closure(root, records)
	leaves = _collection_inventory(root)
	return sorted(leaf for key, (leaf, manifest) in leaves.items() if key not in retained)


def discard_obsolete_versions(root: Path, target: str, index: dict) -> list[Path]:
	obsolete = obsolete_business_versions(root, target, index)
	for leaf in obsolete:
		guard_tree(leaf)
		if not leaf.resolve().is_relative_to(root.resolve()) or leaf == root:
			raise ValueError('Obsolete release path escapes its collection')
		shutil.rmtree(leaf)
	return obsolete


def prune_versions(repo: Path, root: Path, target: str, *, dry_run: bool = False) -> list[Path]:
	root = collection_root(repo, root)
	require_business_layout(root)
	lock = acquire_collection_lock(repo, root)
	try:
		index = verify_collection(root, target)
		return obsolete_business_versions(root, target, index) if dry_run else discard_obsolete_versions(root, target, index)
	finally:
		release_collection_lock(lock)


def publish_businesses(repo: Path, candidate: Path, root: Path, selected: list[str] | None = None,
					   *, shared_consumers=(), rebuild_local_resources=False) -> None:
	root = collection_root(repo, root)
	lock = acquire_collection_lock(repo, root, create_root=True)
	try:
		_publish_locked(repo, candidate, root, selected, shared_consumers=shared_consumers,
			rebuild_local_resources=rebuild_local_resources)
	finally:
		release_collection_lock(lock)


def _feature_sdk_core_contract(path: Path, business: str, item: dict) -> tuple[str, str | None] | None:
	from veroscript_modules import feature_sdk_core_contract
	cache = getattr(_verification_cache, 'records', None)
	key = ('feature-sdk-core-contract', business, item['sha256'])
	if cache is None:
		return feature_sdk_core_contract(path, business)
	if key not in cache:
		cache[key] = feature_sdk_core_contract(path, business)
	return cache[key]


def _business_metadata(identity: dict, business: str, scope: str, artifacts: list, repo: Path, root: Path,
					   collection: Path, *, publishing: set[str]) -> dict:
	target = identity['target']
	versions = identity['businessVersions']
	build_ids = identity.get('businessBuildIds', {})
	manifest = {'schemaVersion': BUSINESS_SCHEMA, 'product': MANIFEST_PRODUCT, 'business': business,
		'version': versions[business], 'target': scope, 'payloadPolicyVersion': 1,
		'buildId': build_ids.get(business, identity['buildId']),
		'nativeVersion': identity.get('businessNativeVersions', {}).get(business, identity.get('nativeVersion', identity['version'])),
		'artifacts': artifacts}
	if scope in ('any', 'wasm32'):
		values = sorted(item['sha256'] for item in artifacts)
		manifest['buildId'] = values[0] if len(values) == 1 else hashlib.sha256(''.join(values).encode()).hexdigest()
		manifest.pop('nativeVersion')
	elif business in identity.get('partialBusinesses', []):
		manifest['partial'] = True
	if scope not in ('any', 'wasm32') and identity.get('buildEnvironment'):
		manifest['buildEnvironment'] = identity['buildEnvironment']
	if business in identity.get('installableModuleBusinesses', []):
		manifest['modulePackagePolicyVersion'] = 1
	if business == 'Python' and scope in NATIVE_TARGETS:
		from veroscript_python_wheels import supported_versions
		if (module_root(repo) / 'Extensions/Language/Python/pyproject.toml').is_file():
			manifest['pythonWheelVersions'] = list(supported_versions(repo))
		elif identity.get('pythonWheelVersions'):
			manifest['pythonWheelVersions'] = identity['pythonWheelVersions']
	if scope in MOBILE_TARGETS and business in MOBILE_NATIVE_BUSINESSES:
		manifest['mobileNativeSdkPolicyVersion'] = 1
		manifest['dependencies'] = {}
	elif business == 'Cpp':
		manifest['dependencies'] = {'CoreSDK': {'version': versions['CoreSDK'], 'buildId': identity['buildId']}}
	if IDE_PRODUCTS.get(business, {}).get('base'):
		manifest['dependencies'] = identity['ideDependencies'][business]
	if business in (*FEATURE_MODULE_BUSINESSES, *ALL_FOUNDATION_BUSINESSES) and scope not in MOBILE_TARGETS:
		from veroscript_modules import read_module_metadata
		metadata = read_module_metadata(root / artifacts[0]['path'])
		if business in ALL_FOUNDATION_BUSINESSES:
			manifest['buildId'] = metadata['payloadId']
			manifest['dependencies'] = {name: {'version': v, 'buildId': metadata['dependencyBuildIds'][name]} for name, v in metadata['dependencies'].items()}
		else:
			if business != 'Json':
				manifest['networkImplementationId'] = metadata['networkImplementationId']
			pins = {}
			for name, v in metadata.get('dependencies', {}).items():
				if v == versions.get(name) and (name in publishing or name in build_ids):
					dependency_id = build_ids.get(name, identity['buildId'])
				else:
					dependency = business_root(collection, name, scope) / v
					if not (dependency / manifest_name(scope)).is_file():
						raise ValueError('Business ' + name + ' dependency version/build is missing')
					dependency_id = read_business(dependency, scope)['buildId']
				pins[name] = {'version': v, 'buildId': dependency_id}
			manifest['dependencies'] = pins
			for artifact in artifacts:
				if artifact['role'] == 'sdks':
					contract = _feature_sdk_core_contract(root / artifact['path'], business, artifact)
					if contract is not None:
						binding_version, binding_build = contract
						manifest['bindingCoreVersion'] = binding_version
						if 'bindingCoreNativeVersion' in metadata:
							manifest['bindingCoreNativeVersion'] = metadata['bindingCoreNativeVersion']
						if binding_build is not None:
							manifest['bindingCoreBuild'] = binding_build
							if 'CoreSDK' in publishing and versions['CoreSDK'] == binding_version:
								core_id = build_ids.get('CoreSDK', identity['buildId'])
							else:
								core = business_root(collection, 'CoreSDK', scope) / binding_version / manifest_name(scope)
								if not core.is_file():
									raise ValueError('Business CoreSDK dependency version/build is missing')
								core_id = json.loads(core.read_text(encoding='utf-8'))['buildId']
							pins['CoreSDK'] = {'version': binding_version, 'buildId': core_id}
	return manifest


def _index_state(root: Path, target: str, businesses: dict) -> dict:
	if target in RELEASE_TARGETS:
		required = list(target_businesses(target))
		missing = sorted(set(required) - set(businesses))
		partial = sorted(business for business, entry in businesses.items() if entry.get('partial') or any(read_business(root / Path(ref['manifest']).parent, ref['target']).get('partial') for ref in entry['manifests']))
	else:
		required, missing, partial = [], [], []
	complete = target in RELEASE_TARGETS and not missing and not partial
	from veroscript_qualification import target_qualification
	return {'schemaVersion': INDEX_SCHEMA, 'product': INDEX_PRODUCT, 'target': target, 'businesses': businesses,
		'requiredBusinesses': required, 'missingBusinesses': missing, 'partialBusinesses': partial,
		'complete': complete, **target_qualification(businesses, complete, target=target)}


def _inherit_qualification(previous, entry):
	qualification = previous.get('qualification')
	if qualification is not None and all(previous.get(field, default) == entry.get(field, default)
		for field, default in (('version', None), ('manifests', None), ('partial', False), ('nativeVersion', None))):
		entry['qualification'] = qualification


@verification_operation
def _publish_locked(repo: Path, candidate: Path, root: Path, selected: list[str] | None, *,
					shared_consumers=(), rebuild_local_resources=False) -> None:
	from veroscript_qualification import bind_qualification, build_only_qualification
	from veroscript_release import verify_release
	identity = json.loads((candidate / 'release-manifest.json').read_text(encoding='utf-8'))
	selection = identity.get('selectedBusinesses')
	identity = verify_release(candidate, repo, businesses=set(selection) if selection else None, partial_businesses=set(identity.get('partialBusinesses', [])))
	selected = selected or selection or list(BUSINESSES)
	publishing = set(selected)
	target = identity['target']
	if not selected or len(selected) != len(publishing) or not publishing.issubset(target_businesses(target, optional=True)) or selection is not None and not publishing.issubset(selection):
		raise ValueError('Unknown/duplicate businesses or selection outside the candidate target')
	publication_targets = (target, *shared_consumers)
	if len(publication_targets) != len(set(publication_targets)) or any(scope not in RELEASE_TARGETS for scope in publication_targets):
		raise ValueError('Invalid or duplicate shared publication consumers')
	if shared_consumers and (set(selected) - PORTABLE_BUSINESSES
			or any(not set(selected).issubset(target_businesses(scope, optional=True)) for scope in shared_consumers)):
		raise ValueError('Only shared distributions can update multiple consumer indexes together')
	if rebuild_local_resources and ('Resources' not in publishing
			or publishing - {'Resources', *LANGUAGE_DISTRIBUTIONS} or 'Resources' in identity.get('partialBusinesses', [])):
		raise ValueError('Local same-version rebuild requires complete Resources and may include language downloads')
	identity = {**identity, 'businessVersions': identity.get('businessVersions') or {b: identity['version'] for b in ALL_BUSINESSES}}
	require_business_layout(root)
	if (root / 'release-index.json').exists():
		metadata, indexes = _read_indexes(root)
		_collection_inventory(root)
		for existing in indexes:
			verify_collection(root, existing)
	else:
		indexes = {}
	with tempfile.TemporaryDirectory(prefix='veroscript-business-stage-', dir=scratch_directory(repo)) as temporary:
		stage = Path(temporary)
		groups, replacements = {}, []
		for item in identity['artifacts']:
			owners = (('JavaScript', 'TypeScript') if _is_shared_react_native_artifact(item['path'])
				else (artifact_business(item['path']),))
			for business in owners:
				if business in selected:
					scope = artifact_scope(item['path'], business, target)
					groups.setdefault((business, scope), []).append(item)
		if set(selected) != {business for business, scope in groups}:
			raise ValueError('No candidate artifacts for selected business')
		refs_by_business, hosts_by_business = {}, {}
		for (business, scope), items in sorted(groups.items()):
			v = version(identity['businessVersions'][business])
			prepared = business_root(stage, business, scope) / v
			prepared.mkdir(parents=True)
			artifacts, support, consumer_targets = [], set(), set()
			for item in sorted(items, key=lambda value: value['path']):
				source = canonical_source(item['path'], business)
				name = destination_name(source, business)
				output = prepared / name
				if output.exists():
					raise ValueError('Duplicate classified business artifact')
				output.parent.mkdir(parents=True, exist_ok=True)
				shutil.copy2(candidate / item['path'], output)
				actual, hosts = artifact_support(output, source, business, scope, product_version=v)
				support.update(actual)
				consumer_targets.update(hosts)
				mode = 0o755 if source.startswith('Resources/') and output.suffix == '.sh' else 0o644
				if os.name != 'nt':
					output.chmod(mode)
				# Candidates accept either hexadecimal spelling (PowerShell hashes
				# are uppercase). Business manifests use canonical lowercase while
				# retaining the already verified expected digest for the copy audit.
				artifacts.append({**item, 'sha256': item['sha256'].lower(), 'path': name,
					'sourcePath': source, 'role': artifact_category(source, business), 'mode': mode})
			if business == 'Java':
				from veroscript_language_distributions import verify_java_bundle
				verify_java_bundle([prepared / item['path'] for item in artifacts], v)
			manifest = _business_metadata(identity, business, scope, artifacts, repo, prepared, root,
				publishing=publishing)
			manifest.update(supportedTargets=sorted(support), consumerTargets=sorted(consumer_targets))
			file = prepared / manifest_name(scope)
			file.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
			(prepared / 'checksums.txt').write_text(''.join(f"{item['sha256']}  {item['path']}\n" for item in artifacts), encoding='utf-8')
			read_business(prepared, scope)
			destination = business_root(root, business, scope) / v
			manifest_path = (destination / manifest_name(scope)).relative_to(root).as_posix()
			if destination.exists():
				previous = verify_business_inventory(destination)
				if business in INSTALLABLE_PACKAGE_NAMES:
					incoming = {item['sourcePath']: item['sha256'] for item in artifacts}
					if any(item['sha256'] != incoming.get(item['sourcePath'])
							for item in previous['artifacts'] if item['sourcePath'].endswith('.vspkg')):
						raise ValueError(f'Published module archive differs; use a new {business} version')
				if business in FEATURE_MODULE_BUSINESSES:
					previous_core = previous.get('dependencies', {}).get('CoreSDK')
					if previous_core is not None and previous_core != manifest.get('dependencies', {}).get('CoreSDK'):
						raise ValueError(f'Published Bindings require their original CoreSDK build: {business}')
				if scope in ('any', 'wasm32') and (destination / manifest_name(scope)).read_bytes() != file.read_bytes():
					if not rebuild_local_resources or business != 'Resources' or scope != 'any':
						raise ValueError('Shared artifact identity differs; use a new business version')
					retaining = [consumer for consumer, index in indexes.items()
						if consumer not in (*publication_targets, 'any') and any(
							ref['manifest'] == manifest_path
							for ref in index['businesses'].get('Resources', {}).get('manifests', []))]
					if retaining:
						raise ValueError('Local Resources rebuild must update all existing consumers: ' + ', '.join(retaining))
			ref = {'target': scope, 'version': v, 'manifest': manifest_path, 'sha256': digest(file)}
			refs_by_business.setdefault(business, []).append(ref)
			hosts_by_business.setdefault(business, set()).update(consumer_targets)
			replacements.append((prepared, destination))
		updated = json.loads(json.dumps(indexes))
		changed_scopes = set(publication_targets)
		qualification_updates = {}
		for scope in publication_targets:
			updated.setdefault(scope, {'businesses': {}})
		for business, refs in refs_by_business.items():
			previous_entry = updated[target]['businesses'].get(business, {})
			updated[target]['businesses'][business] = {'version': identity['businessVersions'][business], 'manifests': refs,
				'partial': business in identity.get('partialBusinesses', [])}
			record = identity.get('businessQualifications', {}).get(business)
			qualification = bind_qualification(record, refs, target=target)
			if record is not None:
				qualification_updates.setdefault(target, {})[business] = record
			if business == 'CSharp':
				updated[target]['businesses'][business]['nativeVersion'] = identity.get('businessNativeVersions', {}).get(business,
					identity.get('nativeVersion', identity['version']))
			entry = updated[target]['businesses'][business]
			if qualification is None:
				_inherit_qualification(previous_entry, entry)
			share_build = qualification is not None and (
				business in LANGUAGE_DISTRIBUTIONS or (business == 'Resources' and rebuild_local_resources))
			for scope in shared_consumers:
				if business in LANGUAGE_DISTRIBUTIONS and scope not in hosts_by_business[business]:
					continue
				other = updated[scope]['businesses'].get(business, {})
				shared_reference = {'version': entry['version'], 'manifests': refs, 'partial': entry['partial']}
				_inherit_qualification(other, shared_reference)
				if share_build and 'qualification' not in shared_reference:
					qualification_updates.setdefault(scope, {})[business] = build_only_qualification(qualification['checks'], scope)
				updated[scope]['businesses'][business] = shared_reference
			for ref in refs:
				if ref['target'] in ('any', 'wasm32'):
					changed_scopes.add(ref['target'])
					shared = updated.setdefault(ref['target'], {'businesses': {}})
					previous_shared = shared['businesses'].get(business, {})
					shared_entry = {'version': ref['version'], 'manifests': [ref]}
					_inherit_qualification(previous_shared, shared_entry)
					if share_build and 'qualification' not in shared_entry:
						qualification_updates.setdefault(ref['target'], {})[business] = build_only_qualification(
							qualification['checks'], ref['target'])
					shared['businesses'][business] = shared_entry
		# Resolve every prospective reference and dependency before replacing files.
		overlay = {destination: prepared for prepared, destination in replacements}
		prospective = {}
		for scope, index in updated.items():
			index['target'] = scope
			prospective.update(manifest_references(root, index, overlay,
				qualification_updates=qualification_updates.get(scope, {})))
			if index != indexes.get(scope):
				changed_scopes.add(scope)
		retained = _dependency_closure(root, prospective, overlay)
		if target in NATIVE_TARGETS:
			_installable_dependency_records(retained, target)
		backup = scratch_directory(repo) / ('veroscript-business-backup-' + uuid.uuid4().hex)
		backup.mkdir()
		moved, files_before = [], {}
		try:
			for prepared, destination in replacements:
				guard_tree(destination)
				destination.parent.mkdir(parents=True, exist_ok=True)
				saved = backup / destination.relative_to(root)
				saved.parent.mkdir(parents=True, exist_ok=True)
				if destination.exists():
					move_directory(destination, saved)
				moved.append((destination, saved))
				move_directory(prepared, destination)
			for scope in sorted(changed_scopes):
				index = updated[scope]
				file = collection_index(root, scope)
				files_before[file] = file.read_bytes() if file.exists() else None
				file.parent.mkdir(parents=True, exist_ok=True)
				updated[scope] = _index_state(root, scope, index['businesses'])
				prepared_file = stage / (scope + '.json')
				prepared_file.write_text(json.dumps(updated[scope], indent=2) + '\n', encoding='utf-8')
				os.replace(prepared_file, file)
			file = root / 'release-index.json'
			files_before[file] = file.read_bytes() if file.exists() else None
			metadata = {'schemaVersion': COLLECTION_SCHEMA, 'product': COLLECTION_PRODUCT, 'generation': uuid.uuid4().hex,
				'indexes': {scope: {'path': 'indexes/' + scope + '.json', 'sha256': digest(collection_index(root, scope))} for scope in sorted(updated)}}
			prepared_file = stage / 'root-index.json'
			prepared_file.write_text(json.dumps(metadata, indent=2) + '\n', encoding='utf-8')
			os.replace(prepared_file, file)
			for scope in sorted(changed_scopes):
				verify_collection(root, scope)
		except BaseException:
			for destination, saved in reversed(moved):
				if destination.exists():
					failed = backup / 'failed' / destination.relative_to(root)
					failed.parent.mkdir(parents=True, exist_ok=True)
					move_directory(destination, failed)
				if saved.exists():
					move_directory(saved, destination)
			for file, data in files_before.items():
				if data is None:
					file.unlink(missing_ok=True)
				else:
					file.write_bytes(data)
			for directory in sorted((path for path in root.rglob('*') if path.is_dir()), key=lambda path: len(path.parts), reverse=True):
				if not any(directory.iterdir()):
					directory.rmdir()
			raise
		try:
			discard_obsolete_versions(root, target, updated[target])
			guard_tree(backup)
			if not backup.resolve().is_relative_to(scratch_directory(repo).resolve()):
				raise ValueError('Publication backup escapes its scratch directory')
			shutil.rmtree(backup)
		except (OSError, ValueError) as error:
			raise RuntimeError('Publication succeeded, but obsolete release cleanup failed: ' + str(error)) from error


def publish_component(repo: Path, source: Path, root: Path, business: str, release_version: str, target: str) -> None:
	"""Merge a verified standalone archive/installer into its owning business."""
	if target not in RELEASE_TARGETS:
		raise ValueError('Component publication requires a native/mobile consuming target')
	if target in MOBILE_TARGETS:
		from veroscript_mobile_release import publish_mobile_component
		publish_mobile_component(repo, source, root, business, release_version, target)
		return
	from veroscript_release import archive_entries, archive_member_digest, write_manifest
	from veroscript_ide import IDE_ARTIFACTS
	release_version = version(release_version)
	config = load_versions(repo, override=release_version, businesses=[business])
	root = collection_root(repo, root)
	require_business_layout(root)
	directory = root
	guard_tree(source)
	lock = acquire_collection_lock(repo, root, create_root=True)
	try:
		with tempfile.TemporaryDirectory(prefix='veroscript-component-', dir=scratch_directory(repo)) as temporary:
			candidate = Path(temporary)
			leaf = business_root(root, business, target) / release_version
			old = None
			if collection_index(root, target).is_file():
				index = verify_collection(root, target)
				old = composed_businesses(root, index).get(business)
				if old and old['version'] != release_version:
					old = None
			if old and old['version'] == release_version:
				for item in old['artifacts']:
					destination = candidate / audit_source(item, business, target)
					destination.parent.mkdir(parents=True, exist_ok=True)
					shutil.copy2(Path(item['_leaf']) / item['path'], destination)
			categories = {'Runtime': 'runtime', 'CoreSDK': 'sdk', 'Interop': 'interop', 'Cpp': 'languages',
						  'CSharp': 'languages', 'Python': 'languages', 'Jit': 'jit', 'Vm': 'vm', 'WebAssembly': 'webassembly',
						  'Resources': 'Resources', **dict.fromkeys(IDE_BUSINESSES, 'ide'),
						  'Json': 'modules', 'Network': 'modules', 'Http': 'modules', 'WebSocket': 'modules', 'Boost': 'modules', 'Curl': 'modules',
						  'P2P': 'modules', 'DataChannel': 'modules',
						  **{business: 'modules' for business in ALL_FOUNDATION_BUSINESSES}}
			retained_sources = {item['path']: item['sourcePath'] for item in old['artifacts']} if old else {}
			found = 0
			component_files = [*source.iterdir(), *((source / 'symbols').iterdir() if (source / 'symbols').is_dir() else [])]
			for file in component_files:
				if not file.is_file() or not (file.name.endswith(('.zip', '.vspkg', '.vsix', '.tar.gz', '.exe', '.whl', '.nupkg', '.snupkg')) or 'Installer-' in file.name):
					continue
				distribution = distribution_identity(file)
				if distribution and target not in distribution_targets(file, target):
					raise ValueError(f'Distribution target mismatch: {file.name} is not for {target}')
				if business in IDE_BUSINESSES:
					prefix, suffix = IDE_ARTIFACTS[business]
					wrong_version = file.name != f'{prefix}-{release_version}{suffix}'
				else:
					wrong_version = (distribution != (business, release_version) if distribution else
									 f'-{release_version}-' not in file.name and file.name != f'VeroScriptDocs-{release_version}.zip')
				if artifact_business(file.name) != business or wrong_version:
					raise ValueError(f'Wrong standalone artifact business/version: {file}')
				from veroscript_module_symbols import MODULES, symbol_archive_name
				module_symbol = business in MODULES and file.name == symbol_archive_name(business, release_version, target)
				category = 'installer' if 'Installer-' in file.name else ('symbols' if module_symbol or file.name.startswith('VeroScriptSymbols-') else categories[business])
				source_path = f'{category}/{file.name}'
				# Retain the original staging route when replacing an owned file.
				# Matrix distributions use distributions/python, not languages.
				destination = candidate / retained_sources.get(destination_name(source_path, business), source_path)
				destination.parent.mkdir(parents=True, exist_ok=True)
				shutil.copy2(file, destination)
				if file.name.endswith(('.zip', '.vspkg', '.vsix', '.tar.gz', '.whl', '.nupkg', '.snupkg')):
					archive_entries(file, max_entry_bytes=4096)
				found += 1
			if not found:
				raise ValueError('No standalone distributable archives/installers were generated')
			index_file = collection_index(root, target)
			index = verify_collection(root, target) if index_file.is_file() else {'businesses': {}}
			core_entry = index['businesses'].get('CoreSDK')
			core = read_business(business_root(root, 'CoreSDK', target) / core_entry['version'], target) if core_entry else None
			if business == 'Cpp' and old:
				# Updating an installer must not retarget the retained C++ SDK.
				dependency = old['dependencies']['CoreSDK']
				core = verify_core_dependency(business_root(root, 'CoreSDK', target) / dependency['version'], target, dependency)
			if core:
				config['businesses']['CoreSDK'] = core['version']
			build_id = old['buildId'] if old else (core['buildId'] if core else digest(next(p for p in candidate.rglob('*') if p.is_file())))
			if business == 'CoreSDK':
				for file in (candidate / 'sdk').glob('*') if (candidate / 'sdk').exists() else []:
					library = 'lib/VeroScript.lib' if TARGETS[target][0] == 'windows' else 'lib/libVeroScript.a'
					prefix = file.name.removesuffix('.tar.gz').removesuffix('.zip')
					build_id = archive_member_digest(file, prefix + '/' + library)
			if business == 'Cpp' and not core:
				raise ValueError('Publish the matching CoreSDK before the standalone C++ package')
			write_manifest(candidate, config['businesses']['CoreSDK'], target, build_id,
						   business_versions=config['businesses'], native_version=config['nativeVersion'])
			path = candidate / 'release-manifest.json'
			manifest = json.loads(path.read_text(encoding='utf-8'))
			manifest['selectedBusinesses'] = [business]
			category = {'Jit': 'jit', 'Vm': 'vm'}.get(business, 'modules')
			if business in MODULE_BUSINESSES and any((candidate / category).glob('*.vspkg')):
				manifest['installableModuleBusinesses'] = [business]
				if business not in {'Jit', 'Vm'}:
					from veroscript_modules import read_module_metadata
					metadata = read_module_metadata(next((candidate / category).glob('*.vspkg')))
					manifest['businessBuildIds'] = {business: metadata['payloadId']}
			if business in IDE_BUSINESSES:
				prefix, suffix = IDE_ARTIFACTS[business]
				artifact = candidate / 'ide' / f'{prefix}-{release_version}{suffix}'
				manifest['businessBuildIds'] = {business: digest(artifact)}
			if business == 'Python' and old and not old.get('partial') and old.get('pythonWheelVersions'):
				# Updating one wheel must pass the recorded complete matrix gate.
				manifest['pythonWheelVersions'] = old['pythonWheelVersions']
			elif (not old or old.get('partial')) and business not in IDE_BUSINESSES and business not in manifest.get('installableModuleBusinesses', []):
				manifest['partialBusinesses'] = [business]
			path.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
			_publish_locked(repo, candidate, root, [business])
	finally:
		release_collection_lock(lock)



def assert_collection_version(index, expected_version, target):
	if not expected_version:
		return
	businesses = index.get('businesses') or {}
	if not businesses:
		raise ValueError(f'Requested version {expected_version} does not match an empty business index for {target}')
	mismatches = []
	for business, entry in sorted(businesses.items()):
		manifests = entry.get('manifests') or []
		if not manifests:
			mismatches.append(f'{business}=<none>')
			continue
		for ref in manifests:
			actual = ref.get('version')
			if actual != expected_version:
				mismatches.append(f'{business}@{ref.get("target", target)}={actual}')
	if mismatches:
		raise ValueError(
			f'Requested version {expected_version} does not match indexed businesses for {target}: '
			+ ', '.join(mismatches)
		)


def validate_summary_report_path(report_path: Path, root: Path, repo: Path | None = None) -> Path:
	"""Ensure the handoff summary report path is strictly outside the release collection and Release/."""
	resolved_report = Path(os.path.abspath(report_path)).resolve()
	resolved_root = Path(os.path.abspath(root)).resolve()
	if resolved_report == resolved_root or resolved_report.is_relative_to(resolved_root):
		raise ValueError(f'Summary report path must be outside the release collection directory: {report_path}')
	if repo is not None:
		managed_release = (module_root(repo.resolve()) / 'Release').resolve()
		if resolved_report == managed_release or resolved_report.is_relative_to(managed_release):
			raise ValueError(f'Summary report path must be outside Release/: {report_path}')
	return resolved_report


def write_summary_report(report_path: Path, report: dict) -> None:
	"""Atomically write deterministic handoff summary JSON, replacing any previous report."""
	report_path.parent.mkdir(parents=True, exist_ok=True)
	payload = json.dumps(report, ensure_ascii=False, indent=2, sort_keys=True) + '\n'
	fd, temp_name = tempfile.mkstemp(prefix='.veroscript-summary-', suffix='.tmp', dir=str(report_path.parent))
	try:
		with os.fdopen(fd, 'w', encoding='utf-8') as stream:
			stream.write(payload)
		os.replace(temp_name, report_path)
	except BaseException:
		try:
			os.unlink(temp_name)
		except OSError:
			pass
		raise


def _detect_candidate_revision(repo: Path | None, manifests_by_target: dict) -> dict:
	"""Extract candidate revision and evidence source, explicitly reporting unknown when absent."""
	revisions = set()
	for manifests in manifests_by_target.values():
		for manifest in manifests.values():
			env = manifest.get('buildEnvironment')
			if isinstance(env, dict):
				for key in ('sourceRevision', 'gitCommit', 'commit', 'revision'):
					val = env.get(key)
					if isinstance(val, str) and val.strip():
						revisions.add(val.strip())
						break
	if len(revisions) == 1:
		return {'revision': next(iter(revisions)), 'source': 'manifest-build-environment'}
	if len(revisions) > 1:
		return {'revision': 'mixed', 'source': 'manifest-build-environment', 'revisions': sorted(revisions)}
	if repo is not None and (repo / '.git').exists():
		import subprocess
		try:
			result = subprocess.run(
				['git', '-C', str(repo), 'rev-parse', 'HEAD'],
				capture_output=True, text=True, timeout=10,
			)
			if result.returncode == 0 and result.stdout.strip():
				return {'revision': result.stdout.strip(), 'source': 'repo-git-head'}
		except OSError:
			pass
	return {'revision': 'unknown', 'source': 'unknown'}


@verification_operation
def verify_all_targets(
	root: Path,
	repo: Path | None = None,
	*,
	check_source: bool = False,
	require_complete: bool = True,
	required_businesses=None,
	include_optional: bool = False,
	require_qualified: bool = False,
	expected_version: str | None = None,
	expect_plans: list[Path] | None = None,
	summary_report: Path | None = None,
	jobs: int | None = None,
) -> dict:
	"""Verify an indexed release collection across all expected consumer targets in one pinned read-only run."""
	from veroscript_products import locked_target_businesses
	from veroscript_release import verify_release
	from veroscript_release_plan import load_expected_plans

	worker_count = default_verification_jobs(jobs)
	resolved_report = validate_summary_report_path(summary_report, root, repo) if summary_report is not None else None
	root = Path(os.path.abspath(root)).resolve()
	source_repo = repo.resolve() if (check_source and repo is not None) else None
	extra_global = tuple(required_businesses or ())
	plan_paths = list(expect_plans or ())
	expected_targets = list(RELEASE_TARGETS)

	report = {
		'schemaVersion': 1,
		'reportType': 'VeroScript Release Verification Summary',
		'mode': 'all-targets',
		'status': 'failed',
		'passed': False,
		'inconclusive': False,
		'candidateRevision': {'revision': 'unknown', 'source': 'unknown'},
		'collection': {
			'rootIndexGeneration': 'unknown',
			'rootIndexSha256': 'unknown',
			'sharedScopes': [],
			'expectedConsumerTargets': expected_targets,
			'presentConsumerTargets': [],
			'missingConsumerTargets': list(expected_targets),
		},
		'options': {
			'requireComplete': bool(require_complete),
			'requireAllOptional': bool(include_optional),
			'requireQualified': bool(require_qualified),
			'requireBusinesses': list(extra_global),
			'version': expected_version,
			'expectPlans': [Path(p).name for p in plan_paths],
		},
		'payloadSummary': {
			'uniqueFileCount': 0,
			'uniqueTotalBytes': 0,
			'perTargetReachable': {target: {'fileCount': 0, 'totalBytes': 0} for target in expected_targets},
		},
		'targets': {},
		'errors': [],
	}
	report_written = False
	inconclusive = False
	manifests_by_target: dict[str, dict] = {}
	collection_payloads: dict[str, int] = {}

	try:
		for business in extra_global:
			unsupported = [target for target in RELEASE_TARGETS if business not in target_businesses(target, optional=True)]
			if unsupported:
				raise ValueError(
					f'Cross-target --require-business {business} is not supported on target(s): '
					f'{", ".join(unsupported)}; provide per-target --expect-plan snapshots instead'
				)
		plan_data = load_expected_plans(plan_paths) if plan_paths else {
			'sources': [], 'perTargetBusinesses': {}, 'expectedVersions': {}, 'expectedRefs': {},
		}
		if expected_version is not None:
			expected_version = version(expected_version)
			for (plan_target, plan_business), plan_ver in sorted(plan_data['expectedVersions'].items()):
				if plan_ver != expected_version:
					raise ValueError(
						f'Requested --version {expected_version} conflicts with expected plan '
						f'{plan_target}/{plan_business}={plan_ver}'
					)
		root_index_file = root / 'release-index.json'
		if not root_index_file.is_file():
			raise ValueError('--all-targets requires an indexed release collection with release-index.json')
		if (root / '.publication-lock').exists() and str(root) not in getattr(_publication_owners, 'paths', set()):
			inconclusive = True
			raise ValueError('Publication in progress; result is inconclusive, retry collection verification')

		start_root_bytes = root_index_file.read_bytes()
		start_root_sha256 = hashlib.sha256(start_root_bytes).hexdigest()
		metadata, indexes = _read_indexes(root)
		start_generation = metadata['generation']
		report['collection']['rootIndexGeneration'] = start_generation
		report['collection']['rootIndexSha256'] = start_root_sha256
		report['collection']['sharedScopes'] = sorted(scope for scope in indexes if scope not in RELEASE_TARGETS)

		artifact_executor = (concurrent.futures.ThreadPoolExecutor(max_workers=worker_count)
			if worker_count > 1 else None)
		try:
			_collection_inventory(root, executor=artifact_executor)
			records = {}
			for scope, value in indexes.items():
				records.update(manifest_references(root, value))
				expected_state = _index_state(root, scope, value['businesses'])
				for field in ('requiredBusinesses', 'missingBusinesses', 'partialBusinesses', 'complete'):
					if value.get(field) != expected_state[field] or type(value.get(field)) is not type(expected_state[field]):
						raise ValueError('Target completeness differs from its actual business inventory: ' + scope)
			retained = _dependency_closure(root, records, executor=artifact_executor)

			present_targets = []
			missing_targets = []
			all_errors = []
			prepared_targets = {}

			if expected_version is not None:
				for shared_scope in report['collection']['sharedScopes']:
					shared_index = indexes[shared_scope]
					shared_mismatches = []
					for business, entry in sorted(shared_index.get('businesses', {}).items()):
						for ref in entry.get('manifests') or []:
							if ref.get('version') != expected_version:
								shared_mismatches.append(f'{business}@{ref.get("target", shared_scope)}={ref.get("version")} (expected {expected_version})')
					if shared_mismatches:
						all_errors.append(f'Version/plan mismatch for {shared_scope}: {"; ".join(shared_mismatches)}')

			for target in expected_targets:
				plan_extra = plan_data['perTargetBusinesses'].get(target, [])
				default_required = list(target_businesses(target))
				expected_selected = list(locked_target_businesses(
					target,
					include_optional=include_optional,
					extra_businesses=(*extra_global, *plan_extra),
				))
				if target not in indexes:
					missing_targets.append(target)
					error_msg = f'Missing consumer target index: {target}'
					report['targets'][target] = {
						'present': False,
						'complete': False,
						'selectedScopeComplete': False,
						'qualificationStatus': 'not-recorded',
						'qualified': False,
						'selectedBusinesses': [],
						'businessVersions': {},
						'differences': {
							'missingDefaultBusinesses': sorted(default_required),
							'missingSelectedBusinesses': sorted(expected_selected),
							'extraBusinesses': [],
							'partialBusinesses': [],
							'mismatches': [],
						},
						'qualificationEvidence': {},
						'reachablePayload': {'fileCount': 0, 'totalBytes': 0},
						'errors': [error_msg],
					}
					continue

				present_targets.append(target)
				index = indexes[target]
				manifests = composed_businesses(root, index)
				manifests_by_target[target] = manifests
				actual_businesses = sorted(manifests)
				missing_default = sorted(set(default_required) - set(manifests))
				missing_selected = sorted(set(expected_selected) - set(manifests))
				extra_present = sorted(set(manifests) - set(expected_selected))
				partial_businesses = sorted(b for b, m in manifests.items() if m.get('partial'))
				mismatches = []

				if expected_version is not None:
					if not index.get('businesses'):
						mismatches.append(f'empty business index does not match --version {expected_version}')
					else:
						for business, entry in sorted(index['businesses'].items()):
							for ref in entry.get('manifests') or []:
								if ref.get('version') != expected_version:
									mismatches.append(f'{business}@{ref.get("target", target)}={ref.get("version")} (expected {expected_version})')

				for business in plan_extra:
					if business not in index['businesses']:
						continue
					expected_ver = plan_data['expectedVersions'][(target, business)]
					expected_refs = plan_data['expectedRefs'][(target, business)]
					entry = index['businesses'][business]
					if entry.get('version') != expected_ver:
						mismatches.append(f'{business} version {entry.get("version")} != expected plan version {expected_ver}')
					actual_refs = {(ref.get('target'), ref.get('version'), ref.get('manifest')) for ref in entry.get('manifests', [])}
					for exp_ref in expected_refs:
						if exp_ref not in actual_refs:
							mismatches.append(f'{business} missing expected plan manifest {exp_ref[2]} ({exp_ref[0]}@{exp_ref[1]})')
					for ref in entry.get('manifests', []):
						if ref.get('version') != expected_ver:
							mismatches.append(f'{business}@{ref.get("target")}={ref.get("version")} != expected plan version {expected_ver}')

				target_payloads: dict[str, int] = {}
				for business, manifest in sorted(manifests.items()):
					for item in manifest['artifacts']:
						rel_path = (Path(item['_leaf']) / item['path']).relative_to(root).as_posix()
						size = item['size']
						target_payloads[rel_path] = size
						collection_payloads[rel_path] = size

				qualification_evidence = {}
				for business, entry in sorted(index['businesses'].items()):
					qual = entry.get('qualification')
					if qual is None:
						qualification_evidence[business] = {
							'status': 'not-recorded',
							'target': target,
							'indexPath': f'indexes/{target}.json',
							'checks': {},
						}
					else:
						qualification_evidence[business] = {
							'status': qual['status'],
							'target': qual.get('target', 'unknown'),
							'indexPath': f'indexes/{target}.json',
							'checks': {
								name: {
									'status': check['status'],
									'evidenceSha256': check.get('evidenceSha256', 'unknown'),
								}
								for name, check in sorted(qual.get('checks', {}).items())
							},
						}

				target_errors = []
				if require_complete and missing_default:
					target_errors.append(f'Incomplete publication: missing default businesses for {target}: {", ".join(missing_default)}')
				extra_missing = sorted(set(missing_selected) - set(missing_default)) if require_complete else missing_selected
				if extra_missing:
					target_errors.append(f'Incomplete publication: missing selected businesses for {target}: {", ".join(extra_missing)}')
				if partial_businesses:
					target_errors.append(f'Incomplete publication: partial businesses for {target}: {", ".join(partial_businesses)}')
				if mismatches:
					target_errors.append(f'Version/plan mismatch for {target}: {"; ".join(mismatches)}')

				prepared_targets[target] = {
					'index': index,
					'manifests': manifests,
					'actual_businesses': actual_businesses,
					'missing_default': missing_default,
					'missing_selected': missing_selected,
					'extra_present': extra_present,
					'partial_businesses': partial_businesses,
					'mismatches': mismatches,
					'target_payloads': target_payloads,
					'qualification_evidence': qualification_evidence,
					'target_errors': target_errors,
				}

			cache = getattr(_verification_cache, 'records', None)
			owners = getattr(_publication_owners, 'paths', None)
			audit_ctx = cache.audit_context(artifact_executor) if isinstance(cache, _ThreadSafeCache) else None
			comp_targets = [target for target in present_targets if prepared_targets[target]['manifests']]

			def _verify_target_composition(target: str) -> str | None:
				entry = prepared_targets[target]
				manifests = entry['manifests']
				businesses = set(manifests)
				try:
					with tempfile.TemporaryDirectory(
						prefix='veroscript-business-audit-',
						dir=scratch_directory(source_repo) if source_repo else None,
					) as temporary:
						stage = Path(temporary).resolve()
						materialize_businesses(root, entry['index'], stage, businesses=businesses, read_only_audit=True)
						module_dependencies = _installable_dependency_records(retained, target) if target in NATIVE_TARGETS else None
						_call_verify_release(
							verify_release,
							stage,
							source_repo,
							businesses=businesses,
							partial_businesses={b for b in businesses if manifests[b].get('partial')},
							resolved_module_dependencies=module_dependencies,
							jobs=worker_count,
							audit_context=audit_ctx,
						)
				except Exception as comp_error:
					return f'Composition verification failed for {target}: {comp_error}'
				return None

			comp_errors: dict[str, str | None] = {}
			if worker_count > 1 and len(comp_targets) > 1:
				lpt_targets = sorted(
					comp_targets,
					key=lambda t: (-sum(prepared_targets[t]['target_payloads'].values()), t),
				)
				with concurrent.futures.ThreadPoolExecutor(max_workers=min(len(comp_targets), worker_count)) as target_pool:
					target_futures = {
						target: target_pool.submit(_run_with_cache, cache, owners, _verify_target_composition, target)
						for target in lpt_targets
					}
					for target in comp_targets:
						comp_errors[target] = target_futures[target].result()
			else:
				for target in comp_targets:
					comp_errors[target] = _verify_target_composition(target)

			for target in present_targets:
				entry = prepared_targets[target]
				index = entry['index']
				manifests = entry['manifests']
				target_errors = entry['target_errors']
				comp_err = comp_errors.get(target)
				if comp_err is not None:
					target_errors.append(comp_err)

				complete = bool(index.get('complete', False))
				selected_scope_complete = (
					not entry['missing_selected']
					and not entry['partial_businesses']
					and not entry['mismatches']
				)
				qualification_status = index.get('qualificationStatus', 'not-recorded')
				qualified = bool(index.get('qualified', False))
				if require_qualified and not qualified:
					target_errors.append(f'Unqualified publication for {target}: {qualification_status}')

				target_payloads = entry['target_payloads']
				reachable = {'fileCount': len(target_payloads), 'totalBytes': sum(target_payloads.values())}
				report['payloadSummary']['perTargetReachable'][target] = reachable
				report['targets'][target] = {
					'present': True,
					'complete': complete,
					'selectedScopeComplete': selected_scope_complete,
					'qualificationStatus': qualification_status,
					'qualified': qualified,
					'selectedBusinesses': entry['actual_businesses'],
					'businessVersions': {business: manifests[business]['version'] for business in entry['actual_businesses']},
					'differences': {
						'missingDefaultBusinesses': entry['missing_default'],
						'missingSelectedBusinesses': entry['missing_selected'],
						'extraBusinesses': entry['extra_present'],
						'partialBusinesses': entry['partial_businesses'],
						'mismatches': entry['mismatches'],
					},
					'qualificationEvidence': entry['qualification_evidence'],
					'reachablePayload': reachable,
					'errors': target_errors,
				}
			for target in expected_targets:
				all_errors.extend(report['targets'][target]['errors'])
		finally:
			if artifact_executor is not None:
				artifact_executor.shutdown(wait=True)

		report['collection']['presentConsumerTargets'] = present_targets
		report['collection']['missingConsumerTargets'] = missing_targets
		report['payloadSummary']['uniqueFileCount'] = len(collection_payloads)
		report['payloadSummary']['uniqueTotalBytes'] = sum(collection_payloads.values())
		report['candidateRevision'] = _detect_candidate_revision(repo.resolve() if repo is not None else None, manifests_by_target)

		if (root / '.publication-lock').exists() and str(root) not in getattr(_publication_owners, 'paths', set()):
			inconclusive = True
			raise ValueError('Publication lock became active during verification; result is inconclusive, retry collection verification')
		end_root_bytes = root_index_file.read_bytes()
		end_root_sha256 = hashlib.sha256(end_root_bytes).hexdigest()
		end_metadata = json.loads(end_root_bytes.decode('utf-8'))
		if end_root_sha256 != start_root_sha256 or end_metadata.get('generation') != start_generation or end_metadata != metadata:
			inconclusive = True
			raise ValueError('Publication generation or root index changed during verification; result is inconclusive, retry verification')

		if all_errors:
			report['status'] = 'failed'
			report['passed'] = False
			report['errors'] = all_errors
			if resolved_report is not None:
				write_summary_report(resolved_report, report)
				report_written = True
			raise ValueError('; '.join(all_errors))

		report['status'] = 'passed'
		report['passed'] = True
		report['errors'] = []
		if resolved_report is not None:
			write_summary_report(resolved_report, report)
			report_written = True
		return report
	except Exception as error:
		report['inconclusive'] = inconclusive
		report['status'] = 'inconclusive' if inconclusive else 'failed'
		report['passed'] = False
		if str(error) not in report['errors']:
			report['errors'].append(str(error))
		if resolved_report is not None and not report_written:
			write_summary_report(resolved_report, report)
		raise


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('command', choices=('versions', 'configuration', 'publish', 'publish-component', 'publish-distributions', 'verify', 'guard', 'materialize', 'prune'))
	parser.add_argument('--repo-root', type=Path, default=repository_root())
	parser.add_argument('--versions-file', type=Path)
	parser.add_argument('--version')
	parser.add_argument('--business', choices=ALL_BUSINESSES, action='append')
	parser.add_argument('--candidate', type=Path)
	parser.add_argument('--release-directory', type=Path)
	parser.add_argument('--target', choices=DISTRIBUTION_SCOPES, default=host_target())
	parser.add_argument('--shared-consumer', choices=tuple(NATIVE_TARGETS), action='append', default=[],
		help='Update another desktop index from the same portable Resources/editor candidate; repeat as needed')
	parser.add_argument('--rebuild-local-resources', action='store_true',
		help='Replace an unpublished local Resources version and update all its consumer indexes in one transaction')
	parser.add_argument('--dry-run', action='store_true')
	parser.add_argument('--runtime-only', action='store_true',
		help='Materialize the portable Runtime and the requested .vspkg archives without their SDKs')
	parser.add_argument('--require-complete', action='store_true')
	parser.add_argument('--require-business', choices=ALL_BUSINESSES, action='append', default=[],
		help='Lock an additional required optional business for this target')
	parser.add_argument('--require-all-optional', action='store_true',
		help='Require all standard optional businesses supported by the selected target')
	parser.add_argument('--require-qualified', action='store_true',
		help='Require passing target runtime qualification')
	parser.add_argument('--check-source', action='store_true')
	parser.add_argument('--jobs', type=int, default=None,
		help='Maximum parallel verification worker threads (default: bounded by CPU count)')
	args = parser.parse_args()
	if args.jobs is not None and args.jobs < 1:
		parser.error('--jobs must be a positive integer')
	if args.shared_consumer and args.command != 'publish':
		parser.error('--shared-consumer is only supported by publish')
	if args.rebuild_local_resources and args.command != 'publish':
		parser.error('--rebuild-local-resources is only supported by publish')
	if args.dry_run and args.command != 'prune':
		parser.error('--dry-run requires prune')
	if args.runtime_only and (args.command != 'materialize' or not args.business):
		parser.error('--runtime-only requires materialize and at least one module --business')
	if (args.require_complete or args.require_business or args.require_all_optional or args.require_qualified or args.check_source) and args.command != 'verify':
		parser.error('--require-complete/--require-business/--require-all-optional/--require-qualified/--check-source require verify')
	if args.command == 'verify':
		if args.business:
			parser.error('--business is not supported by verify; use --require-business <Business> to require additional optional businesses')
		if args.versions_file:
			parser.error('--versions-file is not supported by verify; use --version <X.Y.Z> to require an exact indexed version')
		if args.candidate:
			parser.error('--candidate is not supported by verify; use verify-veroscript-release.py to audit a transient candidate')
	repo = args.repo_root.resolve()
	root = args.release_directory or module_root(repo) / 'Release'
	if args.command in ('versions', 'configuration'):
		config = load_versions(repo, args.versions_file, args.version, args.business)
		if args.command == 'configuration':
			config.update(sourceInventory=check_product_inventory(repo),
				businessPaths={name: business_route(name) for name in ALL_BUSINESSES},
				installerBusinesses=list(INSTALLER_BUSINESSES), ideBusinesses=list(IDE_BUSINESSES), nativeBusinesses=list(BUSINESSES),
				desktopBusinesses=list(DESKTOP_BUSINESSES),
				selectableDesktopBusinesses=list(SELECTABLE_DESKTOP_BUSINESSES),
				mediaBrowserBusinesses=list(MEDIA_BROWSER_BUSINESSES),
				sdkModuleBusinesses=list(SDK_MODULE_BUSINESSES),
				allSdkModuleBusinesses=list(ALL_SDK_MODULE_BUSINESSES),
				targetBusinesses={target: list(target_businesses(target, optional=True)) for target in RELEASE_TARGETS},
				distributionScopes=list(DISTRIBUTION_SCOPES), artifactCategories=list(ARTIFACT_CATEGORIES),
				collectionSchemaVersion=COLLECTION_SCHEMA, targetIndexSchemaVersion=INDEX_SCHEMA, businessManifestSchemaVersion=BUSINESS_SCHEMA)
		print(json.dumps(config))
	elif args.command == 'guard':
		print(collection_root(repo, root))
	elif args.command == 'prune':
		paths = prune_versions(repo, root, args.target, dry_run=args.dry_run)
		print(json.dumps({'dryRun': args.dry_run, 'obsoleteVersions': [str(path) for path in paths]}))
	elif args.command == 'publish':
		if not args.candidate:
			parser.error('--candidate is required')
		publish_businesses(repo, args.candidate, root, args.business, shared_consumers=args.shared_consumer,
			rebuild_local_resources=args.rebuild_local_resources)
	elif args.command == 'publish-component':
		if not args.candidate or not args.business or len(args.business) != 1 or not args.version or args.target not in RELEASE_TARGETS:
			parser.error('publish-component requires --candidate, one --business, --version and a native/mobile consumer --target')
		publish_component(repo, args.candidate, root, args.business[0], args.version, args.target)
	elif args.command == 'publish-distributions':
		if not args.candidate or args.target not in RELEASE_TARGETS:
			parser.error('publish-distributions requires --candidate and a native/mobile consuming --target')
		groups = {}
		guard_tree(args.candidate)
		for file in args.candidate.rglob('*'):
			if file.is_file():
				identity = distribution_identity(file)
				if identity:
					for target in distribution_targets(file, args.target):
						groups.setdefault((*identity, target), []).append(file)
		if not groups:
			raise ValueError('No Python/NuGet distributions found')
		for (business, v, target), files in groups.items():
			with tempfile.TemporaryDirectory(prefix='veroscript-distributions-', dir=scratch_directory(repo)) as temporary:
				stage = Path(temporary)
				for file in files:
					output = stage / file.name
					if output.exists() and digest(output) != digest(file):
						raise ValueError('Conflicting distribution filename')
					shutil.copy2(file, output)
				publish_component(repo, stage, root, business, v, target)
	else:
		expected_version = version(args.version) if args.command == 'verify' and args.version else None
		index = verify_collection(root, args.target, repo if args.check_source else None,
			require_complete=args.require_complete,
			required_businesses=args.require_business or None,
			include_optional=args.require_all_optional,
			require_qualified=args.require_qualified,
			jobs=args.jobs)
		if args.command == 'verify':
			assert_collection_version(index, expected_version, args.target)
		if args.command == 'materialize':
			if not args.candidate or args.target not in RELEASE_TARGETS:
				parser.error('materialize requires --candidate and a native/mobile --target')
			stage = safe_output(repo, args.candidate, component=True)
			if stage.exists() and any(stage.iterdir()):
				raise ValueError('Audit staging directory must be empty')
			stage.mkdir(parents=True, exist_ok=True)
			materialize_businesses(root, index, stage,
				businesses=args.business if args.runtime_only else None, runtime_only=args.runtime_only)
		print(f"Business releases verified: {len(index['businesses'])} businesses, {args.target}")


if __name__ == '__main__':
	main()
