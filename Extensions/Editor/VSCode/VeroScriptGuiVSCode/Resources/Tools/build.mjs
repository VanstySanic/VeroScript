// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import * as fs from 'node:fs/promises';
import * as path from 'node:path';
import * as esbuild from 'esbuild';
import { watchVscodeLocalization, writeVscodeLocalization } from '../../../../../../Resources/Tools/Packaging/veroscript_vscode_locales.mjs';
import { moduleRoot, repositoryRoot, runNode } from './paths.mjs';

async function resources() {
	// Reuse the maintained product PNG without rasterizing artwork during builds.
	await fs.copyFile(path.join(repositoryRoot, 'Resources/Assets/icons/veroscript-icon-256.png'),
		path.join(moduleRoot, 'Resources/Assets/Icons/product.png'));
	await writeVscodeLocalization(repositoryRoot, moduleRoot, moduleRoot, /(?:l10n\.t|new GuiArgumentError|issue)\('([^']+)'/g);
}

await runNode(path.join(moduleRoot, 'Resources/Tools/schema.mjs'), ['--check']);
await resources();
const options = {
	absWorkingDir: moduleRoot, entryPoints: ['Private/extension.ts'], outfile: 'dist/extension.cjs',
	bundle: true, platform: 'node', format: 'cjs', target: 'node22', external: ['vscode'],
	sourcemap: !process.argv.includes('--release') ? 'linked' : false, metafile: true,
	plugins: [{ name: 'gui-resources', setup(build) {
		build.onStart(resources);
		build.onEnd(async result => {
			if (result.metafile) {
				if (Object.keys(result.metafile.inputs).some(input => /(?:^|[/\\])node_modules[/\\]/.test(input))) {
					throw new Error('Review notices before bundling a new GUI runtime dependency.');
				}
				await fs.writeFile(path.join(moduleRoot, 'THIRD-PARTY-NOTICES.txt'),
					'This extension bundle contains project code only.\nVeroScript and native GUI Runtime components are installed and licensed separately.\n');
			}
		});
	} }]
};
if (process.argv.includes('--watch')) {
	const context = await esbuild.context(options);
	await context.watch();
	const { watch } = await import('node:fs');
	const rebuild = () => { void context.rebuild().catch(error => console.error(error.message)); };
	const watchers = watchVscodeLocalization(repositoryRoot, moduleRoot, rebuild);
	watchers.push(watch(path.join(moduleRoot, 'Resources/Schemas'), { recursive: true }, rebuild));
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
if (process.argv.includes('--tests')) {
	for (const directory of ['Unit', 'Integration']) {
		const folder = path.join(moduleRoot, 'Private/Tests', directory);
		const files = (await fs.readdir(folder)).filter(file => file.endsWith('.test.ts')).map(file => path.join(folder, file));
		await esbuild.build({ absWorkingDir: moduleRoot, entryPoints: files, outdir: `out/${directory}`, outExtension: { '.js': '.cjs' },
			bundle: true, platform: 'node', format: 'cjs', target: 'node22', external: ['vscode', 'mocha'], sourcemap: 'linked' });
	}
}
