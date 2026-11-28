// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import * as fs from 'node:fs/promises';
import * as path from 'node:path';
import * as esbuild from 'esbuild';
import { watchVscodeLocalization, writeVscodeLocalization } from '../../../../../../Resources/Tools/Packaging/veroscript_vscode_locales.mjs';
import { moduleRoot, repositoryRoot } from './paths.mjs';

const release = process.argv.includes('--release');
const watch = process.argv.includes('--watch');
const tests = process.argv.includes('--tests');
const readJson = async file => JSON.parse(await fs.readFile(file, 'utf8'));

async function resources() {
	// Reuse the maintained product PNG without rasterizing artwork during builds.
	await fs.copyFile(path.join(repositoryRoot, 'Resources/Assets/icons/veroscript-icon-256.png'),
		path.join(moduleRoot, 'Resources/Assets/Icons/product.png'));
	await writeVscodeLocalization(repositoryRoot, moduleRoot, moduleRoot, /l10n\.t\('([^']+)'/g);
}

async function notices(meta) {
	const packages = new Set();
	for (const input of Object.keys(meta.inputs)) {
		const normalized = input.replaceAll('\\', '/');
		const match = /(?:^|\/)node_modules\/((?:@[^/]+\/)?[^/]+)/.exec(normalized);
		if (match) {
			packages.add(match[1]);
		}
	}
	const sections = ['Third-party code included in dist/extension.cjs.\nThe external VeroScript Runtime is distributed separately.'];
	for (const name of [...packages].sort()) {
		const directory = path.join(moduleRoot, 'node_modules', name);
		const pkg = await readJson(path.join(directory, 'package.json'));
		const files = (await fs.readdir(directory)).filter(file => /^(license|copying)(\..*)?$/i.test(file));
		if (!files.length) {
			throw new Error(`No license text found for bundled dependency ${name}.`);
		}
		const texts = await Promise.all(files.map(file => fs.readFile(path.join(directory, file), 'utf8')));
		sections.push(`${name} ${pkg.version} (${pkg.license})\n${texts.join('\n')}`);
	}
	await fs.writeFile(path.join(moduleRoot, 'THIRD-PARTY-NOTICES.txt'), sections.join('\n\n' + '='.repeat(72) + '\n\n') + '\n');
}

await resources();
const options = {
	absWorkingDir: moduleRoot, entryPoints: ['Private/extension.ts'], outfile: 'dist/extension.cjs',
	bundle: true, platform: 'node', format: 'cjs', target: 'node22', external: ['vscode'],
	sourcemap: release ? false : 'linked', metafile: true, logLevel: 'info',
	plugins: [{ name: 'resources', setup(build) {
		build.onStart(resources);
		build.onEnd(async result => {
			if (result.metafile) {
				await notices(result.metafile);
			}
		});
	} }]
};
if (watch) {
	const context = await esbuild.context(options);
	await context.watch();
	const watchers = watchVscodeLocalization(repositoryRoot, moduleRoot, () => {
		void context.rebuild().catch(error => console.error(error.message));
	});
	for (const signal of ['SIGINT', 'SIGTERM']) {
		process.once(signal, async () => {
			for (const watcher of watchers) {
				watcher.close();
			}
			await context.dispose();
			process.exit(0);
		});
	}
}
else
{
	await esbuild.build(options);
}
if (tests) {
	for (const [directory, output] of [['Unit', 'Unit'], ['Integration', 'Integration']]) {
		const source = path.join(moduleRoot, 'Private/Tests', directory);
		const entries = (await fs.readdir(source)).filter(file => file.endsWith('.test.ts')).map(file => path.join(source, file));
		if (entries.length) {
			await esbuild.build({ absWorkingDir: moduleRoot, entryPoints: entries, outdir: `out/${output}`, outExtension: { '.js': '.cjs' },
				bundle: true, platform: 'node', format: 'cjs', target: 'node22', external: ['vscode', 'mocha'], sourcemap: 'linked' });
		}
	}
}
