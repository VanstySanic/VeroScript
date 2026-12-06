// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import type { ProjectOptions, SourceScalar } from '../VeroScriptTypeScriptFrontend/index.mjs';

export interface ScriptClassSelection {
	name: string;
	construct?: boolean;
	fields?: readonly { name: string; writable?: boolean }[];
	methods?: readonly string[];
	staticMethods?: readonly string[];
}
export interface ScriptBindingOptions { functions?: readonly string[]; classes?: readonly ScriptClassSelection[] }
export interface HostBindingOptions extends ProjectOptions { moduleSpecifier: string; namespace?: string }
export interface HostCatalogSignature {
	name: string;
	returnType: SourceScalar | 'void' | 'object';
	returnHostTypeName: string;
	paramNames: string[];
	paramTypes: (SourceScalar | 'object')[];
	paramHostTypeNames: string[];
}
export interface HostBindingCatalog {
	version: 1;
	functions: HostCatalogSignature[];
	types: {
		name: string;
		kind: 'class';
		members: (HostCatalogSignature & {
			kind: 'constructor' | 'method' | 'staticMethod' | 'propertyGetter' | 'propertySetter';
			constMethod?: boolean;
		})[];
	}[];
}
export declare function generateScriptBindings(reflection: unknown, options?: ScriptBindingOptions): string;
export declare function generateHostBindings(entryPath: string, options: HostBindingOptions): { code: string; catalog: HostBindingCatalog };
