// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import { execFile } from 'node:child_process';
import { constants } from 'node:fs';
import * as fs from 'node:fs/promises';
import * as path from 'node:path';
import { processEnvironment } from './configuration';

interface RuntimeVersion {
	readonly version: string;
	readonly description: string;
}

export interface Runtime extends RuntimeVersion {
	readonly root: string;
	readonly cli: string;
	readonly lsp: string;
	readonly dap: string;
	readonly stdlib: string;
}

interface RuntimeCandidateFailure {
	readonly path: string;
	readonly version?: string;
	readonly detail?: string;
}

interface RuntimeProbe {
	readonly signature: string;
	readonly version: Promise<RuntimeVersion>;
	layout?: { readonly signature: string; readonly runtime: Runtime };
}

const suffix = process.platform === 'win32' ? '.exe' : '';
const cliName = 'veroscript' + suffix;

export async function requireDirectory(directory: string): Promise<void> {
	if (!(await fs.stat(directory)).isDirectory()) {
		throw new Error('Not a directory: ' + directory);
	}
}

async function fileStat(file: string, executable: boolean) {
	const stat = await fs.stat(file);
	if (!stat.isFile()) {
		throw new Error('Not a file: ' + file);
	}
	if (executable && process.platform !== 'win32') {
		await fs.access(file, constants.X_OK);
	}
	return stat;
}

export async function requireFile(file: string, executable = false): Promise<void> {
	await fileStat(file, executable);
}

async function executableStamp(file: string) {
	const stat = await fileStat(file, true);
	return [stat.ino, stat.ctimeMs, stat.mtimeMs, stat.size];
}

function probeVersion(cli: string, root: string): Promise<string> {
	return new Promise((resolve, reject) => {
		execFile(cli, ['--version'], {
			cwd: root, env: processEnvironment(), timeout: 5000, maxBuffer: 65536, windowsHide: true, encoding: 'utf8'
		}, (error, stdout, stderr) => {
			if (error) {
				reject(new Error(stderr.trim() || error.message));
				return;
			}
			resolve(stdout.trim());
		});
	});
}

function isMissing(error: unknown): boolean {
	return error instanceof Error && 'code' in error && (error.code === 'ENOENT' || error.code === 'ENOTDIR');
}

export class RuntimeResolutionError extends Error {
	constructor(readonly requiredVersion: string, readonly candidate?: RuntimeCandidateFailure) {
		super(candidate
			? candidate.path + ' (' + (candidate.version ?? 'unknown') + '), requires ' + requiredVersion + (candidate.detail ? '. ' + candidate.detail : '')
			: 'No VeroScript Runtime ' + requiredVersion + ' found on PATH.');
	}
}

export class RuntimeResolver {
	constructor(private readonly requiredVersion: string, private readonly readVersion = probeVersion) {}

	async resolve(root: string): Promise<Runtime> {
		if (!root) return this.findOnPath();
		let canonical: string;
		let cli = path.join(root, cliName);
		try {
			canonical = await fs.realpath(root);
			cli = path.join(canonical, cliName);
			cli = await fs.realpath(cli);
		}
		catch (error)
		{
			throw this.failure(cli, error);
		}
		return this.inspect(canonical, cli);
	}

	clear(): void {
		this.cache.clear();
	}

	private async findOnPath(): Promise<Runtime> {
		const seen = new Set<string>();
		const failures: RuntimeResolutionError[] = [];
		for (const directory of (process.env.PATH ?? '').split(path.delimiter)) {
			const entry = directory.replace(/^"|"$/g, '');
			if (!entry) {
				continue;
			}
			const candidate = path.resolve(entry, cliName);
			let cli: string;
			try {
				cli = await fs.realpath(candidate);
			}
			catch (error)
			{
				if (!isMissing(error)) {
					failures.push(this.failure(candidate, error));
				}
				continue;
			}
			if (seen.has(cli)) {
				continue;
			}
			seen.add(cli);
			try {
				return await this.inspect(path.dirname(cli), cli);
			}
			catch (error)
			{
				if (!(error instanceof RuntimeResolutionError)) {
					throw error;
				}
				failures.push(error);
			}
		}
		// Prefer a damaged matching installation, then the first known version, over an unreadable probe.
		throw failures.find(error => error.candidate?.version === this.requiredVersion)
			?? failures.find(error => error.candidate?.version) ?? failures[0] ?? new RuntimeResolutionError(this.requiredVersion);
	}

	private async inspect(root: string, cli: string): Promise<Runtime> {
		let detected: RuntimeVersion;
		let probe: RuntimeProbe;
		try {
			const signature = JSON.stringify([cli, await executableStamp(cli)]);
			const previous = this.cache.get(root);
			if (previous?.signature === signature) {
				probe = previous;
			}
			else
			{
				probe = { signature, version: this.inspectVersion(cli, root) };
				this.cache.set(root, probe);
			}
			try {
				detected = await probe.version;
			}
			catch (error)
			{
				if (this.cache.get(root) === probe) {
					this.cache.delete(root);
				}
				throw error;
			}
		}
		catch (error)
		{
			throw this.failure(cli, error);
		}
		if (detected.version !== this.requiredVersion) {
			throw new RuntimeResolutionError(this.requiredVersion, { path: cli, version: detected.version });
		}

		const lsp = path.join(root, 'veroscript-lsp' + suffix);
		const dap = path.join(root, 'veroscript-dap' + suffix);
		const stdlib = path.join(root, 'stdlib');
		try {
			const [lspStamp, dapStamp] = await Promise.all([executableStamp(lsp), executableStamp(dap),
				requireDirectory(stdlib), requireDirectory(path.join(root, 'localization'))]);
			const signature = JSON.stringify([lspStamp, dapStamp]);
			if (probe.layout?.signature === signature) return probe.layout.runtime;

			const runtime = { root, cli, lsp, dap, stdlib, ...detected };
			probe.layout = { signature, runtime };
			return runtime;
		}
		catch (error)
		{
			throw this.failure(cli, error, detected.version);
		}
	}

	private async inspectVersion(cli: string, root: string): Promise<RuntimeVersion> {
		const description = await this.readVersion(cli, root);
		const version = /^VeroScript (\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?)(?=\s|$)/.exec(description)?.[1];
		if (!version) {
			throw new Error(description.slice(0, 256));
		}
		return { version, description };
	}

	private failure(location: string, error: unknown, version?: string): RuntimeResolutionError {
		return new RuntimeResolutionError(this.requiredVersion, {
			path: location, version, detail: error instanceof Error ? error.message : String(error)
		});
	}

	private readonly cache = new Map<string, RuntimeProbe>();
}
