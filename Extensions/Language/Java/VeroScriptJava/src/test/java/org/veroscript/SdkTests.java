// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.math.BigInteger;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;

/** Exercises the installed public API through real Core execution, with JNI checks enabled. */
public final class SdkTests {
	private static int assertions;
	private static void check(boolean condition, String message) {
		++assertions;
		if (!condition) throw new AssertionError(message);
	}
	private static <T extends Throwable> T fails(Class<T> type, Runnable action) {
		try { action.run(); }
		catch (Throwable error)
		{
			if (!type.isInstance(error)) throw new AssertionError("Wrong exception", error);
			++assertions;
			return type.cast(error);
		}
		throw new AssertionError("Expected " + type.getSimpleName());
	}
	private static Session session() {
		Session session = new Session(new Session.Options(line -> {}, line -> {}));
		session.configure(config().build());
		return session;
	}
	private static Configuration.Builder config() {
		Configuration.Builder builder = Configuration.builder().backend(Configuration.Backend.VM);
		String stdlib = NativeLoader.standardLibrary();
		return stdlib.isEmpty() ? builder : builder.stdlibPaths(stdlib);
	}
	private static Value integer(int value) {
		Value result = new Value(); result.setInt32(value); return result;
	}

	private static void primitives() {
		check(VeroScriptRuntime.abiVersion() == VeroScriptRuntime.ABI_VERSION, "ABI identity");
		check(!VeroScriptRuntime.version().isBlank(), "Runtime identity");
		check(VeroScriptRuntime.platform().equals(NativeLoader.target()), "Native runtime matches the JVM platform");
		check(VeroScriptRuntime.supports(Capabilities.HOST_BINDINGS), "Binding capability");
		check(VeroScriptRuntime.supports(Capabilities.RELOAD_STATUS), "Reload status capability");
		try (Value value = new Value()) {
			check(value.kind() == Value.INVALID, "New value");
			value.setInt32(Integer.MIN_VALUE); check(value.getInt32() == Integer.MIN_VALUE, "int32");
			value.setInt64(Long.MAX_VALUE); check(value.getInt64() == Long.MAX_VALUE, "int64 max");
			value.setInt64(Long.MIN_VALUE); check(value.getInt64() == Long.MIN_VALUE, "int64 min");
			value.setUInt32(0xffff_ffffL); check(value.getUInt32() == 0xffff_ffffL, "uint32");
			fails(IllegalArgumentException.class, () -> value.setUInt32(-1));
			BigInteger maximum = BigInteger.ONE.shiftLeft(64).subtract(BigInteger.ONE);
			value.setUInt64(maximum); check(value.getUInt64().equals(maximum), "uint64 lossless");
			check(value.getUInt64Bits() == -1L, "uint64 bit pattern");
			fails(IllegalArgumentException.class, () -> value.setUInt64(maximum.add(BigInteger.ONE)));
			value.setFloat(1.25f); check(value.getFloat() == 1.25f, "float");
			value.setDouble(Double.NaN); check(Double.isNaN(value.getDouble()), "NaN");
			value.setInt8((byte)-128); check(value.getInt8() == -128, "int8");
			value.setUInt8((short)255); check(value.getUInt8() == 255, "uint8");
			value.setInt16(Short.MIN_VALUE); check(value.getInt16() == Short.MIN_VALUE, "int16");
			value.setUInt16('\uffff'); check(value.getUInt16() == 65535, "UTF-16 code unit");
			value.setBoolean(true); check(value.getBoolean(), "boolean");
			String text = "Hello 中文 \u0000 \ud83d\ude80";
			value.setString(text); check(value.getString().equals(text), "UTF-8/NUL/supplementary");
			check(Arrays.equals(value.getUtf8Bytes(), text.getBytes(java.nio.charset.StandardCharsets.UTF_8)), "exact UTF-8 bytes");
			fails(VeroScriptException.class, () -> value.setString("\ud800"));
			check(value.getString().equals(text), "Rejected string preserves old value");
			value.setWideString("\ud800\u0000\uffff"); check(value.getWideString().equals("\ud800\u0000\uffff"), "wide code units");
			value.setUtf8Bytes(new byte[]{(byte)0xff, 0}); check(value.getUtf8Bytes()[0] == (byte)0xff, "byte strings preserve invalid UTF-8");
			fails(VeroScriptException.class, value::getString);
			value.setNull(); check(value.isNull(), "null");
			value.setEmptyVariant(); check(!value.hasVariantValue(), "empty variant");
			value.setEnum("Example", 9); check(value.getEnum() == 9, "enum");
			try (Value copy = value.copy(); Value assigned = new Value()) {
				assigned.assign(copy); check(assigned.getEnum() == 9, "clone and assignment");
			}
			value.reset(); check(value.kind() == Value.INVALID, "reset");
		}
		check(Checks.arraySize(Integer.MAX_VALUE) == Integer.MAX_VALUE, "Java size upper boundary");
		fails(VeroScriptException.class, () -> Checks.arraySize(1L << 31));
		fails(VeroScriptException.class, () -> Checks.arraySize(-1));
		Value closed = new Value(); closed.close(); closed.close();
		fails(IllegalStateException.class, closed::kind);
	}

	private static void containers() {
		try (Value a = integer(2); Value b = integer(4); Value sequence = new Value()) {
			for (int kind : new int[]{Value.ARRAY, Value.QUEUE, Value.STACK, Value.DEQUE, Value.PRIORITY_QUEUE}) {
				sequence.setSequence(kind, "int", a, b);
				check(sequence.size() == 2, "sequence size " + kind);
				try (Value item = sequence.get(0)) { check(item.kind() == Value.INT32, "typed element"); }
				fails(IllegalArgumentException.class, () -> sequence.get(-1));
			}
			for (int kind : new int[]{Value.MAP, Value.ORDERED_MAP, Value.MULTI_MAP, Value.ORDERED_MULTI_MAP}) {
				sequence.setMap(kind, "int", "int", new Value[]{a}, new Value[]{b});
				check(sequence.size() == 1, "map size");
				try (Value found = sequence.find(a).orElseThrow()) {
					if (kind == Value.MULTI_MAP || kind == Value.ORDERED_MULTI_MAP) {
						try (Value first = found.get(0)) { check(first.getInt32() == 4, "multimap lookup"); }
					}
					else
						check(found.getInt32() == 4, "map lookup");
				}
				check(sequence.find(b).isEmpty(), "missing key");
				AtomicReference<Value> borrowed = new AtomicReference<>();
				sequence.visitMap((key, value) -> { check(key.getInt32() == 2, "visitor key"); borrowed.set(value); });
				check(fails(VeroScriptException.class, borrowed.get()::getInt32).status() == Status.EXPIRED, "visitor expiry");
				check(fails(VeroScriptException.class, () -> sequence.visitMap((key, value) -> { throw new Exception("visitor-failed"); })).getMessage().contains("visitor-failed"), "visitor exception");
			}
			for (int kind : new int[]{Value.SET, Value.MULTI_SET, Value.ORDERED_MULTI_SET}) {
				sequence.setSet(kind, "int", a, b); check(sequence.size() == 2, "set size");
				check(sequence.contains(b), "set contains");
				AtomicInteger visits = new AtomicInteger(); sequence.visitSet(value -> visits.incrementAndGet());
				check(visits.get() == 2, "set enumeration");
			}
			sequence.setChannel("int", 1);
			check(sequence.channelCapacity() == 1 && sequence.size() == 0, "channel shape");
			check(sequence.trySend(a) && !sequence.trySend(b), "bounded send");
			try (Value output = integer(99)) {
				check(sequence.tryReceive(output) && output.getInt32() == 2, "channel receive");
				check(!sequence.receiveFor(output, 1) && output.getInt32() == 2, "empty receive preserves output");
			}
			sequence.closeChannel(); check(sequence.isChannelClosed(), "channel close");
			check(!sequence.sendFor(a, 1), "closed channel send");
		}
		try (Value channel = new Value(); Value host = new Value()) {
			Runnable closeHost = host::close;
			AtomicReference<Value> replacement = new AtomicReference<>();
			channel.setChannel("int", 1);
			host.setHostObject(1, "JavaChannelProbe", new Object(), (object, type) -> {
				closeHost.run();
				replacement.set(integer(1234));
				return true;
			});
			try {
				check(!channel.trySend(host) && channel.size() == 0, "Rejected send leaves the replacement value out of the channel");
				fails(IllegalStateException.class, host::kind);
			}
			finally
			{
				if (replacement.get() != null) replacement.get().close();
			}
		}
	}

