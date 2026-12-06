// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import { randomUUID } from 'node:crypto';
import * as vscode from 'vscode';
import { InitializeResult, LSPErrorCodes, ResponseError, State, StateChangeEvent } from 'vscode-languageclient/node';

export interface ModuleSourceClient {
	readonly initializeResult: InitializeResult | undefined;
	readonly state: State;
	readonly onDidChangeState: vscode.Event<StateChangeEvent>;
	sendRequest<T>(method: string, params: unknown, token: vscode.CancellationToken): Promise<T>;
}

interface ModuleSourceRegistration {
	readonly client: ModuleSourceClient;
	readonly states: vscode.Disposable;
	lifetime: string;
}

interface ModuleSourceSnapshot {
	readonly compileFingerprint: string;
	readonly project?: string;
	readonly generation?: string;
}

interface ModuleSource extends ModuleSourceSnapshot {
	readonly uri: string;
	readonly languageId: string;
	readonly text: string;
	readonly readOnly: boolean;
}

interface ModuleSourceCapability {
	readonly moduleSourceMethod: string;
	readonly compileFingerprint?: string;
	readonly dynamicModuleSources?: boolean;
}

interface ModuleSourceSelection {
	readonly registration: ModuleSourceRegistration;
	readonly lifetime: string;
	readonly method: string;
	readonly source: string;
	readonly snapshot: ModuleSourceSnapshot;
}

export function supportsDynamicModuleSources(client: ModuleSourceClient): boolean {
	return capability(client)?.dynamicModuleSources === true;
}

function capability(client: ModuleSourceClient | undefined): ModuleSourceCapability | undefined {
	const value = client?.initializeResult?.capabilities.experimental?.veroscriptModuleEnvironment;
	if (!value || typeof value.moduleSourceMethod !== 'string' || !value.moduleSourceMethod) return undefined;
	if (value.dynamicModuleSources !== true && typeof value.compileFingerprint !== 'string') return undefined;
	return value;
}

function snapshotFor(source: string, value: ModuleSourceCapability | undefined): ModuleSourceSnapshot | undefined {
	if (!source.startsWith('veroscript-module:')) return undefined;
	if (value?.dynamicModuleSources === true) {
		const separator = source.indexOf('?');
		if (separator < 0) return undefined;
		// Parse the original wire URI so delimiters escaped in project paths stay escaped.
		const query = new URLSearchParams(source.slice(separator + 1));
		const compileFingerprint = query.get('compileFingerprint');
		const project = query.get('project');
		const generation = query.get('generation');
		if (!compileFingerprint || !project || !generation || !query.get('session') || !query.get('snapshot')) return undefined;
		return { compileFingerprint, project, generation };
	}
	return value?.compileFingerprint ? { compileFingerprint: value.compileFingerprint } : undefined;
}

/** Routes immutable module snapshots to the language server that returned them. */
export class ModuleSources implements vscode.Disposable, vscode.TextDocumentContentProvider {
	constructor() {
		this.provider = vscode.workspace.registerTextDocumentContentProvider('veroscript-module', this);
		this.documents = vscode.workspace.onDidOpenTextDocument(document => {
			if (this.owner(document.uri) && document.languageId !== 'veroscript') {
				// Module identities need not have a .vs suffix. Honor the source
				// language even when filename-based editor detection chose plaintext.
				void vscode.languages.setTextDocumentLanguage(document, 'veroscript').then(undefined, error => {
					if (!document.isClosed) {
						console.error(error);
					}
				});
			}
		});
	}

	register(origin: string, client: ModuleSourceClient): vscode.Disposable {
		this.clients.get(origin)?.states.dispose();
		const registration: ModuleSourceRegistration = {
			client, lifetime: randomUUID(),
			states: client.onDidChangeState(event => {
				// Automatic restarts reuse the client and can retain the fingerprint.
				// A pending response must never cross the native connection lifetime.
				if (event.newState === State.Starting) {
					registration.lifetime = randomUUID();
				}
			})
		};
		this.clients.set(origin, registration);
		return new vscode.Disposable(() => {
			registration.states.dispose();
			if (this.clients.get(origin) === registration) {
				this.clients.delete(origin);
			}
		});
	}

