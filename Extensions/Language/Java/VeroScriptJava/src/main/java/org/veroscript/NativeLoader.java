// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.nio.file.FileAlreadyExistsException;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.HexFormat;
import java.util.Locale;
import java.util.Properties;

/** Resolves explicit deployments or the platform classifier JAR without PATH edits. */
final class NativeLoader {
	private static Path assets;
	private static boolean assetsChecked;

	static void load() {
		String directory = System.getProperty("veroscript.native.directory", "");
		if (!directory.isEmpty()) {
			Path root = Path.of(directory).toAbsolutePath();
			System.load(root.resolve(System.mapLibraryName("VeroScriptInterop")).toString());
			System.load(root.resolve(System.mapLibraryName("VeroScriptJava")).toString());
			return;
		}
		String target = target();
		String prefix = "org/veroscript/natives/" + target + "/";
		try (InputStream input = nativeResource(prefix + "manifest.txt")) {
			if (input == null) throw new UnsatisfiedLinkError(
				"Missing VeroScript native classifier " + target + "; add the matching native JAR or set veroscript.native.directory");
			Properties common = properties("META-INF/veroscript/sdk.properties");
			InputStream receipt = nativeResource(prefix + "native.properties");
			Properties nativeMetadata = readProperties(receipt != null ? receipt : nativeResource("META-INF/veroscript/native.properties"));
			for (String key : new String[]{"schemaVersion", "version", "sourceIdentity", "interopAbi", "bridgeAbi", "jniContract"}) {
				if (common.getProperty(key) == null || !common.getProperty(key).equals(nativeMetadata.getProperty(key))) {
					throw new UnsatisfiedLinkError("Mismatched VeroScript Java common/native JARs: " + key);
				}
			}
			if (!target.equals(nativeMetadata.getProperty("target"))) throw new UnsatisfiedLinkError("Java native classifier target mismatch");
			byte[] manifest = input.readAllBytes();
			Path root = Path.of(System.getProperty("java.io.tmpdir"), "veroscript-java", "native", target, hash(manifest))
				.toAbsolutePath().normalize();
			Files.createDirectories(root);
			for (String line : new String(manifest, StandardCharsets.UTF_8).split("\n")) {
				if (line.isBlank()) continue;
				String[] entry = line.trim().split(" ", 2);
				if (entry.length != 2) throw new IOException("Invalid native inventory");
				Path output = extract(prefix, entry[1], root, entry[0], true);
				System.load(output.toString());
			}
		}
		catch (IOException error)
		{
			UnsatisfiedLinkError failure = new UnsatisfiedLinkError("Cannot deploy VeroScript native libraries: " + error.getMessage());
			failure.initCause(error);
			throw failure;
		}
	}
	static String sdkVersion() {
		Properties props = properties("META-INF/veroscript/sdk.properties");
		if (props.isEmpty()) props = properties("META-INF/veroscript/build.properties");
		return props.getProperty("version", "development");
	}
	static String bridgeContract() { return properties("META-INF/veroscript/build.properties").getProperty("jniContract", ""); }
	private static Properties properties(String name) {
		return readProperties(NativeLoader.class.getResourceAsStream("/" + name));
	}
	private static Properties readProperties(InputStream stream) {
		Properties props = new Properties();
		try (InputStream input = stream) {
			if (input != null) props.load(new java.io.InputStreamReader(input, StandardCharsets.UTF_8));
		}
		catch (IOException error)
		{
			throw new IllegalStateException("Cannot read Java SDK metadata", error);
		}
		return props;
	}
	private static InputStream nativeResource(String name) {
		return NativeLoader.class.getClassLoader().getResourceAsStream(name);
	}

