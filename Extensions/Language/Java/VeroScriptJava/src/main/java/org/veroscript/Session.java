// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.nio.file.Path;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.function.Consumer;
import java.util.function.LongFunction;

/**
 * Thread-affine compiler/runtime session. Use a fixed platform thread; only
 * requestCancellation may race an owner operation. Always close explicitly.
 */
public final class Session implements AutoCloseable {
	public enum RunMode { EVAL, SCRIPT, EVAL_ONCE }
	public enum ReloadState { NONE, REJECTED, PENDING, ROLLED_BACK, APPLIED, APPLIED_WITH_ERRORS, RESET_REQUIRED }
	public record ReloadStatus(ReloadState state, long operationId, long previousGeneration,
			long candidateGeneration, long currentGeneration, long committedGeneration) {}
	@FunctionalInterface public interface ConsoleQuery { ConsoleInfo query() throws Exception; }
	@FunctionalInterface public interface ConsoleControl { boolean control(int operation, int first, int second) throws Exception; }
	@FunctionalInterface public interface ConsoleWrite { boolean write(String text) throws Exception; }
	public record ConsoleInfo(boolean terminal, int capabilities, int columns, int rows) {}
	public record Options(Consumer<String> print, Consumer<String> diagnostic,
			ConsoleQuery consoleQuery, ConsoleControl consoleControl, ConsoleWrite consoleWrite) {
		public Options(Consumer<String> print, Consumer<String> diagnostic) { this(print, diagnostic, null, null, null); }
		public Options() { this(null, null, null, null, null); }
	}
	public record CompileRoot(String path, String registrationEntry) {
		public CompileRoot { Objects.requireNonNull(path); Objects.requireNonNull(registrationEntry); }
	}
	public record CompileOptions(boolean allowSourceImports, List<CompileRoot> roots,
			Map<String, String> configuration, List<String> allowedRoots,
			long maxInstructions, long timeoutMilliseconds) {
		public CompileOptions {
			roots = List.copyOf(roots); configuration = Map.copyOf(configuration);
			allowedRoots = List.copyOf(allowedRoots);
			Checks.nonnegative(maxInstructions, "maxInstructions");
			Checks.nonnegative(timeoutMilliseconds, "timeoutMilliseconds");
		}
	}
	public record BackendInfo(int kind, int flags, String id, String version,
			String target, String libraryPath, long capabilities, boolean nativeCode) {}
	public record JitPolicy(int hotThreshold, long maxCompileAttempts, long maxCachedEntries,
			long eagerCompileBudget, boolean reuseSessionCode, boolean enableControlledMixed) {
		public JitPolicy {
			if (hotThreshold < 0) throw new IllegalArgumentException("Negative hot threshold");
			Checks.nonnegative(maxCompileAttempts, "maxCompileAttempts");
			Checks.nonnegative(maxCachedEntries, "maxCachedEntries");
			Checks.nonnegative(eagerCompileBudget, "eagerCompileBudget");
		}
	}
	public record JitCacheLimits(long nativeBytes, long retainedBytes) {
		public JitCacheLimits { Checks.nonnegative(nativeBytes, "nativeBytes"); Checks.nonnegative(retainedBytes, "retainedBytes"); }
	}
	public record Serialized(byte[] bytes, int version) {
		public Serialized { bytes = bytes.clone(); }
		@Override public byte[] bytes() { return bytes.clone(); }
	}

	private final Thread owner = Thread.currentThread();
	private final Object cancellationLock = new Object();
	private volatile long handle;
	private int activeOperations;