	uriConverters(origin: string) {
		return {
			protocol2Code: (value: string): vscode.Uri => {
				const uri = vscode.Uri.parse(value);
				if (uri.scheme !== 'veroscript-module') return uri;
				const registration = this.clients.get(origin);
				const snapshot = snapshotFor(value, capability(registration?.client));
				// Identical native URIs can refer to different modules in two roots.
				// Keep the server lifetime and compile snapshot in the editor identity.
				return uri.with({ query: new URLSearchParams({ origin, source: value,
					lifetime: registration?.lifetime ?? '',
					snapshot: snapshot?.compileFingerprint ?? '' }).toString() });
			},
			code2Protocol: (uri: vscode.Uri): string => {
				if (uri.scheme !== 'veroscript-module') return uri.toString();
				const parameters = new URLSearchParams(uri.query);
				return parameters.get('origin') === origin ? parameters.get('source') ?? uri.toString() : uri.toString();
			}
		};
	}

	owner(uri: vscode.Uri): ModuleSourceClient | undefined {
		return this.select(uri)?.registration.client;
	}

	async provideTextDocumentContent(uri: vscode.Uri, token: vscode.CancellationToken): Promise<string> {
		const selected = this.select(uri);
		const unavailable = () => new Error(vscode.l10n.t('The module source is unavailable or its snapshot has changed. Navigate to it again from the owning workspace.'));
		if (!selected) {
			throw unavailable();
		}
		if (token.isCancellationRequested) {
			throw new vscode.CancellationError();
		}
		const { registration, lifetime, method, source, snapshot } = selected;
		let result: ModuleSource | null;
		try {
			result = await registration.client.sendRequest<ModuleSource | null>(method, { uri: source }, token);
		}
		catch (error)
		{
			if (token.isCancellationRequested) {
				throw new vscode.CancellationError();
			}
			if (error instanceof ResponseError && error.code === LSPErrorCodes.ContentModified) {
				throw unavailable();
			}
			throw error;
		}
		if (token.isCancellationRequested) {
			throw new vscode.CancellationError();
		}
		const current = this.select(uri);
		if (current?.registration !== registration || current.lifetime !== lifetime || current.method !== method
			|| !result || result.uri !== source || result.compileFingerprint !== snapshot.compileFingerprint
			|| (snapshot.project !== undefined && (result.project !== snapshot.project || result.generation !== snapshot.generation))
			|| result.readOnly !== true || result.languageId !== 'veroscript' || typeof result.text !== 'string') {
			throw unavailable();
		}
		return result.text;
	}

	dispose(): void {
		for (const registration of this.clients.values()) {
			registration.states.dispose();
		}
		this.clients.clear();
		this.documents.dispose();
		this.provider.dispose();
	}

	private select(uri: vscode.Uri): ModuleSourceSelection | undefined {
		if (uri.scheme !== 'veroscript-module') return undefined;
		const parameters = new URLSearchParams(uri.query);
		const registration = this.clients.get(parameters.get('origin') ?? '');
		if (!registration || registration.client.state !== State.Running || parameters.get('lifetime') !== registration.lifetime) return undefined;
		const source = parameters.get('source');
		const value = capability(registration.client);
		const snapshot = source ? snapshotFor(source, value) : undefined;
		if (!source || !value || !snapshot || parameters.get('snapshot') !== snapshot.compileFingerprint) return undefined;
		return { registration, lifetime: registration.lifetime, method: value.moduleSourceMethod, source, snapshot };
	}

	private readonly clients = new Map<string, ModuleSourceRegistration>();
	private readonly provider: vscode.Disposable;
	private readonly documents: vscode.Disposable;
}
