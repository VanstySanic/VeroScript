// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.nio.file.Path;
import java.util.Objects;

/** Process-wide native compatibility, runtime identity and localization. */
public final class VeroScriptRuntime {
	public static final int ABI_VERSION = 0x00000102;

	public static int abiVersion() { return Native.abiVersion(); }
	public static String version() { return Native.runtimeVersion(); }
	public static String sdkVersion() { return NativeLoader.sdkVersion(); }
	public static String platform() { return Native.hostPlatform(); }
	public static long capabilities() { return Native.capabilities(); }
	public static long compileCapabilities() { return Native.compileCapabilities(); }
	public static boolean supports(long mask) { return (capabilities() & mask) == mask; }
	/** Returns the deployed standard library, or an empty string for an unbundled development build. */
	public static String standardLibraryDirectory() { capabilities(); return NativeLoader.standardLibrary(); }
	public static String language() { return Native.language(); }
	public static void language(String language) { Native.setLanguage(Objects.requireNonNull(language)); }
	public static String availableLanguagesJson() { return Native.availableLanguages(); }
	public static String translate(String message) { return Native.translate(Objects.requireNonNull(message)); }
	public static void loadCatalogs(Path directory) { Native.catalogs(directory.toAbsolutePath().toString(), false, false); }
	public static void mergeCatalogs(Path directory, boolean overrideExisting) {
		Native.catalogs(directory.toAbsolutePath().toString(), true, overrideExisting);
	}

	private VeroScriptRuntime() {}
}

