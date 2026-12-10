// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.function.LongConsumer;
import java.util.function.LongFunction;

/** Keeps an in-flight C handle alive if a synchronous callback closes its Java wrapper. */
abstract class NativeHandle {
	private volatile long handle;
	private long deferredRelease;
	private int activeUses;

	NativeHandle(long handle) {
		if (handle == 0) throw new IllegalArgumentException("Missing native handle");
		this.handle = handle;
	}

	void checkAccess() {}
	abstract void releaseNative(long handle);

	final long handle() {
		checkAccess();
		long current = handle;
		if (current == 0) throw new IllegalStateException("Native handle is closed");
		return current;
	}

	final synchronized long pin() {
		long current = handle();
		++activeUses;
		return current;
	}

	final synchronized long pinIfOpen() {
		checkAccess();
		if (handle != 0) ++activeUses;
		return handle;
	}

	final void unpin() {
		long release;
		synchronized (this) {
			if (--activeUses != 0) return;
			release = deferredRelease;
			deferredRelease = 0;
		}
		if (release != 0) releaseNative(release);
	}

	final <T> T use(LongFunction<T> action) {
		long current = pin();
		try { return action.apply(current); }
		finally
		{
			unpin();
		}
	}

	final void useVoid(LongConsumer action) {
		long current = pin();
		try { action.accept(current); }
		finally
		{
			unpin();
		}
	}

	final void dispose() {
		checkAccess();
		long release;
		synchronized (this) {
			release = handle;
			if (release == 0) return;
			handle = 0;
			if (activeUses != 0) {
				deferredRelease = release;
				return;
			}
		}
		releaseNative(release);
	}
}
