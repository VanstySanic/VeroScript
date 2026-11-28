# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Synchronize the language selectors in the editable documentation."""
import os
import re
import shutil
import tempfile
from pathlib import Path
from urllib.parse import unquote

import veroscript_docs as docs
from veroscript_paths import module_root


_SECTIONS = {'User', 'Developer', 'Overview', 'Tutorials', 'Standards', 'Releases'}
_SEPARATOR = ' · '
_FOOTER = '<!-- docs-navigation -->'
_SELECTOR = '<!-- locale-navigation -->'
_ITEM = re.compile(r'(.*?)(?:\[([^\[\]]+)\]\(([^()\s]+)\)|\*\*([^*]+)\*\*)$')


def _page_family(path, locales):
	for index, part in enumerate(path.parts[:-1]):
		if part in _SECTIONS and path.parts[index + 1] in locales:
			return (path.parts[:index + 1], path.parts[index + 2:]), path.parts[index + 1]
	return None


def _language_switch(line, source, by_page, records, captions, language_labels, *, explicit=False):
	segments = line.split(_SEPARATOR)
	if len(segments) < 2:
		return None
	matches = list(map(_ITEM.fullmatch, segments))
	families = {}
	for index, match in enumerate(matches):
		if not match or not match[3]:
			continue
		parts = docs.url_parts(match[3])
		if parts.scheme or parts.netloc or parts.query or parts.fragment or not parts.path:
			continue
		target = Path(os.path.normpath(source.parent / unquote(parts.path)))
		if target in by_page:
			family = by_page[target]
			families.setdefault(family['en-US'], (family, {}))[1][index] = target

	for family, indexes in families.values():
		active = next((tag for tag, path in family.items() if path == source), None)
		selected = [index for index, match in enumerate(matches) if match and match[4]] if active else []
		matched_captions = sum(matches[index][2] in captions for index in indexes)
		if len(set(indexes.values())) + bool(selected) < 2:
			continue
		if not explicit and matched_captions + bool(selected) < 2:
			continue
		run = sorted([*indexes, *selected])
		if run != list(range(run[0], run[-1] + 1)) or (explicit and len(run) != len(segments)):
			continue
		if any(matches[index][1] for index in run[1:]):
			continue
		tag_labels = all(matches[index][2] in records for index in indexes)
		prefix = matches[run[0]][1]
		if not explicit and prefix and prefix not in language_labels:
			continue
		if active and prefix in language_labels:
			prefix = records[active]['documentation']['language'] + ': '
		choices = []
		for tag, entry in records.items():
			label = tag if tag_labels else entry['name']
			if selected and tag == active:
				choices.append(f'**{label}**')
			else:
				target = docs.relative_url(source, family[tag])
				choices.append(f'[{label}]({target})')
		updated = [*segments[:run[0]], prefix + _SEPARATOR.join(choices), *segments[run[-1] + 1:]]
		return _SEPARATOR.join(updated)
	return None


def _language_switches(text, source, by_page, records, captions, language_labels):
	if _FOOTER not in text and _SELECTOR not in text:
		return text
	masked = docs.prose_mask(text, keep_comments=(_FOOTER, _SELECTOR)).split('\n')
	lines = text.split('\n')
	last_visible = next((index for index in range(len(masked) - 1, -1, -1) if masked[index].strip()), None)
	footer = False
	pending = False
	for index, (line, visible) in enumerate(zip(lines, masked)):
		visible = visible.rstrip('\r')
		if not line.strip():
			continue
		if pending or (footer and index == last_visible and _SEPARATOR in visible):
			updated = None
			if _SEPARATOR in visible:
				updated = _language_switch(line.removesuffix('\r'), source, by_page, records, captions,
											language_labels, explicit=pending)
			if pending and updated is None:
				raise ValueError(f'Invalid marked language selector in {source}:{index + 1}')
			if updated is not None:
				lines[index] = updated + ('\r' if line.endswith('\r') else '')
			pending = False
		elif visible == _SELECTOR:
			pending = True
		elif visible == _FOOTER:
			footer = True
	if pending:
		raise ValueError(f'Missing row after language selector marker: {source}')
	return '\n'.join(lines)


def _table(text, source, records, columns):
	header = '| Language | ' + ' | '.join(label for label, _, _ in columns) + ' |'
	separator = '| ' + ' | '.join('---' for _ in range(len(columns) + 1)) + ' |'
	pattern = re.compile(r'(?m)^' + re.escape(header) + r'(\r?\n)' + re.escape(separator) +
						 r'\r?\n(?:^\| [^\r\n]+\r?\n)+')
	match = pattern.search(docs.prose_mask(text, inline=False))
	if not match:
		return text
	rows = []
	for tag, entry in records.items():
		cells = [tag]
		for _, section, label in columns:
			route = f'{section}/{tag}/index.md'
			if not (source.parent / route).is_file():
				raise ValueError(f'Missing {tag} documentation entry: {source.parent / route}')
			caption = entry['documentation'][label] if label else tag
			cells.append(f'[{caption}]({route})')
		rows.append('| ' + ' | '.join(cells) + ' |')
	ending = match[1]
	return text[:match.start()] + ending.join([header, separator, *rows, '']) + text[match.end():]


