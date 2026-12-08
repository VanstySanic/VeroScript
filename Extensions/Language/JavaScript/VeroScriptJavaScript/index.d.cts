// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export type Backend = 'vm' | 'mixed' | 'jit';
export type RunMode = 'script' | 'eval' | 'evalOnce';
export type Integer = number | bigint;
export type Scalar = number | bigint | boolean | string | null | undefined;
export type Input = Value | Scalar;
export type ScalarKind = 'undefined' | 'null' | 'boolean' | 'int8' | 'uint8' | 'int16' | 'uint16' |
	'int32' | 'uint32' | 'int64' | 'uint64' | 'float' | 'double' | 'string' | 'wstring';
export type SequenceKind = 'array' | 'queue' | 'stack' | 'deque' | 'priorityQueue';
export type MapKind = 'map' | 'orderedMap' | 'multiMap' | 'orderedMultiMap';
export type SetKind = 'set' | 'multiSet' | 'orderedMultiSet';
export type ValueKind = ScalarKind | SequenceKind | MapKind | SetKind | 'nativeArray' | 'enum' |
	'object' | 'hostObject' | 'function' | 'variant' | 'channel';

export interface SessionConfig {
	backend?: Backend;
	importPaths?: readonly string[];
	implicitImports?: readonly string[];
	stdlibPaths?: readonly string[];
	scriptArgs?: readonly string[];
	defines?: readonly string[];
	sourceOverlays?: readonly { path: string; source: string }[];
	bytecodeCacheDirectory?: string;
	useBytecodeCache?: boolean;
	allowCircularImports?: boolean;
	allowProjectWideAccess?: boolean;
	maxCallDepth?: Integer;
	maxInstructions?: Integer;
	timeoutMilliseconds?: Integer;
	executionControl?: boolean;
	allowedScriptCapabilities?: Integer;
}

export interface SessionOptions extends SessionConfig {
	vmBackend?: string;
	jitBackend?: string;
	hotReload?: boolean;
}

export interface Diagnostic {
	message: string;
	messageId: string;
	formattedMessage: string;
	arguments: string[];
	fileLabel: string;
	line: number;
	column: number;
	severity: 0 | 1 | 2 | 3;
}

export interface RunResult {
	success: boolean;
	exitRequested: boolean;
	exitCode: number;
	diagnostics: Diagnostic[];
}

export interface VeroScriptError extends Error {
	readonly name: 'VeroScriptError';
	readonly status: number;
	/** The exact script exit code for a value-returning call interrupted by exit(code). */
	readonly exitCode?: number;
}

export interface PackageBuildOptions {
	kind?: 'application' | 'library';
	name?: string;
	version?: Integer;
	stripDebugInfo?: boolean;
}

export interface VmInfo {
	id: string;
	version: string;
	target: string;
	libraryPath: string;
	capabilities: bigint;
	selected: boolean;
	frozen: boolean;
}

export interface JitInfo {
	id: string;
	target: string;
	capabilities: bigint;
	nativeCode: boolean;
}

export interface ReloadStatus {
	state: 0 | 1 | 2 | 3 | 4 | 5 | 6;
	operationId: bigint;
	previousGeneration: bigint;
	candidateGeneration: bigint;
	currentGeneration: bigint;
	committedGeneration: bigint;
}

export type NativeScalar = 'void' | 'bool' | 'int' | 'uint' | 'int8' | 'uint8' |
	'int16' | 'uint16' | 'int64' | 'uint64' | 'float' | 'double' | 'string' | 'variant';

export type NativeType = NativeScalar | {
	kind: NativeScalar | SequenceKind | MapKind | SetKind | 'hostObject' | 'function' | 'enum' | 'channel';
	name?: string;
	typeArguments?: readonly NativeType[];
};

export type NativeParameter = NativeType | { type: NativeType; name?: string; mode?: 'value' | 'ref' | 'constRef' };
export type HostCallback = (args: readonly Value[], context: CallContext) => Input | void;
export interface ValueInfo { kind: ValueKind; typeName: string; isNull: boolean }

export class Value {
	constructor(value?: Input, kind?: ScalarKind);
	static enumeration(typeName: string, value: Integer): Value;
	static fromBytes(bytes: Uint8Array): Value;
	static sequence(kind: SequenceKind, elementType: string, items?: readonly Input[]): Value;
	static set(kind: SetKind, elementType: string, items?: readonly Input[]): Value;
	static map(kind: MapKind, keyType: string, valueType: string, entries?: Iterable<readonly [Input, Input]>): Value;
	get kind(): ValueKind;
	get typeName(): string;
	get isNull(): boolean;
	get size(): bigint;
	get value(): Scalar;
	set value(value: Input);
	get bytes(): Uint8Array;
	inspect(): ValueInfo;
	set(value: Input, kind?: ScalarKind): void;
	dispose(): void;
	clone(): Value;
	at(index: Integer): Value;
	lookup(key: Input): Value | undefined;
	has(key: Input): boolean;
	unpackVariant(): { typeName: string; value: Value } | undefined;
}