	private static void executionAndCallbacks() throws Exception {
		List<String> output = new ArrayList<>();
		try (Session session = new Session(new Session.Options(output::add, line -> {}))) {
			session.configure(config().arguments("one", "two").defines("JAVA_SDK_TEST=1").build());
			session.loadSource("int add(int a,int b){return a+b;} int main(string[] args){print(\"Hello Java\");return cast<int>(len(args));}", "java-main.vs").orThrow();
			Result run = session.run();
			check(run.success() && run.exitCode() == 2 && !run.exitRequested(), "main arguments and result");
			check(output.equals(List.of("Hello Java")), "print callback");
			try (Value a = integer(20); Value b = integer(22); Value result = session.call("add", a, b)) {
				check(result.getInt32() == 42, "script invocation");
			}
			check(session.hasFunction("add", 2) && !session.hasFunction("missing", 0), "function queries");
			session.clear(); check(!session.isLoaded(), "clear");
			Result failure = session.loadSource("int main(){ return unknown_java_identifier; }", "bad-java.vs");
			check(!failure.success() && !failure.diagnostics().isEmpty(), "structured compilation failure");
			check(failure.diagnostics().get(0).file().contains("bad-java.vs"), "diagnostic source");
			session.loadSource("int main(){exit(7);return 0;}").orThrow();
			check(session.run().exitRequested(), "explicit exit");

			AtomicReference<CallContext> savedContext = new AtomicReference<>();
			AtomicReference<Value> savedArgument = new AtomicReference<>();
			AtomicReference<Value> savedCopy = new AtomicReference<>();
			session.clear();
			session.register(new Bindings.Function("javaAdd", NativeType.INT32, (context, result) -> {
				savedContext.set(context); savedArgument.set(context.argument(0)); savedCopy.set(context.argument(0).copy());
				result.setInt32(context.argument(0).getInt32() + 2);
			}, new Bindings.Parameter(NativeType.INT32)));
			session.register(new Bindings.Function("javaRef", NativeType.VOID, (context, result) -> {
				context.mutableArgument(0).setInt32(42);
			}, new Bindings.Parameter(NativeType.INT32, Bindings.Parameter.REF)));
			session.register(new Bindings.Function("javaNested", NativeType.INT32, (context, result) -> {
				try (Value nested = context.invoke("scriptAnswer")) { result.assign(nested); }
			}));
			session.loadSource("int scriptAnswer(){return 42;} int main(){int x=1;javaRef(ref x);return javaAdd(x)+javaNested();}").orThrow();
			Result hostRun = session.run().orThrow();
			check(hostRun.exitCode() == 86, "host calls, ref and nested invocation: " + hostRun);
			check(savedCopy.get().getInt32() == 42, "retained independent callback value");
			savedCopy.get().close();
			check(fails(VeroScriptException.class, savedContext.get()::argumentCount).status() == Status.EXPIRED, "call context expiry");
			check(fails(VeroScriptException.class, savedArgument.get()::getInt32).status() == Status.EXPIRED, "argument expiry");

			session.clear();
			try (Value argument = integer(5)) {
				Runnable closeArgument = argument::close;
				AtomicReference<Value> replacement = new AtomicReference<>();
				session.register(new Bindings.Function("dropArg", NativeType.VOID, (context, result) -> {
					closeArgument.run();
					replacement.set(integer(1234));
				}));
				session.loadSource("int change(ref int a){dropArg();a=19;return a;}").orThrow();
				try (Value result = session.call("change", argument)) {
					check(result.getInt32() == 19, "Call completes after argument closes");
					fails(IllegalStateException.class, argument::getInt32);
					check(replacement.get().getInt32() == 1234, "Ref writeback leaves independent allocation untouched");
				}
				finally
				{
					if (replacement.get() != null) replacement.get().close();
				}
			}

			session.clear();
			session.register(new Bindings.Function("javaFail", NativeType.INT32, (context, result) -> { throw new Exception("java-failure-中文"); }));
			session.loadSource("int main(){return javaFail();}").orThrow();
			Result callbackFailure = session.run();
			check(!callbackFailure.success() && (callbackFailure.error() + callbackFailure.diagnostics()).contains("java-failure-中文"), "callback exception preserved");
			AtomicReference<Throwable> wrongThread = new AtomicReference<>();
			Thread thread = new Thread(() ->
			{
				try
				{
					session.isLoaded();
				}
				catch (Throwable error)
				{
					wrongThread.set(error);
				}
			});
			thread.start(); thread.join();
			check(wrongThread.get() instanceof VeroScriptException && ((VeroScriptException)wrongThread.get()).status() == Status.WRONG_THREAD, "session thread confinement");
		}
	}

	private static void exitSemantics() {
		try (Session session = session()) {
			session.loadSource("""
				int exitFunction() { exit(0); return 10; }
				class ExitCases {
				public:
					ExitCases() {}
					ExitCases(int code) { exit(code); }
					int leave(int code) { exit(code); return 11; }
				};
				fn()->int makeExit() { return []()->int { exit(19); return 12; }; }
				int main() { exit(7); return 13; }
				""").orThrow();
			checkExit(0, () -> session.call("exitFunction"));
			try (Value object = session.construct("ExitCases"); Value code = integer(17)) {
				checkExit(17, () -> session.callMethod(object, "leave", code));
				checkExit(17, () -> session.callMethodBypassingInterceptor(object, "leave", code));
				checkExit(17, () -> session.construct("ExitCases", code));
			}
			try (Value function = session.call("makeExit"); Callable callable = session.retainCallable(function, true, false)) {
				checkExit(19, callable::invoke);
			}
			Result result = session.run();
			check(result.success() && result.exitRequested() && result.exitCode() == 7, "run preserves explicit exit result");
		}
		try (Session session = session()) {
			AtomicInteger observedRef = new AtomicInteger(-1);
			AtomicInteger observedExit = new AtomicInteger(-1);
			session.register(new Bindings.Function("hostNestedExit", NativeType.INT32, (context, output) -> {
				try (Value arg = integer(7)) {
					VeroScriptExitException exit = fails(VeroScriptExitException.class, () -> context.invoke("nestedExit", arg));
					observedExit.set(exit.exitCode());
					observedRef.set(arg.getInt32());
					// A pending exit must short-circuit further nested calls with the same code.
					VeroScriptExitException second = fails(VeroScriptExitException.class, () -> context.invoke("mustNotRun"));
					check(second.exitCode() == 13, "pending nested exit preserves exit code");
					throw exit;
				}
			}));
			session.register(new Bindings.Function("hostNestedReturn", NativeType.INT32, (context, output) -> {
				try (Value arg = integer(7); Value returned = context.invoke("nestedMutate", arg)) {
					check(arg.getInt32() == 91 && returned.getInt32() == 91, "nested return writes back ref argument");
					output.assign(returned);
				}
			}));
			session.register(new Bindings.Function("hostManualExit", NativeType.INT32, (context, output) -> {
				throw new VeroScriptExitException(99);
			}));
			session.loadSource("""
				int nestedExit(ref int value) { value = 55; exit(13); return 1; }
				int nestedMutate(ref int value) { value = 91; return value; }
				int mustNotRun() { exit(99); return 2; }
				int callExit() { return hostNestedExit(); }
				int callReturn() { return hostNestedReturn(); }
				int callManualExit() { return hostManualExit(); }
				int main() { return hostNestedExit(); }
				""").orThrow();
			try (Value ok = session.call("callReturn")) {
				check(ok.getInt32() == 91, "nested return propagates value");
			}
			Result nestedRun = session.run();
			check(nestedRun.success() && nestedRun.exitRequested() && nestedRun.exitCode() == 13,
				"nested exit propagates cleanly through host callback: " + nestedRun);
			check(observedExit.get() == 13 && observedRef.get() == 7,
				"nested exit preserves caller ref argument and exact exit code");
			checkExit(13, () -> session.call("callExit"));
			VeroScriptException manual = fails(VeroScriptException.class, () -> session.call("callManualExit"));
			check(manual.status() == Status.ENGINE_ERROR, "manual VeroScriptExitException without pending Core exit fails");
		}
	}

