// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.List;
import java.util.Objects;

/** Explicit native signature. Java generic erasure never determines a script type. */
public record NativeType(int kind, String name, List<NativeType> arguments) {
	public static final NativeType VOID = scalar(0), INT32 = scalar(1), BOOL = scalar(2),
		DOUBLE = scalar(3), STRING = scalar(4), UINT32 = scalar(5), INT64 = scalar(10),
		UINT64 = scalar(11), FLOAT = scalar(24), INT8 = scalar(25), UINT8 = scalar(26),
		INT16 = scalar(27), UINT16 = scalar(28), VARIANT = scalar(29);

	public NativeType {
		if (kind < 0 || kind > 29) throw new IllegalArgumentException("Unknown native type");
		Objects.requireNonNull(name, "name");
		arguments = List.copyOf(arguments);
	}

	public NativeType(int kind, String name) {
		this(kind, name, List.of());
	}

	public static NativeType scalar(int kind) {
		return new NativeType(kind, "", List.of());
	}

	public static NativeType host(String name) {
		return new NativeType(6, name);
	}

	public static NativeType enumeration(String name) {
		return new NativeType(12, name);
	}

	public static NativeType function(String signature) {
		return new NativeType(23, signature);
	}

	public static NativeType container(int kind, NativeType... arguments) {
		return new NativeType(kind, "", List.of(arguments));
	}
}

