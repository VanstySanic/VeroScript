# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Read the project's official language roster for build and validation tools."""
import json
import re

from veroscript_paths import linked_path, module_root


REGISTRY = 'Resources/locales.json'
LOCALIZATION_CMAKE = 'Resources/Tools/CMake/VeroScriptLocalization.cmake'
DOCUMENTATION_LABELS = {
	'source', 'developerTitle', 'language', 'overview', 'standards',
	'userGuide', 'developerGuide', 'releaseNotes',
}


def _unique_fields(pairs):
	result = {}
	for key, value in pairs:
		if key in result:
			raise ValueError(f'Duplicate locale registry field: {key}')
		result[key] = value
	return result


def _canonical_tag(tag):
	if not isinstance(tag, str) or not re.fullmatch(r'[a-z]{2,8}(?:-[a-zA-Z0-9]{1,8})+', tag):
		return False
	for part in tag.split('-')[1:]:
		if part.isalpha() and len(part) == 4:
			canonical = part.title()
		elif part.isalpha() and len(part) == 2:
			canonical = part.upper()
		else:
			canonical = part.lower()
		if part != canonical:
			return False
	return True


def _label(value):
	return (isinstance(value, str) and bool(value) and value.strip() == value and value.isprintable()
			and ' · ' not in value and not any(character in value for character in '\\[]|<>`*'))


def load_locale_registry(repo=None):
	"""Return records in the canonical publication order, indexed by locale tag."""
	return read_locale_registry(module_root(repo) / REGISTRY)


def read_locale_registry(path):
	if linked_path(path) or linked_path(path.parent):
		raise ValueError(f'Linked locale registry: {path}')
	return parse_locale_registry(path.read_bytes(), path)


def read_archived_locale_registry(archive, source, names):
	"""Read a source archive's registry, if its localization build uses one."""
	registry = f'{source}/{REGISTRY}'
	reader = f'{source}/Resources/Tools/Packaging/veroscript_locale_registry.py'
	inputs = {registry, reader}
	missing = inputs - names
	if missing == inputs:
		script = f'{source}/{LOCALIZATION_CMAKE}'
		with archive.extractfile(script) as stream:
			if REGISTRY.encode('ascii') not in stream.read():
				return None
	if missing:
		raise ValueError('Python source distribution is missing the official locale registry inputs: '
						 + ', '.join(sorted(missing)))
	with archive.extractfile(registry) as stream:
		return parse_locale_registry(stream.read(), registry)


def parse_locale_registry(data, source):
	data = json.loads(data.decode('utf-8'), object_pairs_hook=_unique_fields)
	if (not isinstance(data, dict) or set(data) != {'schemaVersion', 'locales'}
			or type(data['schemaVersion']) is not int or data['schemaVersion'] != 1
			or not isinstance(data['locales'], list)):
		raise ValueError(f'Invalid locale registry format: {source}')
	result = {}
	for entry in data['locales']:
		if not isinstance(entry, dict) or set(entry) != {'tag', 'name', 'documentation'}:
			raise ValueError(f'Invalid locale registry entry: {entry!r}')
		tag = entry['tag']
		labels = entry['documentation']
		if not _canonical_tag(tag) or tag in result:
			raise ValueError(f'Invalid or duplicate registered locale tag: {tag!r}')
		if (not _label(entry['name']) or not isinstance(labels, dict)
				or set(labels) != DOCUMENTATION_LABELS or not all(_label(value) for value in labels.values())):
			raise ValueError(f'Invalid documentation labels for registered locale: {tag}')
		result[tag] = entry
	if next(iter(result), None) != 'en-US':
		raise ValueError('The locale registry must begin with the en-US translation baseline')
	return result


def _require_owned_catalog(repo, path):
	for entry in (path, *path.parents):
		if entry == repo:
			break
		if linked_path(entry):
			raise ValueError(f'Linked localization source: {entry}')


def official_catalog_files(repo, modules):
	"""Collect the complete native JSON inventories for the chosen owners."""
	repo = module_root(repo)
	records = read_locale_registry(repo / REGISTRY)
	result = {}
	portable_names = set()
	for module in modules:
		root = repo / module / 'Resources/Localization'
		_require_owned_catalog(repo, root)
		files = {path.relative_to(root).as_posix(): path for path in root.rglob('*.json')}
		baseline = {name.removeprefix('en-US/') for name in files if name.startswith('en-US/')}
		if not baseline:
			raise ValueError(f'Missing localization baseline: {root / "en-US"}')
		expected = {f'{tag}/{name}' for tag in records for name in baseline}
		if files.keys() != expected:
			missing = sorted(expected - files.keys())
			extra = sorted(files.keys() - expected)
			raise ValueError(f'Official locale catalog mismatch in {root}: missing={missing}, unexpected={extra}')
		for name, path in sorted(files.items()):
			_require_owned_catalog(repo, path)
			key = name.casefold()
			if key in portable_names:
				raise ValueError(f'Conflicting localization file: {name}')
			portable_names.add(key)
			result[name] = path.read_bytes()
	return result
