// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.LinkedHashMap;
import java.util.Map;
import java.util.Objects;

/** A .vsapp/.vslib container. Successful load consumes its module and retains the metadata. */
public final class ScriptPackage extends NativeHandle implements AutoCloseable {
	public record BuildOptions(int kind, String name, long version, Map<String, byte[]> metadata, boolean stripDebugInfo) {
		public static final int APPLICATION = 1, LIBRARY = 2;
		public BuildOptions {
			if (kind != APPLICATION && kind != LIBRARY) throw new IllegalArgumentException("Unknown package kind");
			Objects.requireNonNull(name);
			Map<String, byte[]> copy = new LinkedHashMap<>();
			metadata.forEach((key, value) -> copy.put(Objects.requireNonNull(key), value.clone()));
			metadata = java.util.Collections.unmodifiableMap(copy);
		}
		@Override public Map<String, byte[]> metadata() {
			Map<String, byte[]> copy = new LinkedHashMap<>();
			metadata.forEach((key, value) -> copy.put(key, value.clone()));
			return java.util.Collections.unmodifiableMap(copy);
		}
	}
	public ScriptPackage(byte[] bytes) { super(Native.packageRead(Objects.requireNonNull(bytes), 0, null)); }
	public ScriptPackage(byte[] bytes, String signaturesJson, ApplicationServices services) {
		super(services.use(handle -> Native.packageRead(Objects.requireNonNull(bytes), handle, Objects.requireNonNull(signaturesJson))));
	}
	public String name() { return use(Native::packageName); }
	/** Package versions preserve all unsigned 64 bits. */
	public long versionBits() { return use(Native::packageVersion); }
	public int kind() { return use(Native::packageKind); }
	public Map<String, byte[]> metadata() {
		return use(handle -> {
			Map<String, byte[]> entries = new LinkedHashMap<>();
			String[] keys = Native.packageMetadataKeys(handle);
			for (int i = 0; i < keys.length; ++i) entries.put(keys[i], Native.packageMetadata(handle, i));
			return java.util.Collections.unmodifiableMap(entries);
		});
	}
	public byte[] canonicalSignedBytes() { return use(Native::packageSignedBytes); }
	@Override void releaseNative(long current) { Native.packageDestroy(current); }
	@Override public void close() { dispose(); }
}

