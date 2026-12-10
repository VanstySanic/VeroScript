// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.List;
import java.util.Objects;

/** Fills one concrete generic host type without retaining its native context. */
public final class GenericContext {
	private final long context;
	private final BorrowScope scope;

	GenericContext(long context, BorrowScope scope) { this.context = context; this.scope = scope; }
	private long handle() { scope.check(); return context; }
	public List<String> arguments() { return List.of(Native.genericArguments(handle())); }
	public void type(Bindings.HostType type) { Native.genericType(handle(), Objects.requireNonNull(type)); }
	public void member(Bindings.Member member) { Native.genericMember(handle(), Objects.requireNonNull(member)); }
	public void protocol(Bindings.Protocol protocol) { Native.genericProtocol(handle(), Objects.requireNonNull(protocol)); }
}

