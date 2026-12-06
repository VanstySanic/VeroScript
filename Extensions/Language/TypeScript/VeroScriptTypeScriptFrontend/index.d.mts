// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import type ts from 'typescript';

export interface SourceDiagnostic {
	readonly message: string;
	readonly file?: string;
	readonly line?: number;
	readonly column?: number;
	readonly code?: number;
}
export declare class TypeScriptSourceError extends Error {
	constructor(diagnostics: readonly SourceDiagnostic[]);
	readonly diagnostics: readonly SourceDiagnostic[];
}
export interface ProjectOptions { projectRoot?: string; tsconfig?: string }
export interface TypeScriptProject {
	root: string;
	source: ts.SourceFile;
	// Keys are implementation modules. Explicit projects can have declaration-only import edges.
	modules: ReadonlyMap<ts.SourceFile, readonly { node: ts.ImportDeclaration; target: ts.SourceFile }[]>;
	checker: ts.TypeChecker;
}
export type SourceScalar = 'double' | 'string' | 'bool';
export interface SourceSignature {
	name: string;
	exported: boolean;
	parameters: { name: string; type: SourceScalar }[];
	returnType: SourceScalar | 'void';
}
export declare function prepareProject(entryPath: string, options?: ProjectOptions): TypeScriptProject;
export declare function unsupported(node: ts.Node, message: string): never;
export declare function symbolOf(checker: ts.TypeChecker, node: ts.Node): ts.Symbol | undefined;
export declare function scalarType(checker: ts.TypeChecker, node: ts.Node): SourceScalar | 'void';
export declare function functionSignature(checker: ts.TypeChecker, node: ts.FunctionDeclaration): SourceSignature;

export interface DeclarationParameter { name: string; type: string }
export type InspectedMember =
	| { kind: 'field'; name: string; static: boolean; type: string; readOnly: boolean }
	| { kind: 'method' | 'getter' | 'setter'; name: string; static: boolean; parameters: DeclarationParameter[]; returnType: string };
export type InspectedDeclaration =
	| { kind: 'function'; name: string; parameters: DeclarationParameter[]; returnType: string }
	| { kind: 'class'; name: string; constructorParameters?: DeclarationParameter[]; members: InspectedMember[] };
export declare function inspectDeclarations(entryPath: string, options?: ProjectOptions): InspectedDeclaration[];
