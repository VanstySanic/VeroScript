// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

/** JNI calls these methods through cached IDs in the SDK's own class loader. */
final class CallbackBridge {
	static boolean function(Bindings.NativeFunction callback, long context, long output) throws Exception {
		BorrowScope scope = new BorrowScope();
		CallContext call = new CallContext(context, scope);
		try {
			callback.invoke(call, new Value(output, scope, false));
			return !call.failed();
		}
		catch (VeroScriptExitException error)
		{
			if (call.exited()) return !call.failed();
			throw error;
		}
		finally
		{
			scope.expire();
		}
	}
	static boolean intercept(Bindings.Interceptor callback, long context, long output) throws Exception {
		BorrowScope scope = new BorrowScope();
		try { return callback.invoke(new Interception(context, scope), new Value(output, scope, false)); }
		finally
		{
			scope.expire();
		}
	}
	static void generic(Bindings.GenericFactory callback, long context) throws Exception {
		BorrowScope scope = new BorrowScope();
		try { callback.instantiate(new GenericContext(context, scope)); }
		finally
		{
			scope.expire();
		}
	}
	static void serialize(Bindings.Serializer callback, long context, boolean decode) throws Exception {
		BorrowScope scope = new BorrowScope();
		try {
			if (decode) callback.deserialize(new Deserialization(context, scope));
			else
				callback.serialize(new Serialization(context, scope));
		}
		finally
		{
			scope.expire();
		}
	}
	static void mutation(Bindings.MutationListener callback, long object, String objectType,
			String field, long fieldIndex, int kind, long value, long version) throws Exception {
		BorrowScope scope = new BorrowScope();
		try {
			callback.accept(new Bindings.Mutation(
				object == 0 ? null : new Value(object, scope, false), objectType, field,
				fieldIndex, kind, value == 0 ? null : new Value(value, scope, false), version));
		}
		finally
		{
			scope.expire();
		}
	}
	static void map(Value.MapVisitor callback, long key, long value) throws Exception {
		BorrowScope scope = new BorrowScope();
		try { callback.accept(new Value(key, scope, false), new Value(value, scope, false)); }
		finally
		{
			scope.expire();
		}
	}
	static void set(Value.SetVisitor callback, long value) throws Exception {
		BorrowScope scope = new BorrowScope();
		try { callback.accept(new Value(value, scope, false)); }
		finally
		{
			scope.expire();
		}
	}
	static void reference(Bindings.ReferenceVisitor callback, int kind, long value) throws Exception {
		BorrowScope scope = new BorrowScope();
		try { callback.accept(kind, new Value(value, scope, false)); }
		finally
		{
			scope.expire();
		}
	}
	private CallbackBridge() {}
}

