// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import * as assert from 'node:assert/strict';
import * as fs from 'node:fs/promises';
import * as os from 'node:os';
import * as path from 'node:path';
import { test, type TestContext } from 'node:test';
import { RuntimeResolutionError, RuntimeResolver } from '../../runtime';

const requiredVersion = '0.5.1';
const olderVersion = '0.2.1';
const cli = process.platform === 'win32' ? 'veroscript.exe' : 'veroscript';

async function fixture(context: TestContext) {
	const parent = await fs.realpath(os.tmpdir());
	const directory = await fs.mkdtemp(path.join(parent, 'veroscript-runtime-'));
	const previousPath = process.env.PATH;
	context.after(async () => {
		if (previousPath === undefined) {
			delete process.env.PATH;
		}
		else
		{
			process.env.PATH = previousPath;
		}
		assert.equal(path.dirname(await fs.realpath(directory)), parent);
		await fs.rm(directory, { recursive: true, force: true });
	});
	const banners = new Map<string, string | Error>();
	const probes: string[] = [];
	const resolver = new RuntimeResolver(requiredVersion, async (file, root) => {
		assert.equal(file, path.join(root, cli));
		probes.push(root);
		const result = banners.get(root);
		if (result instanceof Error) {
			throw result;
		}
		assert.ok(result);
		return result;
	});
	const create = async (name: string, banner: string | Error, layout = true) => {
		const root = path.join(directory, name);
		await fs.mkdir(root);
		await fs.writeFile(path.join(root, cli), 'placeholder', { mode: 0o755 });
		if (layout) {
			const suffix = path.extname(cli);
			await fs.mkdir(path.join(root, 'stdlib'));
			await fs.mkdir(path.join(root, 'localization'));
			await fs.writeFile(path.join(root, 'veroscript-lsp' + suffix), 'placeholder', { mode: 0o755 });
			await fs.writeFile(path.join(root, 'veroscript-dap' + suffix), 'placeholder', { mode: 0o755 });
		}
		banners.set(root, banner);
		return root;
	};
	return { directory, resolver, create, probes, banners };
}

test('automatic discovery skips old and unusable installations in PATH order', async context => {
	const { directory, resolver, create, probes } = await fixture(context);
	const old = await create('old', 'VeroScript 0.2.1 (bytecode 0.5.1)', false);
	const alias = path.join(directory, 'old alias');
	await fs.symlink(old, alias, process.platform === 'win32' ? 'junction' : 'dir');
	const failed = await create('unrunnable', new Error('loader error'));
	const incomplete = await create('incomplete', 'VeroScript 0.5.1', false);
	const first = await create('current 中文', 'VeroScript 0.5.1 (bytecode 0.7.0) [win-x64]');
	const second = await create('second', 'VeroScript 0.5.1');
	process.env.PATH = [directory, '', '"' + old + '"', alias, failed, incomplete, first, second].join(path.delimiter);

	const runtime = await resolver.resolve('');
	assert.equal(runtime.root, first);
	assert.equal(runtime.version, requiredVersion);
	assert.ok([runtime.cli, runtime.lsp, runtime.dap, runtime.stdlib].every(file => path.dirname(file) === first));
	assert.deepEqual(probes, [old, failed, incomplete, first]);
	assert.strictEqual(await resolver.resolve(''), runtime);
	assert.deepEqual(probes, [old, failed, incomplete, first, failed]);
	assert.equal((await resolver.resolve(second)).root, second, 'an explicit compatible installation takes precedence');
});

test('explicit old and incomplete Runtime roots reject without falling back', async context => {
	const { resolver, create, probes } = await fixture(context);
	const old = await create('old', 'VeroScript 0.2.1 (bytecode 0.5.1)', false);
	const incomplete = await create('incomplete', 'VeroScript 0.5.1', false);
	const current = await create('current', 'VeroScript 0.5.1');
	process.env.PATH = current;

	await assert.rejects(resolver.resolve(old), error => {
		assert.ok(error instanceof RuntimeResolutionError);
		assert.equal(error.requiredVersion, requiredVersion);
		assert.deepEqual(error.candidate, { path: path.join(old, cli), version: olderVersion });
		return true;
	});
	await assert.rejects(resolver.resolve(incomplete), error => {
		assert.ok(error instanceof RuntimeResolutionError);
		assert.equal(error.candidate?.path, path.join(incomplete, cli));
		assert.equal(error.candidate?.version, requiredVersion);
		assert.match(error.candidate?.detail ?? '', /veroscript-(lsp|dap)|stdlib|localization/);
		return true;
	});
	assert.deepEqual(probes, [old, incomplete]);
});

test('when automatic selection fails it reports a known version ahead of a failed probe', async context => {
	const { directory, resolver, create } = await fixture(context);
	const foreign = await create('foreign', 'foreign executable 0.5.1');
	const old = await create('old', 'VeroScript 0.2.1');
	const prerelease = await create('prerelease', 'VeroScript 0.5.1-beta.1');
	process.env.PATH = [foreign, old, prerelease].join(path.delimiter);
	await assert.rejects(resolver.resolve(''), error => {
		assert.ok(error instanceof RuntimeResolutionError);
		assert.equal(error.requiredVersion, requiredVersion);
		assert.deepEqual(error.candidate, { path: path.join(old, cli), version: olderVersion });
		return true;
	});

	process.env.PATH = foreign;
	await assert.rejects(resolver.resolve(''), error => {
		assert.ok(error instanceof RuntimeResolutionError);
		assert.equal(error.candidate?.path, path.join(foreign, cli));
		assert.equal(error.candidate?.version, undefined);
		assert.equal(error.candidate?.detail, 'foreign executable 0.5.1');
		return true;
	});

	process.env.PATH = directory;
	await assert.rejects(resolver.resolve(''), error => {
		assert.ok(error instanceof RuntimeResolutionError);
		assert.equal(error.requiredVersion, requiredVersion);
		assert.equal(error.candidate, undefined);
		return true;
	});
});

test('revalidates a replaced CLI or companion and supports clearing cached probes', async context => {
	const { resolver, create, probes, banners } = await fixture(context);
	const root = await create('runtime', 'VeroScript 0.2.1');
	await assert.rejects(resolver.resolve(root), RuntimeResolutionError);
	await assert.rejects(resolver.resolve(root), RuntimeResolutionError);
	assert.deepEqual(probes, [root]);

	banners.set(root, 'VeroScript 0.5.1');
	await fs.appendFile(path.join(root, cli), 'replacement');
	const first = await resolver.resolve(root);
	assert.strictEqual(await resolver.resolve(root), first);
	assert.deepEqual(probes, [root, root]);

	await fs.appendFile(first.lsp, 'updated');
	const second = await resolver.resolve(root);
	assert.notStrictEqual(first, second);
	assert.deepEqual(probes, [root, root]);
	resolver.clear();
	assert.notStrictEqual(await resolver.resolve(root), second);
	assert.deepEqual(probes, [root, root, root]);
});
