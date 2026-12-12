#!/usr/bin/env python3
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Stage and publish the verified desktop language ecosystem downloads."""

import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import shutil
import tempfile

from veroscript_business_release import load_versions, publish_businesses
from veroscript_language_distributions import (language_artifact, language_source,
	language_support, typescript_target_downloads, verify_bound_interop, verify_language_artifact, verify_language_inventory)
from veroscript_docs import publish_docs
from veroscript_paths import repository_root
from veroscript_products import LANGUAGE_DISTRIBUTIONS, NATIVE_TARGETS
from veroscript_qualification import bind_qualification
from veroscript_release import (digest, host_target, portable_asset_bytes, release_asset_files,
	safe_output, scratch_directory, verify_release, write_manifest)


def stage_languages(repo, output, collection, artifacts, target, config, qualifications, *, refresh_resources=False):
	businesses = defaultdict(list)
	seen = set()
	versions = config['businesses']
	for artifact in sorted(artifacts, key=lambda item: item.name):
		business = language_artifact(artifact.name)
		if business is None or artifact.name.casefold() in seen or not artifact.is_file() or artifact.is_symlink():
			raise ValueError(f'Unknown, duplicate or linked language download: {artifact}')
		seen.add(artifact.name.casefold())
		verify_language_artifact(artifact, business, versions[business], repo=repo)
		verify_bound_interop(artifact, business, versions[business], collection)
		businesses[business].append(artifact)
	if set(businesses) != set(LANGUAGE_DISTRIBUTIONS):
		raise ValueError('Provide release downloads for all registered desktop language distributions')
	selected = (*LANGUAGE_DISTRIBUTIONS, 'Resources') if refresh_resources else LANGUAGE_DISTRIBUTIONS
	if set(qualifications) - set(selected):
		raise ValueError('Qualification does not belong to the language downloads')
	for business, files in businesses.items():
		verify_language_inventory(business, versions[business], (file.name for file in files))
		if business == 'Java':
			from veroscript_language_distributions import verify_java_bundle
			verify_java_bundle(files, versions[business])
		if not any(target in language_support(file.name, business, versions[business]) for file in files):
			raise ValueError(f'{business} does not support the publishing desktop target {target}')
	typescript = bind_qualification(qualifications.get('TypeScript'), ())
	if typescript is not None:
		status = typescript['checks']['target-runtime']['status']
		if status == 'not-applicable':
			raise ValueError('TypeScript target runtime acceptance is applicable to desktop targets')
		if status == 'passed':
			for business, names in typescript_target_downloads(versions['TypeScript'], target).items():
				if not set(names).issubset(file.name for file in businesses[business]):
					raise ValueError(f'TypeScript runtime acceptance for {target} requires {", ".join(names)}')

	output = safe_output(repo, output, component=True)
	if output.exists():
		raise FileExistsError(output)
	with tempfile.TemporaryDirectory(prefix='veroscript-language-distributions-', dir=scratch_directory(repo)) as temporary:
		stage = Path(temporary) / 'candidate'
		identities = []
		for business, files in businesses.items():
			for file in files:
				source = language_source(business, file.name)
				destination = stage / source
				destination.parent.mkdir(parents=True, exist_ok=True)
				shutil.copy2(file, destination)
				identities.append((source, digest(destination)))
		if refresh_resources:
			mappings = {}
			for relative, source in release_asset_files(repo):
				destination = stage / relative
				destination.parent.mkdir(parents=True, exist_ok=True)
				destination.write_bytes(portable_asset_bytes(source, document_mappings=mappings))
			publish_docs(repo, stage / 'Resources/Docs', 'User')
		build_id = hashlib.sha256(json.dumps(sorted(identities)).encode('utf-8')).hexdigest()
		write_manifest(stage, config['nativeVersion'], target, build_id,
			business_versions={business: versions[business] for business in selected},
			native_version=config['nativeVersion'])
		file = stage / 'release-manifest.json'
		manifest = json.loads(file.read_bytes())
		manifest.update(selectedBusinesses=list(selected), businessQualifications=qualifications)
		file.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
		verify_release(stage, repo)
		output.parent.mkdir(parents=True, exist_ok=True)
		shutil.copytree(stage, output)
	return output


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--repo-root', type=Path, default=repository_root())
	parser.add_argument('--release-directory', type=Path, required=True,
		help='Existing collection containing the matching Interop packages')
	parser.add_argument('--candidate', type=Path, required=True, help='New candidate directory under .tmp or dist')
	parser.add_argument('--artifact', type=Path, action='append', required=True, help='A real package or SDK archive')
	parser.add_argument('--versions-file', type=Path)
	parser.add_argument('--qualification', type=Path, help='JSON keyed by language business with qualification checks')
	parser.add_argument('--target', choices=NATIVE_TARGETS, default=host_target())
	parser.add_argument('--refresh-local-resources', action='store_true',
		help='Include current localized release documentation when replacing the local Resources inventory')
	parser.add_argument('--publish', action='store_true', help='Publish the verified candidate into the local collection')
	args = parser.parse_args()
	repo = args.repo_root.resolve()
	collection = args.release_directory.resolve(strict=True)
	config = load_versions(repo, args.versions_file)
	qualifications = json.loads(args.qualification.read_bytes()) if args.qualification else {}
	output = stage_languages(repo, args.candidate, collection, args.artifact, args.target, config, qualifications,
		refresh_resources=args.refresh_local_resources)
	if args.publish:
		consumers = tuple(target for target in NATIVE_TARGETS if target != args.target
			and (collection / 'indexes' / f'{target}.json').is_file())
		publish_businesses(repo, output, collection, shared_consumers=consumers,
			rebuild_local_resources=args.refresh_local_resources)
	print(output)


if __name__ == '__main__':
	main()
