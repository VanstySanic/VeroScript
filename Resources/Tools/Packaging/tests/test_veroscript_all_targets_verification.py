# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""REL-03 whole-collection verification and REL-04 handoff summary tests."""
import copy
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch
import uuid
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import veroscript_business_release as release
from veroscript_products import (
	ALL_BUSINESSES, ALL_FOUNDATION_BUSINESSES, ASMJIT_PACKAGE_NAME, BYTECODE_VM_PACKAGE_NAME,
	FEATURE_MODULE_BUSINESSES, FOUNDATION_PACKAGE_NAMES, IDE_PRODUCTS, MEDIA_BROWSER_PACKAGE_NAMES,
	MOBILE_NATIVE_BUSINESSES, MOBILE_NATIVE_PREFIXES, MODULE_PACKAGE_NAMES, NATIVE_TARGETS,
	business_route, target_businesses,
)
from veroscript_qualification import bind_qualification
from veroscript_release import MOBILE_TARGETS, RELEASE_TARGETS, digest
from veroscript_release_plan import parse_expected_plan, release_plan


NET_IMPL_ID = '1' * 64
CORE_LIB_BYTES = b'synthetic-core-library-bytes'
CORE_BUILD_ID = hashlib.sha256(CORE_LIB_BYTES).hexdigest()


def _write_archive(path: Path, files: dict[str, bytes]) -> None:
	path.parent.mkdir(parents=True, exist_ok=True)
	if path.suffix == '.zip' or path.suffix == '.vsix':
		with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_STORED) as archive:
			for name, data in sorted(files.items()):
				info = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
				archive.writestr(info, data)
	elif path.name.endswith('.tar.gz'):
		with tarfile.open(path, 'w:gz') as archive:
			for name, data in sorted(files.items()):
				item = tarfile.TarInfo(name)
				item.size = len(data)
				item.mode = 0o644
				item.mtime = 0
				archive.addfile(item, io.BytesIO(data))
	else:
		path.write_bytes(next(iter(files.values())))


def _source_for_business(business: str, target: str, ver: str) -> str:
	if business == 'Resources':
		return 'Resources/README.md'
	if business == 'WebAssembly':
		return f'webassembly/VeroScriptWebAssemblySDK-{ver}-wasm32.zip'
	if business in IDE_PRODUCTS:
		info = IDE_PRODUCTS[business]
		ext = '.vsix' if info['family'] == 'vscode' else '.zip'
		return f'ide/{info["artifact"]}-{ver}{ext}'
	if target in MOBILE_TARGETS:
		if business == 'Android':
			return f'mobile/VeroScriptAndroidSDK-{ver}-android.zip'
		if business == 'iOS':
			return f'mobile/VeroScriptIOSSDK-{ver}-ios.zip'
		if business in MOBILE_NATIVE_PREFIXES:
			return f'mobile/{MOBILE_NATIVE_PREFIXES[business]}-{ver}-{target}.zip'
		if business == 'CSharp':
			return f'mobile/VeroScriptCSharp-{ver}-{target}.zip'
		if business == 'Python':
			return f'mobile/VeroScriptPythonMobile-{ver}-{target}.zip'
		if business == 'Jit':
			return f'mobile/{ASMJIT_PACKAGE_NAME}-{ver}-{target}.zip'
		raise ValueError(f'Unsupported mobile fixture business {business} for {target}')
	suffix = '.zip' if target.startswith('win-') else '.tar.gz'
	if business == 'Runtime':
		return f'runtime/VeroScriptRuntime-{ver}-{target}{suffix}'
	if business == 'CoreSDK':
		return f'sdk/VeroScriptSDK-{ver}-{target}{suffix}'
	if business == 'Interop':
		return f'interop/VeroScriptInteropSDK-{ver}-{target}{suffix}'
	if business == 'Cpp':
		return f'languages/VeroScriptCpp-{ver}-{target}{suffix}'
	if business == 'CSharp':
		return f'languages/VeroScriptCSharp-{ver}-{target}{suffix}'
	if business == 'Python':
		return f'languages/VeroScriptPython-{ver}-{target}{suffix}'
	if business == 'Jit':
		return f'jit/{ASMJIT_PACKAGE_NAME}-{ver}-{target}{suffix}'
	if business == 'Vm':
		return f'vm/{BYTECODE_VM_PACKAGE_NAME}-{ver}-{target}{suffix}'
	all_mods = {**MODULE_PACKAGE_NAMES, **FOUNDATION_PACKAGE_NAMES, **MEDIA_BROWSER_PACKAGE_NAMES}
	if business in all_mods:
		return f'modules/{all_mods[business]}-{ver}-{target}{suffix}'
	raise ValueError(f'Unsupported desktop fixture business {business} for {target}')


