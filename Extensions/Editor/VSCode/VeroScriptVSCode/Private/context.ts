// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import * as path from 'node:path';
import * as vscode from 'vscode';
import { AnalysisSettings, compileFields, CompileOptions, ConfigurationError, containsPath, readAnalysisSettings, readRuntimeSettings, readSettings, RuntimeSettings, Settings } from './configuration';
import { Runtime, RuntimeResolutionError, RuntimeResolver } from './runtime';

export interface SourceContext {
	readonly uri: vscode.Uri;
	readonly folder: vscode.WorkspaceFolder | undefined;
	readonly base: string;
}

export interface RuntimeContext extends SourceContext {
	readonly settings: RuntimeSettings;
}

export interface AnalysisContext extends RuntimeContext {
	readonly settings: AnalysisSettings;
	readonly compileOverrides: readonly (typeof compileFields[number])[];
}

export interface ResourceContext extends RuntimeContext {
	readonly settings: Settings;
}

export function sourceContext(uri: vscode.Uri): SourceContext {
	if (uri.scheme !== 'file') {
		throw new Error(vscode.l10n.t('Save the VeroScript document to a file first.'));
	}
	const folder = vscode.workspace.getWorkspaceFolder(uri);
	const base = folder?.uri.fsPath ?? path.dirname(uri.fsPath);
	return { uri, folder, base };
}

export function resourceContext(uri: vscode.Uri, file?: string): ResourceContext {
	const context = sourceContext(uri);
	const sourceFile = file ?? (context.folder?.uri.toString() === uri.toString() ? undefined : uri.fsPath);
	return { ...context, settings: readSettings(vscode.workspace.getConfiguration('veroscript', uri), context.base, sourceFile, context.folder !== undefined) };
}

export function targetUri(argument?: unknown): vscode.Uri {
	const uri = argument instanceof vscode.Uri ? argument : vscode.window.activeTextEditor?.document.uri;
	if (!uri || uri.scheme !== 'file' || path.extname(uri.fsPath).toLowerCase() !== '.vs') {
		throw new Error(vscode.l10n.t('Open or select a saved .vs file first.'));
	}
	return uri;
}

export function locale(): string {
	try {
		return Intl.getCanonicalLocales(vscode.env.language)[0] ?? 'en-US';
	}
	catch
	{
		return 'en-US';
	}
}

function isSameLocalFile(left: string, right: string): boolean {
	const resolvedLeft = path.resolve(left);
	const resolvedRight = path.resolve(right);
	return process.platform === 'win32'
		? resolvedLeft.toLowerCase() === resolvedRight.toLowerCase()
		: resolvedLeft === resolvedRight;
}

export function participating(document: vscode.TextDocument, context: SourceContext, options: CompileOptions): boolean {
	if (document.uri.scheme !== 'file') return false;
	const file = document.uri.fsPath;
	if (context.uri.scheme === 'file'
		&& path.extname(context.uri.fsPath).toLowerCase() === '.vs'
		&& isSameLocalFile(file, context.uri.fsPath)) {
		return true;
	}
	if (document.languageId !== 'veroscript') return false;
	return isSameLocalFile(file, context.uri.fsPath) || containsPath(context.base, file)
		|| [...options.importPaths, ...options.stdlibSearchPaths].some(directory => containsPath(directory, file))
		|| options.implicitImportPaths.some(imported => isSameLocalFile(imported, file));
}

export async function saveDocuments(context: SourceContext, options: CompileOptions): Promise<boolean> {
	const dirty = vscode.workspace.textDocuments.filter(document => document.isDirty && participating(document, context, options));
	if (dirty.length === 0) return true;
	const save = vscode.l10n.t('Save and Continue');
	if (await vscode.window.showWarningMessage(vscode.l10n.t('Save {0} VeroScript document(s) before starting?', dirty.length), { modal: true }, save) !== save) return false;
	for (const document of dirty) {
		if (!await document.save()) return false;
	}
	return !vscode.workspace.textDocuments.some(document => document.isDirty && participating(document, context, options));
}

function runtimeSelectionMessage({ candidate, requiredVersion }: RuntimeResolutionError): string {
	if (!candidate) return vscode.l10n.t('No VeroScript Runtime for version {0} was found on PATH.', requiredVersion);
	if (candidate.version !== undefined && candidate.detail === undefined) {
		return vscode.l10n.t('The VeroScript Runtime at {0} reports version {1}. Version {2} is required.',
			candidate.path, candidate.version, requiredVersion);
	}
	return vscode.l10n.t('Cannot use the VeroScript Runtime at {0} (version {1}). Version {2} is required. {3}',
		candidate.path, candidate.version ?? vscode.l10n.t('Unknown'), requiredVersion, candidate.detail ?? '');
}

