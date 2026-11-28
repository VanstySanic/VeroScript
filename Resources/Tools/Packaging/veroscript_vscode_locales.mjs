// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import { watch } from 'node:fs';
import { lstat, mkdir, mkdtemp, readFile, readdir, rename, rm, rmdir, writeFile } from 'node:fs/promises';
import { basename, dirname, join } from 'node:path';

const registryFile = 'Resources/locales.json';
const displayLocalesFile = 'Resources/Tools/Packaging/VSCodeDisplayLocales.json';
const sourceDirectory = 'Resources/Localization';
const catalogNames = ['manifest.json', 'messages.json'];
const catalogEncoding = new TextDecoder('utf-8', { fatal: true, ignoreBOM: true });
export const vscodeLocalizationDirectory = 'dist/l10n';

function canonicalTag(tag) {
	if (typeof tag !== 'string' || !/^[a-z]{2,8}(?:-[a-zA-Z0-9]{1,8})+$/.test(tag)) {
		return false;
	}
	return tag.split('-').slice(1).every(part => {
		if (/^[a-zA-Z]{2}$/.test(part)) {
			return part === part.toUpperCase();
		}
		if (/^[a-zA-Z]{4}$/.test(part)) {
			return part === part[0].toUpperCase() + part.slice(1).toLowerCase();
		}
		return part === part.toLowerCase();
	});
}

export async function readVscodeLocales(repositoryRoot) {
	const registry = JSON.parse(await readFile(join(repositoryRoot, registryFile), 'utf8'));
	if (registry?.schemaVersion !== 1 || !Array.isArray(registry.locales) || registry.locales[0]?.tag !== 'en-US') {
		throw new Error('Invalid official locale registry');
	}
	// Display IDs from https://code.visualstudio.com/docs/configure/locales#_available-locales.
	const codes = JSON.parse(await readFile(join(repositoryRoot, displayLocalesFile), 'utf8'));
	if (!Array.isArray(codes) || !codes.includes('en') || new Set(codes).size !== codes.length
		|| codes.some(code => typeof code !== 'string' || !/^[a-z0-9]+(?:-[a-z0-9]+)*$/.test(code))) {
		throw new Error(`Invalid VS Code display locale list: ${displayLocalesFile}`);
	}
	const supported = new Set(codes);
	const locales = new Map();
	const selected = new Map();
	for (const entry of registry.locales) {
		const tag = entry?.tag;
		if (!canonicalTag(tag) || locales.has(tag) || Object.keys(entry).sort().join() !== 'documentation,name,tag') {
			throw new Error(`Invalid or duplicate registered locale: ${tag}`);
		}
		const lowered = tag.toLowerCase();
		const display = supported.has(lowered) ? lowered : lowered.split('-')[0];
		if (!supported.has(display)) {
			throw new Error(`No VS Code display locale for ${tag} in ${displayLocalesFile}`);
		}
		if (selected.has(display)) {
			throw new Error(`VS Code locale conflict for ${display}: ${selected.get(display)} and ${tag}`);
		}
		selected.set(display, tag);
		locales.set(tag, tag === 'en-US' ? '' : display);
	}
	return locales;
}

async function requireDirectory(directory) {
	if (!(await lstat(directory)).isDirectory()) {
		throw new Error(`Expected an unlinked localization directory: ${directory}`);
	}
}

async function catalog(file) {
	const data = await readFile(file);
	let messages;
	try {
		messages = JSON.parse(catalogEncoding.decode(data));
	}
	catch (error)
	{
		throw new Error(`Invalid VS Code translation catalog: ${file}`, { cause: error });
	}
	if (!messages || typeof messages !== 'object' || Array.isArray(messages)
		|| !Object.keys(messages).length
		|| Object.values(messages).some(value => typeof value !== 'string' || !value.trim())) {
		throw new Error(`Invalid VS Code translation catalog: ${file}`);
	}
	return { data, messages };
}

function validateTranslation(english, translated, type, tag) {
	const keys = Object.keys(english);
	const placeholders = value => [...value.matchAll(/\{\d+\}/g)].map(match => match[0]).sort().join();
	if (keys.length !== Object.keys(translated).length || keys.some(key => !Object.hasOwn(translated, key)
		|| placeholders(type === 'message' ? key : english[key]) !== placeholders(translated[key]))) {
		throw new Error(`VS Code ${type} keys or placeholders differ: ${tag}`);
	}
}

