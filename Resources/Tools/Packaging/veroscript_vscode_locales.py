# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Map registered project locales to the VS Code distribution layout."""
import json
import re

from veroscript_locale_registry import REGISTRY, read_locale_registry


DISPLAY_LOCALES = 'Resources/Tools/Packaging/VSCodeDisplayLocales.json'
L10N_DIRECTORY = 'dist/l10n'


def vscode_locales(module):
	# IDs from https://code.visualstudio.com/docs/configure/locales#_available-locales.
	records = read_locale_registry(module / REGISTRY)
	path = module / DISPLAY_LOCALES
	codes = json.loads(path.read_text(encoding='utf-8'))
	if (not isinstance(codes, list) or any(not isinstance(code, str)
			or not re.fullmatch(r'[a-z0-9]+(?:-[a-z0-9]+)*', code) for code in codes)
			or len(set(codes)) != len(codes) or 'en' not in codes):
		raise ValueError(f'Invalid VS Code display locale list: {path}')
	supported = set(codes)
	selected, suffixes = {}, {}
	for tag in records:
		lowered = tag.lower()
		display = lowered if lowered in supported else lowered.split('-')[0]
		if display not in supported:
			raise ValueError(f'No VS Code display locale for {tag} in {DISPLAY_LOCALES}')
		if display in selected:
			raise ValueError(f'VS Code locale conflict for {display}: {selected[display]} and {tag}')
		selected[display] = tag
		suffixes[tag] = '' if tag == 'en-US' else display
	return suffixes


def _catalog(entries, name):
	try:
		messages = json.loads(entries[name][0].decode('utf-8'))
	except (UnicodeError, ValueError) as error:
		raise ValueError(f'Invalid VS Code translation catalog: {name}') from error
	if (not isinstance(messages, dict) or not messages
			or any(not isinstance(value, str) or not value.strip() for value in messages.values())):
		raise ValueError(f'Invalid VS Code translation catalog: {name}')
	return messages


def verify_vscode_localization(entries, package, module=None, source=None):
	"""Audit generated VS Code catalogs, including in a standalone distribution."""
	bundle_root = f'extension/{L10N_DIRECTORY}'
	bundles = {name for name in entries if name.casefold() == bundle_root
			   or name.casefold().startswith(bundle_root + '/')}
	if package.get('l10n') != './' + L10N_DIRECTORY:
		if source is not None or bundles:
			raise ValueError('VS Code package does not declare its generated localization directory')
		return

	if any(name.casefold().startswith('extension/resources/localization/') for name in entries):
		raise ValueError('VS Code archive includes authored localization catalogs')
	manifest_prefix = 'extension/package.nls'
	bundle_prefix = f'{bundle_root}/bundle.l10n'
	default_manifest = manifest_prefix + '.json'
	default_bundle = bundle_prefix + '.json'
	manifests = {name for name in entries if name.casefold().startswith(manifest_prefix + '.')}
	for default in (default_manifest, default_bundle):
		if default not in entries:
			raise ValueError(f'Missing default VS Code localization catalog: {default}')

	expected_bundles = set()
	for name in sorted(manifests):
		match = re.fullmatch(r'extension/package\.nls(\.[a-z0-9]+(?:-[a-z0-9]+)*)?\.json', name)
		if not match:
			raise ValueError(f'Invalid VS Code manifest localization filename: {name}')
		expected_bundles.add(f'{bundle_prefix}{match[1] or ""}.json')
	if bundles != expected_bundles:
		raise ValueError('VS Code manifest language inventory does not match the runtime bundles')

	if source is not None:
		locales = vscode_locales(module)
		suffixes = {'.' + display if display else '': tag for tag, display in locales.items()}
		for prefix, shipped, filename in ((manifest_prefix, manifests, 'manifest.json'),
										  (bundle_prefix, bundles, 'messages.json')):
			expected = {f'{prefix}{suffix}.json': source / 'Resources/Localization' / tag / filename
						for suffix, tag in suffixes.items()}
			if shipped != expected.keys():
				raise ValueError('VS Code localization language inventory differs from the official locale registry')
			for name, catalog in expected.items():
				if entries[name][0] != catalog.read_bytes():
					raise ValueError(f'Stale VS Code resource: {catalog}')

	placeholders = re.compile(r'\{[0-9]+\}')
	english_manifest = _catalog(entries, default_manifest)
	package_text = entries['extension/package.json'][0].decode('utf-8')
	for key in re.findall(r'%([\w.-]+)%', package_text, re.ASCII):
		if key not in english_manifest:
			raise ValueError(f'Missing VS Code manifest translation: {key}')
	for default, names, baseline in ((default_manifest, manifests, english_manifest),
									 (default_bundle, bundles, _catalog(entries, default_bundle))):
		for name in sorted(names):
			catalog = baseline if name == default else _catalog(entries, name)
			if catalog.keys() != baseline.keys() or any(
					sorted(placeholders.findall(baseline[key] if default == default_manifest else key))
					!= sorted(placeholders.findall(value)) for key, value in catalog.items()):
				raise ValueError(f'VS Code translation keys or placeholders differ: {name}')
