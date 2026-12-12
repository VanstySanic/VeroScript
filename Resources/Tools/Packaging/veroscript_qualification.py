# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Record target acceptance independently from payload generation and integrity."""
import argparse
import json
import os
from pathlib import Path
import re
import tempfile
import uuid

STATUSES = {'passed', 'failed', 'not-run', 'not-applicable'}
FIRST_TARGET_BOUND_RELEASE = (0, 4, 1)
NON_EXECUTABLE_BUSINESSES = frozenset({'Resources'})


def requires_target_runtime(business: str | None, target: str | None) -> bool:
	"""Executable businesses on concrete desktop/mobile targets cannot claim target-runtime=not-applicable."""
	if not business or not target or target == 'any':
		return False
	return business not in NON_EXECUTABLE_BUSINESSES


def _requires_target_binding(references):
	for ref in references:
		value = ref.get('version', '')
		if (isinstance(value, str) and re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+', value)
			and tuple(map(int, value.split('.'))) >= FIRST_TARGET_BOUND_RELEASE):
			return True
	return False


def manifest_identities(references):
	return sorted(({'manifest': ref['manifest'], 'sha256': ref['sha256']} for ref in references),
		key=lambda ref: ref['manifest'])


def bind_qualification(record, references, *, target=None, runtime_dependencies=()):
	if record is None:
		return None
	if not isinstance(record, dict) or set(record) != {'checks'} or not isinstance(record['checks'], dict) or not record['checks']:
		raise ValueError('Qualification requires explicit checks')
	checks = {}
	for name, check in record['checks'].items():
		if (not isinstance(name, str) or not re.fullmatch('[a-z][a-z0-9-]*', name) or not isinstance(check, dict)
			or set(check) - {'status', 'reason', 'required', 'evidenceSha256'}
			or check.get('status') not in STATUSES or type(check.get('required', True)) is not bool
			or not isinstance(check.get('reason'), str) or not check['reason'].strip()):
			raise ValueError('Invalid target qualification check: ' + str(name))
		if 'evidenceSha256' in check and (not isinstance(check['evidenceSha256'], str) or not re.fullmatch('[0-9a-f]{64}', check['evidenceSha256'])):
			raise ValueError('Invalid qualification evidence digest')
		checks[name] = {**check, 'required': check.get('required', True)}
	if checks.get('build', {}).get('status') != 'passed':
		raise ValueError('A distributed payload must have a successful real build')
	if 'target-runtime' not in checks or not checks['target-runtime']['required']:
		raise ValueError('Qualification must explicitly record required target-runtime acceptance')
	checks['inventory'] = {'status': 'passed', 'required': True, 'reason': 'Published payload inventory, hashes and declared target identity verified'}
	required = [check['status'] for check in checks.values() if check['required']]
	status = 'failed' if 'failed' in required else 'not-run' if 'not-run' in required else 'passed'
	result = {'schemaVersion': 1, 'status': status, 'checks': checks, 'manifests': manifest_identities(references)}
	if target is not None:
		result['target'] = target
	if runtime_dependencies:
		result['runtimeDependencies'] = manifest_identities(runtime_dependencies)
	return result


def verify_qualification(record, references, *, target=None, business=None):
	if record is None:
		return 'not-recorded'
	required = {'schemaVersion', 'status', 'checks', 'manifests'}
	if (not isinstance(record, dict) or record.get('schemaVersion') != 1 or not required <= record.keys()
		or record.keys() - required - {'target', 'runtimeDependencies'}):
		raise ValueError('Invalid target qualification record')
	if 'target' in record and target is not None and record['target'] != target:
		raise ValueError('Qualification belongs to a different target')
	if 'target' not in record and target is not None and _requires_target_binding(references):
		raise ValueError('Qualification for release 0.4.1 or later must explicitly identify its target')
	dependencies = record.get('runtimeDependencies', [])
	if not isinstance(dependencies, list) or any(
		not isinstance(ref, dict) or ref.keys() != {'manifest', 'sha256'}
		or not isinstance(ref['manifest'], str) or not isinstance(ref['sha256'], str)
		or not re.fullmatch('[0-9a-f]{64}', ref['sha256']) for ref in dependencies):
		raise ValueError('Invalid runtime qualification dependency references')
	if bind_qualification({'checks': record['checks']}, references, target=record.get('target'),
			runtime_dependencies=dependencies) != record:
		raise ValueError('Qualification is stale or differs from its payload manifest references')
	effective_target = target if target is not None else record.get('target')
	if requires_target_runtime(business, effective_target) and record['checks']['target-runtime']['status'] == 'not-applicable':
		raise ValueError(f'{business} target runtime acceptance is applicable to {effective_target}; use not-run when unexecuted')
	return record['status']


def target_qualification(businesses, complete, *, target=None):
	statuses = [verify_qualification(entry.get('qualification'), entry['manifests'], target=target, business=business)
		for business, entry in businesses.items()]
	status = ('failed' if 'failed' in statuses else 'not-recorded' if 'not-recorded' in statuses
		else 'not-run' if 'not-run' in statuses else 'passed' if statuses else 'not-recorded')
	return {'qualificationStatus': status, 'qualified': bool(complete and statuses and status == 'passed')}


def build_only_qualification(checks, target, reason=None):
	return {'checks': {'build': checks['build'], 'target-runtime': {
		'status': 'not-applicable' if target == 'any' else 'not-run',
		'reason': reason or ('Shared downloads carry no host runtime result' if target == 'any'
			else 'Target runtime was not exercised by this publication'),
	}}}


