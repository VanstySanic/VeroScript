// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import { spawnSync } from 'node:child_process';
import { resolve } from 'node:path';

export function emitTypeScript(scriptPath, { generator, timeout = 120_000 } = {}) {
	if (typeof generator !== 'string' || !generator)
	{
		throw new TypeError('A TypeScript AOT generator executable is required');
	}
	if (!Number.isSafeInteger(timeout) || timeout <= 0)
	{
		throw new TypeError('Expected a positive AOT timeout');
	}
	const result = spawnSync(resolve(generator), [resolve(scriptPath)], {
		encoding: 'utf8', windowsHide: true, timeout, maxBuffer: 16 * 1024 * 1024
	});
	if (result.error)
	{
		throw result.error;
	}
	if (result.status !== 0)
	{
		throw new Error(result.stderr.trim() || 'TypeScript AOT generator exited with ' + (result.status ?? result.signal));
	}
	return result.stdout.replaceAll('\r\n', '\n');
}
