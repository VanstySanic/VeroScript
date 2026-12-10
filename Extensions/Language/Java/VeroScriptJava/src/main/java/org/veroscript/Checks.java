// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

final class Checks {
	static void platformThread() {
		try {
			if ((boolean) Thread.class.getMethod("isVirtual").invoke(Thread.currentThread())) {
				throw new UnsupportedOperationException("Create and use a Session on a fixed platform thread");
			}
		}
		catch (NoSuchMethodException ignored)
		{
			// Java 17 has only platform threads.
		}
		catch (ReflectiveOperationException error)
		{
			throw new IllegalStateException("Cannot verify the session thread", error);
		}
	}
	static long nonnegative(long value, String name) {
		if (value < 0) throw new IllegalArgumentException(name + " must be nonnegative");
		return value;
	}

	static int arraySize(long size) {
		if (size < 0 || size > Integer.MAX_VALUE) {
			throw new VeroScriptException(Status.LIMIT_EXCEEDED, "Native size exceeds the Java array range");
		}
		return (int) size;
	}

	private Checks() {}
}