	private static void checkExit(int code, java.util.function.Supplier<Value> action) {
		var error = fails(VeroScriptExitException.class, () -> action.get().close());
		check(error.exitCode() == code, "value call preserves explicit exit code " + code);
	}

	private static void objectsAndHooks() {
		try (Session session = session()) {
			AtomicInteger mutations = new AtomicInteger(), interceptions = new AtomicInteger();
			session.mutationListener(event -> mutations.incrementAndGet());
			session.interceptor((context, output) -> {
				interceptions.incrementAndGet();
				check(context.target().methodName().equals("add"), "resolved method target");
				context.proceed(output);
				output.setInt32(output.getInt32() + 1);
				return true;
			});
			session.loadSource("class Counter{public:int value=5;Counter(int v){value=v;} int add(int d){value+=d;return value;}};").orThrow();
			try (Value initial = integer(10); Value object = session.construct("Counter", initial); Value step = integer(2)) {
				check(session.hasMethod(object, "add", 1), "method query");
				try (Value result = session.callMethod(object, "add", step)) { check(result.getInt32() == 13, "interceptor proceed"); }
				try (Value result = session.callMethodBypassingInterceptor(object, "add", step)) { check(result.getInt32() == 14, "bypass interceptor"); }
				check(interceptions.get() == 1 && mutations.get() >= 1, "observable callbacks");
				try (Value field = session.field(object, "value")) { check(field.getInt32() == 14, "field read"); }
				session.field(object, "value", initial);
				try (Value field = session.field(object, "value")) { check(field.getInt32() == 10, "field write"); }
				check(session.reflectionJson().contains("Counter"), "reflection");
				AtomicInteger references = new AtomicInteger(); session.visitReferences(object, (kind, value) -> references.incrementAndGet());
				check(references.get() >= 0, "reference traversal");
			}
			session.interceptor(null); session.mutationListener(null);
		}
		try (Session session = session()) {
			int type = session.register(new Bindings.HostType("JavaCounter", Bindings.HostType.CLASS));
			session.register(type, new Bindings.Member(Bindings.Member.METHOD, "add", NativeType.INT32,
				(context, output) -> output.setInt32(context.hostThis(AtomicInteger.class).addAndGet(context.argument(1).getInt32())),
				new Bindings.Parameter(NativeType.INT32)));
			session.register(new Bindings.Function("makeJavaCounter", NativeType.host("JavaCounter"),
				(context, output) -> output.setHostObject(type, "JavaCounter", new AtomicInteger(40))));
			session.loadSource("int main(){auto c=makeJavaCounter();return c.add(2);}").orThrow();
			Result hostObjectRun = session.run().orThrow();
			check(hostObjectRun.exitCode() == 42, "Java object method binding: " + hostObjectRun);
			check(session.bindingsJson().contains("JavaCounter"), "binding catalog");
			int generic = session.registerGeneric("Box", 1, "Generic box", context -> {
				check(context.arguments().equals(List.of("int")), "generic arguments");
				context.type(new Bindings.HostType("Box", Bindings.HostType.STRUCT));
			});
			check(session.instantiateGeneric(generic, "int") != 0, "generic instantiation");
		}
	}

	private static void memoryAndNumbers() {
		try (Session session = session()) {
			session.loadSource("void main(){}").orThrow();
			Memory memory = session.memory();
			session.memoryLimits(1024 * 1024, 2 * 1024 * 1024);
			try (Value region = memory.buffer(16); Value number = integer(0x12345678)) {
				check(memory.size(region) == 16 && memory.capacity(region) >= 16, "memory shape");
				memory.write(region, 0, NativeType.INT32, ByteOrder.LITTLE_ENDIAN, number);
				try (Value read = memory.read(region, 0, NativeType.INT32, ByteOrder.LITTLE_ENDIAN)) { check(read.getInt32() == 0x12345678, "typed memory read"); }
				byte[] bytes = memory.bytes(region); check(bytes[0] == 0x78 && bytes[1] == 0x56, "byte order");
				memory.putBytes(region, 4, new byte[]{9,8,7});
				check(memory.bytes(region)[4] == 9, "bulk byte write");
				try (Value view = memory.slice(region, 4, 3, true)) {
					check(Arrays.equals(memory.bytes(view), new byte[]{9,8,7}), "slice");
					fails(VeroScriptException.class, () -> memory.fill(view, 0, 1, 0));
				}
				try (Value copy = memory.copyOf(region)) { check(memory.equal(region, 0, copy, 0, 16), "memory clone"); }
				memory.reserve(region, 32); memory.resize(region, 20); check(memory.size(region) == 20, "resize and reserve");
				check(memory.statistics().ownedBytes() >= 20, "memory accounting");
				fails(IllegalArgumentException.class, () -> memory.buffer(-1));
				fails(VeroScriptException.class, () -> memory.putBytes(region, 19, new byte[]{1,2}));
			}
			ByteBuffer direct = ByteBuffer.allocateDirect(8);
			direct.put(2, (byte)3); direct.position(2); direct.limit(6);
			try (Value external = memory.wrap(direct, false)) {
				check(memory.size(external) == 4 && memory.bytes(external)[0] == 3, "direct buffer subrange");
				memory.putBytes(external, 0, new byte[]{7}); check(direct.get(2) == 7, "external buffer identity");
				memory.invalidateExternal(external); fails(VeroScriptException.class, () -> memory.bytes(external));
			}
			fails(IllegalArgumentException.class, () -> memory.wrap(ByteBuffer.allocate(1), false));
			try (Value integer = session.numerics().bigint("18446744073709551615");
				 Value converted = session.numerics().convert(integer, NativeType.UINT64, false);
				 Value rational = session.numerics().rational("2/3")) {
				check(converted.getUInt64Bits() == -1, "exact numeric conversion");
				check(session.numerics().text(integer).equals("18446744073709551615"), "exact numeric text");
				check(rational.numericKind() == 2, "rational kind");
			}
			session.numericLimits(1024, 1024, 1024, 1024 * 1024, 100000);
			session.stdlibLimits(1024 * 1024, 1024 * 1024, 10000);
			session.compileOptions(new Session.CompileOptions(false, List.of(), Map.of(), List.of(), 10000, 100));
			session.compileOptions(null);
		}
	}

