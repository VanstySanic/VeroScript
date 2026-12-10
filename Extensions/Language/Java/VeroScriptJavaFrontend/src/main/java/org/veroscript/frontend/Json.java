// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.frontend;

import java.lang.reflect.InvocationTargetException;
import java.util.Collection;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.TreeSet;

/** Deterministic JSON for the owned tooling model; no application reflection is performed. */
public final class Json {
	public static String quote(String text) {
		StringBuilder out = new StringBuilder("\"");
		for (int i = 0; i < text.length(); ++i) {
			char c = text.charAt(i);
			switch (c) {
				case '"' -> out.append("\\\"");
				case '\\' -> out.append("\\\\");
				case '\n' -> out.append("\\n");
				case '\r' -> out.append("\\r");
				case '\t' -> out.append("\\t");
				default -> {
					if (c < 32 || Character.isSurrogate(c)) out.append(String.format("\\u%04x", (int)c));
					else out.append(c);
				}
			}
		}
		return out.append('"').toString();
	}
	public static String write(Object value) {
		if (value == null) return "null";
		if (value instanceof String s) return quote(s);
		if (value instanceof Character c) return Integer.toString(c);
		if (value instanceof Boolean b) return b.toString();
		if (value instanceof Number n) {
			if ((n instanceof Double || n instanceof Float) && !Double.isFinite(n.doubleValue()))
				throw new IllegalArgumentException("JSON cannot represent a non-finite number");
			return n.toString();
		}
		if (value instanceof Enum<?> e) return quote(e.name().toLowerCase(java.util.Locale.ROOT));
		if (value instanceof Map<?, ?> map) {
			StringBuilder out = new StringBuilder("{");
			boolean first = true;
			for (var entry : map.entrySet()) {
				if (!first) out.append(','); first = false;
				out.append(quote((String)entry.getKey())).append(':').append(write(entry.getValue()));
			}
			return out.append('}').toString();
		}
		if (value instanceof java.util.Set<?> set) return write(new java.util.ArrayList<>(new TreeSet<>(set.stream().map(Object::toString).toList())));
		if (value instanceof Collection<?> list) {
			StringBuilder out = new StringBuilder("["); boolean first = true;
			for (Object item : list) { if (!first) out.append(','); first = false; out.append(write(item)); }
			return out.append(']').toString();
		}
		if (value.getClass().isRecord() && value.getClass().getName().startsWith("org.veroscript.")) {
			Map<String, Object> members = new LinkedHashMap<>();
			try {
				for (var component : value.getClass().getRecordComponents())
					members.put(component.getName(), component.getAccessor().invoke(value));
			}
			catch (IllegalAccessException | InvocationTargetException error)
			{
				throw new IllegalArgumentException("Cannot serialize tooling record", error);
			}
			return write(members);
		}
		throw new IllegalArgumentException("Unsupported JSON value: " + value.getClass().getName());
	}
	private Json() {}
}
