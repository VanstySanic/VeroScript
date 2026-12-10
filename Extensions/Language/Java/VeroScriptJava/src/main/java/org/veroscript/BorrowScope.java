// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

/** Confines native callback views to one invocation and one Java thread. */
final class BorrowScope {
	private final Thread thread = Thread.currentThread();
	private volatile boolean alive = true;

	void check() {
		if (!alive) throw new VeroScriptException(Status.EXPIRED, "Callback scope has expired");
		if (Thread.currentThread() != thread) {
			throw new VeroScriptException(Status.WRONG_THREAD, "Callback view belongs to another thread");
		}
	}

	void expire() {
		alive = false;
	}
}