export class CallContext {
	private constructor();
	get receiver(): object | undefined;
	getHostObject(value: Value): object;
	/** Calls a script function. On exit(code), throws a VeroScriptError with exitCode and leaves ref arguments unchanged. */
	call(name: string, ...args: Input[]): Value;
	/** Invokes a script function value. Script exit follows {@link CallContext.call}. */
	invoke(callable: Value, ...args: Input[]): Value;
}

export class Callable {
	private constructor();
	get isValid(): boolean;
	dispose(): void;
	/** Invokes the retained callable. Script exit follows {@link Session.call}. */
	invoke(...args: Input[]): Value;
}

export interface HostMemberOptions {
	documentation?: string;
	const?: boolean;
}

export interface ClassBindingDefinition {
	documentation?: string;
	constructors?: readonly (HostMemberOptions & { parameters?: readonly NativeParameter[] })[];
	members?: readonly (HostMemberOptions & {
		kind: 'method' | 'staticMethod' | 'getter' | 'setter' | 'field';
		name: string;
		source?: string;
		type: NativeType;
		parameters?: readonly NativeParameter[];
		readOnly?: boolean;
	})[];
}

export class HostClass {
	private constructor();
	get name(): string;
	get type(): { kind: 'hostObject'; name: string };
	create(object: object): Value;
	bind(instance: object): Value;
	bindPrototype(constructor: Function, definition?: ClassBindingDefinition): this;
	registerConstructor(
		parameters: readonly NativeParameter[],
		construct: (arguments_: readonly Value[], context: CallContext) => object,
		options?: HostMemberOptions
	): void;
	registerMember(kind: 'method' | 'staticMethod' | 'getter' | 'setter', name: string,
		returnType: NativeType, parameters: readonly NativeParameter[], callback: HostCallback, options?: HostMemberOptions): void;
}

export class Session {
	constructor(options?: SessionOptions);
	close(): void;
	configure(options?: SessionConfig): void;
	clear(): void;
	loadSource(source: string, fileLabel?: string): RunResult;
	loadFile(path: string): RunResult;
	run(mode?: RunMode): RunResult;
	reload(): RunResult;
	get isLoaded(): boolean;
	get diagnostics(): Diagnostic[];
	get reloadStatus(): ReloadStatus;
	setHotReload(enabled: boolean): void;
	setInput(input: string): void;
	drainOutput(): string[];
	requestCancel(): void;
	setVmBackend(selection: string): void;
	setJitBackend(selection: string): void;
	get vmBackend(): VmInfo;
	get jitBackend(): JitInfo;
	get jitStatistics(): Readonly<Record<string, bigint>>;
	loadPackage(bytes: Uint8Array, logicalPath: string): RunResult;
	reloadPackage(bytes: Uint8Array, logicalPath: string): RunResult;
	buildPackage(path: string, options?: PackageBuildOptions): RunResult & { bytes?: Uint8Array };
	/**
	 * Calls a script function. On exit(code), throws a VeroScriptError with the
	 * exact exitCode. Host reference arguments retain their values.
	 * {@link Session.run} exposes exitRequested and exitCode in its result.
	 */
	call(name: string, ...args: Input[]): Value;
	/** Constructs an object. Script exit follows {@link Session.call}. */
	construct(typeName: string, ...args: Input[]): Value;
	/** Calls a method. Script exit follows {@link Session.call}. */
	callMethod(object: Value, method: string, ...args: Input[]): Value;
	getField(object: Value, name: string): Value;
	setField(object: Value, name: string, value: Input): void;
	getGlobal(name: string): Value;
	setGlobal(name: string, value: Input): void;
	variant(typeName?: string, payload?: Input): Value;
	exportReflection(): unknown;
	exportBindings(): unknown;
	registerFunction(name: string, returnType: NativeType, parameters: readonly NativeParameter[],
		callback: HostCallback, options?: { documentation?: string }): void;
	bindFunction(name: string, returnType: NativeType, parameters: readonly NativeParameter[],
		callback: Function, options?: { documentation?: string }): void;
	registerClass(name: string, options?: { documentation?: string }): HostClass;
	bindClass(name: string, constructor: Function, definition?: ClassBindingDefinition): HostClass;
	registeredClass(name: string): HostClass | undefined;
	getHostObject(value: Value): object;
	retainCallable(value: Value, options?: { weakThis?: boolean }): Callable;
}

export function runtimeInfo(): { version: string; platform: string; abiVersion: number; capabilities: bigint };
export const localization: {
	readonly language: string;
	setLanguage(languageTag: string): void;
	availableLanguages(): string[];
	loadCatalogs(directory?: string): void;
};
export const version: string;
