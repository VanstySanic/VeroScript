// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.bindgen;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.stream.Collectors;
import org.veroscript.frontend.JavaModel;
import org.veroscript.frontend.Json;
import org.veroscript.frontend.ScriptNames;

/** Creates a Core binding catalog and Java registration source from semantic declarations. */
public final class JavaBindGen {
	public record Result(String catalog, String registrationSource, List<JavaModel.Diagnostic> diagnostics) {
		public Result { diagnostics = List.copyOf(diagnostics); }
		public boolean success() { return diagnostics.stream().noneMatch(d -> d.severity() == JavaModel.Severity.ERROR); }
	}
	private record Mapped(String nativeName, String scriptName, String host, String element, String key, String value) {}
	public static Result generate(JavaModel.Unit unit, String packageName, String registrationName) {
		if (!javax.lang.model.SourceVersion.isIdentifier(registrationName) || javax.lang.model.SourceVersion.isKeyword(registrationName) || Set.of("record", "sealed", "permits", "var", "yield").contains(registrationName)
			|| !packageName.isEmpty() && !javax.lang.model.SourceVersion.isName(packageName))
			throw new IllegalArgumentException("Invalid generated Java package or class name");
		List<JavaModel.Diagnostic> errors = new ArrayList<>(unit.diagnostics()); List<Object> types = new ArrayList<>();
		List<JavaModel.Declaration> exported = unit.declarations().stream().filter(t -> t.modifiers().contains("public") && !ignored(t.annotations())
			&& unit.declarations().stream().noneMatch(parent -> !t.binaryName().equals(t.qualifiedName())
				&& (!parent.modifiers().contains("public") || ignored(parent.annotations())) && t.binaryName().startsWith(parent.binaryName() + "$")))
			.sorted(java.util.Comparator.comparing(JavaModel.Declaration::binaryName)).toList();
		Set<String> known = exported.stream().map(JavaModel.Declaration::qualifiedName).collect(Collectors.toSet());
		for (JavaModel.Declaration declaration : exported) {
			try {
				if (!packageName.isEmpty() && !declaration.binaryName().contains(".")) throw new IllegalArgumentException("A named registration package cannot refer to an unnamed-package Java type");
				if (!declaration.binaryName().equals(declaration.qualifiedName()) && !declaration.modifiers().contains("static")) throw new IllegalArgumentException("Non-static member classes require an enclosing-instance adapter");
				if (!declaration.typeParameters().isEmpty()) throw new IllegalArgumentException("Open generic host types require an explicit closed adapter");
				if (!Set.of("class", "record", "enum", "interface").contains(declaration.kind())) throw new IllegalArgumentException("Unsupported host declaration kind: " + declaration.kind());
				List<Object> members = new ArrayList<>(); Set<String> signatures = new java.util.HashSet<>();
				int ordinal = 0;
				for (JavaModel.Field field : declaration.fields()) {
					if (field.enumConstant()) {
						int value = ordinal++;
						if (ignored(field.annotations())) continue;
						Map<String, Object> member = member("enumMember", ScriptNames.name(field.name()), new Mapped("enum", script(declaration.qualifiedName()), script(declaration.qualifiedName()), "", "", ""), List.of(), List.of(), List.of());
						member.put("enumValue", value); member.put("enumValueInt64", Integer.toString(value)); members.add(member); continue;
					}
					if (declaration.kind().equals("enum")) continue;
					if (!field.modifiers().contains("public") || ignored(field.annotations())) continue;
					Mapped mapped = map(field.type(), known);
					boolean isStatic = field.modifiers().contains("static");
					if (isStatic && !field.modifiers().contains("final")) throw new IllegalArgumentException("Mutable static fields require public accessors: " + field.name());
					String name = ScriptNames.name(field.name());
					members.add(member(isStatic ? "staticConstant" : "propertyGetter", name, mapped, List.of(), List.of(), List.of()));
					if (!isStatic && !field.modifiers().contains("final")) members.add(member("propertySetter", name, scalar("void"), List.of(mapped), List.of("value"), List.of(0)));
				}
				if (!declaration.kind().equals("enum")) for (JavaModel.Method method : declaration.methods()) {
					if (!method.modifiers().contains("public") || ignored(method.annotations())) continue;
					if (method.constructor() && (declaration.kind().equals("interface") || declaration.modifiers().contains("abstract"))) continue;
					if (!method.typeParameters().isEmpty()) throw new IllegalArgumentException("Open generic host method: " + method.name());
					List<Mapped> parameters = new ArrayList<>(); List<Integer> flags = new ArrayList<>();
					for (JavaModel.Parameter parameter : method.parameters()) {
						boolean ref = parameter.type().javaName().equals("org.veroscript.bindgen.Ref") || parameter.type().javaName().startsWith("org.veroscript.bindgen.Ref<");
						if (ref && parameter.type().arguments().size() != 1) throw new IllegalArgumentException("Ref requires one concrete Java type");
						parameters.add(map(ref ? parameter.type().arguments().get(0) : parameter.type(), known)); flags.add(ref ? 1 : 0);
					}
					String signature = (method.constructor() ? "<init>" : method.name()) + parameters.stream().map(Mapped::scriptName).toList() + flags;
					if (!signatures.add(signature)) throw new IllegalArgumentException("Overloads collapse to the same native signature: " + method.name());
					String kind = method.constructor() ? "constructor" : method.modifiers().contains("static") ? "staticMethod" : "method";
					Mapped result = method.constructor() ? new Mapped("object", script(declaration.qualifiedName()), script(declaration.qualifiedName()), "", "", "") : map(method.returnType(), known);
					String name = method.constructor() ? ScriptNames.typeName(method.name()) : ScriptNames.name(method.name());
					Map<String, Object> member = member(kind, name, result, parameters,
						method.parameters().stream().map(parameter -> ScriptNames.name(parameter.name())).toList(), flags);
					member.put("documentation", method.documentation()); members.add(member);
				}
				members.sort(java.util.Comparator.comparing(JavaBindGen::memberOrder));
				Map<String, Object> type = object("name", script(declaration.qualifiedName()), "kind", declaration.kind().equals("enum") ? "enum" : "class",
					"documentation", declaration.documentation(), "annotations", List.of(), "inheritable", false, "scopedEnum", declaration.kind().equals("enum"),
					"enumUnderlyingType", declaration.kind().equals("enum") ? "int" : "", "genericTemplateName", "", "genericTypeArguments", List.of(), "hasClone", false,
					"hasEquals", false, "hasHash", false, "hasSubclass", false, "members", members);
				types.add(type);
			}
			catch (IllegalArgumentException failure)
			{
				errors.add(new JavaModel.Diagnostic(JavaModel.Severity.ERROR, "VSJB1001", failure.getMessage(), declaration.location()));
			}
		}
		if (errors.stream().anyMatch(d -> d.severity() == JavaModel.Severity.ERROR)) return new Result("", "", errors);
		StringBuilder source = new StringBuilder("// SPDX-FileCopyrightText: VanstySanic\n// SPDX-License-Identifier: MIT\n// Generated by VeroScriptJavaBindGen ")
			.append(JavaModel.VERSION).append('\n');
		if (!packageName.isEmpty()) source.append("package ").append(packageName).append(";\n");
		source.append("public final class ").append(registrationName).append(" {\n\tpublic static org.veroscript.bindgen.JavaHost register(org.veroscript.Session session) {\n\t\treturn org.veroscript.bindgen.JavaHost.register(session");
		for (JavaModel.Declaration type : exported) source.append(", ").append(type.qualifiedName()).append(".class");
		source.append(");\n\t}\n\tprivate ").append(registrationName).append("() {}\n}\n");
		return new Result(Json.write(object("version", 1, "functions", List.of(), "genericTypeTemplates", List.of(), "types", types, "typeAliases", List.of(), "annotations", List.of())) + "\n", source.toString(), errors);
	}
	private static boolean ignored(List<JavaModel.Annotation> annotations) {
		return annotations.stream().anyMatch(annotation -> annotation.name().equals(ScriptIgnore.class.getName()));
	}
	private static Map<String, Object> member(String kind, String name, Mapped result, List<Mapped> parameters, List<String> names, List<Integer> flags) {
		return object("kind", kind, "name", name, "documentation", "", "annotations", List.of(), "paramAnnotations", parameters.stream().map(p -> List.of()).toList(),
			"paramNames", names, "paramDocumentation", parameters.stream().map(p -> "").toList(), "returnDocumentation", "", "returnType", result.nativeName(),
			"paramTypes", parameters.stream().map(Mapped::nativeName).toList(), "returnHostTypeName", result.host(), "paramHostTypeNames", parameters.stream().map(Mapped::host).toList(),
			"returnElementTypeName", result.element(), "paramElementTypeNames", parameters.stream().map(Mapped::element).toList(), "returnKeyTypeName", result.key(),
			"returnValueTypeName", result.value(), "paramKeyTypeNames", parameters.stream().map(Mapped::key).toList(), "paramValueTypeNames", parameters.stream().map(Mapped::value).toList(),
			"paramFlags", flags, "enumValue", 0, "enumValueInt64", "0", "operator", false, "constMethod", false, "mutableThis", false, "nativeName", "");
	}
	private static Mapped scalar(String name) {
		String script = switch (name) { case "char" -> "int8"; case "short" -> "int16"; case "unsigned short" -> "uint16"; default -> name; };
		return new Mapped(name, script, "", "", "", "");
	}
	private static String memberOrder(Object value) {
		Map<?, ?> member = (Map<?, ?>)value; String kind = (String)member.get("kind"), name = (String)member.get("name");
		if (kind.equals("enumMember")) return String.format("%010d", member.get("enumValue"));
		if (kind.equals("propertyGetter") || kind.equals("propertySetter") || kind.equals("staticConstant")) return "1|" + name + (kind.equals("propertySetter") ? "1" : "0");
		StringBuilder key = new StringBuilder("0|").append(kind.equals("constructor") ? "<init>" : name);
		List<?> types = (List<?>)member.get("paramTypes"), flags = (List<?>)member.get("paramFlags");
		for (int i = 0; i < types.size(); ++i) {
			String type = (String)types.get(i);
			String script = switch (type) {
				case "object", "enum" -> (String)((List<?>)member.get("paramHostTypeNames")).get(i);
				case "array", "set" -> type + "<" + ((List<?>)member.get("paramElementTypeNames")).get(i) + ">";
				case "map" -> "map<" + ((List<?>)member.get("paramKeyTypeNames")).get(i) + "," + ((List<?>)member.get("paramValueTypeNames")).get(i) + ">";
				default -> scalar(type).scriptName();
			};
			key.append(((Number)flags.get(i)).intValue() == 1 ? "|ref:" : "|value:").append(script);
		}
		return key.toString();
	}
	private static Mapped map(JavaModel.Type type, Set<String> known) {
		String javaName = type.javaName(); String base = javaName.contains("<") ? javaName.substring(0, javaName.indexOf('<')) : javaName;
		String primitive = switch (base) {
			case "java.lang.Boolean" -> "bool"; case "java.lang.Byte" -> "char"; case "java.lang.Short" -> "short"; case "java.lang.Character" -> "unsigned short";
			case "java.lang.Integer" -> "int"; case "java.lang.Long" -> "int64"; case "java.lang.Float" -> "float"; case "java.lang.Double" -> "double";
			default -> switch (type.scriptName()) { case "int8" -> "char"; case "int16" -> "short"; case "uint16" -> "unsigned short"; default -> ""; };
		};
		if (!primitive.isEmpty()) return scalar(primitive);
		if (base.equals("java.lang.Object")) return scalar("variant");
		if (type.kind().equals("primitive") || base.equals("java.lang.String")) return scalar(type.scriptName());
		if (known.contains(base)) return new Mapped(type.kind().equals("enum") ? "enum" : "object", script(base), script(base), "", "", "");
		if (type.kind().equals("array") || type.scriptName().startsWith("array<") || type.scriptName().startsWith("map<") || type.scriptName().startsWith("set<")) {
			String container = type.scriptName().substring(0, type.scriptName().indexOf('<'));
			if (type.arguments().isEmpty()) throw new IllegalArgumentException("Raw container type: " + javaName);
			List<Mapped> arguments = type.arguments().stream().map(t -> map(t, known)).toList();
			return new Mapped(container, container + "<" + String.join(",", arguments.stream().map(Mapped::scriptName).toList()) + ">", "",
				arguments.size() == 1 ? arguments.get(0).scriptName() : "", arguments.size() == 2 ? arguments.get(0).scriptName() : "", arguments.size() == 2 ? arguments.get(1).scriptName() : "");
		}
		throw new IllegalArgumentException("Unsupported native signature type: " + javaName);
	}
	private static String script(String name) { return ScriptNames.qualified(name); }
	private static Map<String, Object> object(Object... pairs) {
		Map<String, Object> result = new LinkedHashMap<>(); for (int i = 0; i < pairs.length; i += 2) result.put((String)pairs[i], pairs[i + 1]); return result;
	}
	private JavaBindGen() {}
}
