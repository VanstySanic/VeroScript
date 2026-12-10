// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Objects;

/** Loads Core-native AOT output; a Session retains its own program after service.close(). */
public final class AotProgram {
	/** Native code remains loaded for the process lifetime, including after a session retains it. */
	public static NativeService load(Path library) {
		return Native.aotLoad(Objects.requireNonNull(library).toAbsolutePath().normalize().toString());
	}

	/** Loads a generated application and attaches its matching native entries to the supplied session. */
	public static Result loadApplication(Session session, Path library, Path application) throws IOException {
		Objects.requireNonNull(session);
		Path file = Objects.requireNonNull(application).toAbsolutePath().normalize();
		try (NativeService program = load(library);
			 ScriptPackage script = new ScriptPackage(Files.readAllBytes(file))) {
			Result result = session.loadPackage(script, file.toString());
			if (result.success()) session.service(program);
			return result;
		}
	}
	private AotProgram() {}
}
