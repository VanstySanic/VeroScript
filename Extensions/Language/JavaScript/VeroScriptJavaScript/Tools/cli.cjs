#!/usr/bin/env node
// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const fs = require('node:fs');
const path = require('node:path');
const { randomUUID } = require('node:crypto');
const tools = require('./index.cjs');

const rules = {
	frontend: new Set(['--output']),
	transpile: new Set(['--output', '--source-map', '--no-check']),
	bindgen: new Set(['--output', '--catalog', '--namespace']),
	aot: new Set(['--output', '--compiler', '--stdlib-path', '--import-path', '--define']),
	package: new Set(['--output', '--name']),
};

function parse(args) {
	const [command, input, ...rest] = args;
	if (!Object.hasOwn(rules, command) || !input || input.startsWith('-'))
	{
		throw new TypeError('Use veroscript-js frontend|transpile|bindgen|aot|package <input> -o <output>');
	}
	const spec = { command, input: path.resolve(input), stdlibPaths: [], importPaths: [], defines: [] };
	const arrayKeys = { '--stdlib-path': 'stdlibPaths', '--import-path': 'importPaths', '--define': 'defines' };
	for (let index = 0; index < rest.length; ++index) {
		const key = rest[index] === '-o' ? '--output' : rest[index];
		if (!rules[command].has(key))
		{
			throw new TypeError('Unknown option ' + key);
		}
		if (key === '--no-check') { spec[key] = true; continue; }
		const value = rest[++index];
		if (!value || value.startsWith('--'))
		{
			throw new TypeError('Missing argument for ' + key);
		}
		if (arrayKeys[key])
		{
			spec[arrayKeys[key]].push(value);
		}
		else if (spec[key] !== undefined)
		{
			throw new TypeError('Duplicate option ' + key);
		}
		else
		{
			spec[key] = value;
		}
	}
	if (!spec['--output'])
	{
		throw new TypeError('An output path is required');
	}
	if (['bindgen', 'aot', 'package'].includes(command) && path.extname(spec['--output']).toLowerCase() === '.mjs')
	{
		throw new TypeError('Use a .cjs output path for generated CommonJS');
	}
	return spec;
}

function writeOutputs(input, ...files) {
	const pathKey = file => process.platform === 'win32' ? file.toLowerCase() : file;
	const paths = new Set([pathKey(fs.realpathSync.native(input))]);
	const staged = new Map();
	try {
		for (const [file, value] of files) {
			const directory = fs.realpathSync.native(path.dirname(path.resolve(file)));
			const output = path.join(directory, path.basename(file));
			const key = pathKey(output);
			if (paths.has(key))
			{
				throw new TypeError('Input and output paths must be distinct');
			}
			paths.add(key);
			if (fs.lstatSync(output, { throwIfNoEntry: false })?.isDirectory())
			{
				throw new TypeError('Output path is a directory: ' + file);
			}
			const staging = path.join(directory, '.veroscript-js-' + randomUUID() + '.tmp');
			const fd = fs.openSync(staging, 'wx');
			staged.set(staging, output);
			try { fs.writeFileSync(fd, value, 'utf8'); }
			finally
			{
				fs.closeSync(fd);
			}
		}
		for (const [staging, output] of staged) {
			fs.renameSync(staging, output);
			staged.delete(staging);
		}
	}
	finally
	{
		for (const staging of staged.keys())
		{
			fs.rmSync(staging, { force: true });
		}
	}
}

function withSession(callback) {
	const { Session } = require('../index.cjs');
	const session = new Session();
	try { return callback(session); }
	finally
	{
		session.close();
	}
}

function validate(result) {
	if (!result.success) {
		const diagnostics = result.diagnostics.map(item =>
			item.fileLabel + ':' + item.line + ':' + item.column + ' ' + item.formattedMessage);
		throw new Error(diagnostics.join('\n') || 'VeroScript compilation failed');
	}
}

function main(args) {
	if (args.length === 1 && args[0] === '--version') { console.log(tools.version); return; }
	const spec = parse(args);
	const output = spec['--output'];
	if (spec.command === 'aot') {
		writeOutputs(spec.input, [output, tools.compileAot(spec.input, { ...spec, executable: spec['--compiler'] })]);
		return;
	}
	if (spec.command === 'package') {
		const bytes = withSession(session => {
			const result = session.buildPackage(spec.input, { name: spec['--name'] });
			validate(result);
			return result.bytes;
		});
		const logicalPath = path.basename(spec.input, path.extname(spec.input)) + '.vsapp';
		writeOutputs(spec.input, [output, tools.packageLauncher(bytes, { logicalPath })]);
		return;
	}
	const options = { fileName: spec.input,
		typescript: process.env.VEROSCRIPT_JS_TYPESCRIPT ? require(process.env.VEROSCRIPT_JS_TYPESCRIPT) : undefined };
	const source = fs.readFileSync(spec.input, 'utf8');
	if (spec.command === 'frontend') {
		writeOutputs(spec.input, [output, JSON.stringify(tools.parseSource(source, options), null, '\t') + '\n']);
	}
	else if (spec.command === 'transpile')
	{
		const result = tools.transpileSource(source, options);
		if (!spec['--no-check'])
		{
			withSession(session => validate(session.loadSource(result.source, path.resolve(output))));
		}
		const files = [[output, result.source]];
		if (spec['--source-map'])
		{
			files.push([spec['--source-map'], JSON.stringify(result.sourceMap, null, '\t') + '\n']);
		}
		writeOutputs(spec.input, ...files);
	}
	else
	{
		const result = tools.generateBindings(source, { ...options, namespace: spec['--namespace'] });
		const catalog = spec['--catalog'] && withSession(session => tools.bindingCatalog(session, result.spec));
		const files = [[output, result.source]];
		if (spec['--catalog'])
		{
			files.push([spec['--catalog'], JSON.stringify(catalog, null, '\t') + '\n']);
		}
		writeOutputs(spec.input, ...files);
	}
}

try { main(process.argv.slice(2)); }
catch (error)
{
	console.error(error.message); process.exitCode = 2;
}