def _typescript_prerequisites(target, businesses, references):
	from veroscript_language_distributions import typescript_target_downloads
	release_version = businesses['TypeScript']['version']
	for business, names in typescript_target_downloads(release_version, target).items():
		requirement = ('the TypeScript package and its target AOT tool' if business == 'TypeScript'
			else 'the same-version JavaScript package')
		message = f'TypeScript target {target} requires {requirement} ({release_version})'
		entry = businesses.get(business, {})
		ref = next((ref for ref in entry.get('manifests', ()) if ref['target'] == 'any'
			and ref['version'] == release_version), None)
		if entry.get('version') != release_version or entry.get('partial') or ref is None:
			return (), message
		_, manifest = references[(business, 'any', release_version)]
		if manifest.get('partial') or not set(names).issubset(Path(item['path']).name for item in manifest['artifacts']):
			return (), message
	return [ref], None


def update_index_qualifications(index, references, *, updates=None):
	"""Validate existing proofs and apply supplied checks during publication."""
	from veroscript_products import LANGUAGE_DISTRIBUTIONS, NATIVE_TARGETS
	target, businesses = index['target'], index['businesses']
	for business, entry in businesses.items():
		new = updates is not None and business in updates
		if new:
			entry['qualification'] = bind_qualification(updates[business], entry['manifests'], target=target)
		record = entry.get('qualification')
		if record is None:
			continue
		verify_qualification(record, entry['manifests'], target=target, business=business)
		runtime = record['checks']['target-runtime']['status']
		if target == 'any' and business in LANGUAGE_DISTRIBUTIONS and runtime in ('passed', 'failed'):
			raise ValueError('Shared language downloads cannot claim a target runtime result')
		if business != 'TypeScript' or target not in NATIVE_TARGETS:
			if 'runtimeDependencies' in record:
				raise ValueError('Unexpected runtime qualification dependencies')
			continue
		if runtime == 'not-applicable':
			raise ValueError('TypeScript target runtime acceptance is applicable to desktop targets')
		dependencies, missing = (), None
		if runtime in ('passed', 'failed'):
			dependencies, missing = _typescript_prerequisites(target, businesses, references)
		if new:
			if runtime == 'passed' and missing:
				raise ValueError(missing)
			entry['qualification'] = bind_qualification(updates[business], entry['manifests'], target=target,
				runtime_dependencies=dependencies)
		elif (runtime == 'passed' and missing) or record.get('runtimeDependencies', []) != manifest_identities(dependencies):
			if updates is None:
				raise ValueError(missing or 'TypeScript runtime qualification refers to a different JavaScript dependency')
			# A publisher changed the prerequisites while the TypeScript bytes stayed the same.
			build_only = build_only_qualification(record['checks'], target, missing
				or 'The indexed JavaScript dependency changed; repeat target runtime acceptance')
			entry['qualification'] = bind_qualification(build_only, entry['manifests'], target=target)


def record_qualifications(repo, root, target, records):
	from veroscript_business_release import (collection_root, acquire_collection_lock, release_collection_lock,
		_read_indexes, _index_state, _dependency_closure, manifest_references)
	from veroscript_release import digest, scratch_directory
	root = collection_root(repo, root);lock = acquire_collection_lock(repo, root)
	try:
		metadata, indexes = _read_indexes(root)
		if target not in indexes or not set(records).issubset(indexes[target]['businesses']):
			raise ValueError('Qualification selects absent target/business payloads')
		index = indexes[target]
		references = manifest_references(root, index, qualification_updates=records)
		if 'TypeScript' in records and index['businesses']['TypeScript'].get('qualification'):
			typescript = index['businesses']['TypeScript']['qualification']
			if typescript['checks']['target-runtime']['status'] == 'passed':
				_dependency_closure(root, {key: value for key, value in references.items() if key[0] == 'JavaScript'})
		index = _index_state(root, target, index['businesses'])
		index_file = root / 'indexes' / (target + '.json');root_file = root / 'release-index.json'
		before = {index_file: index_file.read_bytes(), root_file: root_file.read_bytes()}
		with tempfile.TemporaryDirectory(prefix='veroscript-qualification-', dir=scratch_directory(repo)) as temporary:
			stage = Path(temporary)
			try:
				prepared = stage / 'index.json';prepared.write_text(json.dumps(index, indent=2)+'\n', encoding='utf-8');os.replace(prepared, index_file)
				metadata['generation'] = uuid.uuid4().hex;metadata['indexes'][target]['sha256'] = digest(index_file)
				prepared = stage / 'root.json';prepared.write_text(json.dumps(metadata, indent=2)+'\n', encoding='utf-8');os.replace(prepared, root_file)
			except BaseException:
				for i, (path, data) in enumerate(before.items()):
					prepared=stage/f'restore-{i}';prepared.write_bytes(data);os.replace(prepared,path)
				raise
	finally:
		release_collection_lock(lock)


if __name__ == '__main__':
	parser=argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--repo-root',type=Path,required=True);parser.add_argument('--release-directory',type=Path,required=True)
	parser.add_argument('--target',required=True);parser.add_argument('--records',type=Path,required=True)
	args=parser.parse_args();record_qualifications(args.repo_root.resolve(),args.release_directory.resolve(),args.target,json.loads(args.records.read_text(encoding='utf-8-sig')))
