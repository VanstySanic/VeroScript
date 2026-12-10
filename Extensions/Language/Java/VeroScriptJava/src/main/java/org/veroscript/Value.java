// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.math.BigInteger;
import java.util.Objects;
import java.util.Optional;
import java.util.function.Function;

/**
 * Owns one native value wrapper, or borrows a callback view. Serialize access and
 * close to owned wrappers; module-dependent values retain native session affinity.
 */
public final class Value extends NativeHandle implements AutoCloseable {
	public static final int INVALID = 0, INT32 = 1, INT64 = 2, DOUBLE = 3, STRING = 4,
		BOOL = 5, OBJECT = 6, ARRAY = 7, UINT32 = 8, UINT64 = 9, WSTRING = 10,
		MAP = 11, SET = 12, QUEUE = 13, STACK = 14, ORDERED_MAP = 15, DEQUE = 16,
		CHANNEL = 17, FUNCTION = 18, ENUM = 19, HOST_OBJECT = 20, NATIVE_ARRAY = 21,
		FLOAT = 22, INT8 = 23, UINT8 = 24, INT16 = 25, UINT16 = 26, NULL = 27,
		MULTI_MAP = 28, ORDERED_MULTI_MAP = 29, PRIORITY_QUEUE = 30,
		MULTI_SET = 31, ORDERED_MULTI_SET = 32, VARIANT = 33;

	@FunctionalInterface public interface MapVisitor { void accept(Value key, Value value) throws Exception; }
	@FunctionalInterface public interface SetVisitor { void accept(Value value) throws Exception; }

	private final BorrowScope scope;
	private final boolean owned;

	public Value() { this(Native.valueCreate(), null, true); }
	Value(long handle) { this(handle, null, true); }
	Value(long handle, BorrowScope scope, boolean owned) {
		super(handle);
		this.scope = scope;
		this.owned = owned;
	}

	@Override void checkAccess() {
		if (scope != null) scope.check();
	}

	static <T> T useAll(Value[] values, Function<long[], T> action) {
		Value[] retained = values.clone();
		long[] handles = new long[retained.length];
		int count = 0;
		try {
			while (count < retained.length) {
				handles[count] = Objects.requireNonNull(retained[count]).pin();
				++count;
			}
			return action.apply(handles);
		}
		finally
		{
			while (count > 0) retained[--count].unpin();
		}
	}

	public Value copy() { return use(current -> new Value(Native.valueClone(current))); }
	public void assign(Value value) {
		useVoid(destination -> value.useVoid(source -> Native.valueAssign(destination, source)));
	}
	public int kind() { return Native.valueKind(handle()); }
	public String typeName() { return Native.valueTypeName(handle()); }
	public void reset() { Native.valueReset(handle()); }
	public void setNull() { Native.valueNull(handle()); }
	public boolean isNull() { return Native.valueIsNull(handle()); }
	public void setString(String value) { Native.valueSetString(handle(), Objects.requireNonNull(value)); }
	public String getString() { return Native.valueGetString(handle()); }
	public void setUtf8Bytes(byte[] value) { Native.valueSetUtf8(handle(), Objects.requireNonNull(value)); }
	public byte[] getUtf8Bytes() { return Native.valueGetUtf8(handle()); }
	public void setWideString(String value) { Native.valueSetWstring(handle(), value.toCharArray()); }
	public String getWideString() { return new String(Native.valueGetWstring(handle())); }
	public void setEnum(String type, long value) { Native.valueSetEnum(handle(), Objects.requireNonNull(type), value); }
	public long getEnum() { return Native.valueGetEnum(handle()); }

	public void setHostObject(int typeId, String typeName, Object value) {
		setHostObject(typeId, typeName, value, null);
	}
	public void setHostObject(int typeId, String typeName, Object value, Bindings.TypePredicate predicate) {
		Native.valueSetHost(handle(), typeId, Objects.requireNonNull(typeName),
			Objects.requireNonNull(value), predicate);
	}
	public Object getHostObject() { return Native.valueGetHost(handle()); }
	public <T> T getHostObject(Class<T> type) { return type.cast(getHostObject()); }

	public void setSequence(int kind, String elementType, Value... values) {
		useVoid(destination -> useAll(values, arguments -> {
			Native.valueSequence(destination, kind, Objects.requireNonNull(elementType), arguments);
			return null;
		}));
	}
	public long size() {
		return switch (kind()) {
			case MAP, ORDERED_MAP, MULTI_MAP, ORDERED_MULTI_MAP -> Native.valueMapCount(handle());
			case SET, MULTI_SET, ORDERED_MULTI_SET -> Native.valueSetCount(handle());
			case CHANNEL -> Native.channelCount(handle(), false);
			default -> Native.valueSequenceCount(handle());
		};
	}
	public Value get(long index) {
		return new Value(Native.valueSequenceGet(handle(), Checks.nonnegative(index, "index")));
	}
	public void setMap(int kind, String keyType, String valueType, Value[] keys, Value[] values) {
		if (keys.length != values.length) throw new IllegalArgumentException("Map arrays differ in length");
		useVoid(destination -> useAll(keys, nativeKeys -> useAll(values, nativeValues -> {
			Native.valueMap(destination, kind, Objects.requireNonNull(keyType),
				Objects.requireNonNull(valueType), nativeKeys, nativeValues);
			return null;
		})));
	}
	public Optional<Value> find(Value key) {
		long result = use(map -> key.use(nativeKey -> Native.valueMapGet(map, nativeKey)));
		return result == 0 ? Optional.empty() : Optional.of(new Value(result));
	}
	public void visitMap(MapVisitor visitor) { useVoid(map -> Native.valueMapVisit(map, Objects.requireNonNull(visitor))); }
	public void setSet(int kind, String elementType, Value... values) {
		useVoid(destination -> useAll(values, arguments -> {
			Native.valueSet(destination, kind, Objects.requireNonNull(elementType), arguments);
			return null;
		}));
	}
	public boolean contains(Value value) {
		return use(set -> value.use(element -> Native.valueSetContains(set, element)));
	}
	public void visitSet(SetVisitor visitor) { useVoid(set -> Native.valueSetVisit(set, Objects.requireNonNull(visitor))); }

