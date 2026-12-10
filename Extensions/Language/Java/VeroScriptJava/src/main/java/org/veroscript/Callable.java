// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

/** Retained script closure. Invocation still obeys Interop session/thread rules. */
public final class Callable extends NativeHandle implements AutoCloseable {
	Callable(long handle) { super(handle); }

	public boolean isValid() {
		long current = pinIfOpen();
		if (current == 0) return false;
		try { return Native.callableValid(current); }
		finally
		{
			unpin();
		}
	}

	public Value invoke(Value... arguments) {
		return use(current -> Value.useAll(arguments, nativeArguments ->
			new Value(Native.callableInvoke(current, nativeArguments))));
	}

	@Override void releaseNative(long current) { Native.callableDestroy(current); }
	@Override public void close() { dispose(); }
}