	private static void serialization() {
		try (Session session = session()) {
			session.serializer("Persisted", 3, new Bindings.Serializer() {
				@Override public void serialize(Serialization context) {
					check(context.fieldCount() == 1, "serializer fields");
					check(context.typeName().endsWith("Persisted"), "serializer type");
					Serialization.Field field = context.field(0);
					check(field.name().equals("value"), "serializer field name");
					context.bytes(ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(field.value().getInt32()).array());
				}
				@Override public void deserialize(Deserialization context) {
					check(context.encodedVersion() == 3, "serializer version");
					try (Value value = integer(ByteBuffer.wrap(context.bytes()).order(ByteOrder.LITTLE_ENDIAN).getInt())) { context.field("value", value); }
				}
			});
			session.loadSource("class Persisted{public:int value=5;Persisted(int v){value=v;}};").orThrow();
			try (Value initial = integer(19); Value object = session.construct("Persisted", initial); Value zero = integer(0)) {
				Session.Serialized bytes = session.serialize(object);
				check(bytes.version() == 3 && bytes.bytes().length == 4, "serialization output");
				session.field(object, "value", zero); session.deserialize(object, bytes);
				try (Value value = session.field(object, "value")) { check(value.getInt32() == 19, "deserialized field"); }
				session.applyClassDefaults(object);
			}
		}
	}

	private static void packagesAndPersistence() throws Exception {
		Path directory = Files.createTempDirectory("veroscript-java-test-");
		Path source = directory.resolve("main-脚本 λ.vs");
		try {
			Files.writeString(source, "int main(){return 42;}");
			byte[] bytes;
			try (Session builder = session()) {
				bytes = builder.buildPackage(source, new ScriptPackage.BuildOptions(
					ScriptPackage.BuildOptions.APPLICATION, "java-package", 11, Map.of("host", new byte[]{1,2}), false));
			}
			try (ScriptPackage pkg = new ScriptPackage(bytes); Session consumer = session()) {
				check(pkg.name().equals("java-package") && pkg.versionBits() == 11, "package identity");
				check(pkg.metadata().get("host")[0] == 1, "package metadata");
				check(pkg.canonicalSignedBytes().length > 0, "signed bytes");
				consumer.loadPackage(pkg, "main.vsapp").orThrow(); check(consumer.run().exitCode() == 42, "package execution");
			}
			packageLifetime(source);
			try (Session session = session()) {
				session.hotReloadEnabled(true); check(session.hotReloadEnabled(), "persistent session opt-in");
				Files.writeString(source, "int value=0; int next(){return ++value;} int main(){return 0;}");
				session.loadFile(source).orThrow(); session.run().orThrow();
				Session.ReloadStatus initial = session.reloadStatus();
				check(initial.state() == Session.ReloadState.NONE && initial.operationId() == 0 &&
					initial.committedGeneration() != 0 && initial.currentGeneration() == initial.committedGeneration(),
					"Initial program has a committed generation");
				try (Value first = session.call("next"); Value second = session.call("next")) {
					check(first.getInt32() == 1 && second.getInt32() == 2, "persistent globals");
				}
				Files.writeString(source, "int value=0; int next(){return ++value;} int added=40; int main(){return added;}");
				session.reload().orThrow();
				Session.ReloadStatus pending = session.reloadStatus();
				check(pending.state() == Session.ReloadState.PENDING && pending.operationId() != 0 &&
					pending.previousGeneration() == initial.committedGeneration() &&
					pending.committedGeneration() == initial.committedGeneration() &&
					pending.currentGeneration() == pending.candidateGeneration(), "Reload stages a new generation");
				check(session.run().orThrow().exitCode() == 40, "Replacement runs");
				Session.ReloadStatus applied = session.reloadStatus();
				check(applied.state() == Session.ReloadState.APPLIED && applied.operationId() == pending.operationId() &&
					applied.committedGeneration() == pending.candidateGeneration() &&
					applied.currentGeneration() == applied.committedGeneration(), "Reload commits the same transaction");
				try (Value third = session.call("next")) {
					check(third.getInt32() == 3, "Persistent globals survive reload");
				}
				Files.writeString(source, "int value=0; int next(){return ++value;} int added=40; int divide(int n){return 1/n;} " +
					"int failed=divide(0); int main(){return 99;}");
				session.reload().orThrow();
				Session.ReloadStatus failing = session.reloadStatus();
				check(failing.state() == Session.ReloadState.PENDING && failing.operationId() != applied.operationId(),
					"A new replacement has its own transaction");
				check(!session.run().success(), "Failed initializer returns an error");
				Session.ReloadStatus rolledBack = session.reloadStatus();
				check(rolledBack.state() == Session.ReloadState.ROLLED_BACK && rolledBack.operationId() == failing.operationId() &&
					rolledBack.committedGeneration() == applied.committedGeneration() &&
					rolledBack.currentGeneration() == applied.committedGeneration(), "Failed initializer restores the prior generation");
			}
			try (Session session = session()) {
				session.hotReloadEnabled(true);
				session.loadSource("fn()->int make(){return [n=40]() mutable -> int{return ++n;};}").orThrow();
				try (Value fn = session.call("make"); Callable callable = session.retainCallable(fn, true, false)) {
					check(callable.isValid(), "retained callable");
					try (Value first = callable.invoke(); Value second = callable.invoke()) {
						check(first.getInt32() == 41 && second.getInt32() == 42, "persistent closure");
					}
				}
			}
		}
		finally
		{
			Files.deleteIfExists(source);
			Files.deleteIfExists(directory);
		}
	}

	private static void packageLifetime(Path source) throws java.io.IOException {
		Files.writeString(source, "export int answer(){return 42;}");
		byte[] bytes;
		try (Session builder = session()) {
			bytes = builder.buildPackage(source, new ScriptPackage.BuildOptions(
				ScriptPackage.BuildOptions.LIBRARY, "java-library", 1, Map.of(), false));
		}
		AtomicReference<ScriptPackage> replacement = new AtomicReference<>();
		try (ScriptPackage pkg = new ScriptPackage(bytes); Session consumer = session()) {
			consumer.hotReloadEnabled(true);
			Runnable closePackage = pkg::close;
			consumer.register(new Bindings.Function("retirePackage", NativeType.VOID, (context, output) -> {
				closePackage.run();
				replacement.set(new ScriptPackage(bytes));
			}));
			consumer.loadSource("class Old{public:~Old(){retirePackage();}};Old held=Old();void main(){}").orThrow();
			consumer.run().orThrow();
			consumer.loadPackage(pkg, "replacement.vslib").orThrow();
			fails(IllegalStateException.class, pkg::name);
			try (Value result = consumer.call("answer"); Session independent = session()) {
				check(result.getInt32() == 42, "Package commit survives reentrant close");
				check(independent.loadPackage(replacement.get(), "independent.vslib").success(),
					"Independent package retains its module");
			}
		}
		finally
		{
			if (replacement.get() != null) replacement.get().close();
		}
	}