	public Session() { this(new Options()); }
	public Session(Options options) {
		Checks.platformThread();
		handle = Native.sessionCreate(Objects.requireNonNull(options));
		try {
			String stdlib = NativeLoader.standardLibrary();
			if (!stdlib.isEmpty()) configure(Configuration.builder().stdlibPaths(stdlib).build());
		}
		catch (RuntimeException | Error error)
		{
			try
			{
				close();
			}
			catch (RuntimeException | Error cleanup)
			{
				error.addSuppressed(cleanup);
			}
			throw error;
		}
	}
	long handle() {
		if (Thread.currentThread() != owner) throw new VeroScriptException(Status.WRONG_THREAD, "Session belongs to its creating platform thread");
		if (handle == 0) throw new IllegalStateException("Session is closed");
		return handle;
	}
	private <T> T operation(LongFunction<T> action) {
		long current = handle();
		++activeOperations;
		try { return action.apply(current); }
		finally
		{
			--activeOperations;
		}
	}
	private Result result(int[] result) {
		String error = Native.sessionError(handle());
		return new Result(result[0], result[1] != 0, result[2] != 0, result[3],
			error, List.of(Native.sessionDiagnostics(handle())));
	}
	public void configure(Configuration configuration) {
		operation(h -> { Native.sessionConfigure(h, defaults(configuration), 0, false); return null; });
	}
	public void configure(Configuration configuration, NativeService environment) {
		operation(handle -> {
			Configuration effective = defaults(configuration);
			if (environment == null) Native.sessionConfigure(handle, effective, 0, true);
			else environment.use(NativeService.MODULE_ENVIRONMENT, service -> {
				Native.sessionConfigure(handle, effective, service, true);
				return null;
			});
			return null;
		});
	}
	private Configuration defaults(Configuration configuration) {
		Objects.requireNonNull(configuration);
		String stdlib = configuration.stdlibPaths().isEmpty() ? NativeLoader.standardLibrary() : "";
		if (stdlib.isEmpty()) return configuration;
		return new Configuration(configuration.importPaths(), configuration.implicitImports(), configuration.arguments(),
			configuration.defines(), List.of(stdlib), configuration.overlays(), configuration.macros(), configuration.cacheDirectory(),
			configuration.maxCallDepth(), configuration.backend(), configuration.useCache(), configuration.allowCircularImports(),
			configuration.allowProjectWideAccess(), configuration.maxInstructions(), configuration.timeoutMilliseconds(),
			configuration.executionControl(), configuration.capabilityPolicy(), configuration.allowedCapabilities());
	}
	public Result loadSource(String source, String label) {
		return operation(h -> result(Native.sessionLoadSource(h, Objects.requireNonNull(source), Objects.requireNonNull(label))));
	}
	public Result loadSource(String source) { return loadSource(source, "main.vs"); }
	public Result loadFile(Path file) {
		return operation(h -> result(Native.sessionLoadFile(h, file.toAbsolutePath().toString())));
	}
	public Result run() { return run(RunMode.SCRIPT); }
	public Result run(RunMode mode) { return operation(h -> result(Native.sessionRun(h, mode.ordinal()))); }
	public Result reload() {
		return operation(h -> result(Native.sessionReload(h)));
	}
	/** Reads the last reload transaction and the generation currently in use. */
	public ReloadStatus reloadStatus() {
		long[] status = Native.sessionReloadStatus(handle());
		return new ReloadStatus(ReloadState.values()[(int) status[0]], status[1], status[2], status[3], status[4], status[5]);
	}
	public void clear() { operation(h -> { Native.sessionClear(h); return null; }); }
	public boolean isLoaded() { return Native.sessionLoaded(handle()); }
	public void input(String value) { Native.sessionInput(handle(), Objects.requireNonNull(value)); }
	public void hotReloadEnabled(boolean enabled) { Native.sessionHotReload(handle(), enabled); }
	public boolean hotReloadEnabled() { return Native.sessionHotReloadEnabled(handle()); }
	public void requestCancellation() {
		synchronized (cancellationLock) {
			if (handle == 0) throw new IllegalStateException("Session is closed");
			Native.sessionCancel(handle);
		}
	}
	public List<Diagnostic> diagnostics() { return List.of(Native.sessionDiagnostics(handle())); }
	public String lastError() { return Native.sessionError(handle()); }
	public Value call(String name, Value... arguments) {
		return invoke(name, null, false, arguments);
	}
	public Value callMethod(Value receiver, String name, Value... arguments) {
		return invoke(name, Objects.requireNonNull(receiver), false, arguments);
	}
	public Value callMethodBypassingInterceptor(Value receiver, String name, Value... arguments) {
		return invoke(name, Objects.requireNonNull(receiver), true, arguments);
	}
	private Value invoke(String name, Value receiver, boolean bypass, Value[] arguments) {
		Objects.requireNonNull(name);
		return operation(h -> Value.useAll(arguments, nativeArguments -> {
			if (receiver == null) return new Value(Native.sessionCall(h, name, 0, nativeArguments, bypass));
			return receiver.use(object -> new Value(Native.sessionCall(h, name, object, nativeArguments, bypass)));
		}));
	}
	public Value construct(String type, Value... arguments) {
		return operation(h -> Value.useAll(arguments, nativeArguments ->
			new Value(Native.sessionConstruct(h, Objects.requireNonNull(type), nativeArguments))));
	}
	public boolean hasFunction(String name, int argumentCount) { return Native.sessionHas(handle(), name, 0, argumentCount); }
	public boolean hasMethod(Value object, String name, int argumentCount) {
		return operation(handle -> object.use(receiver -> Native.sessionHas(handle, name, receiver, argumentCount)));
	}
	public Value global(String name) { return operation(h -> new Value(Native.sessionGet(h, 0, Objects.requireNonNull(name)))); }
	public void global(String name, Value value) {
		operation(h -> { value.useVoid(input -> Native.sessionSet(h, 0, Objects.requireNonNull(name), input)); return null; });
	}
	public Value field(Value object, String name) {
		return operation(h -> object.use(receiver -> new Value(Native.sessionGet(h, receiver, Objects.requireNonNull(name)))));
	}
	public void field(Value object, String name, Value value) {
		operation(h -> {
			object.useVoid(receiver -> value.useVoid(input -> Native.sessionSet(h, receiver, Objects.requireNonNull(name), input)));
			return null;
		});
	}
	public void applyClassDefaults(Value object) {
		operation(h -> { object.useVoid(receiver -> Native.sessionDefaults(h, receiver)); return null; });
	}

