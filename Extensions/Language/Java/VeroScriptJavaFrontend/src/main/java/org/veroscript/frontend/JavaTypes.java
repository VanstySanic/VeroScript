// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.frontend;

import java.util.List;
import javax.lang.model.element.TypeElement;
import javax.lang.model.type.ArrayType;
import javax.lang.model.type.DeclaredType;
import javax.lang.model.type.TypeMirror;

public final class JavaTypes {
	public static JavaModel.Type describe(TypeMirror mirror) {
		String name = mirror.toString();
		String primitive = switch (mirror.getKind()) {
			case BOOLEAN -> "bool";
			case BYTE -> "int8";
			case SHORT -> "int16";
			case CHAR -> "uint16";
			case INT -> "int";
			case LONG -> "int64";
			case FLOAT -> "float";
			case DOUBLE -> "double";
			case VOID -> "void";
			default -> "";
		};
		if (!primitive.isEmpty()) return new JavaModel.Type(mirror.getKind().name().toLowerCase(java.util.Locale.ROOT), primitive, "primitive", List.of());
		if (mirror instanceof ArrayType array) {
			JavaModel.Type element = describe(array.getComponentType());
			return new JavaModel.Type(element.javaName() + "[]", "array<" + element.scriptName() + ">", "array", List.of(element));
		}
		if (mirror instanceof DeclaredType declared) {
			TypeElement element = (TypeElement)declared.asElement();
			String qualified = element.getQualifiedName().toString();
			List<JavaModel.Type> arguments = declared.getTypeArguments().stream().map(JavaTypes::describe).toList();
			String script = switch (qualified) {
				case "java.lang.String" -> "string";
				case "java.lang.Object", "java.lang.Boolean", "java.lang.Byte", "java.lang.Short",
						"java.lang.Character", "java.lang.Integer", "java.lang.Long", "java.lang.Float", "java.lang.Double" -> "variant";
				case "java.util.List", "java.util.ArrayList", "java.util.Collection" -> container("array", arguments, 1);
				case "java.util.Set", "java.util.HashSet", "java.util.LinkedHashSet" -> container("set", arguments, 1);
				case "java.util.Map", "java.util.HashMap", "java.util.LinkedHashMap" -> container("map", arguments, 2);
				case "java.util.Deque", "java.util.ArrayDeque" -> container("deque", arguments, 1);
				case "java.util.Queue" -> container("queue", arguments, 1);
				default -> ScriptNames.qualified(qualified) + (arguments.isEmpty() ? "" : "<" + String.join(",", arguments.stream().map(JavaModel.Type::scriptName).toList()) + ">");
			};
			String canonical = qualified + (arguments.isEmpty() ? "" : "<" + String.join(",", arguments.stream().map(JavaModel.Type::javaName).toList()) + ">");
			return new JavaModel.Type(canonical, script, element.getKind().name().toLowerCase(java.util.Locale.ROOT), arguments);
		}
		return new JavaModel.Type(name, name, mirror.getKind().name().toLowerCase(java.util.Locale.ROOT), List.of());
	}
	private static String container(String name, List<JavaModel.Type> arguments, int arity) {
		if (arguments.size() != arity) return name + "<" + (arity == 1 ? "variant" : "variant,variant") + ">";
		return name + "<" + String.join(",", arguments.stream().map(JavaModel.Type::scriptName).toList()) + ">";
	}
	private JavaTypes() {}
}