	private static void cancellationAndConsole() throws Exception {
		try (Session session = session()) {
			session.configure(config().executionLimits(100, 0).build());
			session.loadSource("void main(){while(true){}}").orThrow();
			check(!session.run().success(), "instruction limit");
			session.configure(config().executionLimits(0, 0).build());
			CountDownLatch entered = new CountDownLatch(1);
			session.register(new Bindings.Function("markEntered", NativeType.VOID, (context, output) -> entered.countDown()));
			session.loadSource("void main(){markEntered();while(true){}}").orThrow();
			AtomicReference<Throwable> cancelError = new AtomicReference<>();
			Thread canceller = new Thread(() -> {
				try {
					if (!entered.await(5, TimeUnit.SECONDS)) throw new AssertionError("Script did not enter");
					session.requestCancellation();
				}
				catch (Throwable error)
				{
					cancelError.set(error);
				}
			});
			canceller.start(); Result result = session.run(); canceller.join(5000);
			check(!canceller.isAlive() && cancelError.get() == null && !result.success(), "cross-thread cancellation");
			session.configure(config().build()); session.loadSource("int main(){return 42;}").orThrow();
			check(session.run().exitCode() == 42, "session reusable after cancellation");
		}
		StringBuilder raw = new StringBuilder();
		try (Session session = new Session(new Session.Options(null, line -> {},
				() -> new Session.ConsoleInfo(true, 14, 80, 24),
				(operation, first, second) -> true,
				text -> { raw.append(text); return true; }))) {
			session.loadSource("void main(){assert(std::console::width()==80);std::console::write(\"A\");std::console::write(\"B\");}").orThrow();
			session.run().orThrow(); check(raw.toString().equals("AB"), "console raw output");
		}
		try (Session session = new Session(new Session.Options(line -> { throw new IllegalStateException("print-failed"); }, line -> {}))) {
			session.loadSource("void main(){print(\"test\");}").orThrow();
			check(fails(VeroScriptException.class, session::run).getMessage().contains("print-failed"), "output callback failure is observable");
		}
		AtomicReference<Session.ConsoleInfo> consoleInfo = new AtomicReference<>();
		try (Session session = new Session(new Session.Options(null, line -> {}, consoleInfo::get, null, null))) {
			session.configure(config().build());
			session.loadSource("int main(){return std::console::width();}").orThrow();
			VeroScriptException error = fails(VeroScriptException.class, session::run);
			check(error.status() == Status.CALLBACK_ERROR && error.getMessage().contains("console query returned null"),
				"A null console query result is contained at the Java boundary");
			consoleInfo.set(new Session.ConsoleInfo(true, 14, 80, 24));
			check(session.run().orThrow().exitCode() == 80, "Console queries recover after a null callback result");
		}
	}

	private static void hotReloadConfiguration() throws Exception {
		Path source = Files.createTempFile("veroscript-java-reset-", ".vs");
		String program = "class Item{public:int id;Item(){id=0;}Item(int n){id=n;}" +
			"~Item(){if(id==2){try{for(;;){}}finally{for(;;){}}}}};" +
			"class Owner{public:Item item=Item(1);};Owner root=Owner();void main(){}";
		try (Session session = session()) {
			session.hotReloadEnabled(true);
			Files.writeString(source, program);
			session.loadFile(source).orThrow();
			session.run(Session.RunMode.EVAL).orThrow();
			Files.writeString(source, program + "int fail(){root.item=Item(2);throw 7;}int trigger=fail();");
			session.reload().orThrow();
			session.configure(config().executionLimits(80, 0).build());
			check(!session.run(Session.RunMode.EVAL).success(), "Bounded replacement initialization fails");
			Session.ReloadStatus resetRequired = session.reloadStatus();
			check(resetRequired.state() == Session.ReloadState.RESET_REQUIRED, "Incomplete rollback requires reset");
			VeroScriptException rejected = fails(VeroScriptException.class, () -> session.hotReloadEnabled(false));
			check(rejected.status() == Status.ENGINE_ERROR && rejected.getMessage().contains("Destroy and recreate"),
				"Rejected hot-reload setting preserves the native status and recovery message");
			check(session.hotReloadEnabled() && session.reloadStatus().equals(resetRequired),
				"Rejected setting preserves the active policy and reload transaction");
		}
		finally
		{
			Files.deleteIfExists(source);
		}
		try (Session replacement = session()) {
			replacement.loadSource("int main(){return 42;}").orThrow();
			check(replacement.run().orThrow().exitCode() == 42, "A fresh session recovers after reset-required teardown");
		}
		try (Session session = new Session(new Session.Options(line -> {
			throw new IllegalStateException("hot-reload-cleanup-sink");
		}, line -> {}))) {
			session.configure(config().build());
			session.hotReloadEnabled(true);
			session.loadSource("import \"core.vs\";class Cleanup{public:~Cleanup(){print(\"done\");}};" +
				"Cleanup held=Cleanup();void main(){}").orThrow();
			session.run(Session.RunMode.EVAL).orThrow();
			VeroScriptException callback = fails(VeroScriptException.class, () -> session.hotReloadEnabled(false));
			check(callback.status() == Status.CALLBACK_ERROR && callback.getMessage().contains("hot-reload-cleanup-sink"),
				"Hot-reload cleanup reports Java callback errors in the same operation");
			check(!session.hotReloadEnabled(), "A reported cleanup callback error does not undo the applied setting");
			session.loadSource("int main(){return 42;}").orThrow();
			check(session.run().orThrow().exitCode() == 42, "Cleanup callback errors do not leak into the next operation");
		}
	}

