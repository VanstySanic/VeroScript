// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.tools;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;
import org.veroscript.frontend.JavaFrontend;
import org.veroscript.frontend.JavaModel;
import org.veroscript.frontend.Json;
import org.veroscript.bindgen.JavaBindGen;
import org.veroscript.transpiler.JavaTranspiler;

/** Command-line surface shared by all build systems; no external Java dependencies. */
public final class JavaTools {
	private static final String USAGE = "frontend|bindgen|transpile [--out path] [--classpath paths] [--entry class] [--host-types qualified,names] [--package name] [--name name] sources.java...";
	public static void main(String[] arguments) {
		try
		{
			System.exit(run(arguments));
		}
		catch (IOException | IllegalArgumentException | IllegalStateException error)
		{
			System.err.println(error.getMessage());
			System.exit(2);
		}
	}
	public static int run(String... arguments) throws IOException {
		if (arguments.length == 1 && arguments[0].equals("--help")) { System.out.println(USAGE); return 0; }
		if (arguments.length == 1 && arguments[0].equals("--version")) { System.out.println(JavaModel.VERSION); return 0; }
		if (arguments.length == 0) throw new IllegalArgumentException("Usage: " + USAGE);
		String command = arguments[0];
		if (!Set.of("frontend", "bindgen", "transpile").contains(command)) throw new IllegalArgumentException("Unknown Java tool: " + command);
		Map<String, String> options = new LinkedHashMap<>(); List<Path> inputs = new ArrayList<>();
		Set<String> allowed = command.equals("frontend") ? Set.of("--out", "--classpath") : command.equals("bindgen") ? Set.of("--out", "--classpath", "--package", "--name") : Set.of("--out", "--classpath", "--entry", "--host-types");
		for (int i = 1; i < arguments.length; ++i) {
			String value = arguments[i];
			if (value.startsWith("--")) {
				if (!allowed.contains(value) || i + 1 == arguments.length) throw new IllegalArgumentException("Invalid or missing option: " + value);
				if (options.putIfAbsent(value, arguments[++i]) != null) throw new IllegalArgumentException("Duplicate option: " + value);
			}
			else
			{
				inputs.add(Path.of(value));
			}
		}
		if (inputs.isEmpty()) throw new IllegalArgumentException("At least one Java source is required");
		List<Path> classpath = options.containsKey("--classpath") ? Arrays.stream(options.get("--classpath").split(java.util.regex.Pattern.quote(java.io.File.pathSeparator))).map(Path::of).toList() : List.of();
		try (JavaFrontend.Compilation compilation = JavaFrontend.analyzeFiles(inputs, new JavaFrontend.Options(classpath, 17))) {
			if (command.equals("frontend")) {
				publish(options.get("--out"), compilation.model().toJson() + "\n");
				return compilation.model().success() ? 0 : 1;
			}
			if (command.equals("bindgen")) {
				if (!options.containsKey("--out")) throw new IllegalArgumentException("bindgen requires --out directory");
				String name = options.getOrDefault("--name", "VeroScriptBindings");
				JavaBindGen.Result result = JavaBindGen.generate(compilation.model(), options.getOrDefault("--package", ""), name);
				if (!result.success()) { diagnostics(result.diagnostics()); return 1; }
				Path output = Path.of(options.get("--out"));
				publish(output.resolve("bindings.json").toString(), result.catalog());
				publish(output.resolve(name + ".java").toString(), result.registrationSource());
				return 0;
			}
			Set<String> hostTypes = options.containsKey("--host-types") ? Set.of(options.get("--host-types").split(",")) : Set.of();
			JavaTranspiler.Result result = JavaTranspiler.generate(compilation, new JavaTranspiler.Options(options.getOrDefault("--entry", ""), hostTypes));
			if (!result.success()) { diagnostics(result.diagnostics()); return 1; }
			publish(options.get("--out"), result.source());
			if (options.containsKey("--out")) publish(options.get("--out") + ".map.json", result.sourceMapJson() + "\n");
			return 0;
		}
	}
	private static void diagnostics(List<JavaModel.Diagnostic> diagnostics) { System.err.println(Json.write(diagnostics)); }
	private static void publish(String file, String text) throws IOException {
		if (file == null) { System.out.print(text); return; }
		Path target = Path.of(file).toAbsolutePath().normalize(); Files.createDirectories(target.getParent());
		Path temporary = Files.createTempFile(target.getParent(), ".java-tool-", ".partial");
		try {
			Files.writeString(temporary, text, StandardCharsets.UTF_8);
			try
			{
				Files.move(temporary, target, StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
			}
			catch (AtomicMoveNotSupportedException unsupported)
			{
				Files.move(temporary, target, StandardCopyOption.REPLACE_EXISTING);
			}
		}
		finally
		{
			Files.deleteIfExists(temporary);
		}
	}
	private JavaTools() {}
}
