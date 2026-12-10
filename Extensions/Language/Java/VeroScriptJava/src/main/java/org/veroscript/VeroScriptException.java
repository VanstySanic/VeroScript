// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

/** An Interop operation failed; the original native status is preserved. */
public final class VeroScriptException extends RuntimeException {
	private static final long serialVersionUID = 1L;
	private final int status;

	public VeroScriptException(int status, String message) {
		super(message);
		this.status = status;
	}

	public int status() {
		return status;
	}
}

