// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.Objects;

/** Borrowed decoder input; added field values are copied by Interop. */
public final class Deserialization {
	private final long context;
	private final BorrowScope scope;
	Deserialization(long context, BorrowScope scope) { this.context = context; this.scope = scope; }
	private long handle() { scope.check(); return context; }
	public byte[] bytes() { return Native.deserializeBytes(handle()); }
	public int encodedVersion() { return Native.deserializeVersion(handle()); }
	public void field(String name, Value value) {
		Native.deserializeField(handle(), Objects.requireNonNull(name), value.handle());
	}
}

