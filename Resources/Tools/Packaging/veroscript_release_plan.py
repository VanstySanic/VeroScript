#!/usr/bin/env python3
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Preview release directories and artifact names without building or publishing."""
import argparse
import json
from pathlib import Path

from veroscript_paths import repository_root
from veroscript_language_distributions import host_artifacts, language_source, portable_artifacts
from veroscript_products import (
	ALL_BUSINESSES, DISTRIBUTION_SCOPES, IDE_PRODUCTS, INSTALLABLE_PACKAGE_NAMES, LANGUAGE_DISTRIBUTIONS,
	INSTALLER_BUSINESSES, MOBILE_LANGUAGE_BUSINESSES, MODULE_BUSINESSES, business_route, check_product_inventory,
	installable_archive, installer_filename, target_businesses, mobile_coverage,
)
from veroscript_business_release import load_versions, PREFIXES
from veroscript_release import ALL_PACKAGES, RELEASE_TARGETS, MOBILE_TARGETS, version


def release_plan(repo, config, targets, businesses=None, include_optional=False):
	from veroscript_business_release import destination_name, artifact_scope, COLLECTION_SCHEMA, INDEX_SCHEMA, BUSINESS_SCHEMA
	selected = businesses or list(ALL_BUSINESSES)
	if (not selected or len(set(selected)) != len(selected) or not set(selected).issubset(ALL_BUSINESSES)
			or not targets or len(set(targets)) != len(targets) or not set(targets).issubset(RELEASE_TARGETS)):
		raise ValueError('Select known, unique release businesses and targets')
	if businesses and any(not any(b in target_businesses(t, optional=True) for t in targets) for b in selected):
		raise ValueError('Selected business is not supported on any selected target')
	root = {'release-index.json': None, 'indexes': {}}
	selections, optional, planned, required_artifacts = {}, [], set(), set()
	def add(business, target, source, optional_file=False):
		v = version(config['businesses'][business])
		scope = artifact_scope(source, business, target)
		parts = (*Path(business_route(business)).parts, scope, v)
		name = destination_name(source, business)
		if optional_file:
			optional.append('/'.join(('Release', *parts, name)))
			return
		required_artifacts.add('/'.join(('Release', *parts, name)))
		node = root
		for part in parts:
			node = node.setdefault(part, {})
		node['release-manifest.json'] = None
		node['checksums.txt'] = None
		for part in Path(name).parts[:-1]:
			node = node.setdefault(part, {})
		node[Path(name).name] = None
		root['indexes'][target + '.json'] = None
		if scope != target:
			root['indexes'][scope + '.json'] = None
		ref = {'target': scope, 'version': v, 'manifest': '/'.join((*parts, 'release-manifest.json'))}
		refs = selections.setdefault(target, {}).setdefault(business, [])
		if ref not in refs:
			refs.append(ref)
		planned.add(business)
	for target in targets:
		for business in selected:
			if business not in target_businesses(target, optional=include_optional or businesses is not None or business in LANGUAGE_DISTRIBUTIONS):
				continue
			v = version(config['businesses'][business])
			if target in MOBILE_TARGETS:
				from veroscript_mobile_release import artifact_names, optional_artifact_names
				for filename in artifact_names(business, target, v):
					add(business, target, 'mobile/' + filename)
				for filename in optional_artifact_names(business, target, v):
					directory = 'symbols/' if business in MODULE_BUSINESSES else 'mobile/'
					add(business, target, directory + filename, True)
				continue
			if business in LANGUAGE_DISTRIBUTIONS:
				for filename in portable_artifacts(business, v):
					add(business, target, language_source(business, filename))
				for filename in host_artifacts(business, v, target):
					add(business, target, language_source(business, filename))
				planned.add(business)
				continue
			suffix = '.zip' if target.startswith('win-') else '.tar.gz'
			for category, names in ALL_PACKAGES.items():
				for prefix in names:
					if PREFIXES[prefix] == business:
						add(business, target, f'{category}/{prefix}-{v}-{target}{suffix}')
			if business in INSTALLABLE_PACKAGE_NAMES:
				add(business, target, installable_archive(business, v, target))
			if business in IDE_PRODUCTS:
				product = IDE_PRODUCTS[business]
				add(business, target, 'ide/' + product['artifact'] + '-' + v + ('.vsix' if product['family'] == 'vscode' else '.zip'))
			if business in INSTALLER_BUSINESSES:
				add(business, target, 'installer/' + installer_filename(business, v, target))
			if business == 'WebAssembly':
				add(business, target, f'webassembly/VeroScriptWebAssemblySDK-{v}-wasm32.zip')
			if business == 'Python':
				from veroscript_python_wheels import supported_versions
				add(business, target, f'distributions/python/veroscript-{v}.tar.gz')
				for minor in supported_versions(repo):
					add(business, target, f'distributions/python/veroscript-{v}-cp{minor.replace(".", "")}-cp{minor.replace(".", "")}-<wheel-platform>.whl')
			if business == 'CSharp':
				from veroscript_csharp_packages import PACKAGE_IDS
				for package_id in PACKAGE_IDS:
					for extension in ('nupkg', 'snupkg'):
						add(business, target, f'distributions/csharp/{package_id}.{v}.{extension}')
			if business == 'Resources':
				for name in ('Assets', 'Docs', 'Scripts', 'Examples'):
					add(business, target, f'Resources/{name}/**')
	target_roles = {}
	for target in targets:
		default_required = list(target_businesses(target))
		allowed_optional = [b for b in target_businesses(target, optional=True) if b not in default_required]
		indexed = [b for b in selected if b in selections.get(target, {})]
		target_roles[target] = {
			'defaultRequired': default_required,
			'selected': indexed,
			'optionalIncluded': [b for b in indexed if b not in default_required],
			'availableOptional': allowed_optional,
		}
	return {'format': 'VeroScript expected release layout', 'previewOnly': True,
		'collectionSchemaVersion': COLLECTION_SCHEMA, 'collectionIndexSchemaVersion': INDEX_SCHEMA, 'businessManifestSchemaVersion': BUSINESS_SCHEMA,
		'requestedTargets': list(targets),
		'requestedBusinesses': list(businesses) if businesses is not None else None,
		'includeOptional': bool(include_optional),
		'targetBusinessRoles': target_roles,
		'businessVersions': {b: config['businesses'][b] for b in selected if b in planned},
		'targets': list(selections), 'indexSelections': selections, 'optionalArtifacts': sorted(set(optional) - required_artifacts),
		'mobileCoverage': {target: mobile_coverage(target) for target in targets if target in MOBILE_TARGETS},
		'notes': ['null denotes a file; ** denotes a resource tree.',
			'Business classification follows the registered source categories; artifact categories are inside each version.',
			'Public any/wasm32 payloads are stored once and referenced by consuming target indexes.',
			'Collect the platform-specific language downloads confirmed by installation tests before publishing the shared language inventories.',
			'Optional NuGet/symbol distributions must be collected before their shared manifest is sealed.',
			'Wheel tags, target acceptance and final hashes require real artifacts; this preview does not build or certify a release.'],
		'directories': {'Release': root}}


def parse_expected_plan(data: dict, source_label: str = '<plan>') -> dict:
	"""Validate an explicit-selection release plan snapshot and derive expected target/business refs."""
	from veroscript_business_release import COLLECTION_SCHEMA, INDEX_SCHEMA, BUSINESS_SCHEMA
	if not isinstance(data, dict):
		raise ValueError(f'Invalid expected plan snapshot ({source_label}): expected a JSON object')
	if (data.get('format') != 'VeroScript expected release layout'
			or data.get('collectionSchemaVersion') != COLLECTION_SCHEMA
			or data.get('collectionIndexSchemaVersion') != INDEX_SCHEMA
			or data.get('businessManifestSchemaVersion') != BUSINESS_SCHEMA):
		raise ValueError(f'Unsupported or mismatched expected plan snapshot schema ({source_label})')
	requested_targets = data.get('requestedTargets')
	if (not isinstance(requested_targets, list) or not requested_targets
			or any(not isinstance(t, str) for t in requested_targets)
			or len(set(requested_targets)) != len(requested_targets)):
		raise ValueError(f'Expected plan snapshot ({source_label}) must declare unique non-empty requestedTargets')
	unknown_targets = [t for t in requested_targets if t not in RELEASE_TARGETS]
	if unknown_targets:
		raise ValueError(f'Expected plan snapshot ({source_label}) contains unknown target(s): {", ".join(unknown_targets)}')
	requested_businesses = data.get('requestedBusinesses')
	if requested_businesses is None:
		raise ValueError(
			f'Expected plan snapshot ({source_label}) is a default browse-only preview without explicit business selection; '
			'generate an explicit-selection snapshot with --business'
		)
	if (not isinstance(requested_businesses, list) or not requested_businesses
			or any(not isinstance(b, str) for b in requested_businesses)
			or len(set(requested_businesses)) != len(requested_businesses)):
		raise ValueError(f'Expected plan snapshot ({source_label}) must declare unique non-empty requestedBusinesses')
	unknown_businesses = [b for b in requested_businesses if b not in ALL_BUSINESSES]
	if unknown_businesses:
		raise ValueError(f'Expected plan snapshot ({source_label}) contains unknown business(es): {", ".join(unknown_businesses)}')
	unsupported_everywhere = [b for b in requested_businesses if not any(b in target_businesses(t, optional=True) for t in requested_targets)]
	if unsupported_everywhere:
		raise ValueError(
			f'Expected plan snapshot ({source_label}) selects business(es) unsupported on all requested targets: '
			+ ', '.join(unsupported_everywhere)
		)
	derived = {}
	for target in requested_targets:
		supported = set(target_businesses(target, optional=True))
		expected_for_target = [b for b in requested_businesses if b in supported]
		if not expected_for_target:
			raise ValueError(f'Expected plan snapshot ({source_label}) has no supported businesses for requested target {target}')
		derived[target] = expected_for_target
	business_versions = data.get('businessVersions')
	derived_businesses = {b for bs in derived.values() for b in bs}
	if not isinstance(business_versions, dict) or set(business_versions) != derived_businesses:
		raise ValueError(f'Expected plan snapshot ({source_label}) businessVersions does not match derived selection')
	validated_versions = {b: version(v) for b, v in business_versions.items()}
	index_selections = data.get('indexSelections')
	if not isinstance(index_selections, dict):
		raise ValueError(f'Expected plan snapshot ({source_label}) is missing indexSelections')
	if set(index_selections) != set(derived):
		missing_t = sorted(set(derived) - set(index_selections))
		extra_t = sorted(set(index_selections) - set(derived))
		details = []
		if missing_t:
			details.append('missing targets: ' + ', '.join(missing_t))
		if extra_t:
			details.append('unexpected targets: ' + ', '.join(extra_t))
		raise ValueError(f'Expected plan snapshot ({source_label}) target mismatch ({"; ".join(details)})')
	expected_versions = {}
	expected_refs = {}
	for target, expected_bs in derived.items():
		target_sel = index_selections[target]
		if not isinstance(target_sel, dict):
			raise ValueError(f'Expected plan snapshot ({source_label}) has invalid indexSelections for {target}')
		if set(target_sel) != set(expected_bs):
			missing_b = sorted(set(expected_bs) - set(target_sel))
			extra_b = sorted(set(target_sel) - set(expected_bs))
			details = []
			if missing_b:
				details.append('missing businesses: ' + ', '.join(missing_b))
			if extra_b:
				details.append('unexpected businesses: ' + ', '.join(extra_b))
			raise ValueError(f'Expected plan snapshot ({source_label}) business mismatch for {target} ({"; ".join(details)})')
		for business in expected_bs:
			refs = target_sel[business]
			if not isinstance(refs, list) or not refs:
				raise ValueError(f'Expected plan snapshot ({source_label}) has empty manifest references for {target}/{business}')
			ver = validated_versions[business]
			seen_scopes = set()
			normalized_refs = []
			for ref in refs:
				if not isinstance(ref, dict):
					raise ValueError(f'Expected plan snapshot ({source_label}) has invalid reference for {target}/{business}')
				scope = ref.get('target')
				ref_ver = ref.get('version')
				manifest_path = ref.get('manifest')
				if scope not in DISTRIBUTION_SCOPES or scope in seen_scopes:
					raise ValueError(f'Expected plan snapshot ({source_label}) has invalid/duplicate scope {scope} for {target}/{business}')
				if scope not in (target, 'any', 'wasm32'):
					raise ValueError(f'Expected plan snapshot ({source_label}) scope {scope} does not match target {target} for {business}')
				if scope == 'wasm32' and business != 'WebAssembly':
					raise ValueError(f'Expected plan snapshot ({source_label}) invalid wasm32 scope for {business}')
				if target in MOBILE_TARGETS and business in MOBILE_LANGUAGE_BUSINESSES and business != 'Rust' and scope != target:
					raise ValueError(f'Expected plan snapshot ({source_label}) mobile language {business} must use scope {target}')
				if version(ref_ver) != ver:
					raise ValueError(f'Expected plan snapshot ({source_label}) reference version {ref_ver} differs from {ver} for {target}/{business}')
				expected_manifest = '/'.join((*Path(business_route(business)).parts, scope, ver, 'release-manifest.json'))
				if manifest_path != expected_manifest:
					raise ValueError(f'Expected plan snapshot ({source_label}) manifest path {manifest_path} differs from {expected_manifest}')
				seen_scopes.add(scope)
				normalized_refs.append((scope, ver, manifest_path))
			expected_versions[(target, business)] = ver
			expected_refs[(target, business)] = sorted(normalized_refs)
	return {
		'source': source_label,
		'perTargetBusinesses': {target: list(bs) for target, bs in derived.items()},
		'expectedVersions': expected_versions,
		'expectedRefs': expected_refs,
	}


def load_expected_plans(paths: list[Path]) -> dict:
	"""Load and merge repeatable --expect-plan snapshots, rejecting conflicting per-(target, business) versions."""
	per_target_businesses: dict[str, set[str]] = {}
	expected_versions: dict[tuple[str, str], str] = {}
	expected_refs: dict[tuple[str, str], set[tuple[str, str, str]]] = {}
	sources: list[str] = []
	for path in paths:
		source_label = str(path)
		try:
			data = json.loads(Path(path).read_text(encoding='utf-8-sig'))
		except (OSError, json.JSONDecodeError) as error:
			raise ValueError(f'Failed to read expected plan snapshot ({source_label}): {error}') from error
		parsed = parse_expected_plan(data, source_label=source_label)
		sources.append(Path(path).name)
		for target, bs in parsed['perTargetBusinesses'].items():
			per_target_businesses.setdefault(target, set()).update(bs)
		for key, ver in parsed['expectedVersions'].items():
			if key in expected_versions and expected_versions[key] != ver:
				target, business = key
				raise ValueError(
					f'Conflicting expected plan versions for {target}/{business}: '
					f'{expected_versions[key]} vs {ver} ({source_label})'
				)
			expected_versions[key] = ver
		for key, refs in parsed['expectedRefs'].items():
			expected_refs.setdefault(key, set()).update(refs)
	return {
		'sources': sources,
		'perTargetBusinesses': {target: sorted(bs) for target, bs in sorted(per_target_businesses.items())},
		'expectedVersions': expected_versions,
		'expectedRefs': {key: sorted(refs) for key, refs in expected_refs.items()},
	}


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--repo-root', type=Path, default=repository_root())
	parser.add_argument('--versions-file', type=Path)
	parser.add_argument('--version')
	parser.add_argument('--business', choices=ALL_BUSINESSES, action='append')
	parser.add_argument('--target', choices=tuple(RELEASE_TARGETS), action='append')
	parser.add_argument('--include-optional', action='store_true',
		help='Include optional businesses supported by the selected targets')
	args = parser.parse_args()
	repo = args.repo_root.resolve()
	check_product_inventory(repo)
	config = load_versions(repo, args.versions_file, args.version, args.business)
	targets = args.target or list(RELEASE_TARGETS)
	print(json.dumps(release_plan(repo, config, targets, args.business, include_optional=args.include_optional), ensure_ascii=False, indent=2))


if __name__ == '__main__':
	main()
