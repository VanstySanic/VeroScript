// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.function.LongFunction;

/**
 * Opaque retained native SDK service, created only by matching native bootstrap
 * code through VeroScriptJava.h. A Java long is never a public service factory.
 */
public final class NativeService extends NativeHandle implements AutoCloseable {
	public static final int MODULE_ENVIRONMENT = 0, AOT_PROGRAM = 1,
		ANNOTATION_PROCESSING = 2, COMPILE_PROCESSING = 3;
	private final int kind;
	private NativeService(long handle, int kind) { super(handle); this.kind = kind; }
	<T> T use(int expectedKind, LongFunction<T> action) {
		if (kind != expectedKind) throw new IllegalArgumentException("Wrong native service kind");
		return use(action);
	}
	public int kind() { return kind; }
	@Override void releaseNative(long handle) { Native.serviceRelease(handle, kind); }
	@Override public void close() { dispose(); }
}

