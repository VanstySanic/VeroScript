// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import * as assert from 'node:assert/strict';
import * as fs from 'node:fs/promises';
import Module from 'node:module';
import * as os from 'node:os';
import * as path from 'node:path';
import { test } from 'node:test';
import { readSettings } from '../../configuration';

interface MockTextDocument {
	readonly uri: MockUri;
	languageId: string;
	isDirty: boolean;
	content: string;
	saveResult: boolean;
	saveCalls: number;
	save(): Promise<boolean>;
}

class MockUri {
	readonly scheme: string;
	readonly fsPath: string;
	constructor(fsPath: string, scheme = 'file') {
		this.scheme = scheme;
		this.fsPath = fsPath;
	}
	toString(): string {
		return `${this.scheme}://${this.fsPath}`;
	}
	static file(fsPath: string): MockUri {
		return new MockUri(path.resolve(fsPath), 'file');
	}
}

class MockTask {
	group?: unknown;
	presentationOptions?: unknown;
	runOptions?: unknown;
	isBackground?: boolean;
	detail?: string;
	constructor(
		readonly definition: unknown,
		readonly scope: unknown,
		readonly name: string,
		readonly source: string,
		readonly execution: unknown,
		readonly problemMatchers: unknown
	) {}
}

class MockProcessExecution {
	constructor(readonly process: string, readonly args: string[], readonly options?: { cwd?: string; env?: Record<string, string> }) {}
}

const mockState = {
	textDocuments: [] as MockTextDocument[],
	activeTextEditor: undefined as { document: MockTextDocument } | undefined,
	warningResponse: 'Save and Continue' as string | undefined,
	warningCalls: 0,
	executedTasks: [] as MockTask[],
	reportedErrors: [] as string[],
	workspaceFolder: undefined as { uri: MockUri } | undefined,
	settings: {} as Record<string, unknown>
};

const vscodeMock = {
	Uri: MockUri,
	Task: MockTask,
	ProcessExecution: MockProcessExecution,
	TaskScope: { Global: 1, Workspace: 2 },
	TaskRevealKind: { Always: 1 },
	TaskPanelKind: { Dedicated: 2 },
	version: '1.106.0',
	env: { language: 'en-US', appName: 'Visual Studio Code', appHost: 'desktop', remoteName: undefined },
	l10n: {
		t: (message: string, ...args: unknown[]) =>
			message.replace(/\{(\d+)\}/g, (_, index: string) => String(args[Number(index)] ?? ''))
	},
	workspace: {
		isTrusted: true,
		get textDocuments() {
			return mockState.textDocuments;
		},
		get workspaceFolders() {
			return mockState.workspaceFolder ? [mockState.workspaceFolder] : [];
		},
		getWorkspaceFolder(uri: MockUri) {
			if (!mockState.workspaceFolder) return undefined;
			const rel = path.relative(mockState.workspaceFolder.uri.fsPath, uri.fsPath);
			return rel === '' || (!rel.startsWith('..') && !path.isAbsolute(rel))
				? mockState.workspaceFolder : undefined;
		},
		getConfiguration() {
			return {
				get: <T>(key: string, fallback: T) => (key in mockState.settings ? mockState.settings[key] : fallback) as T,
				inspect: () => undefined
			};
		}
	},
	window: {
		terminals: [],
		get activeTextEditor() {
			return mockState.activeTextEditor;
		},
		async showWarningMessage() {
			mockState.warningCalls += 1;
			return mockState.warningResponse;
		},
		async showErrorMessage(message: string) {
			mockState.reportedErrors.push(message);
			return undefined;
		},
		async showInputBox() {
			return undefined;
		},
		async showOpenDialog() {
			return undefined;
		}
	},
	tasks: {
		async executeTask(task: MockTask) {
			mockState.executedTasks.push(task);
			return { task };
		}
	},
	commands: {
		async executeCommand() {
			return undefined;
		}
	},
	debug: {
		async startDebugging() {
			return true;
		}
	}
};

// Intercept require('vscode') before loading context/tasks/debugger modules.
const moduleApi = Module as unknown as {
	_load: (request: string, parent: unknown, isMain: boolean) => unknown;
};
const originalLoad = moduleApi._load;
moduleApi._load = function (request: string, parent: unknown, isMain: boolean): unknown {
	if (request === 'vscode') return vscodeMock;
	return originalLoad.call(this, request, parent, isMain);
};

// eslint-disable-next-line @typescript-eslint/no-require-imports
const contextModule = require('../../context') as typeof import('../../context');
// eslint-disable-next-line @typescript-eslint/no-require-imports
const tasksModule = require('../../tasks') as typeof import('../../tasks');
// eslint-disable-next-line @typescript-eslint/no-require-imports
const debuggerModule = require('../../debugger') as typeof import('../../debugger');

