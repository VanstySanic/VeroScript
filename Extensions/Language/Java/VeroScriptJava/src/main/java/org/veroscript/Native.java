// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.nio.ByteBuffer;

/** All JNI entry points are implementation details, never public pointer APIs. */
final class Native {
	static {
		NativeLoader.load();
		if (abiVersion() != VeroScriptRuntime.ABI_VERSION) {
			throw new UnsatisfiedLinkError("VeroScript Java requires Interop ABI 0.1.1");
		}
		if (bridgeAbi() != 1) throw new UnsatisfiedLinkError("VeroScript Java JNI bridge ABI mismatch");
		String expected = NativeLoader.bridgeContract();
		if (!expected.isEmpty() && !expected.equals(bridgeFingerprint())) {
			throw new UnsatisfiedLinkError("VeroScript Java JNI method contract mismatch; rebuild the matching native adapter");
		}
		String sdk = NativeLoader.sdkVersion();
		String runtime = runtimeVersion();
		if (!sdk.equals("development") && !runtime.equals(sdk) && !runtime.startsWith(sdk + " ")) {
			throw new UnsatisfiedLinkError("VeroScript Java SDK " + sdk + " requires the matching runtime, found " + runtime);
		}
	}

	static native int abiVersion();
	static native int bridgeAbi();
	static native String bridgeFingerprint();
	static native String runtimeVersion();
	static native String hostPlatform();
	static native long capabilities();
	static native long compileCapabilities();
	static native NativeService aotLoad(String path);
	static native String language();
	static native void setLanguage(String value);
	static native String availableLanguages();
	static native String translate(String value);
	static native void catalogs(String path, boolean merge, boolean overrideExisting);

	static native long sessionCreate(Session.Options options);
	static native void sessionDestroy(long session, boolean[] consumed);
	static native void sessionConfigure(long session, Configuration config, long environment, boolean replaceEnvironment);
	static native int[] sessionLoadSource(long session, String source, String label);
	static native int[] sessionLoadFile(long session, String path);
	static native int[] sessionRun(long session, int mode);
	static native int[] sessionReload(long session);
	static native long[] sessionReloadStatus(long session);
	static native void sessionClear(long session);
	static native boolean sessionLoaded(long session);
	static native void sessionInput(long session, String text);
	static native void sessionHotReload(long session, boolean enabled);
	static native boolean sessionHotReloadEnabled(long session);
	static native void sessionCancel(long session);
	static native String sessionError(long session);
	static native Diagnostic[] sessionDiagnostics(long session);
	static native long sessionCall(long session, String name, long receiver, long[] arguments, boolean bypass);
	static native long sessionConstruct(long session, String name, long[] arguments);
	static native boolean sessionHas(long session, String name, long receiver, int arguments);
	static native long sessionGet(long session, long receiver, String name);
	static native void sessionSet(long session, long receiver, String name, long value);
	static native void sessionDefaults(long session, long object);
	static native String sessionExport(long session, boolean reflection);
	static native void sessionBackend(long session, String path, boolean vm);
	static native Object[] sessionBackendInfo(long session, boolean vm);
	static native void sessionJitPolicy(long session, int threshold, long attempts, long entries, long eager, boolean reuse, boolean controlled);
	static native long[] sessionJitStats(long session, boolean cache);
	static native void sessionJitLimits(long session, long nativeBytes, long retainedBytes);
	static native long[] sessionGetJitLimits(long session);
	static native void sessionLimits(long session, int kind, long[] values);
	static native void sessionCompileOptions(long session, Session.CompileOptions options);
	static native void sessionService(long session, long service, int kind);

	static native long valueCreate();
	static native long valueClone(long value);
	static native void valueDestroy(long value);
	static native void valueAssign(long destination, long source);
	static native int valueKind(long value);
	static native String valueTypeName(long value);
	static native void valueReset(long value);
	static native void valueNull(long value);
	static native boolean valueIsNull(long value);
	static native void valueSetString(long value, String text);
	static native String valueGetString(long value);
	static native void valueSetUtf8(long value, byte[] bytes);
	static native byte[] valueGetUtf8(long value);
	static native void valueSetWstring(long value, char[] text);
	static native char[] valueGetWstring(long value);
	static native void valueSetEnum(long value, String name, long number);
	static native long valueGetEnum(long value);
	static native void valueSetHost(long value, int typeId, String typeName, Object payload, Bindings.TypePredicate predicate);
	static native Object valueGetHost(long value);
	static native void valueSequence(long value, int kind, String element, long[] elements);
	static native long valueSequenceCount(long value);
	static native long valueSequenceGet(long value, long index);
	static native void valueMap(long value, int kind, String keyType, String valueType, long[] keys, long[] values);
	static native long valueMapCount(long value);
	static native long valueMapGet(long value, long key);
	static native void valueMapVisit(long value, Value.MapVisitor visitor);
	static native void valueSet(long value, int kind, String element, long[] elements);
	static native long valueSetCount(long value);
	static native boolean valueSetContains(long value, long element);
	static native void valueSetVisit(long value, Value.SetVisitor visitor);
	static native void valueChannel(long value, String element, long capacity);
	static native boolean channelSend(long channel, long value, long timeout, int mode);
	static native boolean channelReceive(long channel, long output, long timeout, int mode);
	static native long channelCount(long channel, boolean capacity);
	static native boolean channelClosed(long channel);
	static native void channelClose(long channel);
	static native void valueVariantEmpty(long value);
	static native void valueVariant(long session, long value, String type, long payload);
	static native boolean variantHasValue(long value);
	static native String variantType(long value);
	static native long variantGet(long value);