	private static void callbackLifetimeAndWorkers() throws Exception {
		Thread owner = Thread.currentThread();
		AtomicReference<Thread> callbackThread = new AtomicReference<>();
		AtomicReference<Throwable> borrowedThreadError = new AtomicReference<>();
		try (Session session = session()) {
			session.register(new Bindings.Function("recordWorker", NativeType.VOID, (context, output) -> {
				callbackThread.set(Thread.currentThread());
				try (Value region = context.memory().buffer(4)) {
					context.memory().putBytes(region, 0, new byte[]{1,2,3,4});
					check(context.memory().bytes(region)[3] == 4, "callback memory context");
				}
				Thread foreign = new Thread(() -> {
					try
					{
						context.argumentCount();
					}
					catch (Throwable error)
					{
						borrowedThreadError.set(error);
					}
				});
				foreign.start(); foreign.join(5000);
				if (foreign.isAlive()) throw new AssertionError("Borrowed-thread test stalled");
			}));
			session.loadSource("""
				import "concurrent.vs";
				export void worker(channel<int> output){recordWorker();output.send(42);}
				void main(){task<int> work=std::concurrent::spawn_task<int>("worker");assert(work.await()==42);}
				""").orThrow();
			session.run().orThrow();
			check(callbackThread.get() != null && callbackThread.get() != owner, "native worker enters JVM");
			check(borrowedThreadError.get() instanceof VeroScriptException &&
				((VeroScriptException)borrowedThreadError.get()).status() == Status.WRONG_THREAD, "borrowed callback thread confinement");
		}
		try (Session session = session()) {
			session.register(new Bindings.Function("explicitFailure", NativeType.VOID, (context, output) -> context.error("")));
			session.loadSource("void main(){explicitFailure();}").orThrow();
			check(!session.run().success(), "explicit empty callback error still fails");
		}
		AtomicReference<Callable> live = new AtomicReference<>();
		try (Session session = session()) {
			session.hotReloadEnabled(true);
			session.register(new Bindings.Function("closeCallable", NativeType.VOID, (context, output) -> live.get().close()));
			session.register(new Bindings.Function("tryCloseSession", NativeType.VOID, (context, output) -> {
				check(fails(VeroScriptException.class, session::close).status() == Status.BUSY, "active callable protects session roots");
			}));
			session.loadSource("""
				fn()->int selfClosing(){return []()->int{tryCloseSession();closeCallable();return 42;};}
				""").orThrow();
			try (Value fn = session.call("selfClosing"); Callable callable = session.retainCallable(fn, true, false)) {
				live.set(callable);
				try (Value result = callable.invoke()) { check(result.getInt32() == 42, "self-closing callable completes safely"); }
				check(!callable.isValid(), "closed callable is invalid");
			}
		}
		AtomicInteger teardown = new AtomicInteger();
		Session closing = session();
		closing.hotReloadEnabled(true);
		closing.register(new Bindings.Function("onTeardown", NativeType.VOID, (context, output) -> teardown.incrementAndGet()));
		closing.loadSource("class Tracked{public:~Tracked(){onTeardown();}};Tracked held=Tracked();void main(){}").orThrow();
		closing.run().orThrow(); closing.close(); closing.close();
		check(teardown.get() == 1, "callback roots survive final session teardown");
		Session failingClose = new Session(new Session.Options(line -> {
			throw new IllegalStateException("teardown-print-failed");
		}, line -> {}));
		failingClose.configure(config().build());
		failingClose.hotReloadEnabled(true);
		failingClose.loadSource("class Printed{public:~Printed(){print(\"closing\");}};Printed held=Printed();void main(){}").orThrow();
		failingClose.run().orThrow();
		check(fails(VeroScriptException.class, failingClose::close).getMessage().contains("teardown-print-failed"),
			"teardown callback errors remain observable after native ownership is consumed");
		fails(IllegalStateException.class, failingClose::run);
		failingClose.close();
		Session pendingError = new Session(new Session.Options(line -> {
			throw new IllegalStateException("finalizer-print-failed");
		}, line -> {}));
		pendingError.configure(config().build());
		pendingError.hotReloadEnabled(true);
		pendingError.loadSource("class Printed{public:~Printed(){print(\"closing\");}};Printed make(){return Printed();}").orThrow();
		pendingError.call("make").close();
		check(fails(VeroScriptException.class, pendingError::close).getMessage().contains("finalizer-print-failed"),
			"Close reports an error recorded by an earlier finalizer");
		fails(IllegalStateException.class, pendingError::run);
		AtomicReference<Value> retiring = new AtomicReference<>();
		AtomicInteger finalizers = new AtomicInteger();
		try (Session session = session()) {
			session.hotReloadEnabled(true);
			session.register(new Bindings.Function("onValueTeardown", NativeType.VOID, (context, output) -> {
				finalizers.incrementAndGet();
				check(fails(VeroScriptException.class, session::close).status() == Status.BUSY,
					"Native finalization protects session callback roots");
				retiring.get().close();
				fails(IllegalStateException.class, () -> retiring.get().kind());
			}));
			session.loadSource("class Finalized{public:~Finalized(){onValueTeardown();}};Finalized make(){return Finalized();}").orThrow();
			Value value = session.call("make");
			retiring.set(value); value.close(); value.close();
			check(finalizers.get() == 1, "owned value can be closed reentrantly during finalization");
			check(session.isLoaded(), "Rejected reentrant close preserves the session");
		}
		try (Session session = session()) {
			session.hotReloadEnabled(true);
			session.loadSource("class Item{public:int value=42;}; " +
				"map<int,Item> items(){map<int,Item> result=map<int,Item>();result[1]=Item();return result;}").orThrow();
			try (Value map = session.call("items")) {
				map.visitMap((key, value) -> {
					check(fails(VeroScriptException.class, session::close).status() == Status.BUSY,
						"Standalone visitor protects the source session");
					check(key.getInt32() == 1 && value.kind() == Value.OBJECT, "Visitor values remain accessible");
				});
			}
			check(session.isLoaded(), "Rejected visitor close preserves the session");
		}

		for (boolean generic : List.of(false, true)) {
			AtomicInteger clones = new AtomicInteger();
			int[] id = {0};
			String name = generic ? "JavaGenericKey<int>" : "JavaKey";
			Value retained;
			try (Session session = session()) {
				Bindings.Protocol protocol = new Bindings.Protocol((context, output) -> {
					clones.incrementAndGet();
					output.setHostObject(id[0], name, new AtomicInteger(context.argument(0).getHostObject(AtomicInteger.class).get()));
				}, (context, output) -> output.setBoolean(context.argument(0).getHostObject(AtomicInteger.class).get() ==
					context.argument(1).getHostObject(AtomicInteger.class).get()),
					(context, output) -> output.setUInt64Bits(context.argument(0).getHostObject(AtomicInteger.class).get()), null);
				if (generic) {
					int template = session.registerGeneric("JavaGenericKey", 1, "", context -> {
						context.type(new Bindings.HostType("JavaGenericKey", Bindings.HostType.STRUCT));
						context.protocol(protocol);
					});
					id[0] = session.instantiateGeneric(template, "int");
				}
				else
				{
					id[0] = session.register(new Bindings.HostType(name, Bindings.HostType.STRUCT));
					session.register(id[0], protocol);
				}
				session.register(id[0], new Bindings.Member(Bindings.Member.CONSTRUCTOR,
					generic ? "JavaGenericKey" : name, NativeType.host(name),
					(context, output) -> output.setHostObject(id[0], name, new AtomicInteger(7))));
				session.loadSource(name + " make(){return " + name + "();}" + name + " copyKey(" + name + " value){return value;}").orThrow();
				retained = session.call("make");
				try (Value copied = session.call("copyKey", retained)) { check(copied.getHostObject(AtomicInteger.class).get() == 7, "host protocol clone"); }
			}
			try (Value value = retained; Value copy = retained.copy(); Value map = new Value(); Value mapped = integer(9)) {
				check(copy.getHostObject(AtomicInteger.class).get() == 7, "host protocol survives session close");
				map.setMap(Value.MAP, name, "int", new Value[]{value}, new Value[]{mapped});
				check(map.size() == 1, "retained host hash protocol");
			}
			check(clones.get() > 0, "clone protocol executed");
		}
		try (Session session = session()) {
			int template = session.registerGeneric("RejectedJavaType", 1, "", context -> {
				context.type(new Bindings.HostType("RejectedJavaType", Bindings.HostType.STRUCT));
				context.protocol(new Bindings.Protocol(null, null, (call, result) -> result.setUInt64Bits(1), null));
				throw new IllegalArgumentException("factory-rejected");
			});
			fails(VeroScriptException.class, () -> session.instantiateGeneric(template, "int"));
			session.loadSource("int main(){return 42;}").orThrow();
			check(session.run().orThrow().exitCode() == 42, "rejected generic protocol does not poison the session");
		}
	}

