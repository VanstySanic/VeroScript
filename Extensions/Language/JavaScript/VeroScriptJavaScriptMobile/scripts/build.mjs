// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { stripTypeScriptTypes } from 'node:module';

const rootDir = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const srcDir = path.join(rootDir, 'src');
const distDir = path.join(rootDir, 'dist');

fs.mkdirSync(distDir, { recursive: true });

const nativeSpecTs = fs.readFileSync(path.join(srcDir, 'NativeVeroScript.ts'), 'utf8');
const indexTs = fs.readFileSync(path.join(srcDir, 'index.ts'), 'utf8');

// 1. Emit ESM: dist/index.mjs
// Strip type-only imports/exports cleanly and transpile TS syntax via Node's built-in stripper.
const strippedMjs = stripTypeScriptTypes(indexTs, { mode: 'transform' })
	.replace(/^\s*import\s+type\s+\{[\s\S]*?\}\s+from\s+['"]\.\/NativeVeroScript['"];?\s*$/gm, '')
	.replace(/^\s*export\s+type\s+\{[\s\S]*?\};?\s*$/gm, '')
	.replace(/\n{3,}/g, '\n\n')
	.trimStart();

fs.writeFileSync(path.join(distDir, 'index.mjs'), strippedMjs + (strippedMjs.endsWith('\n') ? '' : '\n'), 'utf8');

// 2. Emit CommonJS: dist/index.cjs
const exportedNames = [];
const cjsBody = strippedMjs
	.replace(/^export\s+(const|let|var)\s+([A-Za-z0-9_$]+)/gm, (_m, kw, name) => {
		exportedNames.push(name);
		return `${kw} ${name}`;
	})
	.replace(/^export\s+function\s+([A-Za-z0-9_$]+)/gm, (_m, name) => {
		exportedNames.push(name);
		return `function ${name}`;
	})
	.replace(/^export\s+class\s+([A-Za-z0-9_$]+)/gm, (_m, name) => {
		exportedNames.push(name);
		return `class ${name}`;
	});

const cjsExports = exportedNames.map(name => `\t${name},`).join('\n');
const cjsContent = `'use strict';\n\n${cjsBody.trimEnd()}\n\nmodule.exports = {\n${cjsExports}\n};\n`;
fs.writeFileSync(path.join(distDir, 'index.cjs'), cjsContent, 'utf8');

// 3. Emit TypeScript declarations: dist/index.d.ts
const dtsContent = `// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

${nativeSpecTs.replace(/^\/\/ SPDX-.*\r?\n/gm, '').trim()}

export declare const INT64_MIN: bigint;
export declare const INT64_MAX: bigint;
export declare const UINT64_MAX: bigint;

export type MobileInput = MobileValue | boolean | number | bigint | string | Uint8Array | null | undefined;

export declare class VeroScriptMobileError extends Error {
	public readonly status: number;
	public readonly exitCode?: number;
	public constructor(message: string, status?: number, exitCode?: number);
}

export declare function encodeBytesBase64(bytes: Uint8Array): Base64Bytes;
export declare function decodeBytesBase64(encoded: Base64Bytes): Uint8Array;
export declare function formatInt64(value: number | bigint | string): Int64String;
export declare function formatUint64(value: number | bigint | string): Uint64String;

export declare class MobileValue {
	public readonly encoded: EncodedMobileValue;
	public constructor(encoded: EncodedMobileValue);
	public static int64(value: number | bigint | string): MobileValue;
	public static uint64(value: number | bigint | string): MobileValue;
	public static fromBytes(bytes: Uint8Array): MobileValue;
	public static from(input: MobileInput): MobileValue;
	public get kind(): MobileScalarKind;
	public get value(): boolean | number | bigint | string | Uint8Array | null | undefined;
	public get bytes(): Uint8Array;
}

export declare class MobileCallContext {
	public constructor(invocation: NativeCallbackInvocation);
	public invalidate(): void;
	public setRefArgument(index: number, value: MobileInput): void;
	public call(name: string, ...args: MobileInput[]): MobileValue;
}

export type MobileHostCallback = (args: readonly MobileValue[], context: MobileCallContext) => MobileInput | void;

export declare function setNativeBridgeForTesting(bridge: Spec | null): void;

export declare class MobileSession {
	public constructor(config?: MobileSessionConfig);
	public close(): void;
	public loadSource(source: string, fileLabel?: string): MobileRunResult;
	public run(mode?: 'script' | 'eval' | 'evalOnce'): MobileRunResult;
	public call(name: string, ...args: MobileInput[]): MobileValue;
	public registerFunction(
		name: string,
		returnType: string,
		parameterTypes: readonly string[],
		callback: MobileHostCallback,
		refParameterIndices?: readonly number[]
	): void;
	public drainOutput(): string[];
	public drainAsyncEvents(): string[];
}

export declare function runtimeInfo(): MobileRuntimeInfo;
export declare function destroyAllSessions(): void;

export declare const localization: Readonly<{
	readonly language: string;
	setLanguage(languageTag: string): void;
	loadCatalogs(directory: string): void;
}>;
`;

fs.writeFileSync(path.join(distDir, 'index.d.ts'), dtsContent, 'utf8');
console.log('Built dist/index.mjs, dist/index.cjs, dist/index.d.ts');
