// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

/** Runs in a separate JVM with a deliberately incompatible JNI adapter. */
public final class CompatibilityTests {
	public static void main(String[] arguments) {
		try {
			VeroScriptRuntime.version();
			throw new AssertionError("Incompatible JNI adapter was accepted");
		}
		catch (UnsatisfiedLinkError expected)
		{
			if (!expected.getMessage().contains("JNI bridge ABI mismatch")) throw expected;
			System.out.println("Incompatible JNI adapter rejected before session creation");
		}
	}
	private CompatibilityTests() {}
}
