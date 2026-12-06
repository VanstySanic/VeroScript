// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import type { ClassBindingDefinition, HostClass, Session, Value } from 'veroscript';
export * from 'veroscript';

export interface BindingValue {
	bool: boolean;
	string: string;
	int: number;
	uint: number;
	int8: number;
	uint8: number;
	int16: number;
	uint16: number;
	int64: bigint;
	uint64: bigint;
	float: number;
	double: number;
}

export type BindingType = keyof BindingValue;
export interface ScriptClassType { readonly className: string }
export type ScriptBindingType = BindingType | ScriptClassType;
export type BindingResult<T extends ScriptBindingType | 'void'> =
	T extends BindingType ? BindingValue[T] : T extends ScriptClassType ? Value : void;
export type BindingParameters<T extends readonly ScriptBindingType[]> =
	{ -readonly [K in keyof T]: BindingResult<T[K]> };

export declare function bindScriptFunction<const P extends readonly ScriptBindingType[], R extends ScriptBindingType | 'void'>(
	session: Session, name: string, returnType: R, parameterTypes: P
): (...args: BindingParameters<P>) => BindingResult<R>;

export declare function bindScriptConstructor<const P extends readonly ScriptBindingType[]>(
	session: Session, className: string, parameterTypes: P
): (...args: BindingParameters<P>) => Value;

export declare function bindScriptMethod<const P extends readonly ScriptBindingType[], R extends ScriptBindingType | 'void'>(
	session: Session, className: string, name: string, returnType: R, parameterTypes: P
): (instance: Value, ...args: BindingParameters<P>) => BindingResult<R>;

export interface ScriptField<T> { get(instance: Value): T }
export interface WritableScriptField<T> extends ScriptField<T> { set(instance: Value, value: T): void }
export declare function bindScriptField<T extends ScriptBindingType>(
	session: Session, className: string, name: string, type: T, options: { writable: true }
): WritableScriptField<BindingResult<T>>;
export declare function bindScriptField<T extends ScriptBindingType>(
	session: Session, className: string, name: string, type: T, options?: { writable?: false }
): ScriptField<BindingResult<T>>;

export interface BoundHostClass<T extends object> {
	readonly name: string;
	readonly type: { kind: 'hostObject'; name: string };
	bind(instance: T): Value;
	get(value: Value): T;
}
export declare function bindHostClass<T extends object>(
	session: Session, name: string | HostClass, constructor: Function & { readonly prototype: T }, definition?: ClassBindingDefinition
): BoundHostClass<T>;

export declare function registerHostFunction<
	const P extends readonly BindingType[],
	R extends BindingType | 'void',
	F extends (...args: BindingParameters<P>) => BindingResult<R>
>(
	session: Session, name: string, returnType: R, parameterTypes: P,
	callback: F & (Extract<ReturnType<F>, PromiseLike<unknown>> extends never ? unknown : never)
): void;
