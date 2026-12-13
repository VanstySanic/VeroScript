// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.tests;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import java.util.Map;
import java.util.Set;
import javax.tools.ToolProvider;
import org.veroscript.*;
import org.veroscript.bindgen.*;
import org.veroscript.frontend.*;
import org.veroscript.transpiler.JavaTranspiler;

public final class ToolsTests {
	public static final class Host {
		public int value;
		public static final int ANSWER = 42;
		public Host(int value) { this.value = value; }
		public int add(int amount) { value += amount; return value; }
		public static long twice(long value) { return value * 2; }
		public static String echo(String value) { return value; }
		public static int sum(List<Integer> values) { return values.stream().mapToInt(Integer::intValue).sum(); }
		public static int[] reverse(int[] values) { int[] result = values.clone(); for (int i = 0; i < values.length; ++i) result[i] = values[values.length - 1 - i]; return result; }
		public static int first(List<Integer>[] bins) { return bins[0].get(0); }
		public int 累加$(int ref) { return value + ref; }
		public static Map<String, Integer> map(Map<String, Integer> values) { return values; }
		public static Set<Integer> set(Set<Integer> values) { return values; }
		public static void increment(Ref<Integer> value) { ++value.value; }
		public static int fail() { throw new IllegalStateException("host failure"); }
		public static Object object(Object value) { return value; }
		public Host self() { return this; }
		public static Host identity(Host value) { return value; }
		@ScriptIgnore public <T> T javaOnly(T value) { return value; }
	}
	public static class GenericBase<T> { public T echo(T value) { return value; } }
	public static final class Closed extends GenericBase<Integer> {}
	public record Data(int number, String text) {}
	public enum Choice { FIRST, @ScriptIgnore SECOND, THIRD }
	public static final class BadHost { public static int mutable = 1; }
	private static int checks;
	private static void check(boolean value, String message) { ++checks; if (!value) throw new AssertionError(message); }
	private static JavaFrontend.Compilation analyze(String name, String source) throws Exception {
		List<Path> paths = java.util.Arrays.stream(System.getProperty("java.class.path").split(java.util.regex.Pattern.quote(java.io.File.pathSeparator))).map(Path::of).toList();
		return JavaFrontend.analyze(List.of(new JavaFrontend.Source(name, source)), new JavaFrontend.Options(paths, 17));
	}
	private static void frontend() throws Exception {
		String source = "package demo; /** API docs */ public class Api { public int value; public Api(int x){value=x;} public long sum(long x,long y){return x+y;} public static String echo(String text){return text;} public <T> T id(T x){return x;} public static class Inner {} }";
		JavaModel.Unit detached;
		try (var compilation = analyze("demo/Api.java", source)) {
			detached = compilation.model(); check(detached.success(), detached.toJson());
			check(detached.declarations().size() == 2, "nested declarations");
			var api = detached.declarations().get(0);
			check(api.documentation().contains("API docs"), "Javadoc");
			check(api.methods().stream().anyMatch(m -> m.name().equals("sum") && m.returnType().scriptName().equals("int64")), "long signature");
			check(api.methods().stream().anyMatch(m -> m.name().equals("id") && m.typeParameters().size() == 1), "generic model");
			check(api.location().line() == 1 && api.location().start() > 0, "located declaration");
			check(!JavaBindGen.generate(detached, "demo", "Registration").success(), "open generic requires adapter");
		}
		check(!JavaModel.VERSION.isEmpty() && !JavaModel.VERSION.equals("development"), "Java SDK version metadata");
		check(detached.toJson().contains(JavaModel.VERSION), "detached immutable model");
		try (var bad = analyze("Bad.java", "public class Bad { int x = missing; }")) { check(!bad.model().success(), "semantic diagnostics"); }
		try (var syntax = analyze("Broken.java", "public class Broken {")) { check(!syntax.model().success(), "syntax diagnostics"); }
		try (var constants = analyze("Constants.java", "public class Constants {public static final double INF=1.0/0.0;public static final float NAN=0.0f/0.0f;}")) {
			check(constants.model().success() && constants.model().toJson().contains("Infinity"), "non-finite Java constants have valid JSON");
		}
		String sourceHost = """
			package demo;
			class HiddenParent {
				public int inherited(int value) { return value + 1; }
			}
			public class Counter extends HiddenParent {
				public enum Choice { A, B }
				public int value;
				public Counter(int initial) { value = initial; }
				public int add(int amount) { return value += amount; }
				public int 加$(int ref) { return ref + value; }
				public static long twice(long x) { return x * 2; }
				public static byte b(byte x) { return x; }
				public static byte[] bytes(byte[] x) { return x; }
			}
			""";
		String hostScript = "int main(){demo::Counter c=demo::Counter(4);return c.add(3)==7 && demo::Counter::twice(21i64)==42i64"
			+ " && c.inherited(41)==42 && c." + ScriptNames.name("加$") + "(35)==42 ? 0 : 1;}";
		try (var compilation = analyze("demo/Counter.java", sourceHost)) {
			var generated = JavaBindGen.generate(compilation.model(), "generated", "CounterBindings");
			check(generated.success(), generated.diagnostics().toString());
			check(generated.catalog().contains("\"version\":1") && generated.catalog().contains("\"paramTypes\":[\"int64\"]"), "canonical binding schema");
			Path root = Files.createTempDirectory("vero-java-bindgen-");
			try {
				Path host = root.resolve("Counter.java"), registration = root.resolve("CounterBindings.java");
				Files.writeString(host, sourceHost); Files.writeString(registration, generated.registrationSource());
				String generator = System.getenv("VEROSCRIPT_JAVA_AOT_GENERATOR");
				if (generator != null) {
					Path catalog = root.resolve("bindings.json"), script = root.resolve("main.vs"), log = root.resolve("catalog-check.log");
					Files.writeString(catalog, generated.catalog());
					Files.writeString(script, hostScript);
					Process process = new ProcessBuilder(generator, script.toString(), VeroScriptRuntime.platform(), root.resolve("aot").toString(), "--catalog", catalog.toString(), "--stdlib", System.getProperty("veroscript.stdlib.directory")).redirectErrorStream(true).redirectOutput(log.toFile()).start();
					try {
						if (!process.waitFor(60, java.util.concurrent.TimeUnit.SECONDS)) throw new AssertionError("Catalog compile timed out");
						check(process.exitValue() == 0, "Core imports and compiles generated catalog: " + Files.readString(log));
					}
					finally
					{
						if (process.isAlive())
						{
							process.destroyForcibly();
							process.waitFor(5, java.util.concurrent.TimeUnit.SECONDS);
						}
					}
				}
				check(ToolProvider.getSystemJavaCompiler().run(null, null, null, "--release", "17", "-parameters", "-proc:none",
					"-encoding", "UTF-8", "-cp", System.getProperty("java.class.path"), "-d", root.toString(),
					host.toString(), registration.toString()) == 0, "generated registrar compiles");
				try (var loader = new java.net.URLClassLoader(new java.net.URL[]{root.toUri().toURL()}, ToolsTests.class.getClassLoader()); Session session = new Session()) {
					loader.loadClass("generated.CounterBindings").getMethod("register", Session.class).invoke(null, session);
					if (generator != null) {
						Path live = root.resolve("live.json"), log = root.resolve("live-check.log"); Files.writeString(live, session.bindingsJson());
						Process process = new ProcessBuilder(generator, root.resolve("main.vs").toString(), VeroScriptRuntime.platform(), root.resolve("live-aot").toString(), "--catalog", live.toString(), "--stdlib", System.getProperty("veroscript.stdlib.directory")).redirectErrorStream(true).redirectOutput(log.toFile()).start();
						try {
							if (!process.waitFor(60, java.util.concurrent.TimeUnit.SECONDS)) throw new AssertionError("Live catalog compile timed out");
							check(process.exitValue() == 0, "Core imports live catalog: " + Files.readString(log));
							check(digest(Files.readString(root.resolve("aot/aot.json"))).equals(digest(Files.readString(root.resolve("live-aot/aot.json")))), "generated and live catalogs have identical native binding order and types");
						}
						finally
						{
							if (process.isAlive())
							{
								process.destroyForcibly();
								process.waitFor(5, java.util.concurrent.TimeUnit.SECONDS);
							}
						}
					}
					session.loadSource(hostScript).orThrow();
					check(session.run().orThrow().exitCode() == 0, "generated registrar executes");
				}
			}
			finally
			{
				removeTemporary(root);
			}
		}
		try (var compilation = analyze("Child.java", "public class Child extends org.veroscript.tests.ToolsTests.GenericBase<Integer> {}")) {
			var declaration = compilation.model().declarations().get(0);
			check(declaration.methods().stream().anyMatch(m -> m.name().equals("echo") && m.returnType().javaName().equals("java.lang.Integer")), "closed inherited generic signature");
			check(JavaBindGen.generate(compilation.model(), "", "ChildBindings").success(), "closed inherited binding generation");
		}
		try (var compilation = analyze("demo/Selection.java", """
			package demo;
			import org.veroscript.bindgen.ScriptIgnore;
			public class Selection {
				@ScriptIgnore public static int helper;
				@ScriptIgnore public <T> T unsupported(T input) { return input; }
				public int pick(int first, int second) { return second; }
				public enum Status { @ScriptIgnore SKIP, KEEP }
			}
			""")) {
			var result = JavaBindGen.generate(compilation.model(), "", "SelectionBindings");
			check(result.success() && !result.catalog().contains("unsupported") && !result.catalog().contains("helper")
				&& !result.catalog().contains("SKIP") && result.catalog().contains("\"enumValueInt64\":\"1\""), "binding selection and stable enum ordinals");
			var method = compilation.model().declarations().get(0).methods().stream().filter(m -> m.name().equals("pick")).findFirst().orElseThrow();
			check(method.parameters().get(0).location().start() < method.parameters().get(1).location().start(), "individual parameter source spans");
		}
	}
	private static void host() {
		try (Session session = new Session()) {
			String before = session.bindingsJson();
			try
			{
				JavaHost.register(session, BadHost.class);
				throw new AssertionError("Mutable static field accepted");
			}
			catch (IllegalArgumentException expected)
			{
				check(session.bindingsJson().equals(before), "invalid signatures do not partially register");
			}
			JavaHost registration = JavaHost.register(session, Host.class, Choice.class, Closed.class, Data.class);
			String name = JavaHost.scriptName(Host.class);
			String source = "int main(){" + name + " h=" + name + "(4); if(h.add(3)!=7)return 1; h.value=9; if(h.value!=9)return 2;"
				+ "if(" + name + "::twice(21i64)!=42)return 3; if(" + name + "::ANSWER!=42)return 4;"
				+ "if(" + name + "::sum(array<int>{2,3,5})!=10)return 5;"
				+ "array<int> a=" + name + "::reverse(array<int>{1,2,3}); if(a[0]!=3)return 6;"
				+ "int x=10;" + name + "::increment(&x);if(x!=11)return 7;"
				+ "if(" + name + "::echo(\"你好🌍\")!=\"你好🌍\")return 8;"
				+ "map<string,int> m=" + name + "::map(map<string,int>{\"x\":3});if(m[\"x\"]!=3)return 9;"
				+ "set<int> s=" + name + "::set(set<int>{1,2});if(len(s)!=2)return 10;"
				+ JavaHost.scriptName(Closed.class) + " c=" + JavaHost.scriptName(Closed.class) + "();if(c.echo(42)!=42)return 11;"
				+ JavaHost.scriptName(Data.class) + " d=" + JavaHost.scriptName(Data.class) + "(5,\"record\");if(d.number()!=5)return 12;"
				+ "if(cast<int>(" + JavaHost.scriptName(Choice.class) + "::THIRD)!=2)return 13;"
				+ "if(" + name + "::first(array<array<int>>{array<int>{42}})!=42)return 14;return 0;}";
			var loaded = session.loadSource(source); check(loaded.success(), loaded + "\n" + source); check(session.run().orThrow().exitCode() == 0, "generated host behavior");
			check(session.bindingsJson().contains("twice"), "host metadata exported");
			check(!session.bindingsJson().contains("javaOnly"), "live binding honors ScriptIgnore");
			check(!session.bindingsJson().contains("\"name\": \"SECOND\""), "live enum skips ignored name without shifting ordinals");
			session.loadSource("int main(){" + name + " bound=" + name + "(40);return bound."
				+ ScriptNames.name("累加$") + "(2)==42 ? 0 : 1;}").orThrow();
			check(session.run().orThrow().exitCode() == 0, "Java member names map to valid script symbols");
			session.loadSource(name + " advanceBound(" + name + " value){"
				+ name + " copy=value.self();if(copy!=value)return nullptr;copy.add(2);return " + name + "::identity(copy);}").orThrow();
			Host existing = new Host(40);
			try (Value bound = registration.bind(Host.class, existing); Value result = session.call("advanceBound", bound)) {
				check(result.getHostObject() == existing && existing.value == 42, "existing instance and return aliases preserve identity");
			}
			try (Value value = new Value(); Value boxed = new Value()) {
				value.setInt64(1L << 42); session.variant(boxed, "int64", value);
				check(boxed.variantType().equals("int64"), "variant concrete type");
			}
			session.loadSource("int main(){variant x=42i64;variant y=" + name + "::object(x);return cast<int64>(y)==42i64 ? 0 : 1;}").orThrow();
			check(session.run().orThrow().exitCode() == 0, "Object variant round trip");
			session.loadSource("int main(){return " + name + "::fail();}").orThrow(); check(!session.run().success(), "Java exception becomes script error");
		}
	}
	private static void staticInitializers() throws Exception {
		try (var compilation = analyze("StaticInitialization.java", """
			class Marker { static int ticks = 0; }
			class Unused {
				static int value = announce();
				static int announce() { Marker.ticks = 9; return 0; }
			}
			public class StaticInitialization {
				public static void main(String[] args) { System.out.println(Marker.ticks); }
			}
			""")) {
			check(compilation.model().success(), compilation.model().toJson());
			var emitted = JavaTranspiler.generate(compilation, "StaticInitialization");
			check(!emitted.success() && emitted.source().isEmpty(), "nonconstant static initializer has no generated output");
			check(emitted.diagnostics().stream().anyMatch(d -> d.message().contains("class initialization timing")
				&& d.location().line() == 3), "static initializer diagnosis points to the call");
		}
		try (var compilation = analyze("ConstantInitialization.java", """
			public class ConstantInitialization {
				static final int ANSWER = (84 / 2);
				static int copied = (ANSWER + 2) - 2;
				public static void main(String[] args) { System.out.println(copied); }
			}
			""")) {
			var emitted = JavaTranspiler.generate(compilation, "ConstantInitialization");
			check(emitted.success(), emitted.diagnostics().toString());
			List<String> output = new java.util.ArrayList<>();
			try (Session session = new Session(new Session.Options(output::add, null))) {
				session.loadSource(emitted.source()).orThrow();
				session.run().orThrow();
				check(output.equals(List.of("42")), "javac-folded and side-effect-free static constants");
			}
		}
	}

