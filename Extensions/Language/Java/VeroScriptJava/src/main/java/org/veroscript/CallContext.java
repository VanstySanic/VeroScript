// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.Objects;

/**
 * Borrowed native invocation, including mutable ref parameters and nested calls.
 * For an instance host member, native argument zero is the implicit receiver;
 * explicit parameters start at one. Free/static functions start at zero.
 */
public final class CallContext {
	private final long context;
	private final BorrowScope scope;
	private boolean failed;
	private boolean exited;

	CallContext(long context, BorrowScope scope) { this.context = context; this.scope = scope; }
	long handle() { scope.check(); return context; }
	public long argumentCount() { return Native.contextArgumentCount(handle()); }
	public Value argument(long index) {
		return new Value(Native.contextArgument(handle(), Checks.nonnegative(index, "index"), false), scope, false);
	}
	public Value mutableArgument(long index) {
		return new Value(Native.contextArgument(handle(), Checks.nonnegative(index, "index"), true), scope, false);
	}
	public Object hostThis() { return Native.contextThis(handle()); }
	public <T> T hostThis(Class<T> type) { return type.cast(hostThis()); }
	public long programGeneration() { return Native.contextGeneration(handle()); }
	public void error(String message) { failed = true; Native.contextError(handle(), Objects.requireNonNull(message)); }
	boolean failed() { return failed; }
	boolean exited() { return exited; }
	public Value invoke(String name, Value... arguments) {
		long current = handle();
		try {
			return Value.useAll(arguments, nativeArguments ->
				new Value(Native.contextInvoke(current, Objects.requireNonNull(name), 0, nativeArguments)));
		}
		catch (VeroScriptExitException error)
		{
			exited = true;
			throw error;
		}
	}
	public Value invoke(Value function, Value... arguments) {
		long current = handle();
		try {
			return function.use(nativeFunction -> Value.useAll(arguments, nativeArguments ->
				new Value(Native.contextInvoke(current, null, nativeFunction, nativeArguments))));
		}
		catch (VeroScriptExitException error)
		{
			exited = true;
			throw error;
		}
	}
	public Memory memory() { scope.check(); return new Memory(0, context, scope, null); }
	public Numerics numerics() { scope.check(); return new Numerics(0, context, scope, null); }
}

