// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import type {
	Base64Bytes,
	EncodedMobileValue,
	Int64String,
	MobileDiagnostic,
	MobileRunResult,
	MobileRuntimeInfo,
	MobileScalarKind,
	MobileSessionConfig,
	NativeCallbackInvocation,
	Spec,
	Uint64String,
} from './NativeVeroScript';

export type {
	Base64Bytes,
	EncodedMobileValue,
	Int64String,
	MobileDiagnostic,
	MobileRunResult,
	MobileRuntimeInfo,
	MobileScalarKind,
	MobileSessionConfig,
	Spec,
	Uint64String,
};

export const INT64_MIN = -9223372036854775808n;
export const INT64_MAX = 9223372036854775807n;
export const UINT64_MAX = 18446744073709551615n;

export type MobileInput = MobileValue | boolean | number | bigint | string | Uint8Array | null | undefined;

export class VeroScriptMobileError extends Error {
	public readonly status: number;
	public readonly exitCode?: number;

	public constructor(message: string, status = -1, exitCode?: number) {
		super(message);
		this.name = 'VeroScriptError';
		this.status = status;
		this.exitCode = exitCode;
	}
}

const BASE64_CHARS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';

export function encodeBytesBase64(bytes: Uint8Array): Base64Bytes {
	let out = '';
	for (let i = 0; i < bytes.length; i += 3) {
		const b0 = bytes[i];
		const has1 = i + 1 < bytes.length;
		const has2 = i + 2 < bytes.length;
		const b1 = has1 ? bytes[i + 1] : 0;
		const b2 = has2 ? bytes[i + 2] : 0;
		const triple = (b0 << 16) | (b1 << 8) | b2;
		out += BASE64_CHARS[(triple >> 18) & 0x3f];
		out += BASE64_CHARS[(triple >> 12) & 0x3f];
		out += has1 ? BASE64_CHARS[(triple >> 6) & 0x3f] : '=';
		out += has2 ? BASE64_CHARS[triple & 0x3f] : '=';
	}
	return out;
}

export function decodeBytesBase64(encoded: Base64Bytes): Uint8Array {
	const cleaned = encoded.trim();
	if (cleaned.length === 0) {
		return new Uint8Array(0);
	}
	if (cleaned.length % 4 !== 0) {
		throw new RangeError('Invalid Base64 byte payload length');
	}
	const padding = cleaned.endsWith('==') ? 2 : cleaned.endsWith('=') ? 1 : 0;
	const byteLength = (cleaned.length / 4) * 3 - padding;
	const out = new Uint8Array(byteLength);
	let outIndex = 0;
	for (let i = 0; i < cleaned.length; i += 4) {
		const c0 = BASE64_CHARS.indexOf(cleaned[i]);
		const c1 = BASE64_CHARS.indexOf(cleaned[i + 1]);
		const c2 = cleaned[i + 2] === '=' ? 0 : BASE64_CHARS.indexOf(cleaned[i + 2]);
		const c3 = cleaned[i + 3] === '=' ? 0 : BASE64_CHARS.indexOf(cleaned[i + 3]);
		if (c0 < 0 || c1 < 0 || c2 < 0 || c3 < 0) {
			throw new RangeError('Invalid Base64 character in byte payload');
		}
		const triple = (c0 << 18) | (c1 << 12) | (c2 << 6) | c3;
		if (outIndex < byteLength) out[outIndex++] = (triple >> 16) & 0xff;
		if (outIndex < byteLength) out[outIndex++] = (triple >> 8) & 0xff;
		if (outIndex < byteLength) out[outIndex++] = triple & 0xff;
	}
	return out;
}

export function formatInt64(value: number | bigint | string): Int64String {
	const parsed = typeof value === 'bigint' ? value : BigInt(value);
	if (parsed < INT64_MIN || parsed > INT64_MAX) {
		throw new RangeError(`int64 value out of range: ${parsed.toString()}`);
	}
	return parsed.toString(10);
}

