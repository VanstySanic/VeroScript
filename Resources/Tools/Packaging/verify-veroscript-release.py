#!/usr/bin/env python3
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import argparse
import json
from pathlib import Path
from veroscript_paths import module_root, repository_root, module_route, source_route
from veroscript_release import RELEASE_TARGETS, host_target, verify_release, version
from veroscript_products import ALL_BUSINESSES, DISTRIBUTION_SCOPES, locked_target_businesses, target_businesses
from veroscript_business_release import assert_collection_version, verify_all_targets, verify_collection, require_business_layout

def main():
	parser = argparse.ArgumentParser(description="Audit native and mobile VeroScript releases without installing them.")
	parser.add_argument("--release-directory", type=Path)
	target_group = parser.add_mutually_exclusive_group()
	target_group.add_argument('--target', choices=DISTRIBUTION_SCOPES, help='Release target or shared distribution scope')
	target_group.add_argument('--all-targets', action='store_true', help='Verify all expected consumer targets in an indexed release collection')
	parser.add_argument("--repo-root", type=Path, default=repository_root())
	parser.add_argument('--require-complete', action='store_true', help='Require every business supported by the selected target, with no partial products')
	parser.add_argument('--require-business', choices=ALL_BUSINESSES, action='append', default=[], help='Lock an additional required optional business for this target')
	parser.add_argument('--require-all-optional', action='store_true', help='Require all standard optional businesses supported by each selected target')
	parser.add_argument('--require-qualified', action='store_true', help='Require passing target runtime qualification')
	parser.add_argument('--check-source', action='store_true', help='Compare packaged public assets with the current repository')
	parser.add_argument('--version', type=version, help='Require this actual version for each selected business')
	parser.add_argument('--expect-plan', type=Path, action='append', default=[], help='Require explicit-selection release plan snapshot(s) in --all-targets mode')
	parser.add_argument('--summary-report', type=Path, help='Write a deterministic handoff verification summary JSON strictly outside Release/')
	parser.add_argument('--jobs', type=int, default=None, help='Maximum parallel verification worker threads (default: bounded by CPU count)')
	args = parser.parse_args()
	if args.jobs is not None and args.jobs < 1:
		parser.error('--jobs must be a positive integer')
	if args.expect_plan and not args.all_targets:
		parser.error('--expect-plan requires --all-targets')
	if args.summary_report and not args.all_targets:
		parser.error('--summary-report requires --all-targets')
	root = (args.release_directory or module_root(args.repo_root) / 'Release').resolve()
	if args.all_targets:
		report = verify_all_targets(
			root,
			args.repo_root.resolve(),
			check_source=args.check_source,
			require_complete=True,
			required_businesses=args.require_business or None,
			include_optional=args.require_all_optional,
			require_qualified=args.require_qualified,
			expected_version=args.version,
			expect_plans=args.expect_plan or None,
			summary_report=args.summary_report,
			jobs=args.jobs,
		)
		shared = report['collection']['sharedScopes']
		shared_label = f" + {len(shared)} shared scopes ({', '.join(shared)})" if shared else ""
		print(
			f"All-targets release verified: {len(report['collection']['presentConsumerTargets'])} consumer targets"
			f"{shared_label}, generation {report['collection']['rootIndexGeneration']}, "
			f"{report['payloadSummary']['uniqueFileCount']} unique files"
		)
		return
	target = args.target or host_target()
	if (root / 'release-index.json').is_file():
		index = verify_collection(root, target, args.repo_root.resolve() if args.check_source else None,
								  require_complete=args.require_complete,
								  required_businesses=args.require_business or None,
								  include_optional=args.require_all_optional,
								  require_qualified=args.require_qualified,
								  jobs=args.jobs)
		assert_collection_version(index, args.version, target)
		print(f"Business release verified: {len(index['businesses'])} businesses, {target}")
		return
	# A transient candidate has its own audit contract. It is never an old
	# published collection and must be outside the managed Release directory.
	if root == module_root(args.repo_root) / 'Release':
		require_business_layout(root)
		raise ValueError('Managed Release requires release-index.json')
	identity = json.loads((root / 'release-manifest.json').read_text(encoding='utf-8-sig'))
	selected = identity.get('selectedBusinesses')
	versions = identity.get('businessVersions') or {}
	if args.version:
		if versions:
			checked = [(business, value) for business, value in sorted(versions.items()) if not selected or business in selected]
			if not checked:
				raise ValueError(f'Requested version {args.version} does not match an empty candidate selection for {identity.get("target", target)}')
			mismatches = [f'{business}={value}' for business, value in checked if value != args.version]
			if mismatches:
				raise ValueError(f'Requested version {args.version} does not match selected candidate businesses for {identity.get("target", target)}: ' + ', '.join(mismatches))
		elif identity.get('version') != args.version:
			raise ValueError(f'Requested version {args.version} does not match candidate version {identity.get("version")} for {identity.get("target", target)}')
	if args.target and args.target not in RELEASE_TARGETS:
		raise ValueError('A candidate requires a native/mobile target')
	if args.target and RELEASE_TARGETS[args.target] != (identity.get('platform'), identity.get('architecture')):
		raise ValueError('Requested target does not match the release manifest')
	partial = set(identity.get('partialBusinesses', []))
	candidate_target = identity.get('target', target)
	selected_set = set(selected or ())
	if args.require_complete or args.require_all_optional or args.require_business:
		if args.require_all_optional or args.require_business:
			required = locked_target_businesses(candidate_target, include_optional=args.require_all_optional,
				extra_businesses=args.require_business)
		else:
			required = target_businesses(candidate_target)
		missing = sorted(set(required) - selected_set)
		if missing or partial:
			raise ValueError(f'Incomplete publication: missing businesses for {candidate_target}: {", ".join(missing)}' if missing
				else 'Incomplete publication: all release businesses are required without partial products')
	if args.require_qualified:
		from veroscript_qualification import bind_qualification, requires_target_runtime
		required_for_qual = (locked_target_businesses(candidate_target, include_optional=args.require_all_optional,
			extra_businesses=args.require_business) if (args.require_all_optional or args.require_business)
			else target_businesses(candidate_target))
		if not set(required_for_qual).issubset(selected_set) or partial:
			raise ValueError(f'Unqualified candidate for {candidate_target}: incomplete or partial business selection')
		qualifications = identity.get('businessQualifications')
		if not isinstance(qualifications, dict):
			raise ValueError(f'Unqualified candidate for {candidate_target}: missing businessQualifications')
		for business in required_for_qual:
			record = qualifications.get(business)
			if record is None:
				raise ValueError(f'Unqualified candidate for {candidate_target}: missing qualification for {business}')
			bound = bind_qualification(record, [], target=candidate_target)
			if (requires_target_runtime(business, candidate_target)
					and bound['checks']['target-runtime']['status'] == 'not-applicable'):
				raise ValueError(f'Unqualified candidate for {candidate_target}: {business} target-runtime cannot be not-applicable')
			if bound['status'] != 'passed':
				raise ValueError(f'Unqualified candidate for {candidate_target}: {business} qualification status is {bound["status"]}')
	if partial and (not selected or not partial.issubset(selected)):
		raise ValueError('Partial businesses must belong to the release selection')
	manifest = verify_release(root, args.repo_root.resolve() if args.check_source else None,
							  businesses=set(selected) if selected else None, partial_businesses=partial,
							  jobs=args.jobs)
	print(f"Release verified: {len(manifest['artifacts'])} files, {manifest['platform']}-{manifest['architecture']}, build {manifest['buildId']}")

if __name__ == "__main__":
	main()
