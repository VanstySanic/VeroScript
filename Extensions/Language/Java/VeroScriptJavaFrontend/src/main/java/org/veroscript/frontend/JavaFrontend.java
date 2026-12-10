// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.frontend;

import com.sun.source.tree.ClassTree;
import com.sun.source.tree.CompilationUnitTree;
import com.sun.source.tree.Tree;
import com.sun.source.util.JavacTask;
import com.sun.source.util.TreePath;
import com.sun.source.util.TreePathScanner;
import com.sun.source.util.Trees;
import java.io.IOException;
import java.net.URI;
import java.net.URISyntaxException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.stream.Collectors;
import javax.lang.model.element.Element;
import javax.lang.model.element.ElementKind;
import javax.lang.model.element.ExecutableElement;
import javax.lang.model.element.TypeElement;
import javax.lang.model.element.VariableElement;
import javax.tools.DiagnosticCollector;
import javax.tools.JavaCompiler;
import javax.tools.JavaFileObject;
import javax.tools.SimpleJavaFileObject;
import javax.tools.StandardJavaFileManager;
import javax.tools.ToolProvider;

/** Semantic declaration analysis using supported javac APIs, with annotation processing disabled. */
public final class JavaFrontend {
	public record Source(String path, String text) {
		public Source { java.util.Objects.requireNonNull(path); java.util.Objects.requireNonNull(text); }
	}
	public record Options(List<Path> classPath, int release) {
		public Options { classPath = List.copyOf(classPath); if (release < 17) throw new IllegalArgumentException("Java source baseline is 17"); }
		public Options() { this(List.of(), 17); }
	}
	private static final class Input extends SimpleJavaFileObject {
		final Source source;
		Input(Source source) { super(uri(source.path()), Kind.SOURCE); this.source = source; }
		@Override public CharSequence getCharContent(boolean ignoreEncodingErrors) { return source.text(); }
		@Override public String getName() { return source.path(); }
	}
	private static URI uri(String name) {
		try
		{
			return new URI("memory", null, "/" + name.replace('\\', '/').replace(':', '_'), null);
		}
		catch (URISyntaxException error)
		{
			throw new IllegalArgumentException("Invalid Java source label", error);
		}
	}
	public static final class Compilation implements AutoCloseable {
		private final StandardJavaFileManager files;
		private final JavacTask task;
		private final Trees trees;
		private final List<CompilationUnitTree> syntax;
		private final Map<URI, Source> sources;
		private final JavaModel.Unit model;
		private boolean closed;
		private Compilation(StandardJavaFileManager files, JavacTask task, Trees trees,
				List<CompilationUnitTree> syntax, Map<URI, Source> sources, JavaModel.Unit model) {
			this.files = files; this.task = task; this.trees = trees; this.syntax = List.copyOf(syntax);
			this.sources = Map.copyOf(sources); this.model = model;
		}
		public JavaModel.Unit model() { return model; }
		public JavacTask task() { check(); return task; }
		public Trees trees() { check(); return trees; }
		public List<CompilationUnitTree> syntax() { check(); return syntax; }
		public String source(CompilationUnitTree unit) { check(); return sources.get(unit.getSourceFile().toUri()).text(); }
		public JavaModel.Location location(CompilationUnitTree unit, Tree tree) {
			check(); return position(trees, unit, tree, sources);
		}
		/** Builds one identity index for analyses that resolve many nodes in the same unit. */
		public Map<Tree, TreePath> paths(CompilationUnitTree unit) {
			check();
			Map<Tree, TreePath> result = new java.util.IdentityHashMap<>();
			result.put(unit, new TreePath(unit));
			new TreePathScanner<Void, Void>() {
				@Override public Void scan(Tree tree, Void unused) {
					if (tree != null) result.put(tree, new TreePath(getCurrentPath(), tree));
					return super.scan(tree, unused);
				}
			}.scan(new TreePath(unit), null);
			return java.util.Collections.unmodifiableMap(result);
		}
		private void check() { if (closed) throw new IllegalStateException("Java compilation is closed"); }
		@Override public void close() throws IOException { if (!closed) { closed = true; files.close(); } }
	}
	public static Compilation analyzeFiles(List<Path> paths, Options options) throws IOException {
		List<Source> sources = new ArrayList<>();
		for (Path path : paths) sources.add(new Source(path.toString(), Files.readString(path, StandardCharsets.UTF_8)));
		return analyze(sources, options);
	}
	public static Compilation analyze(List<Source> sources, Options options) throws IOException {
		if (sources.isEmpty()) throw new IllegalArgumentException("At least one Java source is required");
		JavaCompiler compiler = ToolProvider.getSystemJavaCompiler();
		if (compiler == null) throw new IllegalStateException("Java source tools require a full JDK 17 or newer");
		DiagnosticCollector<JavaFileObject> diagnostics = new DiagnosticCollector<>();
		StandardJavaFileManager manager = compiler.getStandardFileManager(diagnostics, Locale.ROOT, StandardCharsets.UTF_8);
		try {
			List<String> arguments = new ArrayList<>(List.of("--release", Integer.toString(options.release()), "-proc:none", "-implicit:none", "-encoding", "UTF-8"));
			if (!options.classPath().isEmpty()) {
				arguments.add("-classpath"); arguments.add(String.join(java.io.File.pathSeparator, options.classPath().stream().map(Path::toString).toList()));
			}
			Map<URI, Source> byUri = new LinkedHashMap<>(); List<Input> inputs = new ArrayList<>();
			for (Source source : sources) {
				Input input = new Input(source);
				if (byUri.putIfAbsent(input.toUri(), source) != null) throw new IllegalArgumentException("Duplicate Java source: " + source.path());
				inputs.add(input);
			}
			JavacTask task = (JavacTask)compiler.getTask(null, manager, diagnostics, arguments, null, inputs);
			List<CompilationUnitTree> units = new ArrayList<>(); task.parse().forEach(units::add); task.analyze();
			Trees trees = Trees.instance(task); List<JavaModel.Declaration> declarations = new ArrayList<>();
			for (CompilationUnitTree unit : units) for (Tree tree : unit.getTypeDecls()) {
				if (tree instanceof ClassTree type) collect(task, trees, unit, type, byUri, declarations);
			}
			List<JavaModel.Diagnostic> messages = diagnostics.getDiagnostics().stream().map(d -> {
				JavaModel.Severity severity = switch (d.getKind()) {
					case ERROR -> JavaModel.Severity.ERROR;
					case WARNING, MANDATORY_WARNING -> JavaModel.Severity.WARNING;
					default -> JavaModel.Severity.NOTE;
				};
				String file = d.getSource() == null ? "" : byUri.getOrDefault(d.getSource().toUri(), new Source(d.getSource().getName(), "")).path();
				return new JavaModel.Diagnostic(severity, d.getCode(), d.getMessage(Locale.ROOT),
					new JavaModel.Location(file, d.getLineNumber(), d.getColumnNumber(), d.getStartPosition(), d.getEndPosition()));
			}).toList();
			return new Compilation(manager, task, trees, units, byUri, new JavaModel.Unit(JavaModel.VERSION, declarations, messages));
		}
		catch (IOException | RuntimeException | Error error)
		{
			try
			{
				manager.close();
			}
			catch (IOException cleanup)
			{
				error.addSuppressed(cleanup);
			}
			throw error;
		}
	}
	private static void collect(JavacTask task, Trees trees, CompilationUnitTree unit, ClassTree syntax,
			Map<URI, Source> sources, List<JavaModel.Declaration> declarations) {
		Element raw = trees.getElement(TreePath.getPath(unit, syntax));
		if (!(raw instanceof TypeElement type)) return;
		List<JavaModel.Field> fields = new ArrayList<>(); List<JavaModel.Method> methods = new ArrayList<>();
		java.util.Set<Element> members = new java.util.LinkedHashSet<>(type.getEnclosedElements());
		for (Element member : task.getElements().getAllMembers(type))
			if (member.getModifiers().contains(javax.lang.model.element.Modifier.PUBLIC)
				&& !member.getEnclosingElement().toString().equals("java.lang.Object")) members.add(member);
		List<Element> allFields = members.stream().filter(member -> member.getKind().isField()).toList();
		for (Element member : members) {
			if (member.getKind().isField() && allFields.stream().anyMatch(other -> other != member
				&& other.getSimpleName().equals(member.getSimpleName()) && task.getElements().hides(other, member))) continue;
			Tree node = trees.getTree(member);
			TreePath memberPath = trees.getPath(member);
			CompilationUnitTree memberUnit = memberPath == null ? unit : memberPath.getCompilationUnit();
			if (!sources.containsKey(memberUnit.getSourceFile().toUri())) { node = null; memberUnit = unit; }
			JavaModel.Location location = node == null ? position(trees, unit, syntax, sources) : position(trees, memberUnit, node, sources);
			if (member instanceof VariableElement field) {
				var fieldType = task.getTypes().asMemberOf((javax.lang.model.type.DeclaredType)type.asType(), field);
				fields.add(new JavaModel.Field(field.getSimpleName().toString(), JavaTypes.describe(fieldType), modifiers(field),
					field.getKind() == ElementKind.ENUM_CONSTANT, constant(field.getConstantValue()), annotations(field), documentation(task, field), location));
			}
			else if (member instanceof ExecutableElement method)
			{
				var methodType = (javax.lang.model.type.ExecutableType)task.getTypes().asMemberOf((javax.lang.model.type.DeclaredType)type.asType(), method);
				List<JavaModel.Parameter> parameters = new ArrayList<>();
				for (int i = 0; i < method.getParameters().size(); ++i) {
					VariableElement parameter = method.getParameters().get(i);
					Tree parameterTree = node == null ? null : trees.getTree(parameter);
					JavaModel.Location parameterLocation = parameterTree == null ? location : position(trees, memberUnit, parameterTree, sources);
					parameters.add(new JavaModel.Parameter(parameter.getSimpleName().toString(), JavaTypes.describe(methodType.getParameterTypes().get(i)),
						method.isVarArgs() && i + 1 == method.getParameters().size(), annotations(parameter), parameterLocation));
				}
				String owner = type.getQualifiedName().toString(); boolean constructor = method.getKind() == ElementKind.CONSTRUCTOR;
				String name = constructor ? type.getSimpleName().toString() : method.getSimpleName().toString();
				String signature = owner + "#" + name + "(" + String.join(",", methodType.getParameterTypes().stream().map(p -> task.getTypes().erasure(p).toString()).toList()) + ")";
				String body = "";
				if (node instanceof com.sun.source.tree.MethodTree methodTree && methodTree.getBody() != null)
					body = text(trees, memberUnit, methodTree.getBody(), sources);
				methods.add(new JavaModel.Method(signature, owner, name, constructor,
					constructor ? JavaTypes.describe(type.asType()) : JavaTypes.describe(methodType.getReturnType()), parameters,
					method.getTypeParameters().stream().map(Object::toString).toList(), modifiers(method), annotations(method),
					documentation(task, method), body, location));
			}
		}
		List<JavaModel.Type> bases = new ArrayList<>();
		if (type.getSuperclass().getKind() != javax.lang.model.type.TypeKind.NONE) bases.add(JavaTypes.describe(type.getSuperclass()));
		type.getInterfaces().forEach(parent -> bases.add(JavaTypes.describe(parent)));
		declarations.add(new JavaModel.Declaration(type.getSimpleName().toString(), type.getQualifiedName().toString(),
			task.getElements().getBinaryName(type).toString(), type.getKind().name().toLowerCase(Locale.ROOT), modifiers(type),
			type.getTypeParameters().stream().map(Object::toString).toList(), bases, fields, methods, annotations(type), documentation(task, type), position(trees, unit, syntax, sources)));
		for (Tree member : syntax.getMembers()) if (member instanceof ClassTree nested) collect(task, trees, unit, nested, sources, declarations);
	}
	private static Set<String> modifiers(Element element) {
		return element.getModifiers().stream().map(m -> m.name().toLowerCase(Locale.ROOT)).collect(Collectors.toCollection(java.util.TreeSet::new));
	}
	private static Object constant(Object value) {
		if (value instanceof Double number && !Double.isFinite(number)) return new JavaModel.NonFiniteNumber("double", number.toString());
		if (value instanceof Float number && !Float.isFinite(number)) return new JavaModel.NonFiniteNumber("float", number.toString());
		return value;
	}
	private static List<JavaModel.Annotation> annotations(Element element) {
		return element.getAnnotationMirrors().stream().map(a -> new JavaModel.Annotation(a.getAnnotationType().toString(),
			a.getElementValues().entrySet().stream().map(e -> e.getKey().getSimpleName() + "=" + e.getValue()).toList())).toList();
	}
	private static String documentation(JavacTask task, Element element) {
		String result = task.getElements().getDocComment(element); return result == null ? "" : result;
	}
	private static String text(Trees trees, CompilationUnitTree unit, Tree tree, Map<URI, Source> sources) {
		long start = trees.getSourcePositions().getStartPosition(unit, tree), end = trees.getSourcePositions().getEndPosition(unit, tree);
		String source = sources.get(unit.getSourceFile().toUri()).text();
		return start >= 0 && end >= start && end <= source.length() ? source.substring((int)start, (int)end) : "";
	}
	private static JavaModel.Location position(Trees trees, CompilationUnitTree unit, Tree tree, Map<URI, Source> sources) {
		long start = trees.getSourcePositions().getStartPosition(unit, tree), end = trees.getSourcePositions().getEndPosition(unit, tree);
		return new JavaModel.Location(sources.get(unit.getSourceFile().toUri()).path(), start < 0 ? 0 : unit.getLineMap().getLineNumber(start),
			start < 0 ? 0 : unit.getLineMap().getColumnNumber(start), start, end);
	}
	private JavaFrontend() {}
}
