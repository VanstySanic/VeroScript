// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.bindgen;

import java.lang.reflect.*;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.Map;

/** Resolves closed inherited Java signatures without relying on erased reflection types. */
final class JavaSignatures {
	private static final class Applied implements ParameterizedType {
		private final Type raw, owner;
		private final Type[] arguments;
		Applied(Type raw, Type owner, Type[] arguments) { this.raw = raw; this.owner = owner; this.arguments = arguments.clone(); }
		@Override public Type getRawType() { return raw; }
		@Override public Type getOwnerType() { return owner; }
		@Override public Type[] getActualTypeArguments() { return arguments.clone(); }
		@Override public String getTypeName() { return raw.getTypeName() + "<" + String.join(",", java.util.Arrays.stream(arguments).map(Type::getTypeName).toList()) + ">"; }
	}
	static Type applied(Class<?> type, Type... arguments) { return new Applied(type, null, arguments); }
	static Method visibleDeclaration(Method method) {
		if (!method.isSynthetic() && !method.isBridge()) return method;
		if (!method.isBridge()) return null;

		// javac can publish a public bridge for an inherited method on a
		// package-private base. Invoke through it, but recover the source signature.
		Class<?> owner = method.getDeclaringClass();
		for (Class<?> parent = owner.getSuperclass(); parent != null && !Modifier.isPublic(parent.getModifiers()); parent = parent.getSuperclass()) {
			for (Method inherited : parent.getDeclaredMethods()) {
				if (inherited.isSynthetic() || !Modifier.isPublic(inherited.getModifiers())
					|| !inherited.getName().equals(method.getName()) || inherited.getReturnType() != method.getReturnType()
					|| !Arrays.equals(inherited.getParameterTypes(), method.getParameterTypes())) continue;

				var parameters = parameterNames(owner, inherited);
				for (Method declared : owner.getDeclaredMethods()) {
					if (!declared.isSynthetic() && declared.getName().equals(method.getName())
						&& method.getReturnType().isAssignableFrom(declared.getReturnType())
						&& parameterNames(owner, declared).equals(parameters)) return null;
				}
				return inherited;
			}
		}
		return null;
	}
	private static java.util.List<String> parameterNames(Class<?> owner, Method method) {
		return Arrays.stream(method.getGenericParameterTypes())
			.map(type -> resolve(owner, method.getDeclaringClass(), type).getTypeName()).toList();
	}
	static Type resolve(Class<?> owner, Class<?> declaring, Type type) {
		Map<TypeVariable<?>, Type> variables = bindings(owner, declaring, Map.of());
		return substitute(type, variables == null ? Map.of() : variables);
	}
	private static Map<TypeVariable<?>, Type> bindings(Type current, Class<?> declaring, Map<TypeVariable<?>, Type> inherited) {
		Class<?> raw = current instanceof Class<?> cls ? cls : (Class<?>)((ParameterizedType)current).getRawType();
		Map<TypeVariable<?>, Type> variables = new LinkedHashMap<>(inherited);
		if (current instanceof ParameterizedType applied) {
			TypeVariable<?>[] parameters = raw.getTypeParameters(); Type[] arguments = applied.getActualTypeArguments();
			for (int i = 0; i < parameters.length; ++i) variables.put(parameters[i], substitute(arguments[i], inherited));
		}
		if (raw == declaring) return variables;
		if (raw.getGenericSuperclass() != null) {
			var result = bindings(raw.getGenericSuperclass(), declaring, variables); if (result != null) return result;
		}
		for (Type parent : raw.getGenericInterfaces()) { var result = bindings(parent, declaring, variables); if (result != null) return result; }
		return null;
	}
	private static Type substitute(Type type, Map<TypeVariable<?>, Type> variables) {
		if (type instanceof TypeVariable<?> variable) return variables.getOrDefault(variable, variable);
		if (type instanceof ParameterizedType applied) return new Applied(applied.getRawType(), applied.getOwnerType(),
			java.util.Arrays.stream(applied.getActualTypeArguments()).map(t -> substitute(t, variables)).toArray(Type[]::new));
		if (type instanceof GenericArrayType array) {
			Type component = substitute(array.getGenericComponentType(), variables);
			if (component instanceof Class<?> cls) return Array.newInstance(cls, 0).getClass();
			return new GenericArrayType() {
				@Override public Type getGenericComponentType() { return component; }
				@Override public String getTypeName() { return component.getTypeName() + "[]"; }
			};
		}
		return type;
	}
	private JavaSignatures() {}
}
