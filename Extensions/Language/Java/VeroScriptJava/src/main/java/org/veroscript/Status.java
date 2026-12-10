// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

/** Stable Interop status codes, independent of script exit codes. */
public final class Status {
	public static final int OK = 0, INVALID_ARGUMENT = 1, OUT_OF_MEMORY = 2,
		WRONG_THREAD = 3, ENGINE_ERROR = 4, TYPE_MISMATCH = 5, BUFFER_TOO_SMALL = 6,
		CALLBACK_ERROR = 7, UNSUPPORTED = 8, INTERNAL_ERROR = 9,
		PERMISSION_DENIED = 10, EXPIRED = 11, READ_ONLY = 12, BUSY = 13,
		LIMIT_EXCEEDED = 14;

	private Status() {}
}