export class RuntimeSelectionError extends Error {
	constructor(failure: RuntimeResolutionError, readonly uri?: vscode.Uri) {
		super(runtimeSelectionMessage(failure));
	}
}

function localizeConfigurationError(error: ConfigurationError): string {
	switch (error.code) {
		case 'expectedStringWithoutNul':
			return vscode.l10n.t('{0}: expected a string without NUL.', error.args[0] ?? '');
		case 'expectedStringArray':
			return vscode.l10n.t('{0}: expected an array of strings.', error.args[0] ?? '');
		case 'expectedBoolean':
			return vscode.l10n.t('{0}: expected a boolean.', error.args[0] ?? '');
		case 'unresolvedVariable':
			return vscode.l10n.t('Unresolved variable: {0}', error.args[0] ?? '');
		case 'emptyPath':
			return vscode.l10n.t('A path must not be empty.');
		case 'expectedEnvObject':
			return vscode.l10n.t('env: expected an object of strings.');
		case 'invalidEnvName':
			return vscode.l10n.t('Invalid environment variable name.');
		case 'reservedEnvVariable':
			return vscode.l10n.t('Use VeroScript path settings instead of {0}.', error.args[0] ?? '');
		case 'expectedMacroArray':
			return vscode.l10n.t('predefinedMacros: expected an array.');
		case 'invalidMacro':
			return vscode.l10n.t('Invalid predefined macro.');
		case 'invalidOrDuplicateMacro':
			return vscode.l10n.t('Invalid or duplicate predefined macro: {0}', error.args[0] ?? '');
		case 'invalidBackend':
			return vscode.l10n.t('backend: expected vm, mixed or jit.');
		case 'workspaceFolderRequired':
			return vscode.l10n.t('workspaceFolder requires an owning workspace folder.');
		case 'expectedIntegerInRange':
			return vscode.l10n.t('{0}: expected an integer in {1}..{2}.', error.args[0] ?? '', error.args[1] ?? '', error.args[2] ?? '');
	}
}

export function localizeUserError(error: unknown): string {
	if (error instanceof ConfigurationError) {
		return localizeConfigurationError(error);
	}
	return error instanceof Error ? error.message : String(error);
}

export class Services {
	constructor(readonly output: vscode.LogOutputChannel, requiredRuntimeVersion: string) {
		this.resolver = new RuntimeResolver(requiredRuntimeVersion);
	}

	context(uri: vscode.Uri, file?: string): ResourceContext {
		return resourceContext(uri, file);
	}

	analysisContext(uri: vscode.Uri): AnalysisContext {
		const context = sourceContext(uri);
		const configuration = vscode.workspace.getConfiguration('veroscript', uri);
		const configured = (key: string) => {
			const entry = configuration.inspect(key);
			return entry !== undefined && [
				entry.globalValue, entry.workspaceValue, entry.workspaceFolderValue,
				entry.globalLanguageValue, entry.workspaceLanguageValue, entry.workspaceFolderLanguageValue
			].some(value => value !== undefined);
		};
		const settings = readAnalysisSettings(configuration, context.base, context.folder !== undefined, configured);
		const compileOverrides = settings.executablePath ? compileFields.filter(configured) : [];
		return { ...context, settings, compileOverrides };
	}

	runtimeContext(uri: vscode.Uri): RuntimeContext {
		const context = sourceContext(uri);
		return { ...context, settings: readRuntimeSettings(vscode.workspace.getConfiguration('veroscript', uri), context.base, context.folder !== undefined) };
	}

	async runtime(context: RuntimeContext): Promise<Runtime> {
		return this.resolveRuntime(context.settings.runtimePath, context.uri);
	}

	async resolveRuntime(root: string, uri?: vscode.Uri): Promise<Runtime> {
		try {
			return await this.resolver.resolve(root);
		}
		catch (error)
		{
			if (error instanceof RuntimeResolutionError) {
				throw new RuntimeSelectionError(error, uri);
			}
			throw error;
		}
	}

	reportRuntimeError(error: unknown): boolean {
		if (!(error instanceof RuntimeSelectionError)) return false;
		this.output.error(error.message);
		const select = vscode.l10n.t('Select Runtime');
		void vscode.window.showErrorMessage(vscode.l10n.t('VeroScript: {0}', error.message), select).then(choice => {
			if (choice === select) {
				return vscode.commands.executeCommand('veroscript.selectRuntime', error.uri);
			}
			return undefined;
		});
		return true;
	}

	report(error: unknown): void {
		if (this.reportRuntimeError(error)) return;
		const message = localizeUserError(error);
		this.output.error(message);
		void vscode.window.showErrorMessage(vscode.l10n.t('VeroScript: {0}', message));
	}

	readonly resolver: RuntimeResolver;
}
