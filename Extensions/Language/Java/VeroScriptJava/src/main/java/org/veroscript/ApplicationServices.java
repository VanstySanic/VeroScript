// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.Objects;

/** Optional Application services. Paths in the host options JSON are absolute. */
public final class ApplicationServices extends NativeHandle implements AutoCloseable {
	public ApplicationServices(String optionsJson) { this(optionsJson, null); }
	public ApplicationServices(String optionsJson, NativeService environment) {
		super(open(Objects.requireNonNull(optionsJson), environment));
	}
	private static long open(String optionsJson, NativeService environment) {
		if (environment == null) return Native.applicationServices(optionsJson, 0);
		return environment.use(NativeService.MODULE_ENVIRONMENT, handle -> Native.applicationServices(optionsJson, handle));
	}
	@Override void releaseNative(long handle) { Native.applicationServicesDestroy(handle); }
	@Override public void close() { dispose(); }
}