	public void register(Bindings.Function function) { operation(h -> { Native.registerFunction(h, Objects.requireNonNull(function)); return null; }); }
	public int register(Bindings.HostType type) { return operation(h -> Native.registerType(h, Objects.requireNonNull(type))); }
	public void register(int type, Bindings.Member member) { operation(h -> { Native.registerMember(h, type, Objects.requireNonNull(member)); return null; }); }
	public void register(int type, Bindings.Protocol protocol) { operation(h -> { Native.registerProtocol(h, type, Objects.requireNonNull(protocol)); return null; }); }
	public void register(Bindings.AnnotationDefinition annotation) { operation(h -> { Native.registerAnnotation(h, Objects.requireNonNull(annotation)); return null; }); }
	public void registerAlias(String name, List<String> parameters, String target, String documentation) {
		operation(h -> { Native.registerAlias(h, Objects.requireNonNull(name), parameters.toArray(String[]::new),
			Objects.requireNonNull(target), Objects.requireNonNull(documentation)); return null; });
	}
	public int registerGeneric(String name, int arity, String documentation, Bindings.GenericFactory factory) {
		if (arity <= 0) throw new IllegalArgumentException("Generic arity must be positive");
		return operation(h -> Native.registerGeneric(h, Objects.requireNonNull(name), arity,
			Objects.requireNonNull(documentation), Objects.requireNonNull(factory)));
	}
	public int instantiateGeneric(int templateId, String... arguments) {
		return operation(h -> Native.instantiateGeneric(h, templateId, Objects.requireNonNull(arguments)));
	}
	public String bindingsJson() { return Native.sessionExport(handle(), false); }
	public String reflectionJson() { return Native.sessionExport(handle(), true); }
	public void interceptor(Bindings.Interceptor callback) { operation(h -> { Native.sessionInterceptor(h, callback); return null; }); }
	public void mutationListener(Bindings.MutationListener callback) { operation(h -> { Native.sessionMutation(h, callback); return null; }); }
	public void serializer(String type, int version, Bindings.Serializer serializer) {
		operation(h -> { Native.sessionSerializer(h, Objects.requireNonNull(type), version, Objects.requireNonNull(serializer)); return null; });
	}
	public Serialized serialize(Value object) {
		return operation(h -> object.use(receiver -> {
			int[] version = new int[1];
			byte[] bytes = Native.sessionSerialize(h, receiver, version);
			return new Serialized(bytes, version[0]);
		}));
	}
	public void deserialize(Value object, Serialized data) {
		operation(h -> {
			object.useVoid(receiver -> Native.sessionDeserialize(h, receiver, data.bytes(), data.version()));
			return null;
		});
	}
	public void visitReferences(Value object, Bindings.ReferenceVisitor visitor) {
		operation(h -> {
			object.useVoid(receiver -> Native.sessionReferences(h, receiver, Objects.requireNonNull(visitor)));
			return null;
		});
	}
	public Callable retainCallable(Value value, boolean ownerThreadOnly, boolean weakThis) {
		return operation(handle -> value.use(closure -> new Callable(Native.callableRetain(handle, closure, ownerThreadOnly, weakThis))));
	}
	public void variant(Value box, String type, Value payload) {
		operation(h -> {
			box.useVoid(destination -> payload.useVoid(input -> Native.valueVariant(h, destination, Objects.requireNonNull(type), input)));
			return null;
		});
	}
	public void vmBackend(String path) { Native.sessionBackend(handle(), Objects.requireNonNull(path), true); }
	public void jitBackend(String path) { Native.sessionBackend(handle(), Objects.requireNonNull(path), false); }
	public BackendInfo vmBackendInfo() { return backendInfo(true); }
	public BackendInfo jitBackendInfo() { return backendInfo(false); }
	private BackendInfo backendInfo(boolean vm) {
		Object[] v = Native.sessionBackendInfo(handle(), vm);
		return new BackendInfo((Integer) v[0], (Integer) v[1], (String) v[2], (String) v[3],
			(String) v[4], (String) v[5], (Long) v[6], (Boolean) v[7]);
	}
	public void jitPolicy(JitPolicy policy) {
		Native.sessionJitPolicy(handle(), policy.hotThreshold(), policy.maxCompileAttempts(),
			policy.maxCachedEntries(), policy.eagerCompileBudget(), policy.reuseSessionCode(), policy.enableControlledMixed());
	}
	public JitStatistics jitStatistics() { return new JitStatistics(Native.sessionJitStats(handle(), false), false); }
	public JitStatistics jitCacheStatistics() { return new JitStatistics(Native.sessionJitStats(handle(), true), true); }
	public void jitCacheLimits(JitCacheLimits limits) { Native.sessionJitLimits(handle(), limits.nativeBytes(), limits.retainedBytes()); }
	public JitCacheLimits jitCacheLimits() { long[] values = Native.sessionGetJitLimits(handle()); return new JitCacheLimits(values[0], values[1]); }
	public void memoryLimits(long maxBufferBytes, long maxRetainedBytes) {
		Native.sessionLimits(handle(), 0, new long[]{Checks.nonnegative(maxBufferBytes, "maxBufferBytes"), Checks.nonnegative(maxRetainedBytes, "maxRetainedBytes")});
	}
	public void numericLimits(long valueBits, long inputBytes, long outputBytes, long scratchBytes, long workUnits) {
		long[] values = {valueBits, inputBytes, outputBytes, scratchBytes, workUnits};
		for (long value : values) Checks.nonnegative(value, "numeric limit");
		Native.sessionLimits(handle(), 1, values);
	}
	public void stdlibLimits(long textBytes, long readBytes, long splitParts) {
		Native.sessionLimits(handle(), 2, new long[]{Checks.nonnegative(textBytes, "textBytes"), Checks.nonnegative(readBytes, "readBytes"), Checks.nonnegative(splitParts, "splitParts")});
	}
	public void compileOptions(CompileOptions options) { Native.sessionCompileOptions(handle(), options); }
	public void service(NativeService service) {
		operation(handle -> service.use(nativeService -> {
			Native.sessionService(handle, nativeService, service.kind());
			return null;
		}));
	}
	public void clearService(int kind) {
		operation(handle -> { Native.sessionService(handle, 0, kind); return null; });
	}
	public Memory memory() { return new Memory(handle(), 0, null, this); }
	public Numerics numerics() { return new Numerics(handle(), 0, null, this); }
	public Result loadPackage(ScriptPackage scriptPackage, String label) {
		return operation(h -> scriptPackage.use(pkg -> result(Native.sessionPackage(h, pkg, label, false))));
	}
	public Result reloadPackage(ScriptPackage scriptPackage, String label) {
		return operation(h -> scriptPackage.use(pkg -> result(Native.sessionPackage(h, pkg, label, true))));
	}
	public byte[] buildPackage(Path source, ScriptPackage.BuildOptions options) {
		return operation(h -> Native.sessionBuildPackage(h, source.toAbsolutePath().toString(), Objects.requireNonNull(options)));
	}
	public Result loadApplication(Path path, ApplicationServices services) {
		return operation(handle -> services.use(nativeServices ->
			result(Native.sessionApplication(handle, path.toAbsolutePath().toString(), nativeServices))));
	}

	@Override public void close() {
		if (handle == 0) return;
		handle();
		if (activeOperations != 0) throw new VeroScriptException(Status.BUSY, "Cannot close a session inside its active operation");
		boolean[] consumed = new boolean[1];
		long closing;
		synchronized (cancellationLock) { closing = handle; handle = 0; }
		try { Native.sessionDestroy(closing, consumed); }
		catch (RuntimeException | Error error)
		{
			if (!consumed[0]) synchronized (cancellationLock) { handle = closing; }
			throw error;
		}
	}
}

