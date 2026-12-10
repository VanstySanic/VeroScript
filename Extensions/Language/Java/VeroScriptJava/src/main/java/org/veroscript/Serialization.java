// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.Objects;

/** Borrowed serialization input and an explicitly copied output payload. */
public final class Serialization {
	public record Field(String name, String declaredType, String runtimeType, long index, Value value) {}
	private final long context;
	private final BorrowScope scope;
	Serialization(long context, BorrowScope scope) { this.context = context; this.scope = scope; }
	private long handle() { scope.check(); return context; }
	public String typeName() { return Native.serializeType(handle()); }
	public long mutationVersion() { return Native.serializeVersion(handle()); }
	public long fieldCount() { return Native.serializeFieldCount(handle()); }
	public Field field(long index) {
		Object[] fields = Native.serializeField(handle(), Checks.nonnegative(index, "index"));
		return new Field((String) fields[0], (String) fields[1], (String) fields[2],
			(Long) fields[3], new Value((Long) fields[4], scope, false));
	}
	public void bytes(byte[] payload) { Native.serializeBytes(handle(), Objects.requireNonNull(payload)); }
}

