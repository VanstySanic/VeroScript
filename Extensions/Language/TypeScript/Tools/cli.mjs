#!/usr/bin/env node
// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import { lstatSync, mkdtempSync, readFileSync, renameSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { parseArgs } from 'node:util';

import { inspectDeclarations, prepareProject } from '../VeroScriptTypeScriptFrontend/index.mjs';
import { transpileProject } from '../VeroScriptTypeScriptTranspiler/index.mjs';
import { generateHostBindings, generateScriptBindings } from '../VeroScriptTypeScriptBindGen/index.mjs';
import { emitTypeScript } from '../VeroScriptTypeScriptAot/index.mjs';

const manifest = JSON.parse(readFileSync(new URL('../package.json', import.meta.url), 'utf8'));
const commands = {
	frontend: { 'project-root': { type: 'string' }, tsconfig: { type: 'string' }, declarations: { type: 'boolean' } },
	transpile: { 'project-root': { type: 'string' }, tsconfig: { type: 'string' }, 'output-dir': { type: 'string' }, 'module-name': { type: 'string' } },
	'bind-host': { 'project-root': { type: 'string' }, tsconfig: { type: 'string' }, 'output-dir': { type: 'string' },
		'module-specifier': { type: 'string' }, namespace: { type: 'string' } },
	'bind-script': { output: { type: 'string' }, function: { type: 'string', multiple: true },
		'class-spec': { type: 'string' }, 'no-functions': { type: 'boolean' } },
	aot: { output: { type: 'string' }, generator: { type: 'string' } }
};
const usage = [
	'vs-typescript frontend <entry.ts> [--project-root <path>] [--tsconfig <path>] [--declarations]',
	'vs-typescript transpile <entry.ts> --output-dir <new-path> [--project-root <path>] [--tsconfig <path>] [--module-name <name>]',
	'vs-typescript bind-host <entry.ts> --module-specifier <specifier> --output-dir <new-path> [--tsconfig <path>]',
	'vs-typescript bind-script <reflection.json> [--function <name> | --no-functions] [--class-spec <json>] [--output <new-file>]',
	'vs-typescript aot <script.vs> --generator <exe> [--output <new-file>]'
].join('\n');

function textOutput(output, text) {
	if (output)
	{
		writeFileSync(output, text, { encoding: 'utf8', flag: 'wx' });
	}
	else
	{
		process.stdout.write(text);
	}
}

function writeBundle(requested, files) {
	if (!requested)
	{
		throw new TypeError('--output-dir is required');
	}
	const output = resolve(requested);
	// Prepare in a sibling directory so the final rename stays on the same volume.
	const staged = mkdtempSync(join(dirname(output), '.vs-typescript-'));
	try {
		for (const [name, text] of files)
		{
			writeFileSync(join(staged, name), text, { encoding: 'utf8', flag: 'wx' });
		}
		if (lstatSync(output, { throwIfNoEntry: false }))
		{
			throw new Error('Output already exists: ' + output);
		}
		renameSync(staged, output);
	}
	catch (error)
	{
		rmSync(staged, { recursive: true, force: true });
		throw error;
	}
}

function main(args) {
	const [command, ...rest] = args;
	if (command === '--version' && rest.length === 0) return console.log(manifest.version);
	if (!command || command === '--help') return console.log(usage);
	if (!Object.hasOwn(commands, command))
	{
		throw new TypeError('Unknown command: ' + command);
	}
	const { values, positionals } = parseArgs({ args: rest, options: commands[command], allowPositionals: true });
	if (positionals.length !== 1)
	{
		throw new TypeError('Expected one input path');
	}
	const [input] = positionals;
	const projectRoot = values['project-root'];
	const projectOptions = { projectRoot, tsconfig: values.tsconfig };
	switch (command) {
	case 'frontend': {
		if (values.declarations) {
			console.log(JSON.stringify(inspectDeclarations(input, projectOptions)));
			break;
		}
		const result = prepareProject(input, projectOptions);
		console.log(JSON.stringify({ entry: result.source.fileName, modules: [...result.modules.keys()].map(file => file.fileName) }));
		break;
	}
	case 'transpile': {
		const { entry, modules, exports, classes } = transpileProject(input, { ...projectOptions, moduleName: values['module-name'] });
		writeBundle(values['output-dir'], [
			...modules.map(module => [module.fileName, module.code]),
			['typescript.manifest.json', JSON.stringify({
				version: manifest.version, entry, exports, classes,
				modules: modules.map(({ fileName, mappings }) => ({ fileName, mappings }))
			}, null, 2) + '\n']
		]);
		break;
	}
	case 'bind-host': {
		const { code, catalog } = generateHostBindings(input, {
			...projectOptions, moduleSpecifier: values['module-specifier'], namespace: values.namespace
		});
		writeBundle(values['output-dir'], [
			['bindings.mts', code], ['bindings.json', JSON.stringify(catalog, null, 2) + '\n']
		]);
		break;
	}
	case 'bind-script': {
		if (values.function && values['no-functions'])
		{
			throw new TypeError('Choose --function or --no-functions');
		}
		const classes = values['class-spec'] && JSON.parse(readFileSync(values['class-spec'], 'utf8'));
		textOutput(values.output, generateScriptBindings(JSON.parse(readFileSync(input, 'utf8')), {
			functions: values['no-functions'] ? [] : values.function, classes
		}));
		break;
	}
	case 'aot': {
		textOutput(values.output, emitTypeScript(input, { generator: values.generator }));
		break;
	}
	default: {
		// The command was validated before dispatch.
		break;
	}
	}
}

try {
	main(process.argv.slice(2));
}
catch (error)
{
	console.error(error.message);
	process.exitCode = 1;
}
