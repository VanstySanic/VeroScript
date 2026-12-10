// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import org.veroscript.Bindings;
import org.veroscript.Configuration;
import org.veroscript.NativeType;
import org.veroscript.Session;
import org.veroscript.Value;
import org.veroscript.VeroScriptRuntime;

/** Compile and run using only the common and matching native classifier JARs. */
public final class PackagedConsumer {
	public static void main(String[] arguments) {
		if (arguments.length == 2 && (!VeroScriptRuntime.version().split(" ", 2)[0].equals(arguments[0]) ||
			!VeroScriptRuntime.platform().equals(arguments[1]))) {
			throw new AssertionError("Packaged native runtime version/target mismatch: " +
				VeroScriptRuntime.version() + " on " + VeroScriptRuntime.platform());
		}
		if (System.getProperty("veroscript.native.directory") != null ||
			System.getProperty("veroscript.stdlib.directory") != null) {
			throw new AssertionError("Packaged consumer must resolve its own native libraries and assets");
		}
		try (Session session = new Session(new Session.Options(System.out::println, System.err::println))) {
			session.configure(Configuration.builder().backend(Configuration.Backend.VM).build());
			session.register(new Bindings.Function("javaAnswer", NativeType.INT32,
				(context, output) -> output.setInt32(42)));
			session.loadSource("""
				import "core.vs";
				int main() {
					string text = "Hello from Java";
					print(text);
					assert(len(text) == 15);
					return javaAnswer();
				}
				""", "packaged-main.vs").orThrow();
			if (session.run().orThrow().exitCode() != 42) throw new AssertionError("Unexpected script result");
			var statistics = session.jitStatistics();
			for (String field : new String[]{"native_leaf_executions", "native_cfg_executions",
					"bridge_executions", "linear_executions", "vm_trampoline_executions"}) {
				if (statistics.get(field) != 0) throw new AssertionError("Unexpected JIT entry in VM mode: " + field);
			}
			try (Value payload = new Value(); Value variant = new Value()) {
				payload.setInt64(1L << 40);
				session.variant(variant, "int64", payload);
				try (Value result = variant.variantValue()) {
					if (result.getInt64() != (1L << 40)) throw new AssertionError("64-bit variant lost data");
				}
			}
		}
		System.out.println("Packaged Java consumer passed on " + VeroScriptRuntime.platform());
	}
	private PackagedConsumer() {}
}

