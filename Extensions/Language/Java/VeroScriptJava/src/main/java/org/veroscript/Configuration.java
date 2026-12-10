// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.List;
import java.util.Objects;

/** Complete immutable configuration; separate memory/numeric limits remain separate. */
public record Configuration(List<String> importPaths, List<String> implicitImports,
		List<String> arguments, List<String> defines, List<String> stdlibPaths,
		List<Overlay> overlays, List<Macro> macros, String cacheDirectory,
		long maxCallDepth, Backend backend, boolean useCache, boolean allowCircularImports,
		boolean allowProjectWideAccess, long maxInstructions, long timeoutMilliseconds,
		boolean executionControl, boolean capabilityPolicy, int allowedCapabilities) {
	public enum Backend { VM, MIXED, JIT }

	public record Overlay(String path, String source) {
		public Overlay {
			Objects.requireNonNull(path, "path");
			Objects.requireNonNull(source, "source");
		}
	}

	public record Macro(String name, String body, List<String> parameters,
			String sourceName, boolean variadic) {
		public Macro {
			Objects.requireNonNull(name, "name");
			Objects.requireNonNull(body, "body");
			parameters = List.copyOf(parameters);
			Objects.requireNonNull(sourceName, "sourceName");
		}
	}

	public Configuration {
		importPaths = List.copyOf(importPaths);
		implicitImports = List.copyOf(implicitImports);
		arguments = List.copyOf(arguments);
		defines = List.copyOf(defines);
		stdlibPaths = List.copyOf(stdlibPaths);
		overlays = List.copyOf(overlays);
		macros = List.copyOf(macros);
		Objects.requireNonNull(cacheDirectory, "cacheDirectory");
		Objects.requireNonNull(backend, "backend");
		Checks.nonnegative(maxCallDepth, "maxCallDepth");
		Checks.nonnegative(maxInstructions, "maxInstructions");
		Checks.nonnegative(timeoutMilliseconds, "timeoutMilliseconds");
	}

	public static Builder builder() { return new Builder(); }

	public static final class Builder {
		private List<String> imports = List.of(), implicit = List.of(), args = List.of(),
			defines = List.of(), stdlib = List.of();
		private List<Overlay> overlays = List.of();
		private List<Macro> macros = List.of();
		private String cache = "";
		private long depth, instructions, timeout;
		private Backend backend = Backend.MIXED;
		private boolean useCache, circular, project, control, policy;
		private int capabilities;

		public Builder importPaths(String... value) { imports = List.of(value); return this; }
		public Builder implicitImports(String... value) { implicit = List.of(value); return this; }
		public Builder arguments(String... value) { args = List.of(value); return this; }
		public Builder defines(String... value) { defines = List.of(value); return this; }
		public Builder stdlibPaths(String... value) { stdlib = List.of(value); return this; }
		public Builder overlays(Overlay... value) { overlays = List.of(value); return this; }
		public Builder macros(Macro... value) { macros = List.of(value); return this; }
		public Builder cache(String path) { cache = Objects.requireNonNull(path); useCache = true; return this; }
		public Builder maxCallDepth(long value) { depth = value; return this; }
		public Builder backend(Backend value) { backend = Objects.requireNonNull(value); return this; }
		public Builder allowCircularImports(boolean value) { circular = value; return this; }
		public Builder allowProjectWideAccess(boolean value) { project = value; return this; }
		public Builder executionLimits(long maxInstructions, long timeoutMilliseconds) {
			instructions = maxInstructions; timeout = timeoutMilliseconds; control = true; return this;
		}
		public Builder executionControl(boolean value) { control = value; return this; }
		public Builder allowedCapabilities(int value) { capabilities = value; policy = true; return this; }

		public Configuration build() {
			return new Configuration(imports, implicit, args, defines, stdlib, overlays, macros,
				cache, depth, backend, useCache, circular, project, instructions, timeout,
				control, policy, capabilities);
		}
	}
}