class NineTargetCollectionBuilder:
	"""Builds a lightweight, schema-valid 9-target release collection on disk."""

	def __init__(self, root: Path, versions: dict[str, str]):
		self.root = root
		self.versions = dict(versions)
		self.shared_refs: dict[tuple[str, str, str], dict] = {}
		self.shared_build_ids: dict[tuple[str, str, str], str] = {}
		self.indexes: dict[str, dict] = {}
		self.root.mkdir(parents=True, exist_ok=True)

	def _write_business_leaf(
		self,
		business: str,
		scope: str,
		ver: str,
		source: str,
		*,
		dependencies: dict | None = None,
		native_version: str = '0.7.1',
		core_lib_bytes: bytes | None = None,
	) -> tuple[dict, str]:
		leaf = release.business_root(self.root, business, scope) / ver
		manifest_file = leaf / 'release-manifest.json'
		key = (business, scope, ver)
		if key in self.shared_refs and manifest_file.is_file():
			return self.shared_refs[key], self.shared_build_ids[key]

		dest = release.destination_name(source, business)
		artifact_path = leaf / dest
		prefix = artifact_path.name.removesuffix('.tar.gz').removesuffix('.zip')
		build_id = hashlib.sha256(f'{business}:{scope}:{ver}'.encode()).hexdigest()

		if business == 'Resources':
			artifact_path.parent.mkdir(parents=True, exist_ok=True)
			artifact_path.write_text(f'VeroScript shared resources {ver}\n', encoding='utf-8')
		elif business == 'CoreSDK' and scope not in MOBILE_TARGETS:
			lib_bytes = core_lib_bytes if core_lib_bytes is not None else CORE_LIB_BYTES
			build_id = hashlib.sha256(lib_bytes).hexdigest()
			lib_rel = 'lib/VeroScript.lib' if scope.startswith('win-') else 'lib/libVeroScript.a'
			_write_archive(artifact_path, {f'{prefix}/{lib_rel}': lib_bytes})
		elif business in (*FEATURE_MODULE_BUSINESSES, *ALL_FOUNDATION_BUSINESSES) and scope not in MOBILE_TARGETS:
			module_meta = {
				'schemaVersion': 1,
				'business': business,
				'version': ver,
				'payloadId': build_id,
				'dependencies': {},
			}
			if business in ALL_FOUNDATION_BUSINESSES:
				module_meta['dependencyBuildIds'] = {}
			elif business != 'Json':
				module_meta['networkImplementationId'] = NET_IMPL_ID
			_write_archive(artifact_path, {f'{prefix}/veroscript-module.json': json.dumps(module_meta).encode('utf-8')})
		else:
			_write_archive(artifact_path, {f'{prefix}/payload.txt': f'{business}-{scope}-{ver}'.encode('utf-8')})

		file_sha = digest(artifact_path)
		if business in IDE_PRODUCTS:
			build_id = file_sha
		elif scope in ('any', 'wasm32'):
			build_id = file_sha

		artifacts = [{
			'path': dest,
			'sourcePath': source,
			'role': release.artifact_category(source, business),
			'size': artifact_path.stat().st_size,
			'sha256': file_sha,
			'mode': 0o644,
		}]
		supported, consumers = release.artifact_support(artifact_path, source, business, scope, product_version=ver)
		manifest = {
			'schemaVersion': release.BUSINESS_SCHEMA,
			'product': release.MANIFEST_PRODUCT,
			'business': business,
			'version': ver,
			'target': scope,
			'payloadPolicyVersion': 1,
			'buildId': build_id,
			'supportedTargets': sorted(supported),
			'consumerTargets': sorted(consumers),
			'artifacts': artifacts,
		}
		if scope not in ('any', 'wasm32'):
			manifest['nativeVersion'] = native_version
		if scope in MOBILE_TARGETS and business in MOBILE_NATIVE_BUSINESSES:
			manifest['mobileNativeSdkPolicyVersion'] = 1
			manifest['dependencies'] = {}
		elif dependencies:
			manifest['dependencies'] = dependencies
		if business in FEATURE_MODULE_BUSINESSES and business != 'Json' and scope not in MOBILE_TARGETS:
			manifest['networkImplementationId'] = NET_IMPL_ID

		manifest_file.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
		(leaf / 'checksums.txt').write_text(f'{file_sha}  {dest}\n', encoding='utf-8')
		ref = {
			'target': scope,
			'version': ver,
			'manifest': manifest_file.relative_to(self.root).as_posix(),
			'sha256': digest(manifest_file),
		}
		if scope in ('any', 'wasm32'):
			self.shared_refs[key] = ref
			self.shared_build_ids[key] = build_id
		return ref, build_id

	def build_all(
		self,
		*,
		extra_by_target: dict[str, list[str]] | None = None,
		version_overrides: dict[tuple[str, str], str] | None = None,
		qualified_targets: set[str] | None = None,
		not_run_targets: set[str] | None = None,
		historical_core_for_cpp: dict[str, str] | None = None,
	) -> None:
		extra_by_target = extra_by_target or {}
		version_overrides = version_overrides or {}
		qualified_targets = set(qualified_targets or ())
		not_run_targets = set(not_run_targets or ())
		historical_core_for_cpp = historical_core_for_cpp or {}
		shared_indexes: dict[str, dict] = {}

		# Build shared IDE base products first so GuiVSCode / GuiJetBrains can pin their buildIds.
		ide_build_ids = {}
		for base_ide in ('VSCode', 'JetBrains'):
			ver = self.versions[base_ide]
			source = _source_for_business(base_ide, 'win-x64', ver)
			ref, bid = self._write_business_leaf(base_ide, 'any', ver, source)
			ide_build_ids[base_ide] = bid
			shared_indexes.setdefault('any', {})[base_ide] = {'version': ver, 'manifests': [ref]}

		for target in RELEASE_TARGETS:
			businesses_for_target = list(target_businesses(target))
			for extra in extra_by_target.get(target, ()):
				if extra not in businesses_for_target:
					businesses_for_target.append(extra)
			entries = {}
			# Ensure CoreSDK is created before Cpp.
			ordered = sorted(businesses_for_target, key=lambda b: (0 if b == 'CoreSDK' else 1, b))
			core_info: dict[str, tuple[str, str]] = {}
			for business in ordered:
				ver = version_overrides.get((target, business), self.versions[business])
				source = _source_for_business(business, target, ver)
				scope = release.artifact_scope(source, business, target)
				deps = None
				if business == 'Cpp' and target not in MOBILE_TARGETS:
					if target in historical_core_for_cpp:
						hist_ver = historical_core_for_cpp[target]
						hist_bytes = f'historical-core-{target}-{hist_ver}'.encode('utf-8')
						hist_src = _source_for_business('CoreSDK', target, hist_ver)
						_, hist_bid = self._write_business_leaf('CoreSDK', target, hist_ver, hist_src, core_lib_bytes=hist_bytes)
						deps = {'CoreSDK': {'version': hist_ver, 'buildId': hist_bid}}
					else:
						c_ver, c_bid = core_info[target]
						deps = {'CoreSDK': {'version': c_ver, 'buildId': c_bid}}
				elif business == 'GuiVSCode':
					deps = {'VSCode': {'version': self.versions['VSCode'], 'buildId': ide_build_ids['VSCode']}}
				elif business == 'GuiJetBrains':
					deps = {'JetBrains': {'version': self.versions['JetBrains'], 'buildId': ide_build_ids['JetBrains']}}

				ref, bid = self._write_business_leaf(business, scope, ver, source, dependencies=deps)
				if business == 'CoreSDK' and target not in MOBILE_TARGETS:
					core_info[target] = (ver, bid)
				if business == 'Cpp' and target not in MOBILE_TARGETS:
					# Cpp manifest requires buildId == CoreSDK dependency buildId.
					leaf = release.business_root(self.root, 'Cpp', target) / ver
					mfile = leaf / 'release-manifest.json'
					mdata = json.loads(mfile.read_text(encoding='utf-8'))
					mdata['buildId'] = deps['CoreSDK']['buildId']
					mfile.write_text(json.dumps(mdata, indent=2) + '\n', encoding='utf-8')
					ref['sha256'] = digest(mfile)

				entry = {'version': ver, 'manifests': [ref], 'partial': False}
				if business == 'CSharp':
					entry['nativeVersion'] = '0.7.1'
				if target in qualified_targets:
					runtime_status = 'not-applicable' if business == 'Resources' else 'passed'
					entry['qualification'] = bind_qualification(
						{'checks': {
							'build': {'status': 'passed', 'reason': 'Built from source'},
							'target-runtime': {'status': runtime_status, 'reason': 'Verified on target'},
						}},
						[ref],
						target=target,
					)
				elif target in not_run_targets:
					runtime_status = 'not-applicable' if business == 'Resources' else 'not-run'
					entry['qualification'] = bind_qualification(
						{'checks': {
							'build': {'status': 'passed', 'reason': 'Built from source'},
							'target-runtime': {'status': runtime_status, 'reason': 'No target runner attached'},
						}},
						[ref],
						target=target,
					)
				entries[business] = entry
				if scope in ('any', 'wasm32'):
					shared_indexes.setdefault(scope, {})[business] = {'version': ver, 'manifests': [ref]}
			self.indexes[target] = release._index_state(self.root, target, entries)

		for scope, businesses_map in shared_indexes.items():
			if scope == 'any':
				for business, entry in businesses_map.items():
					entry['qualification'] = bind_qualification(
						{'checks': {
							'build': {'status': 'passed', 'reason': 'Shared build passed'},
							'target-runtime': {'status': 'not-applicable', 'reason': 'Shared scope has no host runtime'},
						}},
						entry['manifests'],
						target='any',
					)
			self.indexes[scope] = release._index_state(self.root, scope, businesses_map)

		self.write_indexes()

	def write_indexes(self) -> None:
		indexes_dir = self.root / 'indexes'
		indexes_dir.mkdir(parents=True, exist_ok=True)
		root_refs = {}
		for scope, index_data in sorted(self.indexes.items()):
			path = release.collection_index(self.root, scope)
			path.write_text(json.dumps(index_data, indent=2) + '\n', encoding='utf-8')
			root_refs[scope] = {'path': f'indexes/{scope}.json', 'sha256': digest(path)}
		metadata = {
			'schemaVersion': release.COLLECTION_SCHEMA,
			'product': release.COLLECTION_PRODUCT,
			'generation': uuid.uuid4().hex,
			'indexes': root_refs,
		}
		(self.root / 'release-index.json').write_text(json.dumps(metadata, indent=2) + '\n', encoding='utf-8')