function makeDocument(filePath: string, languageId: string, content: string, isDirty: boolean, saveResult = true): MockTextDocument {
	const doc: MockTextDocument = {
		uri: MockUri.file(filePath),
		languageId,
		isDirty,
		content,
		saveResult,
		saveCalls: 0,
		async save() {
			doc.saveCalls += 1;
			if (!doc.saveResult) return false;
			await fs.writeFile(doc.uri.fsPath, doc.content, 'utf8');
			doc.isDirty = false;
			return true;
		}
	};
	return doc;
}

function makeFakeServices(root: string, runtimeRoot: string) {
	const fakeRuntime = {
		root: runtimeRoot,
		cli: path.join(runtimeRoot, process.platform === 'win32' ? 'veroscript.exe' : 'veroscript'),
		dap: path.join(runtimeRoot, process.platform === 'win32' ? 'veroscript-dap.exe' : 'veroscript-dap'),
		lsp: path.join(runtimeRoot, process.platform === 'win32' ? 'veroscript-lsp.exe' : 'veroscript-lsp'),
		stdlib: path.join(runtimeRoot, 'stdlib')
	};
	return {
		output: { error: () => undefined, info: () => undefined, warn: () => undefined },
		context: (uri: MockUri, file?: string) => contextModule.resourceContext(uri as never, file),
		runtimeContext: (uri: MockUri) => ({
			...contextModule.sourceContext(uri as never),
			settings: { ...readSettings({ get: <T>(_k: string, f: T) => f }, root), runtimePath: runtimeRoot }
		}),
		runtime: async () => fakeRuntime,
		resolveRuntime: async () => fakeRuntime,
		report: (error: unknown) => {
			mockState.reportedErrors.push(error instanceof Error ? error.message : String(error));
		}
	} as unknown as import('../../context').Services;
}

function resetMocks(workspaceDir: string) {
	mockState.textDocuments = [];
	mockState.activeTextEditor = undefined;
	mockState.warningResponse = 'Save and Continue';
	mockState.warningCalls = 0;
	mockState.executedTasks = [];
	mockState.reportedErrors = [];
	mockState.workspaceFolder = { uri: MockUri.file(workspaceDir) };
	mockState.settings = {};
}

test('TOOL-05: participating and saveDocuments always include selected local .vs entry regardless of languageId', async () => {
	const tempDir = await fs.mkdtemp(path.join(os.tmpdir(), 'vs-tool05-ctx-'));
	try {
		resetMocks(tempDir);
		const entryPath = path.join(tempDir, 'entry.vs');
		const notePath = path.join(tempDir, 'notes.txt');
		const helperPath = path.join(tempDir, 'helper.vs');
		await fs.writeFile(entryPath, 'void main() { print(1); }\n', 'utf8');
		await fs.writeFile(notePath, 'notes\n', 'utf8');
		await fs.writeFile(helperPath, 'void h() {}\n', 'utf8');

		const entryDoc = makeDocument(entryPath, 'plaintext', 'void main() { print(2); }\n', true);
		const noteDoc = makeDocument(notePath, 'plaintext', 'edited notes\n', true);
		const helperDoc = makeDocument(helperPath, 'veroscript', 'void h() { print(3); }\n', true);
		mockState.textDocuments = [entryDoc, noteDoc, helperDoc];

		const ctx = contextModule.sourceContext(entryDoc.uri as never);
		const options = readSettings({ get: <T>(_k: string, f: T) => f }, tempDir);

		assert.equal(contextModule.participating(entryDoc as never, ctx, options), true,
			'selected .vs entry must participate even with plaintext languageId');
		assert.equal(contextModule.participating(helperDoc as never, ctx, options), true,
			'normal veroscript workspace document participates');
		assert.equal(contextModule.participating(noteDoc as never, ctx, options), false,
			'unrelated plaintext document must not participate');

		const saved = await contextModule.saveDocuments(ctx, options);
		assert.equal(saved, true);
		assert.equal(entryDoc.saveCalls, 1);
		assert.equal(helperDoc.saveCalls, 1);
		assert.equal(noteDoc.saveCalls, 0);
		assert.equal(await fs.readFile(entryPath, 'utf8'), 'void main() { print(2); }\n');
	}
	finally {
		await fs.rm(tempDir, { recursive: true, force: true });
	}
});

