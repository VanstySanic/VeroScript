// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.bindgen;

import java.lang.reflect.Array;
import java.lang.reflect.Constructor;
import java.lang.reflect.Executable;
import java.lang.reflect.Field;
import java.lang.reflect.GenericArrayType;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.lang.reflect.ParameterizedType;
import java.lang.reflect.Type;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collection;
import java.util.Comparator;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.Set;
import org.veroscript.Bindings;
import org.veroscript.CallContext;
import org.veroscript.NativeType;
import org.veroscript.Session;
import org.veroscript.Value;
import org.veroscript.frontend.ScriptNames;

/** Public, typed host registration. Containers cross the boundary as values; Ref opts into writeback. */
public final class JavaHost {
	private final Session session;
	private final Map<Class<?>, Integer> ids = new LinkedHashMap<>();
	private final Map<String, Class<?>> names = new LinkedHashMap<>();
	private record HostExecutable(Executable target, Executable declaration) {}
	private JavaHost(Session session, Class<?>[] classes) {
		this.session = Objects.requireNonNull(session);
		Class<?>[] types = Arrays.stream(classes).filter(type -> !ignoredType(type))
			.sorted(Comparator.comparing(Class::getName)).toArray(Class<?>[]::new);
		for (Class<?> type : types) {
			for (Class<?> owner = type.getEnclosingClass(); owner != null; owner = owner.getEnclosingClass())
				if (!Modifier.isPublic(owner.getModifiers())) throw new IllegalArgumentException("Enclosing host types must be public: " + owner.getName());
			if (!Modifier.isPublic(type.getModifiers()) || type.getTypeParameters().length != 0 || type.isAnonymousClass() || type.isLocalClass())
				throw new IllegalArgumentException("Host types must be public, named and closed: " + type.getName());
			if (type.isMemberClass() && !Modifier.isStatic(type.getModifiers()))
				throw new IllegalArgumentException("A non-static member class requires an enclosing instance: " + type.getName());
			if (names.putIfAbsent(scriptName(type), type) != null) throw new IllegalArgumentException("Duplicate host type: " + type.getName());
		}
		// Resolve all signatures before the first registration changes the session.
		Map<Class<?>, List<HostExecutable>> methods = new LinkedHashMap<>();
		for (Class<?> type : types) {
			Set<String> signatures = new LinkedHashSet<>();
			List<HostExecutable> members = executables(type);
			methods.put(type, members);
			for (HostExecutable member : members) {
				Executable executable = member.declaration();
				if (executable.getTypeParameters().length != 0) throw new IllegalArgumentException("Open generic host method: " + executable);
				String key = executable instanceof Constructor<?> ? "<init>" : executable.getName();
				for (Type parameter : executable.getGenericParameterTypes()) {
					Type resolved = JavaSignatures.resolve(type, executable.getDeclaringClass(), parameter);
					key += "|" + (raw(resolved) == Ref.class ? "ref:" : "") + parameterType(resolved);
				}
				if (!signatures.add(key)) throw new IllegalArgumentException("Host overloads have the same script signature: " + executable);
				if (!Modifier.isPublic(member.target().getDeclaringClass().getModifiers()) && !member.target().trySetAccessible())
					throw new IllegalArgumentException("Java host executable is inaccessible: " + member.target());
				if (executable instanceof Method method) nativeType(JavaSignatures.resolve(type, executable.getDeclaringClass(), method.getGenericReturnType()));
			}
			for (Field field : type.isEnum() ? List.<Field>of() : fields(type)) {
				if (!Modifier.isPublic(field.getDeclaringClass().getModifiers()) && !field.trySetAccessible())
					throw new IllegalArgumentException("Java host field is inaccessible: " + field);
				nativeType(JavaSignatures.resolve(type, field.getDeclaringClass(), field.getGenericType()));
				if (Modifier.isStatic(field.getModifiers()) && !Modifier.isFinal(field.getModifiers())) throw new IllegalArgumentException("Mutable static host fields require explicit accessors: " + field);
			}
		}
		for (Class<?> type : types) ids.put(type, session.register(new Bindings.HostType(scriptName(type), type.isEnum() ? Bindings.HostType.ENUM : Bindings.HostType.CLASS, "", List.of(), false, type.isEnum(), type.isEnum() ? "int" : "")));
		for (Class<?> type : types) register(type, methods.get(type));
	}
	public static JavaHost register(Session session, Class<?>... types) { return new JavaHost(session, types); }
	private static boolean ignoredType(Class<?> type) {
		for (Class<?> current = type; current != null; current = current.getEnclosingClass())
			if (current.isAnnotationPresent(ScriptIgnore.class)) return true;
		return false;
	}
	public static String scriptName(Class<?> type) { return ScriptNames.qualified(type.getCanonicalName()); }
	/** Creates an owned script handle for an existing Java instance. Reuse the handle or a copy to preserve identity. */
	public <T> Value bind(Class<T> type, T instance) {
		typeId(type);
		type.cast(Objects.requireNonNull(instance));
		Value value = new Value();
		try {
			write(value, type, instance);
			return value;
		}
		catch (RuntimeException | Error failure)
		{
			value.close();
			throw failure;
		}
	}
	public int typeId(Class<?> type) {
		Integer id = ids.get(type); if (id == null) throw new IllegalArgumentException("Unregistered Java host type: " + type);
		return id;
	}
	private List<HostExecutable> executables(Class<?> type) {
		List<HostExecutable> result = new ArrayList<>();
		if (type.isEnum()) return result;
		if (!type.isInterface() && !Modifier.isAbstract(type.getModifiers())) {
			for (Constructor<?> constructor : type.getConstructors()) result.add(new HostExecutable(constructor, constructor));
		}
		for (Method method : type.getMethods()) {
			if (method.getDeclaringClass() == Object.class) continue;
			Method declaration = JavaSignatures.visibleDeclaration(method);
			if (declaration != null) result.add(new HostExecutable(method, declaration));
		}
		result.removeIf(member -> member.declaration().isAnnotationPresent(ScriptIgnore.class));
		result.sort(Comparator.comparing(member -> signature(type, member.declaration())));
		return result;
	}
	private String signature(Class<?> owner, Executable executable) {
		StringBuilder key = new StringBuilder(executable instanceof Constructor<?> ? "<init>" : ScriptNames.name(executable.getName()));
		for (Type parameter : executable.getGenericParameterTypes()) {
			Type type = JavaSignatures.resolve(owner, executable.getDeclaringClass(), parameter);
			key.append(raw(type) == Ref.class ? "|ref:" : "|value:").append(scriptType(parameterType(type)));
		}
		return key.toString();
	}
	private static List<Field> fields(Class<?> type) {
		Map<String, Field> result = new LinkedHashMap<>();
		for (Field field : type.getFields()) {
			if (field.isSynthetic() || field.isEnumConstant()) continue;
			Field old = result.get(field.getName());
			if (old == null || old.getDeclaringClass().isAssignableFrom(field.getDeclaringClass())) result.put(field.getName(), field);
			else if (!field.getDeclaringClass().isAssignableFrom(old.getDeclaringClass())) throw new IllegalArgumentException("Ambiguous inherited Java field: " + field.getName());
		}
		return result.values().stream().filter(field -> !field.isAnnotationPresent(ScriptIgnore.class))
			.sorted(Comparator.comparing(field -> ScriptNames.name(field.getName()))).toList();
	}
	private static Type argument(Type type, int index) {
		if (!(type instanceof ParameterizedType parameterized)) throw new IllegalArgumentException("Raw containers and references require explicit type arguments: " + type);
		return parameterized.getActualTypeArguments()[index];
	}
	private static Class<?> raw(Type type) {
		if (type instanceof Class<?> result) return result;
		if (type instanceof ParameterizedType parameterized && parameterized.getRawType() instanceof Class<?> result) return result;
		if (type instanceof GenericArrayType array) return Array.newInstance(raw(array.getGenericComponentType()), 0).getClass();
		throw new IllegalArgumentException("An unresolved Java generic type cannot cross the script boundary: " + type);
	}
	private static Type component(Type type, Class<?> rawClass) {
		return type instanceof GenericArrayType array ? array.getGenericComponentType() : rawClass.getComponentType();
	}
	private NativeType parameterType(Type type) {
		return nativeType(raw(type) == Ref.class ? argument(type, 0) : type);
	}
	public NativeType nativeType(Type type) {
		Class<?> cls = raw(type);
		if (cls == Ref.class) throw new IllegalArgumentException("Ref is supported only as a direct Java parameter");
		if (cls == void.class) return NativeType.VOID;
		if (cls == boolean.class || cls == Boolean.class) return NativeType.BOOL;
		if (cls == byte.class || cls == Byte.class) return NativeType.INT8;
		if (cls == short.class || cls == Short.class) return NativeType.INT16;
		if (cls == char.class || cls == Character.class) return NativeType.UINT16;
		if (cls == int.class || cls == Integer.class) return NativeType.INT32;
		if (cls == long.class || cls == Long.class) return NativeType.INT64;
		if (cls == float.class || cls == Float.class) return NativeType.FLOAT;
		if (cls == double.class || cls == Double.class) return NativeType.DOUBLE;
		if (cls == String.class) return NativeType.STRING;
		if (cls == Object.class) return NativeType.VARIANT;
		if (Collection.class.isAssignableFrom(cls) && !cls.isAssignableFrom(List.class.isAssignableFrom(cls) || cls == Collection.class ? ArrayList.class : LinkedHashSet.class)
			|| Map.class.isAssignableFrom(cls) && !cls.isAssignableFrom(LinkedHashMap.class))
			throw new IllegalArgumentException("Concrete Java container needs an explicit adapter: " + type);
		if (cls.isArray()) return NativeType.container(Value.ARRAY, nativeType(component(type, cls)));
		if (List.class.isAssignableFrom(cls) || Collection.class == cls) return NativeType.container(7, nativeType(argument(type, 0)));
		if (Set.class.isAssignableFrom(cls)) return NativeType.container(9, nativeType(argument(type, 0)));
		if (Map.class.isAssignableFrom(cls)) return NativeType.container(8, nativeType(argument(type, 0)), nativeType(argument(type, 1)));
		if (!names.containsKey(scriptName(cls))) throw new IllegalArgumentException("The host signature refers to an unregistered class: " + type);
		return cls.isEnum() ? NativeType.enumeration(scriptName(cls)) : NativeType.host(scriptName(cls));
	}
	private void register(Class<?> type, List<HostExecutable> executables) {
		int id = ids.get(type);
		if (type.isEnum()) {
			Object[] values = type.getEnumConstants();
			for (int i = 0; i < values.length; ++i) {
				String name = ((Enum<?>)values[i]).name();
				try {
					if (type.getField(name).isAnnotationPresent(ScriptIgnore.class)) continue;
				}
				catch (NoSuchFieldException failure)
				{
					throw new IllegalStateException(failure);
				}
				session.register(id, new Bindings.Member(Bindings.Member.ENUM_MEMBER, ScriptNames.name(name), NativeType.enumeration(scriptName(type)),
					List.of(), null, i, "", "", List.of(), false, false, false));
			}
			return;
		}
		for (HostExecutable member : executables) {
			Executable executable = member.declaration();
			boolean constructor = executable instanceof Constructor<?>;
			boolean isStatic = Modifier.isStatic(executable.getModifiers());
			int kind = constructor ? Bindings.Member.CONSTRUCTOR : isStatic ? Bindings.Member.STATIC_METHOD : Bindings.Member.METHOD;
			Type resultType = constructor ? type : JavaSignatures.resolve(type, executable.getDeclaringClass(), ((Method)executable).getGenericReturnType());
			Type[] parameterTypes = Arrays.stream(executable.getGenericParameterTypes()).map(t -> JavaSignatures.resolve(type, executable.getDeclaringClass(), t)).toArray(Type[]::new);
			List<Bindings.Parameter> parameters = new ArrayList<>();
			for (int i = 0; i < parameterTypes.length; ++i) parameters.add(new Bindings.Parameter(parameterType(parameterTypes[i]),
				raw(parameterTypes[i]) == Ref.class ? Bindings.Parameter.REF : 0, ScriptNames.name(executable.getParameters()[i].getName()), "", List.of()));
			String name = constructor ? ScriptNames.typeName(type.getSimpleName()) : ScriptNames.name(executable.getName());
			session.register(id, new Bindings.Member(kind, name, nativeType(resultType), parameters,
				(context, output) -> invoke(member.target(), parameterTypes, resultType, constructor || isStatic ? 0 : 1, context, output),
				0, "", "", List.of(), false, false, false));
		}
		for (Field field : fields(type)) {
			if (!Modifier.isPublic(field.getDeclaringClass().getModifiers())) field.trySetAccessible();
			Type fieldType = JavaSignatures.resolve(type, field.getDeclaringClass(), field.getGenericType());
			String name = ScriptNames.name(field.getName());
			boolean isStatic = Modifier.isStatic(field.getModifiers());
			if (isStatic && !Modifier.isFinal(field.getModifiers())) throw new IllegalArgumentException("Mutable static host fields require explicit accessors: " + field);
			session.register(id, new Bindings.Member(isStatic ? Bindings.Member.STATIC_CONSTANT : Bindings.Member.GETTER,
				name, nativeType(fieldType), (context, output) -> write(output, fieldType, field.get(isStatic ? null : context.hostThis()))));
			if (!isStatic && !Modifier.isFinal(field.getModifiers())) session.register(id, new Bindings.Member(Bindings.Member.SETTER,
				name, NativeType.VOID, (context, output) -> field.set(context.hostThis(), read(context.argument(1), fieldType)), new Bindings.Parameter(nativeType(fieldType))));
		}
		// Java reference types use Core's host-class identity. Value equality/hash
		// protocols belong to host structs and must not be installed on classes.
	}
	private void invoke(Executable executable, Type[] types, Type resultType, int offset, CallContext context, Value output) throws Exception {
		Object[] arguments = new Object[types.length];
		for (int i = 0; i < types.length; ++i) {
			if (raw(types[i]) == Ref.class) arguments[i] = new Ref<>(read(context.argument(i + offset), argument(types[i], 0)));
			else arguments[i] = read(context.argument(i + offset), types[i]);
		}
		Object receiver = offset == 0 ? null : context.hostThis();
		Object result;
		try {
			result = executable instanceof Constructor<?> constructor ? constructor.newInstance(arguments)
				: ((Method)executable).invoke(receiver, arguments);
		}
		catch (InvocationTargetException failure)
		{
			Throwable cause = failure.getCause(); if (cause instanceof Exception error) throw error;
			if (cause instanceof Error error) throw error; throw new IllegalStateException(cause);
		}
		for (int i = 0; i < types.length; ++i) if (arguments[i] instanceof Ref<?> reference)
			write(context.mutableArgument(i + offset), argument(types[i], 0), reference.value);
		if (raw(resultType) != void.class && !assignExisting(output, resultType, result, receiver, arguments, offset, context))
			write(output, resultType, result);
	}
	private boolean assignExisting(Value output, Type type, Object result, Object receiver, Object[] arguments, int offset, CallContext context) {
		if (result == null) return false;
		NativeType signature = nativeType(type);
		if (signature.kind() != 6 && signature.kind() != NativeType.VARIANT.kind()) return false;
		if (offset != 0 && result == receiver && assignCompatible(output, signature, context.argument(0))) return true;
		for (int i = 0; i < arguments.length; ++i)
			if (result == arguments[i] && assignCompatible(output, signature, context.argument(i + offset))) return true;
		return false;
	}
	private static boolean assignCompatible(Value output, NativeType signature, Value input) {
		boolean matches;
		if (signature.kind() == 6) {
			matches = input.kind() == Value.HOST_OBJECT && input.typeName().equals(signature.name());
		}
		else
		{
			if (input.kind() != Value.VARIANT || !input.hasVariantValue()) return false;
			try (Value payload = input.variantValue()) {
				matches = payload.kind() == Value.HOST_OBJECT;
			}
		}
		if (matches) output.assign(input);
		return matches;
	}
	public Object read(Value value, Type type) {
		return read(value, type, 0);
	}
	private Object read(Value value, Type type, int depth) {
		if (depth > 64) throw new IllegalArgumentException("Script binding value nesting exceeds 64 levels");
		Class<?> cls = raw(type);
		if (cls == Object.class) return readDynamic(value, depth + 1);
		if (value.isNull()) { if (cls.isPrimitive()) throw new IllegalArgumentException("A primitive Java parameter cannot be null"); return null; }
		if (cls == String.class) return value.getString();
		if (cls == boolean.class || cls == Boolean.class) return value.getBoolean();
		if (cls == byte.class || cls == Byte.class) return value.getInt8();
		if (cls == short.class || cls == Short.class) return value.getInt16();
		if (cls == char.class || cls == Character.class) return value.getUInt16();
		if (cls == int.class || cls == Integer.class) return value.getInt32();
		if (cls == long.class || cls == Long.class) return value.getInt64();
		if (cls == float.class || cls == Float.class) return value.getFloat();
		if (cls == double.class || cls == Double.class) return value.getDouble();
		if (cls.isEnum()) { long index = value.getEnum(); Object[] values = cls.getEnumConstants(); if (index < 0 || index >= values.length) throw new IllegalArgumentException("Unknown enum ordinal"); return values[(int)index]; }
		if (cls.isArray() || Collection.class.isAssignableFrom(cls)) {
			long count = value.size(); if (count > Integer.MAX_VALUE) throw new IllegalArgumentException("Container exceeds Java capacity");
			Type element = cls.isArray() ? component(type, cls) : argument(type, 0);
			if (Set.class.isAssignableFrom(cls)) {
				Set<Object> result = new LinkedHashSet<>(); value.visitSet(item -> result.add(read(item, element, depth + 1))); return result;
			}
			List<Object> result = new ArrayList<>((int)count);
			for (int i = 0; i < count; ++i) try (Value item = value.get(i)) { result.add(read(item, element, depth + 1)); }
			if (!cls.isArray()) return result;
			Object array = Array.newInstance(cls.getComponentType(), (int)count);
			for (int i = 0; i < count; ++i) Array.set(array, i, result.get(i));
			return array;
		}
		if (Map.class.isAssignableFrom(cls)) {
			Map<Object, Object> result = new LinkedHashMap<>();
			value.visitMap((key, item) -> result.put(read(key, argument(type, 0), depth + 1), read(item, argument(type, 1), depth + 1))); return result;
		}
		return cls.cast(value.getHostObject());
	}
	public void write(Value output, Type type, Object value) {
		write(output, type, value, 0, java.util.Collections.newSetFromMap(new java.util.IdentityHashMap<>()));
	}
	private void write(Value output, Type type, Object value, int depth, Set<Object> active) {
		if (depth > 64) throw new IllegalArgumentException("Java binding value nesting exceeds 64 levels");
		Class<?> cls = raw(type);
		if (cls == Object.class) {
			if (value == null) { output.setEmptyVariant(); return; }
			Type concrete = dynamicType(value);
			try (Value payload = new Value()) { write(payload, concrete, value, depth + 1, active); session.variant(output, scriptType(nativeType(concrete)), payload); }
			return;
		}
		if (value == null) { output.setNull(); return; }
		if (cls == String.class) { output.setString((String)value); return; }
		if (cls == boolean.class || cls == Boolean.class) { output.setBoolean((Boolean)value); return; }
		if (cls == byte.class || cls == Byte.class) { output.setInt8((Byte)value); return; }
		if (cls == short.class || cls == Short.class) { output.setInt16((Short)value); return; }
		if (cls == char.class || cls == Character.class) { output.setUInt16((Character)value); return; }
		if (cls == int.class || cls == Integer.class) { output.setInt32((Integer)value); return; }
		if (cls == long.class || cls == Long.class) { output.setInt64((Long)value); return; }
		if (cls == float.class || cls == Float.class) { output.setFloat((Float)value); return; }
		if (cls == double.class || cls == Double.class) { output.setDouble((Double)value); return; }
		if (cls.isEnum()) { output.setEnum(scriptName(cls), ((Enum<?>)value).ordinal()); return; }
		if (cls.isArray() || Collection.class.isAssignableFrom(cls)) {
			if (!active.add(value)) throw new IllegalArgumentException("Cyclic Java containers require an explicit host object adapter");
			Type element = cls.isArray() ? component(type, cls) : argument(type, 0);
			List<Object> items = new ArrayList<>();
			if (cls.isArray()) for (int i = 0; i < Array.getLength(value); ++i) items.add(Array.get(value, i));
			else items.addAll((Collection<?>)value);
			Value[] converted = new Value[items.size()];
			try {
				for (int i = 0; i < items.size(); ++i) { converted[i] = new Value(); write(converted[i], element, items.get(i), depth + 1, active); }
				if (Set.class.isAssignableFrom(cls)) output.setSet(Value.SET, scriptType(nativeType(element)), converted);
				else output.setSequence(Value.ARRAY, scriptType(nativeType(element)), converted);
			}
			finally
			{
				for (Value item : converted) if (item != null) item.close();
				active.remove(value);
			}
			return;
		}
		if (Map.class.isAssignableFrom(cls)) {
			if (!active.add(value)) throw new IllegalArgumentException("Cyclic Java containers require an explicit host object adapter");
			Map<?, ?> map = (Map<?, ?>)value; Value[] keys = new Value[map.size()], values = new Value[map.size()]; int i = 0;
			try {
				for (var entry : map.entrySet()) { keys[i] = new Value(); values[i] = new Value(); write(keys[i], argument(type, 0), entry.getKey(), depth + 1, active); write(values[i], argument(type, 1), entry.getValue(), depth + 1, active); ++i; }
				output.setMap(Value.MAP, scriptType(nativeType(argument(type, 0))), scriptType(nativeType(argument(type, 1))), keys, values);
			}
			finally
			{
				for (Value item : keys) if (item != null) item.close();
				for (Value item : values) if (item != null) item.close();
				active.remove(value);
			}
			return;
		}
		output.setHostObject(typeId(cls), scriptName(cls), value,
			(object, expected) -> names.containsKey(expected) && names.get(expected).isInstance(object));
	}
	public static String scriptType(NativeType type) {
		return switch (type.kind()) {
			case 0 -> "void"; case 1 -> "int"; case 2 -> "bool"; case 3 -> "double"; case 4 -> "string";
			case 5 -> "unsigned int"; case 6, 12 -> type.name(); case 10 -> "int64"; case 11 -> "uint64";
			case 24 -> "float"; case 25 -> "int8"; case 26 -> "uint8"; case 27 -> "int16"; case 28 -> "uint16"; case 29 -> "variant";
			case 7, 8, 9 -> (type.kind() == 7 ? "array" : type.kind() == 8 ? "map" : "set") + "<" + String.join(",", type.arguments().stream().map(JavaHost::scriptType).toList()) + ">";
			default -> throw new IllegalArgumentException("Unsupported generated binding type: " + type);
		};
	}
	private Type dynamicType(Object value) {
		if (value instanceof Map<?, ?>) return JavaSignatures.applied(Map.class, Object.class, Object.class);
		if (value instanceof Set<?>) return JavaSignatures.applied(Set.class, Object.class);
		if (value instanceof Collection<?>) return JavaSignatures.applied(List.class, Object.class);
		Class<?> type = value.getClass();
		if (ids.containsKey(type) || type.isArray() || value instanceof Number || value instanceof Boolean || value instanceof Character || value instanceof String) return type;
		return ids.keySet().stream().filter(t -> t.isInstance(value)).findFirst().orElseThrow(() -> new IllegalArgumentException("Unregistered dynamic Java value: " + type.getName()));
	}
	private Object readDynamic(Value value, int depth) {
		if (depth > 64) throw new IllegalArgumentException("Script binding value nesting exceeds 64 levels");
		if (value.kind() == Value.VARIANT) {
			if (!value.hasVariantValue()) return null;
			try (Value payload = value.variantValue()) { return readDynamic(payload, depth + 1); }
		}
		return switch (value.kind()) {
			case Value.NULL -> null;
			case Value.INT8 -> value.getInt8(); case Value.UINT8 -> value.getUInt8(); case Value.INT16 -> value.getInt16(); case Value.UINT16 -> value.getUInt16();
			case Value.INT32 -> value.getInt32(); case Value.INT64 -> value.getInt64(); case Value.FLOAT -> value.getFloat(); case Value.DOUBLE -> value.getDouble();
			case Value.BOOL -> value.getBoolean(); case Value.STRING -> value.getString(); case Value.HOST_OBJECT -> value.getHostObject();
			case Value.ARRAY -> read(value, JavaSignatures.applied(List.class, Object.class), depth + 1);
			case Value.MAP -> read(value, JavaSignatures.applied(Map.class, Object.class, Object.class), depth + 1);
			case Value.SET -> read(value, JavaSignatures.applied(Set.class, Object.class), depth + 1);
			case Value.ENUM -> { Class<?> type = names.get(value.typeName()); if (type == null) throw new IllegalArgumentException("Unregistered enum value"); yield read(value, type, depth + 1); }
			default -> throw new IllegalArgumentException("Script value requires an explicit Java adapter: " + value.kind());
		};
	}
}