def _directory_index(text, source, records, entrypoint):
	pattern = re.compile(r'(?m)(?:^- \[[^\r\n\]]+\]\([a-zA-Z0-9-]+/' + re.escape(entrypoint) + r'\)(\r?\n))+')
	masked = docs.prose_mask(text, inline=False)
	match = next((block for block in pattern.finditer(text)
				  if masked[block.start():block.end()].count('](') == block[0].count('](')), None)
	if not match:
		return text
	rows = []
	for tag, entry in records.items():
		route = f'{tag}/{entrypoint}'
		if not (source.parent / route).is_file():
			raise ValueError(f'Missing {tag} documentation entry: {source.parent / route}')
		rows.append(f"- [{entry['name']}]({route})")
	ending = match[1]
	return text[:match.start()] + ending.join([*rows, '']) + text[match.end():]


def navigation_updates(repo, settings, user, developer, manifests):
	"""Prepare updates in memory so an incomplete locale cannot partially rewrite navigation."""
	records = settings['localeRegistry']
	module = module_root(repo)
	docs_root = module / 'Resources/Docs'
	pages = {*user, *developer}
	locales = list(records)
	if (docs_root / 'Overview').exists() or settings.get('overviewRoot'):
		_, overview = docs.overview_bundle(repo, locales)
		pages.update(path for path in overview if path.suffix == '.md')
	for folder, entrypoint in (('Tutorials', 'index.md'), ('Standards', 'README.md')):
		if route := settings.get(folder.lower() + 'Root'):
			_, localized = docs.localized_bundle(repo, route, folder, locales, entrypoint)
			pages.update(path for path in localized if path.suffix == '.md')
	pages.update(source for source, _ in docs.release_note_sources(repo, list(records), manifests)
				 if source.suffix == '.md')
	groups = {}
	for source in pages:
		info = _page_family(source.relative_to(repo), records)
		if info:
			key, tag = info
			groups.setdefault(key, {})[tag] = source
	readme_root = docs_root / 'Repository'
	if readme_root.is_dir():
		readmes = {tag: module / 'README.md' if tag == 'en-US' else readme_root / f'README.{tag}.md'
				   for tag in records}
		for source in readmes.values():
			if not source.is_file():
				raise ValueError(f'Missing localized repository README: {source}')
		pages.update(readmes.values())
		groups[('repository',)] = readmes
	by_page = {source: family for family in groups.values() if family.keys() == records.keys()
			   for source in family.values()}

	user_columns = [('User', 'User', 'userGuide'), ('Developer', 'Developer', 'developerGuide')]
	tables = {p.parent / 'README.md': user_columns if definition.get('developer') else user_columns[:1]
			  for p, definition in manifests}
	tables[docs_root / 'README.md'] = [('Overview', 'Overview', None), *user_columns,
									  ('Release notes', 'Releases', 'releaseNotes')]
	directory_indexes = {docs_root / 'Standards/README.md': 'README.md', docs_root / 'Tutorials/README.md': 'index.md'}
	pages.update(path for path in docs.documentation_entrypoints(repo, settings)
				 if path.is_relative_to(module) and path.suffix == '.md')
	pages.update(path for path in (*tables, *directory_indexes) if path.is_file())

	captions = set(records) | {item['name'] for item in records.values()}
	language_labels = {item['documentation']['language'] + ': ' for item in records.values()}
	updates = {}
	for source in sorted(pages):
		docs.reject_linked_ancestors(source, repo)
		raw = source.read_bytes()
		text = raw.decode('utf-8')
		updated = text
		if source in tables:
			updated = _table(updated, source, records, tables[source])
		if source in directory_indexes:
			updated = _directory_index(updated, source, records, directory_indexes[source])
		updated = _language_switches(updated, source, by_page, records, captions, language_labels)
		if updated != text:
			updates[source] = (raw, updated.encode('utf-8'))
	return updates


def check_navigation(repo, settings, user, developer, manifests):
	updates = navigation_updates(repo, settings, user, developer, manifests)
	if updates:
		example = next(iter(updates)).relative_to(repo)
		raise ValueError(f'Outdated language navigation in {len(updates)} files, including {example}; run sync-navigation')


def sync_navigation(repo):
	settings, user, developer, manifests = docs.catalog(repo)
	updates = navigation_updates(repo, settings, user, developer, manifests)
	for path, (before, _) in updates.items():
		if path.read_bytes() != before:
			raise ValueError(f'Documentation changed during navigation synchronization: {path}')
	for path, (before, updated) in updates.items():
		with tempfile.TemporaryDirectory(dir=path.parent) as directory:
			staged = Path(directory) / path.name
			staged.write_bytes(updated)
			shutil.copymode(path, staged)
			if path.read_bytes() != before:
				raise ValueError(f'Documentation changed during navigation synchronization: {path}')
			staged.replace(path)
	return len(updates)