class AllTargetsVerificationTests(unittest.TestCase):
	def setUp(self):
		self.temp = tempfile.TemporaryDirectory(prefix='veroscript-all-targets-')
		self.addCleanup(self.temp.cleanup)
		self.repo = Path(self.temp.name) / 'repo'
		self.repo.mkdir()
		self.root = self.repo / 'Release'
		self.qa_dir = self.repo / 'dist/qa/batch-1'
		self.versions = {business: '0.7.1' for business in ALL_BUSINESSES}
		self.real_repo_root = Path(__file__).resolve().parents[4]

	def _build_full_collection(self, **kwargs) -> NineTargetCollectionBuilder:
		builder = NineTargetCollectionBuilder(self.root, self.versions)
		builder.build_all(**kwargs)
		return builder

	def _write_plan(self, filename: str, targets: list[str], businesses: list[str] | None, *, versions: dict[str, str] | None = None, include_optional: bool = False) -> Path:
		config = {'businesses': versions or self.versions, 'nativeVersion': '0.7.1'}
		plan = release_plan(self.real_repo_root, config, targets, businesses, include_optional=include_optional)
		path = self.qa_dir / filename
		path.parent.mkdir(parents=True, exist_ok=True)
		path.write_text(json.dumps(plan, indent=2) + '\n', encoding='utf-8')
		return path

	def test_nine_target_baseline_and_deterministic_summary_report(self):
		self._build_full_collection(qualified_targets=set(RELEASE_TARGETS))
		summary_path = self.qa_dir / 'summary.json'
		with patch('veroscript_release.verify_release', return_value={}):
			report = release.verify_all_targets(
				self.root, self.repo, require_qualified=True, summary_report=summary_path,
			)
			first_bytes = summary_path.read_bytes()
			release.verify_all_targets(
				self.root, self.repo, require_qualified=True, summary_report=summary_path,
			)
			second_bytes = summary_path.read_bytes()

		self.assertEqual(first_bytes, second_bytes)
		self.assertEqual(report['status'], 'passed')
		self.assertTrue(report['passed'])
		self.assertFalse(report['inconclusive'])
		self.assertEqual(report['candidateRevision'], {'revision': 'unknown', 'source': 'unknown'})
		self.assertEqual(report['collection']['expectedConsumerTargets'], list(RELEASE_TARGETS))
		self.assertEqual(report['collection']['presentConsumerTargets'], list(RELEASE_TARGETS))
		self.assertEqual(report['collection']['missingConsumerTargets'], [])
		self.assertEqual(report['collection']['sharedScopes'], ['any', 'wasm32'])
		self.assertEqual(len(report['targets']), 9)
		for target in RELEASE_TARGETS:
			entry = report['targets'][target]
			self.assertTrue(entry['present'])
			self.assertTrue(entry['complete'])
			self.assertTrue(entry['selectedScopeComplete'])
			self.assertEqual(entry['qualificationStatus'], 'passed')
			self.assertTrue(entry['qualified'])
		# Deduplicated unique file count must be strictly smaller than sum of per-target reachable counts.
		total_reachable = sum(v['fileCount'] for v in report['payloadSummary']['perTargetReachable'].values())
		self.assertLess(report['payloadSummary']['uniqueFileCount'], total_reachable)

	def test_single_mutation_remove_target_and_root_ref(self):
		self._build_full_collection()
		# Remove macos-arm64 index and its reference in release-index.json.
		release.collection_index(self.root, 'macos-arm64').unlink()
		root_file = self.root / 'release-index.json'
		meta = json.loads(root_file.read_text(encoding='utf-8'))
		meta['indexes'].pop('macos-arm64')
		root_file.write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')
		# Also remove unowned macos-arm64 leaves? No, _collection_inventory allows leaves not in index
		# as long as they are valid business directories; removing the index + root ref is the exact mutation.
		summary_path = self.qa_dir / 'missing-target.json'
		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaisesRegex(ValueError, 'Missing consumer target index: macos-arm64'):
				release.verify_all_targets(self.root, self.repo, summary_report=summary_path)
		summary = json.loads(summary_path.read_text(encoding='utf-8'))
		self.assertEqual(summary['status'], 'failed')
		self.assertIn('macos-arm64', summary['collection']['missingConsumerTargets'])

	def test_single_mutation_drop_explicit_selection_from_expect_plan(self):
		self._build_full_collection(extra_by_target={'win-x64': ['Media']})
		plan_path = self._write_plan('win-media.json', ['win-x64'], ['Media'])
		with patch('veroscript_release.verify_release', return_value={}):
			report = release.verify_all_targets(self.root, self.repo, expect_plans=[plan_path])
			self.assertTrue(report['passed'])

		# Now drop Media from win-x64 index and reseal.
		idx_path = release.collection_index(self.root, 'win-x64')
		idx = json.loads(idx_path.read_text(encoding='utf-8'))
		idx['businesses'].pop('Media')
		idx = release._index_state(self.root, 'win-x64', idx['businesses'])
		idx_path.write_text(json.dumps(idx, indent=2) + '\n', encoding='utf-8')
		root_file = self.root / 'release-index.json'
		meta = json.loads(root_file.read_text(encoding='utf-8'))
		meta['indexes']['win-x64']['sha256'] = digest(idx_path)
		root_file.write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')

		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaisesRegex(ValueError, 'missing selected businesses for win-x64: Media'):
				release.verify_all_targets(self.root, self.repo, expect_plans=[plan_path])

	def test_single_mutation_break_non_first_target_composition(self):
		self._build_full_collection()
		def fail_on_android(stage, *args, **kwargs):
			manifest = json.loads((stage / 'release-manifest.json').read_text(encoding='utf-8'))
			if manifest['target'] == 'android':
				raise ValueError('corrupted android archive composition')
			return manifest

		summary_path = self.qa_dir / 'broken-android.json'
		with patch('veroscript_release.verify_release', side_effect=fail_on_android):
			with self.assertRaisesRegex(ValueError, 'Composition verification failed for android'):
				release.verify_all_targets(self.root, self.repo, summary_report=summary_path)
		summary = json.loads(summary_path.read_text(encoding='utf-8'))
		self.assertEqual(summary['status'], 'failed')
		self.assertTrue(summary['targets']['android']['errors'])
		self.assertFalse(summary['targets']['win-x64']['errors'])

	def test_single_mutation_tamper_shared_file(self):
		self._build_full_collection()
		shared_file = self.root / 'Resources/any/0.7.1/Resources/README.md'
		shared_file.write_text('TAMPERED SHARED CONTENT\n', encoding='utf-8')
		summary_path = self.qa_dir / 'tampered-shared.json'
		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaisesRegex(ValueError, 'Missing/stale business artifact'):
				release.verify_all_targets(self.root, self.repo, summary_report=summary_path)
		summary = json.loads(summary_path.read_text(encoding='utf-8'))
		self.assertEqual(summary['status'], 'failed')
		self.assertFalse(summary['passed'])

	def test_single_mutation_generation_changed_mid_run_is_inconclusive(self):
		self._build_full_collection()
		mutated = {'done': False}
		def mutate_mid_run(stage, *args, **kwargs):
			if not mutated['done']:
				mutated['done'] = True
				root_file = self.root / 'release-index.json'
				meta = json.loads(root_file.read_text(encoding='utf-8'))
				meta['generation'] = 'f' * 32
				root_file.write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')
			return {}

		summary_path = self.qa_dir / 'mid-run-mutation.json'
		with patch('veroscript_release.verify_release', side_effect=mutate_mid_run):
			with self.assertRaisesRegex(ValueError, 'inconclusive'):
				release.verify_all_targets(self.root, self.repo, summary_report=summary_path)
		summary = json.loads(summary_path.read_text(encoding='utf-8'))
		self.assertEqual(summary['status'], 'inconclusive')
		self.assertTrue(summary['inconclusive'])
		self.assertFalse(summary['passed'])

	def test_valid_independent_business_and_historical_dependency_pass(self):
		self._build_full_collection(
			extra_by_target={'win-x64': ['Media'], 'android': ['Jit']},
			historical_core_for_cpp={'linux-x64': '0.6.1'},
		)
		with patch('veroscript_release.verify_release', return_value={}):
			report = release.verify_all_targets(self.root, self.repo)
		self.assertTrue(report['passed'])
		self.assertEqual(report['targets']['win-x64']['differences']['extraBusinesses'], ['Media'])
		self.assertEqual(report['targets']['android']['differences']['extraBusinesses'], ['Jit'])

	def test_expect_plan_rejects_default_preview_conflicts_and_invalid_combos(self):
		self._build_full_collection(extra_by_target={'win-x64': ['Media']})
		default_preview = self._write_plan('default-preview.json', ['win-x64'], None, include_optional=False)
		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaisesRegex(ValueError, 'default browse-only preview'):
				release.verify_all_targets(self.root, self.repo, expect_plans=[default_preview])

		plan_a = self._write_plan('plan-a.json', ['win-x64'], ['Media'], versions={**self.versions, 'Media': '0.7.1'})
		plan_b = self._write_plan('plan-b.json', ['win-x64'], ['Media'], versions={**self.versions, 'Media': '0.8.0'})
		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaisesRegex(ValueError, 'Conflicting expected plan versions for win-x64/Media'):
				release.verify_all_targets(self.root, self.repo, expect_plans=[plan_a, plan_b])

		# Snapshot with unknown target or invalid combo is rejected.
		bad_target = json.loads(plan_a.read_text(encoding='utf-8'))
		bad_target['requestedTargets'] = ['unknown-os']
		with self.assertRaisesRegex(ValueError, 'unknown target'):
			parse_expected_plan(bad_target, 'bad-target')

		bad_combo = json.loads(plan_a.read_text(encoding='utf-8'))
		bad_combo['requestedTargets'] = ['ios']
		bad_combo['requestedBusinesses'] = ['Jit']
		with self.assertRaisesRegex(ValueError, 'unsupported'):
			parse_expected_plan(bad_combo, 'bad-combo')

		# Snapshot cannot shrink default required set.
		small_plan = self._write_plan('small.json', ['win-x64'], ['Runtime'])
		idx_path = release.collection_index(self.root, 'win-x64')
		idx = json.loads(idx_path.read_text(encoding='utf-8'))
		idx['businesses'].pop('Jit')
		idx = release._index_state(self.root, 'win-x64', idx['businesses'])
		idx_path.write_text(json.dumps(idx, indent=2) + '\n', encoding='utf-8')
		root_file = self.root / 'release-index.json'
		meta = json.loads(root_file.read_text(encoding='utf-8'))
		meta['indexes']['win-x64']['sha256'] = digest(idx_path)
		root_file.write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')
		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaisesRegex(ValueError, 'missing default businesses for win-x64: Jit'):
				release.verify_all_targets(self.root, self.repo, expect_plans=[small_plan])

	def test_cross_target_require_business_rejects_target_specific_business(self):
		self._build_full_collection()
		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaisesRegex(ValueError, 'not supported on target.*--expect-plan'):
				release.verify_all_targets(self.root, self.repo, required_businesses=['Media'])

	def test_complete_but_unqualified_normal_vs_require_qualified(self):
		qualified = set(RELEASE_TARGETS) - {'ios'}
		self._build_full_collection(qualified_targets=qualified, not_run_targets={'ios'})
		with patch('veroscript_release.verify_release', return_value={}):
			report = release.verify_all_targets(self.root, self.repo, require_qualified=False)
		self.assertTrue(report['passed'])
		self.assertTrue(report['targets']['ios']['complete'])
		self.assertTrue(report['targets']['ios']['selectedScopeComplete'])
		self.assertEqual(report['targets']['ios']['qualificationStatus'], 'not-run')
		self.assertFalse(report['targets']['ios']['qualified'])

		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaisesRegex(ValueError, 'Unqualified publication for ios: not-run'):
				release.verify_all_targets(self.root, self.repo, require_qualified=True)

	def test_summary_report_rejects_inside_release_and_never_reuses_previous_pass(self):
		self._build_full_collection()
		inside_path = self.root / 'summary.json'
		with self.assertRaisesRegex(ValueError, 'outside the release collection'):
			release.verify_all_targets(self.root, self.repo, summary_report=inside_path)
		self.assertFalse(inside_path.exists())

		summary_path = self.qa_dir / 'reused.json'
		with patch('veroscript_release.verify_release', return_value={}):
			passed = release.verify_all_targets(self.root, self.repo, summary_report=summary_path)
		self.assertTrue(passed['passed'])

		# Tamper a shared file and re-run with the same summary_path -> must overwrite with failure!
		(self.root / 'Resources/any/0.7.1/Resources/README.md').write_text('BROKEN\n', encoding='utf-8')
		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaises(ValueError):
				release.verify_all_targets(self.root, self.repo, summary_report=summary_path)
		overwritten = json.loads(summary_path.read_text(encoding='utf-8'))
		self.assertEqual(overwritten['status'], 'failed')
		self.assertFalse(overwritten['passed'])
		self.assertTrue(overwritten['errors'])

	def test_cli_and_powershell_all_targets_wrapper(self):
		tools_dir = Path(__file__).resolve().parents[1]
		py_cli = tools_dir / 'verify-veroscript-release.py'
		ps_cli = tools_dir / 'verify-veroscript-release.ps1'

		# Mutually exclusive --all-targets and --target -> exit code 2
		res = subprocess.run(
			[sys.executable, '-B', str(py_cli), '--all-targets', '--target', 'win-x64'],
			capture_output=True, text=True, timeout=30,
		)
		self.assertEqual(res.returncode, 2)

		# --expect-plan without --all-targets -> exit code 2
		res = subprocess.run(
			[sys.executable, '-B', str(py_cli), '--expect-plan', str(self.qa_dir / 'p.json')],
			capture_output=True, text=True, timeout=30,
		)
		self.assertEqual(res.returncode, 2)

		# --all-targets on non-indexed directory (ad-hoc candidate) -> fails cleanly
		candidate_dir = self.repo / '.tmp/candidate'
		candidate_dir.mkdir(parents=True)
		res = subprocess.run(
			[sys.executable, '-B', str(py_cli), '--all-targets', '--release-directory', str(candidate_dir),
			 '--repo-root', str(self.repo)],
			capture_output=True, text=True, timeout=30,
		)
		self.assertNotEqual(res.returncode, 0)
		self.assertIn('release-index.json', res.stderr)

		# PowerShell wrapper real CLI checks (when powershell is available on Windows).
		if os.name == 'nt' and shutil.which('powershell'):
			from test_veroscript_release_layout import ClassifiedLayoutTests
			fixture = ClassifiedLayoutTests()
			fixture.setUp()
			try:
				fixture.publish('x64')
				fixture.publish('arm64', arch='arm64')
				ps_summary = fixture.repo / '.tmp/qa/ps-summary.json'
				ps_res = subprocess.run(
					['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(ps_cli),
					 '-AllTargets', '-ReleaseDirectory', str(fixture.root), '-SummaryReport', str(ps_summary)],
					capture_output=True, text=True, timeout=90,
				)
				self.assertNotEqual(ps_res.returncode, 0)
				# Must NOT have injected --target win-x64 (which would cause argparse conflict).
				self.assertNotIn('not allowed with argument', ps_res.stderr)
				self.assertTrue(ps_summary.is_file())
				ps_data = json.loads(ps_summary.read_text(encoding='utf-8'))
				self.assertEqual(ps_data['mode'], 'all-targets')
				self.assertEqual(ps_data['collection']['presentConsumerTargets'], ['linux-x64', 'linux-arm64'])
				self.assertEqual(len(ps_data['collection']['missingConsumerTargets']), 7)

				# -AllTargets with explicit -Target must be rejected.
				ps_conflict = subprocess.run(
					['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(ps_cli),
					 '-AllTargets', '-Target', 'win-x64', '-ReleaseDirectory', str(fixture.root)],
					capture_output=True, text=True, timeout=30,
				)
				self.assertNotEqual(ps_conflict.returncode, 0)
				self.assertIn('cannot be combined', ps_conflict.stderr + ps_conflict.stdout)

				# -AllTargets with default preview as -ExpectPlan must be rejected.
				default_preview = self._write_plan('ps-default.json', ['linux-x64'], None)
				ps_plan = subprocess.run(
					['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(ps_cli),
					 '-AllTargets', '-ReleaseDirectory', str(fixture.root), '-ExpectPlan', str(default_preview)],
					capture_output=True, text=True, timeout=60,
				)
				self.assertNotEqual(ps_plan.returncode, 0)
				self.assertIn('default browse-only preview', ps_plan.stderr + ps_plan.stdout)
			finally:
				fixture.doCleanups()

	def test_all_targets_include_optional_distinguishes_desktop_and_mobile(self):
		from veroscript_products import (
			LANGUAGE_DISTRIBUTIONS, MEDIA_BROWSER_BUSINESSES, MOBILE_LANGUAGE_BUSINESSES,
			MOBILE_SDK_MODULE_BUSINESSES,
		)
		self._build_full_collection()
		summary_path = self.qa_dir / 'optional-matrix.json'
		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaises(ValueError):
				release.verify_all_targets(
					self.root, self.repo, include_optional=True, summary_report=summary_path, jobs=4,
				)
		summary = json.loads(summary_path.read_text(encoding='utf-8'))
		for desktop in NATIVE_TARGETS:
			missing = set(summary['targets'][desktop]['differences']['missingSelectedBusinesses'])
			self.assertEqual(missing, {*LANGUAGE_DISTRIBUTIONS, *MEDIA_BROWSER_BUSINESSES}, desktop)
		android_missing = set(summary['targets']['android']['differences']['missingSelectedBusinesses'])
		self.assertEqual(android_missing, {*MOBILE_LANGUAGE_BUSINESSES, 'Jit'})
		self.assertFalse(android_missing & set(MOBILE_SDK_MODULE_BUSINESSES))
		self.assertFalse(android_missing & set(MEDIA_BROWSER_BUSINESSES))
		ios_missing = set(summary['targets']['ios']['differences']['missingSelectedBusinesses'])
		self.assertEqual(ios_missing, set(MOBILE_LANGUAGE_BUSINESSES))
		self.assertNotIn('Jit', ios_missing)
		self.assertFalse(ios_missing & set(MOBILE_SDK_MODULE_BUSINESSES))

	def test_parallel_jobs_deterministic_report_and_error_order(self):
		import threading
		import time
		self._build_full_collection(qualified_targets=set(RELEASE_TARGETS))
		summary_1 = self.qa_dir / 'summary-j1.json'
		summary_4 = self.qa_dir / 'summary-j4.json'
		seen_threads = set()
		lock = threading.Lock()
		def record_thread(stage, *args, **kwargs):
			with lock:
				seen_threads.add(threading.get_ident())
			time.sleep(0.02)
			return {}

		with patch('veroscript_release.verify_release', side_effect=record_thread):
			report_1 = release.verify_all_targets(
				self.root, self.repo, require_qualified=True, summary_report=summary_1, jobs=1,
			)
			seen_threads.clear()
			report_4 = release.verify_all_targets(
				self.root, self.repo, require_qualified=True, summary_report=summary_4, jobs=4,
			)
		self.assertEqual(report_1, report_4)
		self.assertEqual(summary_1.read_bytes(), summary_4.read_bytes())
		self.assertGreater(len(seen_threads), 1)

		# Inject failures on both linux-x64 and android plus remove macos-arm64,
		# delaying linux-x64 so android fails earlier in wall-clock time; output must
		# still preserve exact RELEASE_TARGETS deterministic error ordering.
		release.collection_index(self.root, 'macos-arm64').unlink()
		root_file = self.root / 'release-index.json'
		meta = json.loads(root_file.read_text(encoding='utf-8'))
		meta['indexes'].pop('macos-arm64')
		root_file.write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')

		def fail_multi(stage, *args, **kwargs):
			manifest = json.loads((stage / 'release-manifest.json').read_text(encoding='utf-8'))
			if manifest['target'] == 'linux-x64':
				time.sleep(0.08)
				raise ValueError('synthetic linux-x64 error')
			if manifest['target'] == 'android':
				raise ValueError('synthetic android error')
			return manifest

		err_1_path = self.qa_dir / 'err-j1.json'
		err_4_path = self.qa_dir / 'err-j4.json'
		with patch('veroscript_release.verify_release', side_effect=fail_multi):
			with self.assertRaises(ValueError) as exc_1:
				release.verify_all_targets(self.root, self.repo, summary_report=err_1_path, jobs=1)
			with self.assertRaises(ValueError) as exc_4:
				release.verify_all_targets(self.root, self.repo, summary_report=err_4_path, jobs=4)
		self.assertEqual(str(exc_1.exception), str(exc_4.exception))
		self.assertEqual(err_1_path.read_bytes(), err_4_path.read_bytes())
		err_summary = json.loads(err_4_path.read_text(encoding='utf-8'))
		self.assertEqual(
			err_summary['errors'],
			[
				'Composition verification failed for linux-x64: synthetic linux-x64 error',
				'Missing consumer target index: macos-arm64',
				'Composition verification failed for android: synthetic android error',
			],
		)

	def test_jobs_validation_and_parallel_tamper_detection(self):
		from veroscript_release import default_verification_jobs
		for bad in (0, -1, True):
			with self.assertRaisesRegex(ValueError, '--jobs'):
				default_verification_jobs(bad)
		tools_dir = Path(__file__).resolve().parents[1]
		py_cli = tools_dir / 'verify-veroscript-release.py'
		res = subprocess.run(
			[sys.executable, '-B', str(py_cli), '--all-targets', '--jobs', '0'],
			capture_output=True, text=True, timeout=30,
		)
		self.assertEqual(res.returncode, 2)

		self._build_full_collection()
		tampered = self.root / 'Resources/any/0.7.1/Resources/README.md'
		tampered.write_text('CORRUPTED_BY_TEST\n', encoding='utf-8')
		with patch('veroscript_release.verify_release', return_value={}):
			with self.assertRaisesRegex(ValueError, 'Missing/stale business artifact'):
				release.verify_all_targets(self.root, self.repo, jobs=4)


if __name__ == '__main__':
	unittest.main()
