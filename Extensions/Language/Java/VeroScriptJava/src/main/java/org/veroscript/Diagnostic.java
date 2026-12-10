// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.List;

/** A copied diagnostic; positions use the native compiler's one-based coordinates. */
public record Diagnostic(String message, String messageId, String file,
		long line, long column, int severity, List<String> arguments) {
	public Diagnostic {
		arguments = List.copyOf(arguments);
	}
}

