// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

namespace VeroScript.Interop;

/// <summary>Keeps managed owners alive through calls that use their raw native handles or views.</summary>
internal readonly ref struct NativeLifetime
{
	// Callback-capable calls may synchronously reenter managed code and close a
	// session. Native destruction then leaves its callback data in use until
	// the outermost call returns, including callbacks from deferred teardown.
	[ThreadStatic] private static int _callbackDepth;

	internal NativeLifetime(object? owner, object? argument = null, object? secondArgument = null,
		bool mayInvokeCallbacks = false)
	{
		(_owner, _argument, _secondArgument, _mayInvokeCallbacks) = (owner, argument, secondArgument, mayInvokeCallbacks);
		if (mayInvokeCallbacks)
		{
			++_callbackDepth;
		}
	}

	internal static bool CanReleaseCallbacks => _callbackDepth == 0;

	public void Dispose()
	{
		GC.KeepAlive(_owner);
		GC.KeepAlive(_argument);
		GC.KeepAlive(_secondArgument);
		if (_mayInvokeCallbacks && --_callbackDepth == 0)
		{
			VeroScriptSession.ReleaseDeferredCallbacks();
		}
	}

	private readonly object? _owner;
	private readonly object? _argument;
	private readonly object? _secondArgument;
	private readonly bool _mayInvokeCallbacks;
}
