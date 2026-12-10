// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.List;

/** Engine success is independent of a successful script's integer exit code. */
public record Result(int status, boolean success, boolean exitRequested, int exitCode,
		String error, List<Diagnostic> diagnostics) {
	public Result {
		diagnostics = List.copyOf(diagnostics);
	}

	public Result orThrow() {
		if (!success) {
			throw new VeroScriptException(status == Status.OK ? Status.ENGINE_ERROR : status,
				error.isEmpty() ? diagnostics.toString() : error);
		}
		return this;
	}
}

