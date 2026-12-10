// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

/** Execution requested exit before a value-returning operation could produce its value. */
public final class VeroScriptExitException extends RuntimeException {
	private static final long serialVersionUID = 1L;
	private final int exitCode;

	public VeroScriptExitException(int exitCode) {
		super("VeroScript requested exit(" + exitCode + ")");
		this.exitCode = exitCode;
	}

	public int exitCode() { return exitCode; }
}