export async function writeVscodeLocalization(repositoryRoot, moduleRoot, destination, messageReferences) {
	const locales = await readVscodeLocales(repositoryRoot);
	const source = join(moduleRoot, sourceDirectory);
	await requireDirectory(join(moduleRoot, 'Resources'));
	await requireDirectory(source);
	const cultures = await readdir(source, { withFileTypes: true });
	if (cultures.length !== locales.size || cultures.some(entry => !entry.isDirectory() || !locales.has(entry.name))) {
		throw new Error(`VS Code source directories differ from the official locale registry: ${source}`);
	}
	const manifests = new Map();
	const bundles = new Map();
	let englishManifest;
	let englishMessages;
	for (const [tag, suffix] of locales) {
		const folder = join(source, tag);
		const entries = await readdir(folder, { withFileTypes: true });
		if (entries.length !== catalogNames.length || entries.some(entry => !entry.isFile() || !catalogNames.includes(entry.name))) {
			throw new Error(`Expected manifest.json and messages.json in ${folder}`);
		}
		const [manifest, bundle] = await Promise.all(catalogNames.map(file => catalog(join(folder, file))));
		if (tag === 'en-US') {
			englishManifest = manifest.messages;
			englishMessages = bundle.messages;
		}
		validateTranslation(englishManifest, manifest.messages, 'manifest', tag);
		validateTranslation(englishMessages, bundle.messages, 'message', tag);
		const part = suffix ? '.' + suffix : '';
		manifests.set(`package.nls${part}.json`, manifest.data);
		bundles.set(`bundle.l10n${part}.json`, bundle.data);
	}
	const packagePath = join(moduleRoot, 'package.json');
	const packageText = await readFile(packagePath, 'utf8');
	if (JSON.parse(packageText).l10n !== './' + vscodeLocalizationDirectory) {
		throw new Error(`VS Code package must declare its generated localization directory: ${packagePath}`);
	}
	for (const [, key] of packageText.matchAll(/%([\w.-]+)%/g)) {
		if (!Object.hasOwn(englishManifest, key)) {
			throw new Error(`Missing manifest translation: ${key}`);
		}
	}
	if (messageReferences) {
		const privateRoot = join(moduleRoot, 'Private');
		for (const file of (await readdir(privateRoot)).filter(file => file.endsWith('.ts'))) {
			const text = await readFile(join(privateRoot, file), 'utf8');
			for (const [, key] of text.matchAll(messageReferences)) {
				if (!Object.hasOwn(englishMessages, key)) {
					throw new Error(`Missing message translation: ${key}`);
				}
			}
		}
	}

	const bundleRoot = join(destination, vscodeLocalizationDirectory);
	for (const directory of [destination, join(destination, 'dist'), bundleRoot]) {
		await mkdir(directory, { recursive: true });
		await requireDirectory(directory);
	}
	const outputs = [[destination, /^package\.nls(?:\.[^.]+)?\.json$/i, manifests],
		[bundleRoot, /^bundle\.l10n(?:\.[^.]+)?\.json$/i, bundles]];
	const stale = [];
	for (const [directory, pattern, files] of outputs) {
		for (const entry of await readdir(directory, { withFileTypes: true })) {
			if (!pattern.test(entry.name)) {
				continue;
			}
			const file = join(directory, entry.name);
			if (!entry.isFile()) {
				throw new Error(`Expected an unlinked generated localization file: ${file}`);
			}
			if (!files.has(entry.name)) {
				stale.push(file);
			}
		}
	}
	const staged = [];
	try {
		// Stage every catalog before replacing any outputs. Renaming keeps existing
		// hard links untouched and never exposes a partially written catalog.
		for (const [directory, , files] of outputs) {
			const temporary = await mkdtemp(join(directory, '.l10n-'));
			staged.push({ directory, temporary, files });
			for (const [name, data] of files) {
				await writeFile(join(temporary, name), data, { flag: 'wx' });
			}
		}
		// Remove case-only aliases before installing their canonical names.
		for (const file of stale) {
			await rm(file, { force: true });
		}
		for (const { directory, temporary, files } of staged) {
			for (const name of files.keys()) {
				await rename(join(temporary, name), join(directory, name));
			}
		}
	}
	finally
	{
		for (const { temporary, files } of staged) {
			for (const name of files.keys()) {
				await rm(join(temporary, name), { force: true });
			}
			await rmdir(temporary);
		}
	}
}

export function watchVscodeLocalization(repositoryRoot, moduleRoot, rebuild) {
	const watchers = [watch(join(moduleRoot, sourceDirectory), { recursive: true }, rebuild)];
	for (const input of [registryFile, displayLocalesFile]) {
		const file = join(repositoryRoot, input);
		watchers.push(watch(dirname(file), (_, name) => {
			if (!name || name === basename(file)) {
				rebuild();
			}
		}));
	}
	return watchers;
}
