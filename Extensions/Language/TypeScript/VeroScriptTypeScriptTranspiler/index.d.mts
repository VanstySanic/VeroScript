// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import type { ProjectOptions, SourceScalar } from '../VeroScriptTypeScriptFrontend/index.mjs';

export interface SourceMapping { generatedLine: number; source: string; line: number; column: number }
export interface TranspiledModule { fileName: string; code: string; mappings: readonly SourceMapping[] }
export type TranspiledType = SourceScalar | { readonly className: string };
export interface TranspiledParameter { name: string; type: TranspiledType }
export interface TranspiledExport {
	source: string;
	module: string;
	name: string;
	scriptName: string;
	parameters: TranspiledParameter[];
	returnType: TranspiledType | 'void';
}
export interface TranspiledClass {
	source: string;
	name: string;
	scriptName: string;
	constructorParameters?: TranspiledParameter[];
	members: (
		{ name: string; scriptName: string; static: boolean } & (
			| { kind: 'field'; type: TranspiledType; readOnly: boolean }
			| { kind: 'method'; parameters: TranspiledParameter[]; returnType: TranspiledType | 'void' }
		)
	)[];
}
export interface Transpilation {
	entry: string;
	modules: readonly TranspiledModule[];
	exports: readonly TranspiledExport[];
	classes: readonly TranspiledClass[];
}
export interface TranspileOptions extends ProjectOptions { moduleName?: string }
export declare function transpileProject(entryPath: string, options?: TranspileOptions): Transpilation;
