// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

/**
 * React Native Pure C++ Turbo Native Module specification for VeroScript.
 *
 * 64-bit signed/unsigned integers cross the JSI/Codegen boundary as exact
 * base-10 strings so values outside IEEE-754 safe integer range (2^53 - 1)
 * round-trip without precision loss. Byte payloads cross as standard Base64.
 */

export type Int64String = string;
export type Uint64String = string;
export type Base64Bytes = string;

export type MobileScalarKind =
	| 'undefined'
	| 'null'
	| 'boolean'
	| 'int8'
	| 'uint8'
	| 'int16'
	| 'uint16'
	| 'int32'
	| 'uint32'
	| 'int64'
	| 'uint64'
	| 'float'
	| 'double'
	| 'string'
	| 'bytes';

export interface EncodedMobileValue {
	kind: MobileScalarKind;
	booleanValue?: boolean;
	numberValue?: number;
	int64Value?: Int64String;
	uint64Value?: Uint64String;
	stringValue?: string;
	bytesBase64?: Base64Bytes;
}

export interface MobileDiagnostic {
	message: string;
	messageId: string;
	fileLabel: string;
	line: number;
	column: number;
	severity: number;
}

export interface MobileRunResult {
	success: boolean;
	exitRequested: boolean;
	exitCode: number;
	diagnostics: MobileDiagnostic[];
}

export interface MobileRuntimeInfo {
	version: string;
	platform: string;
	abiVersion: number;
	capabilities: Uint64String;
	executionBackend: 'vm';
}

export interface MobileSessionConfig {
	stdlibPaths?: string[];
	importPaths?: string[];
	defines?: string[];
	maxCallDepth?: Uint64String;
	maxInstructions?: Uint64String;
	timeoutMilliseconds?: Uint64String;
}

export interface NativeCallbackSpec {
	name: string;
	returnType: string;
	parameterTypes: string[];
	refParameterIndices: number[];
}

export interface NativeCallbackInvocation {
	callbackId: number;
	arguments: EncodedMobileValue[];
	callNested: (name: string, args: EncodedMobileValue[]) => EncodedMobileValue;
	setRefArgument: (index: number, value: EncodedMobileValue) => void;
}

export interface Spec {
	runtimeInfo(): MobileRuntimeInfo;
	getLanguage(): string;
	setLanguage(languageTag: string): void;
	loadCatalogs(directory: string): void;

	createSession(config: MobileSessionConfig): number;
	destroySession(sessionId: number): void;
	destroyAllSessions(): void;

	loadSource(sessionId: number, source: string, fileLabel: string): MobileRunResult;
	run(sessionId: number, mode: string): MobileRunResult;
	callFunction(sessionId: number, name: string, args: EncodedMobileValue[]): EncodedMobileValue;

	registerSyncCallback(
		sessionId: number,
		spec: NativeCallbackSpec,
		handler: (invocation: NativeCallbackInvocation) => EncodedMobileValue
	): void;

	drainOutput(sessionId: number): string[];
	drainAsyncEvents(sessionId: number): string[];
}
