// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript;

/** Classifier routing is based on the JVM process architecture, independent of the build host. */
public final class PlatformTests {
	public static void main(String[] args) {
		String os = System.getProperty("os.name"), cpu = System.getProperty("os.arch");
		try {
			for (String[] sample : new String[][]{{"Windows 11", "amd64", "win-x64"}, {"Windows 11", "aarch64", "win-arm64"}, {"Windows 10", "x86", "win-x86"},
				{"Linux", "x86_64", "linux-x64"}, {"Linux", "aarch64", "linux-arm64"}, {"Mac OS X", "x86_64", "macos-x64"}, {"Mac OS X", "aarch64", "macos-arm64"}, {"Darwin", "arm64", "macos-arm64"}}) {
				System.setProperty("os.name", sample[0]); System.setProperty("os.arch", sample[1]);
				if (!NativeLoader.target().equals(sample[2])) throw new AssertionError(java.util.Arrays.toString(sample));
			}
			System.setProperty("os.name", "Linux"); System.setProperty("os.arch", "i386");
			try
			{
				NativeLoader.target();
				throw new AssertionError("Unsupported architecture accepted");
			}
			catch (UnsupportedOperationException expected)
			{
				// No misleading classifier fallback.
			}
		}
		finally
		{
			System.setProperty("os.name", os);
			System.setProperty("os.arch", cpu);
		}
		System.out.println("Java classifier routing passed");
	}
	private PlatformTests() {}
}