	static synchronized String standardLibrary() {
		String explicit = System.getProperty("veroscript.stdlib.directory", "");
		if (!explicit.isEmpty()) return Path.of(explicit).toAbsolutePath().toString();
		if (assetsChecked) return assets == null ? "" : assets.resolve("stdlib").toString();
		assetsChecked = true;
		try (InputStream input = NativeLoader.class.getResourceAsStream("/org/veroscript/assets/manifest.txt")) {
			if (input == null) return "";
			Path root = Files.createTempDirectory("veroscript-java-assets-").toAbsolutePath().normalize();
			root.toFile().deleteOnExit();
			for (String line : new String(input.readAllBytes(), StandardCharsets.UTF_8).split("\n")) {
				if (line.isBlank()) continue;
				String[] entry = line.trim().split(" ", 2);
				if (entry.length != 2) throw new IOException("Invalid asset inventory");
				extract("org/veroscript/assets/", entry[1], root, entry[0], false);
			}
			assets = root;
			Path locale = assets.resolve("localization");
			if (Files.isDirectory(locale)) Native.catalogs(locale.toString(), true, false);
			return assets.resolve("stdlib").toString();
		}
		catch (IOException error)
		{
			assetsChecked = false;
			throw new IllegalStateException("Cannot deploy VeroScript runtime assets", error);
		}
		catch (RuntimeException | Error error)
		{
			assets = null;
			assetsChecked = false;
			throw error;
		}
	}

	private static Path extract(String prefix, String name, Path root, String expectedHash, boolean persistent) throws IOException {
		Path output = root.resolve(name).normalize();
		if (!output.startsWith(root) || output.equals(root)) throw new IOException("Invalid inventory path");
		if (persistent && Files.exists(output)) {
			if (!hash(output).equals(expectedHash)) throw new IOException("Native cache checksum mismatch: " + name);
			return output;
		}
		Files.createDirectories(output.getParent());
		// Register parents before children because deleteOnExit runs in reverse order.
		if (!persistent) {
			java.util.List<Path> parents = new java.util.ArrayList<>();
			for (Path parent = output.getParent(); !parent.equals(root); parent = parent.getParent()) parents.add(parent);
			for (int index = parents.size() - 1; index >= 0; --index) parents.get(index).toFile().deleteOnExit();
		}
		Path temporary = Files.createTempFile(output.getParent(), "deploy-", ".partial");
		try {
			try (InputStream data = persistent ? nativeResource(prefix + name) : NativeLoader.class.getResourceAsStream("/" + prefix + name)) {
				if (data == null) throw new IOException("Missing packaged resource: " + name);
				Files.copy(data, temporary, StandardCopyOption.REPLACE_EXISTING);
			}
			if (!hash(temporary).equals(expectedHash)) throw new IOException("Packaged resource checksum mismatch: " + name);
			try { Files.move(temporary, output); }
			catch (FileAlreadyExistsException race)
			{
				if (!hash(output).equals(expectedHash)) throw new IOException("Native cache checksum mismatch: " + name, race);
			}
		}
		finally
		{
			Files.deleteIfExists(temporary);
		}
		if (!persistent) output.toFile().deleteOnExit();
		return output;
	}
	private static MessageDigest digest() {
		try { return MessageDigest.getInstance("SHA-256"); }
		catch (NoSuchAlgorithmException error)
		{
			throw new AssertionError(error);
		}
	}
	private static String hash(byte[] data) { return HexFormat.of().formatHex(digest().digest(data)); }
	private static String hash(Path path) throws IOException {
		MessageDigest digest = digest();
		try (InputStream input = Files.newInputStream(path)) {
			byte[] buffer = new byte[65536];
			for (int count; (count = input.read(buffer)) >= 0;) if (count != 0) digest.update(buffer, 0, count);
		}
		return HexFormat.of().formatHex(digest.digest());
	}

	static String target() {
		String os = System.getProperty("os.name").toLowerCase(Locale.ROOT);
		String arch = System.getProperty("os.arch").toLowerCase(Locale.ROOT);
		String cpu = switch (arch) {
			case "amd64", "x86_64", "x64" -> "x64";
			case "aarch64", "arm64" -> "arm64";
			case "x86", "i386", "i686" -> "x86";
			default -> throw new UnsupportedOperationException("Unsupported Java process architecture: " + arch);
		};
		String platform = os.startsWith("win") ? "win" : os.contains("mac") || os.contains("darwin") ? "macos"
			: os.contains("linux") ? "linux" : "";
		if (platform.isEmpty() || (!platform.equals("win") && cpu.equals("x86"))) {
			throw new UnsupportedOperationException("Unsupported Java native target: " + os + "/" + arch);
		}
		return platform + "-" + cpu;
	}

	private NativeLoader() {}
}

