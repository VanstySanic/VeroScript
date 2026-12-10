// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.Objects;

/**
 * Managed script memory. Byte transfers are copies; Java never retains a lease
 * pointer after its token is released. External direct buffers are rooted natively.
 */
public final class Memory {
	public record Statistics(long ownedBytes, long borrowedBytes, long peakOwnedBytes) {}
	private final long session, context;
	private final BorrowScope scope;
	private final Session owner;

	Memory(long session, long context, BorrowScope scope, Session owner) {
		this.session = session; this.context = context; this.scope = scope; this.owner = owner;
	}
	private long session() {
		if (scope != null) scope.check();
		if (owner != null) owner.handle();
		return session;
	}
	public Statistics statistics() {
		long[] values = Native.memoryStats(session(), context);
		return new Statistics(values[0], values[1], values[2]);
	}
	public Value buffer(long size) { return new Value(Native.memoryBuffer(session(), context, Checks.nonnegative(size, "size"))); }
	public Value emptyView(boolean readOnly) { return new Value(Native.memoryView(session(), context, readOnly)); }
	public long size(Value region) { return Native.memorySize(session(), context, region.handle(), false); }
	public long capacity(Value buffer) { return Native.memorySize(session(), context, buffer.handle(), true); }
	public void resize(Value buffer, long size) { Native.memoryResize(session(), context, buffer.handle(), Checks.nonnegative(size, "size"), false); }
	public void reserve(Value buffer, long capacity) { Native.memoryResize(session(), context, buffer.handle(), Checks.nonnegative(capacity, "capacity"), true); }
	public Value slice(Value region, long offset, long count, boolean readOnly) {
		return new Value(Native.memorySlice(session(), context, region.handle(),
			Checks.nonnegative(offset, "offset"), Checks.nonnegative(count, "count"), readOnly));
	}
	public void copy(Value destination, long destinationOffset, Value source, long sourceOffset, long count) {
		Native.memoryCopy(session(), context, destination.handle(), Checks.nonnegative(destinationOffset, "destinationOffset"),
			source.handle(), Checks.nonnegative(sourceOffset, "sourceOffset"), Checks.nonnegative(count, "count"));
	}
	public void fill(Value region, long offset, long count, int value) {
		if (value < 0 || value > 255) throw new IllegalArgumentException("Fill byte is out of range");
		Native.memoryFill(session(), context, region.handle(), Checks.nonnegative(offset, "offset"), Checks.nonnegative(count, "count"), value);
	}
	public boolean equal(Value left, long leftOffset, Value right, long rightOffset, long count) {
		return Native.memoryEqual(session(), context, left.handle(), Checks.nonnegative(leftOffset, "leftOffset"),
			right.handle(), Checks.nonnegative(rightOffset, "rightOffset"), Checks.nonnegative(count, "count"));
	}
	public Value copyOf(Value region) { return new Value(Native.memoryConvert(session(), context, region.handle(), 0)); }
	public Value fromArray(Value array) { return new Value(Native.memoryConvert(session(), context, array.handle(), 1)); }
	public Value toArray(Value region) { return new Value(Native.memoryConvert(session(), context, region.handle(), 2)); }
	public Value read(Value region, long offset, NativeType type, ByteOrder order) {
		return new Value(Native.memoryRead(session(), context, region.handle(), Checks.nonnegative(offset, "offset"),
			type.kind(), byteOrder(order)));
	}
	public void write(Value region, long offset, NativeType type, ByteOrder order, Value value) {
		Native.memoryWrite(session(), context, region.handle(), Checks.nonnegative(offset, "offset"),
			type.kind(), byteOrder(order), value.handle());
	}
	private static int byteOrder(ByteOrder order) {
		return Objects.requireNonNull(order) == ByteOrder.LITTLE_ENDIAN ? 0 : 1;
	}
	public Value wrap(ByteBuffer buffer, boolean readOnly) {
		Objects.requireNonNull(buffer);
		if (!buffer.isDirect()) throw new IllegalArgumentException("External buffer must be direct");
		if (!readOnly && buffer.isReadOnly()) throw new IllegalArgumentException("Cannot expose a read-only buffer as writable");
		return new Value(Native.memoryWrap(session(), context, buffer.slice(), readOnly));
	}
	public void invalidateExternal(Value region) { Native.memoryInvalidate(session(), context, region.handle()); }
	public byte[] bytes(Value region) { return Native.memoryBytes(session(), context, region.handle()); }
	public void putBytes(Value region, long offset, byte[] bytes) {
		Native.memoryPutBytes(session(), context, region.handle(), Checks.nonnegative(offset, "offset"), Objects.requireNonNull(bytes));
	}
	public long mutationVersion(Value region) { return Native.memoryMutationVersion(session(), context, region.handle()); }
	public long objectIdentity(Value value) { return Native.memoryObjectId(session(), context, value.handle()); }
}

