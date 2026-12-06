// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const { spawnSync } = require('node:child_process');
const { existsSync } = require('node:fs');
const { extname, resolve, join } = require('node:path');

function compileAot(sourcePath, options = {}) {
	if (typeof sourcePath !== 'string' || extname(sourcePath) !== '.vs')
	{
		throw new TypeError('Expected a .vs source path');
	}
	const bundled = join(__dirname, '..', process.platform === 'win32' ? 'veroscript-js-aot.exe' : 'veroscript-js-aot');
	const executable = options.executable || process.env.VEROSCRIPT_JS_AOT ||
		(existsSync(bundled) ? bundled : 'veroscript-js-aot');
	const timeout = options.timeoutMilliseconds ?? 120000;
	if (!Number.isSafeInteger(timeout) || timeout < 1)
	{
		throw new RangeError('Expected a positive compiler timeout');
	}
	const args = [];
	for (const directory of options.importPaths ?? [])
	{
		args.push('-I', resolve(directory));
	}
	for (const directory of options.stdlibPaths ?? [])
	{
		args.push('--stdlib-path', resolve(directory));
	}
	for (const define of options.defines ?? []) {
		if (typeof define !== 'string' || !define)
		{
			throw new TypeError('Expected non-empty macro definitions');
		}
		args.push('-D', define);
	}
	args.push(resolve(sourcePath));
	const result = spawnSync(executable, args, { encoding: 'utf8', timeout, maxBuffer: 64 * 1024 * 1024, windowsHide: true });
	if (result.error)
	{
		throw new Error('Unable to run the VeroScript JavaScript AOT compiler: ' + result.error.message, { cause: result.error });
	}
	if (result.status !== 0 || !result.stdout)
	{
		throw new Error(result.stderr.trim() || 'The VeroScript JavaScript AOT compiler produced no output');
	}
	return result.stdout.replace(/\r\n/gu, '\n');
}

function packageLauncher(bytes, { logicalPath = 'application.vsapp' } = {}) {
	if (!require('node:util').types.isUint8Array(bytes))
	{
		throw new TypeError('Expected compiled application bytes');
	}
	const encoded = Buffer.from(bytes).toString('base64');
	const label = JSON.stringify(logicalPath);
	return "'use strict';\nconst { Session } = require('veroscript');\n" +
		'const bytes = Buffer.from(' + JSON.stringify(encoded) + ", 'base64');\n" +
		'function run(options) {\n\tconst session = new Session(options);\n' +
		'\ttry {\n\t\tconst loaded = session.loadPackage(bytes, ' + label + ');\n' +
		'\t\tconst result = loaded.success ? session.run() : loaded;\n' +
		'\t\treturn { ...result, output: session.drainOutput() };\n\t} finally { session.close(); }\n}\n' +
		'module.exports = { run };\nif (require.main === module) {\n\tconst result = run();\n' +
		'\tfor (const line of result.output) console.log(line);\n' +
		'\tfor (const item of result.diagnostics) console.error(item.formattedMessage);\n' +
		'\tprocess.exitCode = result.success ? result.exitCode : 2;\n}\n';
}

module.exports = { compileAot, packageLauncher };
