// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.Objects;

/** Exact Core bigint/rational values; no double intermediate is introduced. */
public final class Numerics {
	private final long session, context;
	private final BorrowScope scope;
	private final Session owner;
	Numerics(long session, long context, BorrowScope scope, Session owner) {
		this.session = session; this.context = context; this.scope = scope; this.owner = owner;
	}
	private long session() {
		if (scope != null) scope.check();
		if (owner != null) owner.handle();
		return session;
	}
	public Value bigint(String value) { return new Value(Native.numericParse(session(), context, 1, Objects.requireNonNull(value))); }
	public Value rational(String value) { return new Value(Native.numericParse(session(), context, 2, Objects.requireNonNull(value))); }
	public String text(Value value) { return Native.numericText(session(), context, value.handle()); }
	public Value convert(Value value, NativeType type, boolean exactFloat) {
		return new Value(Native.numericConvert(session(), context, value.handle(), type.kind(), exactFloat));
	}
}