	static native long callableRetain(long session, long value, boolean ownerThreadOnly, boolean weakThis);
	static native boolean callableValid(long callable);
	static native void callableDestroy(long callable);
	static native long callableInvoke(long callable, long[] arguments);

	static native void registerFunction(long session, Bindings.Function function);
	static native int registerType(long session, Bindings.HostType type);
	static native void registerMember(long session, int typeId, Bindings.Member member);
	static native void registerProtocol(long session, int typeId, Bindings.Protocol protocol);
	static native void registerAnnotation(long session, Bindings.AnnotationDefinition annotation);
	static native void registerAlias(long session, String name, String[] parameters, String target, String documentation);
	static native int registerGeneric(long session, String name, int arity, String documentation, Bindings.GenericFactory factory);
	static native int instantiateGeneric(long session, int template, String[] arguments);
	static native void sessionInterceptor(long session, Bindings.Interceptor callback);
	static native void sessionMutation(long session, Bindings.MutationListener callback);
	static native void sessionSerializer(long session, String type, int version, Bindings.Serializer callback);
	static native byte[] sessionSerialize(long session, long value, int[] version);
	static native void sessionDeserialize(long session, long value, byte[] bytes, int version);
	static native void sessionReferences(long session, long value, Bindings.ReferenceVisitor visitor);

	static native long contextArgumentCount(long context);
	static native long contextArgument(long context, long index, boolean mutable);
	static native Object contextThis(long context);
	static native long contextGeneration(long context);
	static native void contextError(long context, String message);
	static native long contextInvoke(long context, String name, long function, long[] arguments);
	static native long interceptReceiver(long context);
	static native long interceptCount(long context);
	static native long interceptArgument(long context, long index);
	static native Bindings.MethodTarget interceptTarget(long context);
	static native void interceptProceed(long context, long output);
	static native void genericType(long context, Bindings.HostType type);
	static native void genericMember(long context, Bindings.Member member);
	static native void genericProtocol(long context, Bindings.Protocol protocol);
	static native String[] genericArguments(long context);
	static native Object[] serializeField(long context, long index);
	static native String serializeType(long context);
	static native long serializeVersion(long context);
	static native long serializeFieldCount(long context);
	static native void serializeBytes(long context, byte[] bytes);
	static native byte[] deserializeBytes(long context);
	static native int deserializeVersion(long context);
	static native void deserializeField(long context, String name, long value);

	static native long packageRead(byte[] bytes, long services, String signatures);
	static native void packageDestroy(long value);
	static native String packageName(long value);
	static native long packageVersion(long value);
	static native int packageKind(long value);
	static native String[] packageMetadataKeys(long value);
	static native byte[] packageMetadata(long value, long index);
	static native byte[] packageSignedBytes(long value);
	static native int[] sessionPackage(long session, long value, String label, boolean reload);
	static native byte[] sessionBuildPackage(long session, String path, ScriptPackage.BuildOptions options);
	static native long applicationServices(String options, long environment);
	static native void applicationServicesDestroy(long services);
	static native int[] sessionApplication(long session, String path, long services);
	static native void serviceRelease(long service, int kind);

	static native long numericParse(long session, long context, int kind, String text);
	static native int numericKind(long value);
	static native String numericText(long session, long context, long value);
	static native long numericConvert(long session, long context, long value, int target, boolean exact);
	static native long memoryBuffer(long session, long context, long size);
	static native long memoryView(long session, long context, boolean readOnly);
	static native long[] memoryStats(long session, long context);
	static native long memorySize(long session, long context, long value, boolean capacity);
	static native void memoryResize(long session, long context, long value, long size, boolean reserve);
	static native long memorySlice(long session, long context, long value, long offset, long count, boolean readOnly);
	static native void memoryCopy(long session, long context, long destination, long destinationOffset, long source, long sourceOffset, long count);
	static native void memoryFill(long session, long context, long value, long offset, long count, int fill);
	static native boolean memoryEqual(long session, long context, long left, long leftOffset, long right, long rightOffset, long count);
	static native long memoryConvert(long session, long context, long value, int mode);
	static native long memoryRead(long session, long context, long value, long offset, int type, int byteOrder);
	static native void memoryWrite(long session, long context, long value, long offset, int type, int byteOrder, long input);
	static native long memoryWrap(long session, long context, ByteBuffer buffer, boolean readOnly);
	static native void memoryInvalidate(long session, long context, long value);
	static native byte[] memoryBytes(long session, long context, long value);
	static native void memoryPutBytes(long session, long context, long value, long offset, byte[] bytes);
	static native long memoryMutationVersion(long session, long context, long value);
	static native long memoryObjectId(long session, long context, long value);
	static native void valueSetInt32(long value, int data);
	static native int valueGetInt32(long value);
	static native void valueSetUInt32(long value, long data);
	static native long valueGetUInt32(long value);
	static native void valueSetInt64(long value, long data);
	static native long valueGetInt64(long value);
	static native void valueSetUInt64Bits(long value, long data);
	static native long valueGetUInt64Bits(long value);
	static native void valueSetDouble(long value, double data);
	static native double valueGetDouble(long value);
	static native void valueSetFloat(long value, float data);
	static native float valueGetFloat(long value);
	static native void valueSetInt8(long value, byte data);
	static native byte valueGetInt8(long value);
	static native void valueSetUInt8(long value, short data);
	static native short valueGetUInt8(long value);
	static native void valueSetInt16(long value, short data);
	static native short valueGetInt16(long value);
	static native void valueSetUInt16(long value, char data);
	static native char valueGetUInt16(long value);
	static native void valueSetBoolean(long value, boolean data);
	static native boolean valueGetBoolean(long value);
	private Native() {}
}

