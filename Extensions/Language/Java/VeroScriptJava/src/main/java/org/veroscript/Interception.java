// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

/** Borrowed method interception; proceed preserves the native ref-writeback contract. */
public final class Interception {
	private final long context;
	private final BorrowScope scope;

	Interception(long context, BorrowScope scope) { this.context = context; this.scope = scope; }
	private long handle() { scope.check(); return context; }
	public Value receiver() { return new Value(Native.interceptReceiver(handle()), scope, false); }
	public long argumentCount() { return Native.interceptCount(handle()); }
	public Value argument(long index) {
		return new Value(Native.interceptArgument(handle(), Checks.nonnegative(index, "index")), scope, false);
	}
	public Bindings.MethodTarget target() { return Native.interceptTarget(handle()); }
	public void proceed(Value output) {
		long current = handle();
		output.useVoid(nativeOutput -> Native.interceptProceed(current, nativeOutput));
	}
}

