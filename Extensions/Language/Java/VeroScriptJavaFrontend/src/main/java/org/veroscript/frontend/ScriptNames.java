// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.frontend;

import java.nio.charset.StandardCharsets;
import java.util.HexFormat;
import java.util.Set;
import java.util.regex.Pattern;
import java.util.stream.Collectors;

/** Shared spelling for names crossing from Java into VeroScript. */
public final class ScriptNames {
	private static final String ESCAPE = "vs_java_name_";
	private static final Pattern ASCII_NAME = Pattern.compile("[A-Za-z_][A-Za-z_0-9]*");
	private static final Set<String> RESERVED = Set.of(
		"bool", "int8", "uint8", "int16", "uint16", "int32", "uint32", "int64", "uint64",
		"string", "wstring", "unsigned", "auto", "fn", "function", "fallthrough", "struct",
		"import", "export", "using", "typedef", "namespace", "friend", "delete", "const",
		"constexpr", "ref", "explicit", "virtual", "override", "where", "operator", "template", "in", "nullptr", "null");
	private static final Set<String> CONTAINERS = Set.of(
		"channel", "array", "map", "multimap", "set", "multiset", "queue", "priority_queue",
		"stack", "ordered_map", "ordered_multimap", "deque", "ordered_multiset");

	public static String name(CharSequence javaName) { return encode(javaName.toString(), false); }
	public static String typeName(CharSequence javaName) { return encode(javaName.toString(), true); }
	public static String qualified(String javaName) {
		return java.util.Arrays.stream(javaName.split("\\.")).map(ScriptNames::typeName).collect(Collectors.joining("::"));
	}
	private static String encode(String name, boolean type) {
		if (ASCII_NAME.matcher(name).matches() && !RESERVED.contains(name)
			&& !(type && CONTAINERS.contains(name)) && !name.startsWith(ESCAPE)
			&& !name.startsWith("vs_java_generated_") && !name.startsWith("__")) return name;
		return ESCAPE + HexFormat.of().formatHex(name.getBytes(StandardCharsets.UTF_8));
	}
	private ScriptNames() {}
}