test('TOOL-05: run/check tasks save plaintext-associated .vs entry, stop on cancel or save failure, and leave tasks.json to saveBeforeRun', async () => {
	const tempDir = await fs.mkdtemp(path.join(os.tmpdir(), 'vs-tool05-tasks-'));
	const runtimeDir = path.join(tempDir, 'runtime');
	try {
		await fs.mkdir(runtimeDir, { recursive: true });
		const entryPath = path.join(tempDir, 'script.vs');
		await fs.writeFile(entryPath, 'void main() { print(1); }\n', 'utf8');

		resetMocks(tempDir);
		const services = makeFakeServices(tempDir, runtimeDir);
		const tasks = new tasksModule.VeroTasks(services);

		// 1. Plaintext-associated dirty .vs entry is saved before run.
		const doc = makeDocument(entryPath, 'plaintext', 'void main() { print(2); }\n', true);
		mockState.textDocuments = [doc];
		mockState.activeTextEditor = { document: doc };
		const runExec = await tasks.run(doc.uri as never, 'run');
		assert.ok(runExec, 'run should proceed after saving plaintext .vs entry');
		assert.equal(doc.saveCalls, 1);
		assert.equal(await fs.readFile(entryPath, 'utf8'), 'void main() { print(2); }\n');

		// 2. Check action also saves dirty plaintext .vs entry before running --check.
		doc.content = 'void main() { int x = "bad"; }\n';
		doc.isDirty = true;
		const checkExec = await tasks.run(doc.uri as never, 'check');
		assert.ok(checkExec, 'check should proceed after saving plaintext .vs entry');
		assert.equal(doc.saveCalls, 2);
		assert.equal(await fs.readFile(entryPath, 'utf8'), 'void main() { int x = "bad"; }\n');

		// 3. Declining save stops run/check without executing task.
		doc.content = 'void main() { print(3); }\n';
		doc.isDirty = true;
		mockState.warningResponse = undefined;
		const declined = await tasks.run(doc.uri as never, 'run');
		assert.equal(declined, undefined, 'declining save must stop run');
		assert.equal(doc.saveCalls, 2);

		// 4. Failed save stops run/check without executing task.
		mockState.warningResponse = 'Save and Continue';
		doc.saveResult = false;
		const failed = await tasks.run(doc.uri as never, 'check');
		assert.equal(failed, undefined, 'failed save must stop check');
		assert.equal(doc.isDirty, true);

		// 5. Direct tasks.json resolveTask does not prompt saveDocuments (honors VS Code task.saveBeforeRun).
		mockState.warningCalls = 0;
		const directTask = new MockTask(
			{ type: 'veroscript', action: 'run', program: '${workspaceFolder}/script.vs' },
			mockState.workspaceFolder,
			'custom',
			'VeroScript',
			undefined,
			[]
		);
		const resolved = await tasks.resolveTask(directTask as never);
		assert.ok(resolved, 'direct tasks.json task resolves');
		assert.equal(mockState.warningCalls, 0, 'resolveTask must not prompt saveDocuments directly');
	}
	finally {
		await fs.rm(tempDir, { recursive: true, force: true });
	}
});

test('TOOL-05: debugger resolves launch variables before saving final local .vs entry (even as plaintext)', async () => {
	const tempDir = await fs.mkdtemp(path.join(os.tmpdir(), 'vs-tool05-dbg-'));
	const runtimeDir = path.join(tempDir, 'runtime');
	try {
		await fs.mkdir(runtimeDir, { recursive: true });
		const activePath = path.join(tempDir, 'active.vs');
		const targetPath = path.join(tempDir, 'target.vs');
		await fs.writeFile(activePath, 'void main() { print(10); }\n', 'utf8');
		await fs.writeFile(targetPath, 'void main() { print(1); }\n', 'utf8');

		resetMocks(tempDir);
		const services = makeFakeServices(tempDir, runtimeDir);
		const dbg = new debuggerModule.VeroDebugger(services);

		const activeDoc = makeDocument(activePath, 'veroscript', 'void main() { print(11); }\n', true);
		const targetDoc = makeDocument(targetPath, 'plaintext', 'void main() { print(2); }\n', true);
		mockState.textDocuments = [activeDoc, targetDoc];
		mockState.activeTextEditor = { document: activeDoc };

		// Step 1: resolveDebugConfiguration with unresolved ${input:targetScript} must NOT guess activePath.
		const preConfig = await dbg.resolveDebugConfiguration(
			mockState.workspaceFolder as never,
			{ name: 'Debug', type: 'veroscript', request: 'launch', program: '${input:targetScript}' }
		);
		assert.ok(preConfig, 'resolveDebugConfiguration returns config for VS Code variable substitution');
		assert.equal(targetDoc.saveCalls, 0, 'unresolved variable defers saving until substitution completes');

		// Step 2: resolveDebugConfigurationWithSubstitutedVariables receives final substituted path and saves targetDoc!
		const finalConfig = await dbg.resolveDebugConfigurationWithSubstitutedVariables(
			mockState.workspaceFolder as never,
			{ name: 'Debug', type: 'veroscript', request: 'launch', program: targetPath }
		);
		assert.ok(finalConfig, 'debug launch proceeds after saving substituted plaintext .vs entry');
		assert.equal(targetDoc.saveCalls, 1);
		assert.equal(await fs.readFile(targetPath, 'utf8'), 'void main() { print(2); }\n');

		// Step 3: If user declines save after substitution, debug launch stops (returns undefined).
		targetDoc.content = 'void main() { print(3); }\n';
		targetDoc.isDirty = true;
		mockState.warningResponse = undefined;
		const cancelled = await dbg.resolveDebugConfigurationWithSubstitutedVariables(
			mockState.workspaceFolder as never,
			{ name: 'Debug', type: 'veroscript', request: 'launch', program: targetPath }
		);
		assert.equal(cancelled, undefined, 'declining save after variable substitution must cancel debug');
	}
	finally {
		await fs.rm(tempDir, { recursive: true, force: true });
	}
});
