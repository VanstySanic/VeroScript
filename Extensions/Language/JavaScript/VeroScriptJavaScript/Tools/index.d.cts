// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import type { ClassBindingDefinition, HostClass, NativeParameter, NativeType, Session } from '../index.cjs';

export interface SourceLocation { file: string; line: number; column: number; start: number; end: number }
export class SourceError extends Error {
	readonly code: string;
	readonly location?: SourceLocation;
	constructor(code: string, message: string, location?: SourceLocation);
}
export interface TypeReference { name: string; arguments?: TypeReference[] }
export interface Parameter { name: string; type: TypeReference; location: SourceLocation }
export interface CallableDeclaration {
	kind: 'function' | 'constructor' | 'method' | 'staticMethod' | 'getter' | 'setter';
	name: string;
	parameters: Parameter[];
	returns: TypeReference;
	location: SourceLocation;
	documentation: string;
	exported?: boolean;
	static?: boolean;
}
export interface FieldDeclaration {
	kind: 'field'; name: string; type: TypeReference; static: boolean; readOnly: boolean;
	location: SourceLocation; documentation: string;
}
export interface ClassDeclaration {
	kind: 'class'; name: string; extends: boolean; exported: boolean; location: SourceLocation; documentation: string;
	members: (CallableDeclaration | FieldDeclaration | { kind: 'private'; name: string; location: SourceLocation })[];
}
export interface FrontendModule {
	kind: 'veroscript.javascript-frontend'; version: string; fileName: string;
	imports: { specifier: string; location: SourceLocation; names: { imported: string; local: string }[] }[];
	declarations: (CallableDeclaration | ClassDeclaration)[];
}
export interface SourceOptions { fileName?: string; typescript?: object }
export function parseSource(source: string, options?: SourceOptions): FrontendModule;
export interface TranspiledSource { source: string; sourceMap: { generatedLine: number; source: SourceLocation }[] }
/**
 * Translates the typed JavaScript subset. BigInt storage and arithmetic use
 * explicit int64 (-2^63 through 2^63 - 1) or uint64 (0 through 2^64 - 1).
 * Binary arithmetic and comparisons accept nonnegative BigInt literals in
 * range with uint64 operands. Mixed int64 and uint64 operands report a source error.
 */
export function transpileSource(source: string, options?: SourceOptions & { moduleName?: string }): TranspiledSource;
/** Uses the same scalar rules as {@link transpileSource} across project imports. */
export function transpileProject(inputs: Iterable<{ path: string; source: string }>, entry: string, options?: SourceOptions):
	{ entry: string; files: (TranspiledSource & { path: string; namespace: string })[] };
export interface BindGenOptions extends SourceOptions { namespace?: string; toolsModule?: string }
export interface BindingSpec {
	kind: 'veroscript.javascript-host-bindings'; version: string;
	functions: { name: string; source: string; type: NativeType; parameters: NativeParameter[]; documentation: string }[];
	types: (ClassBindingDefinition & { name: string; source: string })[];
}
export function bindingSpec(source: string, options?: BindGenOptions): BindingSpec;
export function generateBindings(source: string, options?: BindGenOptions): { spec: BindingSpec; source: string };
export function applyBindings(session: Session, spec: BindingSpec, hostModule: object): Map<string, HostClass>;
export function bindingCatalog(session: Session, spec: BindingSpec): unknown;
export function compileAot(sourcePath: string, options?: {
	executable?: string; timeoutMilliseconds?: number; importPaths?: readonly string[];
	stdlibPaths?: readonly string[]; defines?: readonly string[];
}): string;
export function packageLauncher(bytes: Uint8Array, options?: { logicalPath?: string }): string;
export const version: string;
