// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package android.content.res;

import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.Map;

/** Test-only filesystem fixture; never packaged into the Android AAR. */
public final class AssetManager {
	private final Path root;
	private final Map<String, Integer> openCounts = new HashMap<>();
	public AssetManager(Path root) { this.root = root; }
	public String[] list(String path) throws IOException {
		Path directory = root.resolve(path);
		if (!Files.isDirectory(directory)) { return new String[0]; }
		try (var children = Files.list(directory)) {
			return children.map(child -> child.getFileName().toString()).toArray(String[]::new);
		}
	}
	public InputStream open(String path) throws IOException {
		openCounts.merge(path, 1, Integer::sum);
		return Files.newInputStream(root.resolve(path));
	}
	public int openCount(String path) { return openCounts.getOrDefault(path, 0); }
}
