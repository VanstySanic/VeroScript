// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.tests;

import java.nio.file.Path;
import org.veroscript.*;

public final class AotTests {
	public static void main(String[] args) throws Exception {
		StringBuilder output = new StringBuilder();
		try (Session session = new Session(new Session.Options(text -> output.append(text), null))) {
			// The catalog used at build time comes from Java source. Register the
			// matching live class before loading the application's bytecode.
			Class.forName("VeroScriptBindings").getMethod("register", Session.class).invoke(null, session);
			session.configure(Configuration.builder().backend(Configuration.Backend.MIXED).build());
			// The generated Java entry is compiled alongside the native bundle.
			Class<?> application = Class.forName("VeroScriptAotApplication");
			Result loaded = (Result)application.getMethod("load", Session.class, Path.class, Path.class)
				.invoke(null, session, Path.of(args[0]).getParent(), Path.of(args[1]));
			loaded.orThrow();
			if (session.run().orThrow().exitCode() != 0 || !output.toString().equals("47")) throw new AssertionError("AOT output differs: " + output);
			if (session.jitStatistics().get("aot_executions") == 0) throw new AssertionError("AOT native entries were not executed");
			// Program identity mismatches must fail without output or replay.
			output.setLength(0);
			session.loadSource("int main(){print(123);return 0;}").orThrow();
			if (session.run().success() || !output.isEmpty()) throw new AssertionError("Unrelated program accepted the AOT service");
		}
		System.out.println("Java Core-native AOT passed");
	}
	private AotTests() {}
}