	private static void backendAndMetadata() throws Exception {
		String path = System.getenv("VEROSCRIPT_JAVA_TEST_JIT");
		jitExecutionStatistics(Configuration.Backend.VM, null);
		if (path != null && !path.isEmpty()) {
			for (Configuration.Backend backend : List.of(Configuration.Backend.MIXED, Configuration.Backend.JIT)) {
				try (Session session = session()) {
					session.configure(config().backend(backend).build());
					session.jitBackend(path);
					check(session.jitBackendInfo().kind() == 1, "external JIT metadata");
					session.jitPolicy(new Session.JitPolicy(0, 0, 0, 0, true, false));
					session.jitCacheLimits(new Session.JitCacheLimits(8 * 1024 * 1024, 32 * 1024 * 1024));
					check(session.jitCacheLimits().nativeBytes() == 8 * 1024 * 1024, "JIT cache limits");
					session.loadSource("int add(int a){return a+1;}").orThrow();
					for (int index = 0; index < 3; ++index) {
						try (Value input = integer(41); Value output = session.call("add", input)) { check(output.getInt32() == 42, "native backend result"); }
					}
					check(session.jitStatistics().get("dispatches") > 0, "JIT selected execution");
					check(session.jitCacheStatistics().get("compile_attempts") > 0, "JIT cache statistics");
					check(!session.vmBackendInfo().id().isEmpty(), "VM backend metadata");
					fails(VeroScriptException.class, () -> session.vmBackend(""));
				}
				jitExecutionStatistics(backend, path);
				persistentBackend(backend, path);
			}
		}
		try (Session session = session()) {
			session.register(new Bindings.AnnotationDefinition("JavaTag", "tag", "Java SDK annotation",
				List.of(new Bindings.AnnotationArgumentDefinition("name", "name", "name of the tag")), false));
			session.registerAlias("JavaInt", List.of(), "int", "Java integer alias");
			session.register(new Bindings.Function("javaMeta", NativeType.INT32,
				List.of(new Bindings.Parameter(NativeType.INT32, 0, "number", "input number", List.of())),
				(context, output) -> output.assign(context.argument(0)), "Java function", "same number",
				List.of(new Bindings.Annotation("JavaTag", List.of(new Bindings.AnnotationArgument("name", "example", true)))),
				List.of(), "", false));
			check(session.bindingsJson().contains("input number") && session.bindingsJson().contains("Java function"), "binding documentation metadata");
			session.configure(config().overlays(new Configuration.Overlay("virtual.vs", "export int virtualAnswer(){return 42;}")).build());
			session.loadSource("import \"virtual.vs\"; int main(){return virtualAnswer();}").orThrow();
			check(session.run().orThrow().exitCode() == 42, "source overlays");
		}
		String os = System.getProperty("os.name"), arch = System.getProperty("os.arch");
		try {
			System.setProperty("os.name", "Darwin"); System.setProperty("os.arch", "aarch64");
			check(NativeLoader.target().equals("macos-arm64"), "Darwin is not Windows");
			System.setProperty("os.name", "Windows 11"); System.setProperty("os.arch", "amd64");
			check(NativeLoader.target().equals("win-x64"), "Windows normalization");
		}
		finally
		{
			System.setProperty("os.name", os);
			System.setProperty("os.arch", arch);
		}
		try {
			var startVirtualThread = Thread.class.getMethod("startVirtualThread", Runnable.class);
			AtomicReference<Throwable> rejected = new AtomicReference<>();
			Thread virtual = (Thread)startVirtualThread.invoke(null, (Runnable)() -> {
				try (Session unexpected = new Session()) { throw new AssertionError("Virtual-thread session was accepted: " + unexpected.isLoaded()); }
				catch (Throwable error)
				{
					rejected.set(error);
				}
			});
			virtual.join(5000);
			check(!virtual.isAlive() && rejected.get() instanceof UnsupportedOperationException,
				"virtual threads cannot own native-affine sessions");
		}
		catch (NoSuchMethodException ignored)
		{
			// Java 17 has no virtual threads.
		}
	}

	private static long ordinaryJitEntries(JitStatistics statistics) {
		return statistics.get("native_leaf_executions") + statistics.get("native_cfg_executions") +
			statistics.get("bridge_executions") + statistics.get("linear_executions") +
			statistics.get("vm_trampoline_executions");
	}

	private static void jitExecutionStatistics(Configuration.Backend backend, String path) {
		boolean vm = backend == Configuration.Backend.VM;
		try (Session session = session(); Value input = integer(16); Value zero = integer(0)) {
			session.configure(config().backend(backend).build());
			if (!vm) session.jitBackend(path);
			boolean nativeCode = !vm && session.jitBackendInfo().nativeCode();
			session.jitPolicy(new Session.JitPolicy(1, 128, 128, 128, true, false));
			session.loadSource("int answer(){return 7;}" +
				"int sum(int n){int total=0;for(int i=0;i<n;i++)total+=i;return total;}" +
				"int protectedCall(){try{return 9;}finally{int ignored=1;}}" +
				"int divide(int a,int b){return a/b;}").orThrow();
			for (int call = 0; call < 2; ++call) {
				try (Value result = session.call("answer")) { check(result.getInt32() == 7, "Statistics call result"); }
				JitStatistics statistics = session.jitStatistics();
				check(ordinaryJitEntries(statistics) == (vm ? 0 : 1), "Actual JIT entries count each cold/warm call once");
				check(statistics.get("native_leaf_executions") + statistics.get("native_cfg_executions") ==
					(nativeCode ? 1 : 0), "Native execution counters are separate from trampoline entries");
				if (call > 0) check(statistics.get("compile_attempts") == 0, "Warm execution counters do not count compilation");
			}
			try (Value result = session.call("sum", input)) { check(result.getInt32() == 120, "CFG statistics result"); }
			if (nativeCode) check(session.jitStatistics().get("native_cfg_executions") == 1, "JNI preserves actual CFG entries");
			try (Value result = session.call("protectedCall")) { check(result.getInt32() == 9, "VM fallback statistics result"); }
			JitStatistics fallback = session.jitStatistics();
			Map<String, Long> fallbackValues = Map.copyOf(fallback.values());
			check(ordinaryJitEntries(fallback) == fallback.get("vm_trampoline_executions") &&
				fallback.get("vm_trampoline_executions") == fallback.get("dispatches"), "VM fallback counts only dispatched trampolines");
			VeroScriptException failure = fails(VeroScriptException.class, () -> {
				try (Value unexpected = session.call("divide", input, zero)) {
					throw new AssertionError("Division by zero unexpectedly returned: " + unexpected.getInt32());
				}
			});
			check(failure.status() == Status.ENGINE_ERROR, "Statistics preserve the original execution failure");
			check(ordinaryJitEntries(session.jitStatistics()) == (vm ? 0 : 1), "Failed executable entries are counted once");
			check(fallback.values().equals(fallbackValues), "Copied statistics survive later operations");
		}
	}

	private static void persistentBackend(Configuration.Backend backend, String path) throws Exception {
		Path source = Files.createTempFile("veroscript-java-jit-reload-", ".vs");
		String program = "class Counter{public:int value=0;int add(ref int seen){" +
			"++seen;value+=javaStep();return value+seen;}};Counter root=Counter();" +
			"int tick(ref int seen){return root.add(ref seen);}int plain(int n){return n+1;}void main(){}";
		try (Session session = session(); Value input = integer(41); Value seen = integer(0)) {
			session.configure(config().backend(backend).build());
			session.jitBackend(path);
			session.jitPolicy(new Session.JitPolicy(0, 0, 0, 0, true, false));
			session.hotReloadEnabled(true);
			session.register(new Bindings.Function("javaStep", NativeType.INT32, (context, output) -> output.setInt32(1)));
			AtomicInteger interceptions = new AtomicInteger(), mutations = new AtomicInteger();
			session.interceptor((context, output) -> {
				interceptions.incrementAndGet(); context.proceed(output); return true;
			});
			session.mutationListener(event -> mutations.incrementAndGet());
			Files.writeString(source, program);
			session.loadFile(source).orThrow();
			session.run(Session.RunMode.EVAL).orThrow();
			try (Value result = session.call("plain", input)) { check(result.getInt32() == 42, "Persistent native result"); }
			long coldAttempts = session.jitCacheStatistics().get("compile_attempts");
			check(coldAttempts > 0 && session.jitStatistics().get("dispatches") > 0 &&
				session.jitCacheStatistics().get("retained_payload_bytes") > 0,
				"Persistent sessions with stable Java bindings and hooks retain JIT code");
			try (Value result = session.call("plain", input)) { check(result.getInt32() == 42, "Warm persistent native result"); }
			check(session.jitStatistics().get("compile_attempts") == 0 &&
				session.jitCacheStatistics().get("compile_attempts") == coldAttempts, "Stable context reuses compiled code");
			for (int index = 1; index <= 2; ++index) {
				try (Value result = session.call("tick", seen)) {
					check(result.getInt32() == 2 * index && seen.getInt32() == index,
						"Persistent method hooks preserve proceed, state and ref writeback");
				}
			}
			check(interceptions.get() == 2 && mutations.get() >= 2, "Persistent method hooks remain observable");
			AtomicInteger newInterceptions = new AtomicInteger(), newMutations = new AtomicInteger();
			session.interceptor((context, output) -> {
				newInterceptions.incrementAndGet(); context.proceed(output); return true;
			});
			check(session.jitCacheStatistics().get("retained_payload_bytes") == 0, "Interceptor replacement invalidates JIT code");
			try (Value result = session.call("plain", input)) { check(result.getInt32() == 42, "Rebuilt interceptor context"); }
			session.mutationListener(event -> newMutations.incrementAndGet());
			check(session.jitCacheStatistics().get("retained_payload_bytes") == 0, "Mutation callback replacement invalidates JIT code");
			int oldMutations = mutations.get();
			try (Value result = session.call("tick", seen)) {
				check(result.getInt32() == 6 && seen.getInt32() == 3 && newInterceptions.get() == 1 &&
					newMutations.get() > 0 && interceptions.get() == 2 && mutations.get() == oldMutations,
					"Replacement Java callbacks take effect without stale roots");
			}
			session.register(new Bindings.Function("javaExtra", NativeType.INT32, (context, output) -> output.setInt32(7)));
			try (Value result = session.call("plain", input)) { check(result.getInt32() == 42, "Changed binding revision remains usable"); }
			check(session.jitStatistics().get("compile_attempts") > 0, "Binding revision changes rebuild JIT code");
			Files.writeString(source, program.replace("return n+1;", "return n+2;"));
			session.reload().orThrow();
			check(session.reloadStatus().state() == Session.ReloadState.PENDING &&
				session.jitCacheStatistics().get("retained_payload_bytes") == 0, "Reload invalidates the previous generation's JIT code");
			session.run(Session.RunMode.EVAL).orThrow();
			check(session.reloadStatus().state() == Session.ReloadState.APPLIED, "Persistent native replacement commits");
			try (Value result = session.call("plain", input)) { check(result.getInt32() == 43, "Replacement executes updated code"); }
			check(session.jitStatistics().get("dispatches") > 0, "JIT execution resumes after reload");
			try (Value result = session.call("tick", seen)) {
				check(result.getInt32() == 8 && seen.getInt32() == 4, "Reload preserves object state and ref writeback");
			}
		}
		finally
		{
			Files.deleteIfExists(source);
		}
	}