export function formatUint64(value: number | bigint | string): Uint64String {
	const parsed = typeof value === 'bigint' ? value : BigInt(value);
	if (parsed < 0n || parsed > UINT64_MAX) {
		throw new RangeError(`uint64 value out of range: ${parsed.toString()}`);
	}
	return parsed.toString(10);
}

export class MobileValue {
	public readonly encoded: EncodedMobileValue;

	public constructor(encoded: EncodedMobileValue) {
		this.encoded = encoded;
	}

	public static int64(value: number | bigint | string): MobileValue {
		return new MobileValue({ kind: 'int64', int64Value: formatInt64(value) });
	}

	public static uint64(value: number | bigint | string): MobileValue {
		return new MobileValue({ kind: 'uint64', uint64Value: formatUint64(value) });
	}

	public static fromBytes(bytes: Uint8Array): MobileValue {
		return new MobileValue({ kind: 'bytes', bytesBase64: encodeBytesBase64(bytes) });
	}

	public static from(input: MobileInput): MobileValue {
		if (input instanceof MobileValue) {
			return input;
		}
		if (input === undefined) {
			return new MobileValue({ kind: 'undefined' });
		}
		if (input === null) {
			return new MobileValue({ kind: 'null' });
		}
		if (typeof input === 'boolean') {
			return new MobileValue({ kind: 'boolean', booleanValue: input });
		}
		if (typeof input === 'bigint') {
			if (input >= 0n && input > INT64_MAX) {
				return MobileValue.uint64(input);
			}
			return MobileValue.int64(input);
		}
		if (typeof input === 'number') {
			if (Number.isInteger(input) && input >= -2147483648 && input <= 2147483647) {
				return new MobileValue({ kind: 'int32', numberValue: input });
			}
			return new MobileValue({ kind: 'double', numberValue: input });
		}
		if (typeof input === 'string') {
			return new MobileValue({ kind: 'string', stringValue: input });
		}
		if (input instanceof Uint8Array) {
			return MobileValue.fromBytes(input);
		}
		throw new TypeError('Unsupported VeroScript mobile value');
	}

	public get kind(): MobileScalarKind {
		return this.encoded.kind;
	}

	public get value(): boolean | number | bigint | string | Uint8Array | null | undefined {
		switch (this.encoded.kind) {
		case 'undefined':
			return undefined;
		case 'null':
			return null;
		case 'boolean':
			return Boolean(this.encoded.booleanValue);
		case 'int64':
			return BigInt(this.encoded.int64Value ?? '0');
		case 'uint64':
			return BigInt(this.encoded.uint64Value ?? '0');
		case 'string':
			return this.encoded.stringValue ?? '';
		case 'bytes':
			return decodeBytesBase64(this.encoded.bytesBase64 ?? '');
		default:
			return this.encoded.numberValue ?? 0;
		}
	}

	public get bytes(): Uint8Array {
		if (this.encoded.kind !== 'bytes') {
			throw new TypeError(`Expected a bytes value, got '${this.encoded.kind}'`);
		}
		return decodeBytesBase64(this.encoded.bytesBase64 ?? '');
	}
}

export class MobileCallContext {
	readonly #invocation: NativeCallbackInvocation;
	#active = true;

	public constructor(invocation: NativeCallbackInvocation) {
		this.#invocation = invocation;
	}

	public invalidate(): void {
		this.#active = false;
	}

	#ensureActive(): void {
		if (!this.#active) {
			throw new VeroScriptMobileError('The VeroScript callback context has returned');
		}
	}

	public setRefArgument(index: number, value: MobileInput): void {
		this.#ensureActive();
		this.#invocation.setRefArgument(index, MobileValue.from(value).encoded);
	}

	public call(name: string, ...args: MobileInput[]): MobileValue {
		this.#ensureActive();
		const encodedArgs = args.map(arg => MobileValue.from(arg).encoded);
		return new MobileValue(this.#invocation.callNested(name, encodedArgs));
	}
}

export type MobileHostCallback = (args: readonly MobileValue[], context: MobileCallContext) => MobileInput | void;

let activeNativeBridge: Spec | null = null;

