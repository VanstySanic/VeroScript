// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.List;
import java.util.Objects;

/** Explicit host contracts; registering metadata never executes Java reflection. */
public final class Bindings {
	@FunctionalInterface public interface NativeFunction { void invoke(CallContext context, Value output) throws Exception; }
	@FunctionalInterface public interface TypePredicate { boolean isType(Object value, String expectedType) throws Exception; }
	@FunctionalInterface public interface GenericFactory { void instantiate(GenericContext context) throws Exception; }
	@FunctionalInterface public interface Interceptor { boolean invoke(Interception context, Value output) throws Exception; }
	@FunctionalInterface public interface MutationListener { void accept(Mutation event) throws Exception; }
	@FunctionalInterface public interface ReferenceVisitor { void accept(int kind, Value value) throws Exception; }
	public interface Serializer {
		void serialize(Serialization context) throws Exception;
		void deserialize(Deserialization context) throws Exception;
	}

	public record AnnotationArgument(String name, String value, boolean hasValue) {
		public AnnotationArgument { Objects.requireNonNull(name); Objects.requireNonNull(value); }
	}
	public record Annotation(String name, List<AnnotationArgument> arguments) {
		public Annotation { Objects.requireNonNull(name); arguments = List.copyOf(arguments); }
	}
	public record AnnotationArgumentDefinition(String name, String detail, String documentation) {
		public AnnotationArgumentDefinition { Objects.requireNonNull(name); Objects.requireNonNull(detail); Objects.requireNonNull(documentation); }
	}
	public record AnnotationDefinition(String name, String detail, String documentation,
			List<AnnotationArgumentDefinition> arguments, boolean ignoreCase) {
		public AnnotationDefinition {
			Objects.requireNonNull(name); Objects.requireNonNull(detail); Objects.requireNonNull(documentation);
			arguments = List.copyOf(arguments);
		}
	}
	public record Parameter(NativeType type, int flags, String name, String documentation,
			List<Annotation> annotations) {
		public static final int REF = 1, CONST_REF = 2;
		public Parameter {
			Objects.requireNonNull(type); Objects.requireNonNull(name); Objects.requireNonNull(documentation);
			annotations = List.copyOf(annotations);
			if ((flags & ~3) != 0 || flags == 3) throw new IllegalArgumentException("Invalid parameter flags");
		}
		public Parameter(NativeType type) { this(type, 0, "", "", List.of()); }
		public Parameter(NativeType type, int flags) { this(type, flags, "", "", List.of()); }
	}
	public record Function(String name, NativeType returnType, List<Parameter> parameters,
			NativeFunction callback, String documentation, String returnDocumentation,
			List<Annotation> annotations, List<String> typeParameters, String scriptReturnType,
			boolean genericHostObjectCast) {
		public Function {
			Objects.requireNonNull(name); Objects.requireNonNull(returnType); Objects.requireNonNull(callback);
			parameters = List.copyOf(parameters); Objects.requireNonNull(documentation);
			Objects.requireNonNull(returnDocumentation); annotations = List.copyOf(annotations);
			typeParameters = List.copyOf(typeParameters); Objects.requireNonNull(scriptReturnType);
		}
		public Function(String name, NativeType returnType, NativeFunction callback, Parameter... parameters) {
			this(name, returnType, List.of(parameters), callback, "", "", List.of(), List.of(), "", false);
		}
	}
	public record HostType(String name, int kind, String documentation, List<Annotation> annotations,
			boolean inheritable, boolean scopedEnum, String enumStorage) {
		public static final int ENUM = 0, STRUCT = 1, CLASS = 2;
		public HostType {
			Objects.requireNonNull(name); Objects.requireNonNull(documentation);
			annotations = List.copyOf(annotations); Objects.requireNonNull(enumStorage);
			if (kind < 0 || kind > 2) throw new IllegalArgumentException("Invalid host type kind");
		}
		public HostType(String name, int kind) { this(name, kind, "", List.of(), false, false, ""); }
	}
	public record Member(int kind, String name, NativeType returnType, List<Parameter> parameters,
			NativeFunction callback, long enumValue, String documentation, String returnDocumentation,
			List<Annotation> annotations, boolean operator, boolean constMethod, boolean mutableThis) {
		public static final int CONSTRUCTOR = 0, METHOD = 1, STATIC_METHOD = 2, GETTER = 3,
			SETTER = 4, ENUM_MEMBER = 5, FIELD = 6, STATIC_CONSTANT = 7;
		public Member {
			Objects.requireNonNull(name); Objects.requireNonNull(returnType);
			parameters = List.copyOf(parameters); Objects.requireNonNull(documentation);
			Objects.requireNonNull(returnDocumentation); annotations = List.copyOf(annotations);
			if (kind < 0 || kind > 7) throw new IllegalArgumentException("Invalid member kind");
		}
		public Member(int kind, String name, NativeType returnType, NativeFunction callback, Parameter... parameters) {
			this(kind, name, returnType, List.of(parameters), callback, 0, "", "", List.of(), false, false, false);
		}
	}
	public record Protocol(NativeFunction cloneValue, NativeFunction equalsValue,
			NativeFunction hashValue, NativeFunction subclassFactory) {}

	public record MethodTarget(long generation, long moduleIdentity, long declaringTypeIdentity,
			long methodIdentity, long functionIndex, String moduleName, String declaringType,
			String methodName, String qualifiedName, boolean virtualMethod,
			boolean constMethod, boolean returnsVoid) {}

	/** Values in this notification are borrowed until the listener returns. */
	public record Mutation(Value object, String objectType, String fieldName, long fieldIndex,
			int kind, Value value, long mutationVersion) {}

	private Bindings() {}
}