	public void setChannel(String elementType, long capacity) {
		Native.valueChannel(handle(), Objects.requireNonNull(elementType), Checks.nonnegative(capacity, "capacity"));
	}
	public void send(Value value) { send(value, 0, 0); }
	public boolean trySend(Value value) { return send(value, 0, 1); }
	public boolean sendFor(Value value, long milliseconds) {
		return send(value, Checks.nonnegative(milliseconds, "milliseconds"), 2);
	}
	private boolean send(Value value, long milliseconds, int mode) {
		return use(channel -> value.use(input -> Native.channelSend(channel, input, milliseconds, mode)));
	}
	public Value receive() {
		Value value = new Value();
		try { receive(value, 0, 0); return value; }
		catch (RuntimeException | Error error)
		{
			value.close();
			throw error;
		}
	}
	public boolean tryReceive(Value output) { return receive(output, 0, 1); }
	public boolean receiveFor(Value output, long milliseconds) {
		return receive(output, Checks.nonnegative(milliseconds, "milliseconds"), 2);
	}
	private boolean receive(Value output, long milliseconds, int mode) {
		return use(channel -> output.use(destination -> Native.channelReceive(channel, destination, milliseconds, mode)));
	}
	public long channelCapacity() { return Native.channelCount(handle(), true); }
	public boolean isChannelClosed() { return Native.channelClosed(handle()); }
	public void closeChannel() { Native.channelClose(handle()); }

	public void setEmptyVariant() { Native.valueVariantEmpty(handle()); }
	public boolean hasVariantValue() { return Native.variantHasValue(handle()); }
	public String variantType() { return Native.variantType(handle()); }
	public Value variantValue() { return use(current -> new Value(Native.variantGet(current))); }
	public int numericKind() { return Native.numericKind(handle()); }

	public void setUInt64(BigInteger value) {
		Objects.requireNonNull(value);
		if (value.signum() < 0 || value.bitLength() > 64) throw new IllegalArgumentException("uint64 is out of range");
		setUInt64Bits(value.longValue());
	}
	public BigInteger getUInt64() {
		return new BigInteger(Long.toUnsignedString(getUInt64Bits()));
	}

	public void setInt32(int value) { Native.valueSetInt32(handle(), value); }
	public int getInt32() { return Native.valueGetInt32(handle()); }
	public void setUInt32(long value) { if (value < 0 || value > 0xffff_ffffL) throw new IllegalArgumentException("uint32 is out of range"); Native.valueSetUInt32(handle(), value); }
	public long getUInt32() { return Native.valueGetUInt32(handle()); }
	public void setInt64(long value) { Native.valueSetInt64(handle(), value); }
	public long getInt64() { return Native.valueGetInt64(handle()); }
	public void setUInt64Bits(long value) { Native.valueSetUInt64Bits(handle(), value); }
	public long getUInt64Bits() { return Native.valueGetUInt64Bits(handle()); }
	public void setDouble(double value) { Native.valueSetDouble(handle(), value); }
	public double getDouble() { return Native.valueGetDouble(handle()); }
	public void setFloat(float value) { Native.valueSetFloat(handle(), value); }
	public float getFloat() { return Native.valueGetFloat(handle()); }
	public void setInt8(byte value) { Native.valueSetInt8(handle(), value); }
	public byte getInt8() { return Native.valueGetInt8(handle()); }
	public void setUInt8(short value) { if (value < 0 || value > 255) throw new IllegalArgumentException("uint8 is out of range"); Native.valueSetUInt8(handle(), value); }
	public short getUInt8() { return Native.valueGetUInt8(handle()); }
	public void setInt16(short value) { Native.valueSetInt16(handle(), value); }
	public short getInt16() { return Native.valueGetInt16(handle()); }
	public void setUInt16(char value) { Native.valueSetUInt16(handle(), value); }
	public char getUInt16() { return Native.valueGetUInt16(handle()); }
	public void setBoolean(boolean value) { Native.valueSetBoolean(handle(), value); }
	public boolean getBoolean() { return Native.valueGetBoolean(handle()); }

	@Override void releaseNative(long current) { if (owned) Native.valueDestroy(current); }
	@Override public void close() { dispose(); }
}