export function setNativeBridgeForTesting(bridge: Spec | null): void {
	activeNativeBridge = bridge;
}

function getNativeBridge(): Spec {
	if (activeNativeBridge !== null) {
		return activeNativeBridge;
	}
	const globalRef = globalThis as Record<string, unknown>;
	const proxy = globalRef.__turboModuleProxy as ((name: string) => Spec | null) | undefined;
	const resolved = typeof proxy === 'function' ? proxy('VeroScriptReactNative') : null;
	if (!resolved) {
		throw new VeroScriptMobileError(
			'VeroScriptReactNative Turbo Native Module is not registered. Ensure New Architecture (JSI) is enabled and the native module is linked.'
		);
	}
	return resolved;
}

export class MobileSession {
	#sessionId: number | null;
	#inCallback = false;

	public constructor(config: MobileSessionConfig = {}) {
		this.#sessionId = getNativeBridge().createSession(config);
	}

	#requireOpen(): number {
		if (this.#sessionId === null) {
			throw new VeroScriptMobileError('The VeroScript mobile session is closed');
		}
		if (this.#inCallback) {
			throw new VeroScriptMobileError(
				'VeroScript Session is active inside a synchronous host callback; use CallContext.call() for nested calls'
			);
		}
		return this.#sessionId;
	}

	public close(): void {
		if (this.#sessionId === null) {
			return;
		}
		if (this.#inCallback) {
			throw new VeroScriptMobileError('Cannot close a VeroScript Session while a host callback is active');
		}
		const id = this.#sessionId;
		this.#sessionId = null;
		getNativeBridge().destroySession(id);
	}

	public loadSource(source: string, fileLabel = '<react-native>'): MobileRunResult {
		return getNativeBridge().loadSource(this.#requireOpen(), source, fileLabel);
	}

	public run(mode: 'script' | 'eval' | 'evalOnce' = 'script'): MobileRunResult {
		return getNativeBridge().run(this.#requireOpen(), mode);
	}

	public call(name: string, ...args: MobileInput[]): MobileValue {
		const id = this.#requireOpen();
		const encodedArgs = args.map(arg => MobileValue.from(arg).encoded);
		return new MobileValue(getNativeBridge().callFunction(id, name, encodedArgs));
	}

	public registerFunction(
		name: string,
		returnType: string,
		parameterTypes: readonly string[],
		callback: MobileHostCallback,
		refParameterIndices: readonly number[] = []
	): void {
		const id = this.#requireOpen();
		getNativeBridge().registerSyncCallback(
			id,
			{
				name,
				returnType,
				parameterTypes: [...parameterTypes],
				refParameterIndices: [...refParameterIndices],
			},
			(invocation: NativeCallbackInvocation): EncodedMobileValue => {
				const context = new MobileCallContext(invocation);
				const prev = this.#inCallback;
				this.#inCallback = true;
				try {
					const args = invocation.arguments.map(item => new MobileValue(item));
					const result = callback(args, context);
					if (result !== null && result !== undefined && typeof result === 'object' && 'then' in result) {
						throw new TypeError('Mobile host callbacks must return synchronously on the owning JS thread');
					}
					return MobileValue.from(result === undefined ? undefined : result).encoded;
				}
				finally
				{
					this.#inCallback = prev;
					context.invalidate();
				}
			}
		);
	}

	public drainOutput(): string[] {
		return getNativeBridge().drainOutput(this.#requireOpen());
	}

	public drainAsyncEvents(): string[] {
		return getNativeBridge().drainAsyncEvents(this.#requireOpen());
	}
}

export function runtimeInfo(): MobileRuntimeInfo {
	return getNativeBridge().runtimeInfo();
}

export function destroyAllSessions(): void {
	getNativeBridge().destroyAllSessions();
}

export const localization = Object.freeze({
	get language(): string {
		return getNativeBridge().getLanguage();
	},
	setLanguage(languageTag: string): void {
		getNativeBridge().setLanguage(languageTag);
	},
	loadCatalogs(directory: string): void {
		getNativeBridge().loadCatalogs(directory);
	},
});
