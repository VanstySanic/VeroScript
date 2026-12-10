// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.frontend;

import java.util.List;
import java.util.Set;

/** Immutable, compiler-independent declaration data. Offsets are UTF-16 source offsets. */
public final class JavaModel {
	public static final String VERSION = org.veroscript.VeroScriptRuntime.sdkVersion();
	public record Location(String file, long line, long column, long start, long end) {}
	public enum Severity { ERROR, WARNING, NOTE }
	public record Diagnostic(Severity severity, String code, String message, Location location) {}
	public record Type(String javaName, String scriptName, String kind, List<Type> arguments) {
		public Type { arguments = List.copyOf(arguments); }
	}
	public record Annotation(String name, List<String> arguments) {
		public Annotation { arguments = List.copyOf(arguments); }
	}
	/** JSON-safe spelling for Java compile-time infinities and NaN. */
	public record NonFiniteNumber(String kind, String value) {}
	public record Parameter(String name, Type type, boolean varargs, List<Annotation> annotations, Location location) {
		public Parameter { annotations = List.copyOf(annotations); }
	}
	public record Method(String id, String owner, String name, boolean constructor, Type returnType,
			List<Parameter> parameters, List<String> typeParameters, Set<String> modifiers,
			List<Annotation> annotations, String documentation, String body, Location location) {
		public Method {
			parameters = List.copyOf(parameters); typeParameters = List.copyOf(typeParameters);
			modifiers = Set.copyOf(modifiers); annotations = List.copyOf(annotations);
		}
	}
	public record Field(String name, Type type, Set<String> modifiers, boolean enumConstant,
			Object constantValue, List<Annotation> annotations, String documentation, Location location) {
		public Field { modifiers = Set.copyOf(modifiers); annotations = List.copyOf(annotations); }
	}
	public record Declaration(String name, String qualifiedName, String binaryName, String kind,
			Set<String> modifiers, List<String> typeParameters, List<Type> bases, List<Field> fields,
			List<Method> methods, List<Annotation> annotations, String documentation, Location location) {
		public Declaration {
			modifiers = Set.copyOf(modifiers); typeParameters = List.copyOf(typeParameters);
			bases = List.copyOf(bases); fields = List.copyOf(fields); methods = List.copyOf(methods);
			annotations = List.copyOf(annotations);
		}
	}
	public record Unit(String version, List<Declaration> declarations, List<Diagnostic> diagnostics) {
		public Unit { declarations = List.copyOf(declarations); diagnostics = List.copyOf(diagnostics); }
		public boolean success() { return diagnostics.stream().noneMatch(d -> d.severity() == Severity.ERROR); }
		public String toJson() { return Json.write(this) + "\n"; }
	}
	private JavaModel() {}
}