	private static void transpiler() throws Exception {
		try (var compilation = analyze("namespace/计数器$.java", """
			package namespace;
			public class 计数器$ {
				int ref;
				计数器$(int 数量) { this.ref = 数量; }
				int 加$(int export) { return ref + export; }
				public static void main(String[] args) {
					计数器$ 对象 = new 计数器$(40);
					int vs_java_name_726566 = 2;
					System.out.println(对象.加$(vs_java_name_726566));
				}
			}
			""")) {
			var emitted = JavaTranspiler.generate(compilation, "namespace.计数器$");
			check(emitted.success(), emitted.diagnostics().toString());
			StringBuilder printed = new StringBuilder();
			try (Session session = new Session(new Session.Options(printed::append, null))) {
				session.loadSource(emitted.source()).orThrow();
				session.run().orThrow();
				check(printed.toString().equals("42"), "Java names are translated consistently without collisions");
			}
		}
		try (var compilation = analyze("ArraysAndEnums.java", """
			import static java.lang.Integer.MAX_VALUE;
			enum Mode { FIRST, SECOND }
			public class ArraysAndEnums {
				static class NumberCell {
					int value;
					NumberCell(int value) { this.value = value; }
				}
				public static int test() {
					int[] values = new int[3];
					values[1] = (byte)255;
					values[2] = (short)65539;
					int total = 0;
					for (int value : values) total += value;
					Mode mode = Mode.SECOND;
					NumberCell cell = new NumberCell(total);
					NumberCell alias = cell;
					long width = cell == alias ? MAX_VALUE : 1L;
					return alias != null && alias.value == 2 && width == 2147483647L && mode == Mode.SECOND && (int)4294967297L == 1 ? 0 : 1;
				}
			}
			""")) {
			var generated = JavaTranspiler.generate(compilation, "");
			check(generated.success(), generated.diagnostics().toString());
			try (Session session = new Session()) {
				session.loadSource(generated.source() + "\nint main(){return ArraysAndEnums::test();}").orThrow();
				check(session.run().orThrow().exitCode() == 0, "primitive array defaults, for-each, enums and narrowing");
			}
		}
		String client = "public class Client {public static int test(){org.veroscript.tests.ToolsTests.Host host=new org.veroscript.tests.ToolsTests.Host(4);return host.add(3);}}";
		try (var compilation = analyze("Client.java", client)) {
			var emitted = JavaTranspiler.generate(compilation, new JavaTranspiler.Options("", Set.of(Host.class.getCanonicalName())));
			check(emitted.success(), emitted.diagnostics().toString());
			try (Session session = new Session()) {
				JavaHost.register(session, Host.class);
				session.loadSource(emitted.source() + "\nint main(){return Client::test()==7 ? 0 : 1;}").orThrow();
				check(session.run().orThrow().exitCode() == 0, "transpiler and live Java host interoperate");
			}
		}
		String arithmetic = "public class Arithmetic { public static int test(){int max=2147483647;int min=-2147483648;"
			+ "if(max+1!=min)return 1;if(min-1!=max)return 2;if(-min!=min)return 3;if(min/-1!=min)return 4;if(min%-1!=0)return 5;"
			+ "long big=9223372036854775807L;long small=-9223372036854775808L;if(big+1L!=small)return 6;if(small/-1L!=small)return 7;"
			+ "int old=max++;if(old!=2147483647||max!=min)return 8;if((-1>>>1)!=2147483647)return 9;if((1<<32)!=1)return 10;"
			+ "if((-1L>>>1)!=9223372036854775807L)return 11;if((-8>>2)!=-2)return 12;"
			+ "byte narrow=127;char letter='A';if(narrow+letter!=192)return 13;long total=2147483647L;total+=1;if(total!=2147483648L)return 14;return 0;} }";
		try (var compilation = analyze("Arithmetic.java", arithmetic)) {
			var emitted = JavaTranspiler.generate(compilation, ""); check(emitted.success(), emitted.diagnostics().toString());
			try (Session session = new Session()) {
				var loaded = session.loadSource(emitted.source() + "\nint main(){return Arithmetic::test();}"); check(loaded.success(), loaded.toString());
				var run = session.run().orThrow(); check(run.exitCode() == 0, "Java integer overflow semantics: " + run);
			}
		}
		String source = "package sample; public class Calc { public int value=0; public Calc(int x){this.value=x;} public int add(int x){value+=x;return value;} public static int total(int limit){int n=0;for(int i=0;i<limit;i++){if(i==2)continue;n+=i;}return n;} public static int test(){Calc c=new Calc(3);return c.add(4)+total(5);} }";
		try (var compilation = analyze("sample/Calc.java", source)) {
			var emitted = JavaTranspiler.generate(compilation, ""); check(emitted.success(), emitted.diagnostics().toString());
			check(!emitted.mappings().isEmpty(), "source map emitted");
			try (Session session = new Session()) {
				session.loadSource(emitted.source() + "\nint main(){return sample::Calc::test()==15 ? 0 : 1;}", "transpiled.vs").orThrow();
				check(session.run().orThrow().exitCode() == 0, "Java body executes with Core");
			}
		}
		try (var compilation = analyze("Program.java", "public class Program {public static void main(String[] args){System.out.println();System.out.println(42);}}")) {
			var emitted = JavaTranspiler.generate(compilation, "Program"); check(emitted.success(), emitted.diagnostics().toString());
			List<String> output = new java.util.ArrayList<>();
			try (Session session = new Session(new Session.Options(output::add, null))) {
				session.loadSource(emitted.source()).orThrow(); session.run().orThrow();
				check(output.equals(List.of("", "42")), "Java entry preserves blank and non-empty output lines");
			}
		}
		try (var compilation = analyze("Arguments.java", "public class Arguments {public static void main(String[] args){System.out.println(args.length);System.out.println(\"你好🌍\");}}")) {
			var emitted = JavaTranspiler.generate(compilation, "Arguments"); check(emitted.success(), emitted.diagnostics().toString());
			StringBuilder output = new StringBuilder();
			try (Session session = new Session(new Session.Options(text -> output.append(text), null))) {
				session.configure(Configuration.builder().arguments("a", "b").build()); session.loadSource(emitted.source()).orThrow(); session.run().orThrow();
				check(output.toString().equals("2你好🌍"), "entry arguments and Unicode literal: " + output);
			}
		}
		try (var compilation = analyze("Unsupported.java", "public class Unsupported {public static int f(){try{return 1;}finally{System.out.println(2);}}}")) {
			var emitted = JavaTranspiler.generate(compilation, ""); check(!emitted.success() && emitted.source().isEmpty(), "unsupported finally never silently dropped");
			check(emitted.diagnostics().get(0).location().line() > 0, "unsupported feature has source location");
		}
		check(!ScriptNames.name("null").equals("null"), "reserved VeroScript null literal is escaped");
		check(ScriptNames.name("ref").equals("ref"), "ref is a valid VeroScript identifier");
		try (var compilation = analyze("DefiniteAssignment.java", """
			public class DefiniteAssignment {
				public static int pick(boolean flag) {
					int chosen;
					if (flag) {
						chosen = 40;
					} else {
						chosen = 10;
					}
					return chosen + 2;
				}
			}
			""")) {
			var emitted = JavaTranspiler.generate(compilation, "");
			check(emitted.success(), emitted.diagnostics().toString());
			try (Session session = new Session()) {
				session.loadSource(emitted.source() + "\nint main(){return DefiniteAssignment::pick(true) == 42 && DefiniteAssignment::pick(false) == 12 ? 0 : 1;}").orThrow();
				check(session.run().orThrow().exitCode() == 0, "transpiler emits valid W1 definite-assignment locals");
			}
		}
		try (var unassigned = analyze("Unassigned.java", "public class Unassigned { public static int bad() { int x; return x; } }")) {
			check(!unassigned.model().success(), "unassigned Java local read is rejected");
		}
		nullableStrings();
		numericPromotionCompoundAndEnum();
	}
	private static void nullableStrings() throws Exception {
		record Case(String name, String source, int expectedLine) {}
		List<Case> cases = List.of(
			new Case("FieldNull.java", "public class FieldNull {\n\tString s = null;\n}", 2),
			new Case("StaticFieldNull.java", "public class StaticFieldNull {\n\tstatic String s = null;\n}", 2),
			new Case("LocalNull.java", "public class LocalNull {\n\tpublic static void f() {\n\t\tString s = null;\n\t}\n}", 3),
			new Case("ArrayNull.java", "public class ArrayNull {\n\tpublic static void f() {\n\t\tString[] s = {null};\n\t}\n}", 3),
			new Case("AssignNull.java", "public class AssignNull {\n\tpublic static void f() {\n\t\tString s = \"ok\";\n\t\ts = null;\n\t}\n}", 4),
			new Case("TernaryTrueNull.java", "public class TernaryTrueNull {\n\tpublic static String f(boolean b) {\n\t\treturn b ? null : \"ok\";\n\t}\n}", 3),
			new Case("TernaryFalseNull.java", "public class TernaryFalseNull {\n\tpublic static String f(boolean b) {\n\t\treturn b ? \"ok\" : null;\n\t}\n}", 3),
			new Case("MethodArgNull.java", "public class MethodArgNull {\n\tstatic void take(String s) {}\n\tpublic static void f() {\n\t\ttake(null);\n\t}\n}", 4),
			new Case("CtorArgNull.java", "public class CtorArgNull {\n\tString s = \"\";\n\tCtorArgNull(String s) { this.s = s; }\n\tpublic static CtorArgNull f() {\n\t\treturn new CtorArgNull(null);\n\t}\n}", 5),
			new Case("ReturnNull.java", "public class ReturnNull {\n\tpublic static String f() {\n\t\treturn null;\n\t}\n}", 3),
			new Case("SizedStringArray.java", "public class SizedStringArray {\n\tpublic static void f(int n) {\n\t\tString[] s = new String[n];\n\t}\n}", 3)
		);
		for (Case item : cases) {
			try (var compilation = analyze(item.name(), item.source())) {
				check(compilation.model().success(), item.name() + ": " + compilation.model().toJson());
				var emitted = JavaTranspiler.generate(compilation, "");
				check(!emitted.success() && emitted.source().isEmpty() && emitted.mappings().isEmpty(),
					item.name() + " must fail and suppress source/mappings");
				check(emitted.diagnostics().stream().anyMatch(d -> d.code().equals("VSJT1001")
					&& d.location().line() == item.expectedLine()),
					item.name() + " must emit VSJT1001 at line " + item.expectedLine() + ": " + emitted.diagnostics());
			}
		}
		try (var compilation = analyze("ValidStringsAndNullableClass.java", """
			public class ValidStringsAndNullableClass {
				static class Node {
					String label = "";
					Node next = null;
					Node(String label) { this.label = label; }
				}
				public static Node maybe(boolean ok) {
					String s = ok ? "hello" : "world";
					return ok ? new Node(s) : null;
				}
			}
			""")) {
			check(compilation.model().success(), compilation.model().toJson());
			var emitted = JavaTranspiler.generate(compilation, "");
			check(emitted.success() && !emitted.source().isEmpty() && !emitted.mappings().isEmpty(),
				"ordinary strings and nullable classes remain supported: " + emitted.diagnostics());
		}
	}
	private static void numericPromotionCompoundAndEnum() throws Exception {
		try (var compilation = analyze("NumericPromotion.java", """
			public class NumericPromotion {
				static int ticks = 0;
				static int bumpInt(int value) { ticks += 1; return value; }
				static float bumpFloat(float value) { ticks += 10; return value; }
				public static int test() {
					int ix = 16777217;
					float fy = 16777216f;
					if (!(ix == fy) || (ix != fy) || (ix > fy) || (ix < fy) || !(ix >= fy) || !(ix <= fy)) return 1;
					if (!(fy == ix) || (fy != ix) || (fy > ix) || (fy < ix) || !(fy >= ix) || !(fy <= ix)) return 2;
					if ((ix - fy) != 0f) return 3;
					int iz = 16777218;
					if ((iz == fy) || !(iz > fy) || !(fy < iz)) return 4;
					long lx = 16777217L;
					if (!(lx == fy) || (lx > fy) || !(fy == lx) || (lx != fy)) return 5;
					long lbig = 9007199254740993L;
					double dbig = 9007199254740992.0;
					if (!(lbig == dbig) || (lbig > dbig) || !(dbig == lbig)) return 6;
					boolean b = true;
					if (!(b == true) || (b != true)) return 7;
					ticks = 0;
					boolean eq = bumpInt(16777217) == bumpFloat(16777216f);
					if (!eq || ticks != 11) return 8;
					return 0;
				}
			}
			""")) {
			var emitted = JavaTranspiler.generate(compilation, "");
			check(emitted.success(), emitted.diagnostics().toString());
			try (Session session = new Session()) {
				session.loadSource(emitted.source() + "\nint main(){return NumericPromotion::test();}").orThrow();
				check(session.run().orThrow().exitCode() == 0, "Java binary numeric promotion in comparisons");
			}
		}
		try (var compilation = analyze("NarrowCompound.java", """
			public class NarrowCompound {
				public static int test() {
					byte b1 = 2; byte b2 = 1; b1 += b2;
					if ((int)b1 != 3) return 1;
					byte bWrap = 127; bWrap += b2;
					if ((int)bWrap != -128) return 2;
					byte bShift = 64; bShift <<= 1;
					if ((int)bShift != -128) return 3;
					short s1 = 2; short s2 = 1; s1 += s2;
					if ((int)s1 != 3) return 4;
					short sWrap = 32767; sWrap += s2;
					if ((int)sWrap != -32768) return 5;
					short sShift = 2; sShift <<= 3;
					if ((int)sShift != 16) return 6;
					char c1 = 65; char c2 = 1; c1 += c2;
					if ((int)c1 != 66) return 7;
					char cWrap = 65535; cWrap += c2;
					if ((int)cWrap != 0) return 8;
					int i1 = 2; int i2 = 1; i1 += i2;
					if (i1 != 3) return 9;
					return 0;
				}
			}
			""")) {
			var emitted = JavaTranspiler.generate(compilation, "");
			check(emitted.success(), emitted.diagnostics().toString());
			try (Session session = new Session()) {
				session.loadSource(emitted.source() + "\nint main(){return NarrowCompound::test();}").orThrow();
				check(session.run().orThrow().exitCode() == 0, "Java narrow integer compound assignment and shifts");
			}
		}
		try (var compilation = analyze("EnumReceiver.java", """
			enum Fruit { Apple, Pear }
			public class EnumReceiver {
				static Fruit select() { System.out.println(7); return Fruit.Pear; }
				public static void main(String[] args) {
					Fruit local = Fruit.Pear;
					System.out.println(select().Apple == Fruit.Apple);
					System.out.println(local.Apple == Fruit.Apple);
					System.out.println(Fruit.Apple == Fruit.Apple);
				}
			}
			""")) {
			var emitted = JavaTranspiler.generate(compilation, "EnumReceiver");
			check(emitted.success(), emitted.diagnostics().toString());
			List<String> output = new java.util.ArrayList<>();
			try (Session session = new Session(new Session.Options(output::add, null))) {
				session.loadSource(emitted.source()).orThrow();
				session.run().orThrow();
				check(output.equals(List.of("7", "true", "true", "true")), "enum value receiver preserves side effects: " + output);
			}
		}
	}
	private static void removeTemporary(Path root) throws Exception {
		// Only this test's freshly created directory; never user-supplied paths.
		try (var paths = Files.walk(root)) { for (Path path : paths.sorted(java.util.Comparator.reverseOrder()).toList()) Files.delete(path); }
	}
	private static String digest(String json) {
		var match = java.util.regex.Pattern.compile("\"nativeBindingsDigest\"\\s*:\\s*\"([0-9a-f]+)\"").matcher(json);
		if (!match.find()) throw new AssertionError("Missing native binding digest"); return match.group(1);
	}
	public static void main(String[] args) throws Exception {
		if (!java.util.Arrays.equals(args, new String[]{"static-initializers"})) {
			frontend();
			host();
			transpiler();
		}
		staticInitializers();
		System.out.println("Java tools checks: " + checks);
	}
	private ToolsTests() {}
}