	private static void core051Semantics() {
		try (Session session = session()) {
			// W1: definite assignment (legal declare-then-assign vs illegal unassigned read).
			session.loadSource("""
				int pick(bool flag) {
					int value;
					if (flag) { value = 40; } else { value = 10; }
					return value + 2;
				}
				int main() { return pick(true); }
				""").orThrow();
			check(session.run().orThrow().exitCode() == 42, "W1 definite assignment legal path");
			check(!session.loadSource("int main() { int x; return x; }").success(), "W1 unassigned local read rejected");

			// W2: generic type aliases and typedef Type Alias; syntax.
			session.loadSource("""
				typedef int Whole;
				template<T> using BoxList = array<T>;
				template<T> typedef array<T> Seq;
				int main() {
					Whole base = 40;
					BoxList<Whole> a = BoxList<Whole>();
					a.push(base);
					Seq<int> b = Seq<int>();
					b.push(2);
					return a[0] + b[0];
				}
				""").orThrow();
			check(session.run().orThrow().exitCode() == 42, "W2 generic aliases and typedef Type Alias");
			check(!session.loadSource("typedef Whole = int; int main() { return 0; }").success(), "W2 legacy typedef syntax rejected");

			// W3: two-level const, null literal, shared/handle forwarding, weak.lock(), readonly<T> removal.
			session.loadSource("""
				class Box {
				public:
					int value = 0;
					Box(int v) { value = v; }
					int read() const { return value; }
					int add(int d) { value += d; return value; }
				};
				int main() {
					Box a = Box(10);
					Box b = Box(30);
					const Box view = a;
					view = b;
					Box const fixedSlot = a;
					fixedSlot.add(2);
					shared<Box> h = shared<Box>(Box(20));
					h.add(22);
					weak<Box> w = a;
					Box locked = w.lock();
					if (locked == null || view.read() != 30 || fixedSlot.read() != 12) return 1;
					return h.get().read();
				}
				""").orThrow();
			check(session.run().orThrow().exitCode() == 42, "W3 two-level const, null, shared forwarding, weak.lock");
			check(!session.loadSource("int main() { int null = 1; return null; }").success(), "W3 reserved null literal rejected as identifier");
			check(!session.loadSource("int main() { readonly<int> x = 1; return x; }").success(), "W3 removed readonly<T> rejected");

			// W4: enum member and parameter annotations in script execution and host bindings catalog.
			session.register(new Bindings.AnnotationDefinition("Tag", "Tag annotation", "", List.of(
				new Bindings.AnnotationArgumentDefinition("label", "Label text", "")), false));
			var paramTag = new Bindings.Annotation("Tag", List.of(new Bindings.AnnotationArgument("label", "host-input", true)));
			var enumTag = new Bindings.Annotation("Tag", List.of(new Bindings.AnnotationArgument("label", "host-enum", true)));
			session.register(new Bindings.Function("hostAnnotated", NativeType.INT32, List.of(
				new Bindings.Parameter(NativeType.INT32, 0, "value", "Annotated input", List.of(paramTag))),
				(ctx, out) -> out.setInt32(ctx.argument(0).getInt32() + 40),
				"", "", List.of(), List.of(), "", false));
			int hostEnumId = session.register(new Bindings.HostType("HostMode", Bindings.HostType.ENUM, "", List.of(), false, true, "int"));
			session.register(hostEnumId, new Bindings.Member(Bindings.Member.ENUM_MEMBER, "First", NativeType.enumeration("HostMode"),
				List.of(), null, 1, "", "", List.of(enumTag), false, false, false));
			String bindings = session.bindingsJson();
			check(bindings.contains("host-input") && bindings.contains("host-enum"),
				"W4 host parameter and enum member annotations exported in bindings catalog");
			session.loadSource("""
				enum class Mode : int {
					@Tag(label = "first")
					Alpha = 1,
					Beta = 2
				};
				int annotated(@Tag(label = "input") int value) { return value + 1; }
				int main() { return hostAnnotated(annotated(cast<int>(Mode::Alpha))); }
				""").orThrow();
			check(session.run().orThrow().exitCode() == 42, "W4 enum member and parameter annotations execute");
		}
	}

	public static void main(String[] arguments) throws Exception {
		if (Arrays.equals(arguments, new String[]{"exit-semantics"})) {
			exitSemantics();
			System.out.println("Java exit semantics passed " + assertions + " assertions");
			return;
		}
		for (String test : List.of("primitives", "containers", "executionAndCallbacks", "objectsAndHooks",
				"memoryAndNumbers", "serialization", "packagesAndPersistence", "cancellationAndConsole",
				"hotReloadConfiguration", "callbackLifetimeAndWorkers", "backendAndMetadata", "exitSemantics",
				"core051Semantics")) {
			System.out.println("Java SDK: " + test);
			switch (test) {
				case "primitives" -> primitives();
				case "containers" -> containers();
				case "executionAndCallbacks" -> executionAndCallbacks();
				case "objectsAndHooks" -> objectsAndHooks();
				case "memoryAndNumbers" -> memoryAndNumbers();
				case "serialization" -> serialization();
				case "packagesAndPersistence" -> packagesAndPersistence();
				case "cancellationAndConsole" -> cancellationAndConsole();
				case "hotReloadConfiguration" -> hotReloadConfiguration();
				case "callbackLifetimeAndWorkers" -> callbackLifetimeAndWorkers();
				case "backendAndMetadata" -> backendAndMetadata();
				case "exitSemantics" -> exitSemantics();
				case "core051Semantics" -> core051Semantics();
				default -> throw new AssertionError(test);
			}
		}
		System.out.println("Java SDK passed " + assertions + " assertions on " + VeroScriptRuntime.platform());
	}
	private SdkTests() {}
}

