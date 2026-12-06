// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Runtime.InteropServices;
using System.Runtime.Versioning;
using Microsoft.Win32;

namespace VeroScriptInstaller.Core.Platform;

internal enum WindowsPathValueKind
{
	String,
	ExpandString,
}

internal sealed record WindowsPathValue(string Text, WindowsPathValueKind Kind);
internal sealed record WindowsPathChange(WindowsPathValue? Before, WindowsPathValue After)
{
	internal void Validate()
	{
		if (After is null || !Valid(After) || Before is not null && (!Valid(Before) || Before.Kind != After.Kind)
			|| Before == After)
			throw new InvalidDataException("Invalid user PATH transaction.");
	}

	private static bool Valid(WindowsPathValue value) =>
		value.Text is not null && value.Text.Length <= 32_767 && !value.Text.Contains('\0')
		&& value.Kind is WindowsPathValueKind.String or WindowsPathValueKind.ExpandString;
}

[SupportedOSPlatform("windows")]
internal sealed partial class WindowsPathIntegration : IPathIntegration
{
	private readonly Func<bool, RegistryKey?> _openEnvironment;
	private readonly bool _notify;
	internal string LockPath { get; }

	internal WindowsPathIntegration() : this(
		writable => writable ? Registry.CurrentUser.CreateSubKey("Environment") : Registry.CurrentUser.OpenSubKey("Environment"),
		Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
			"VeroScript", "Installer", "Locks", "user-path.lock"), notify: true)
	{
	}

	internal WindowsPathIntegration(Func<bool, RegistryKey?> openEnvironment, string lockPath, bool notify = false)
	{
		_openEnvironment = openEnvironment;
		LockPath = lockPath;
		_notify = notify;
	}

	public Task<bool> ContainsUserPathAsync(string directory, CancellationToken cancellationToken = default)
	{
		cancellationToken.ThrowIfCancellationRequested();
		return Task.FromResult(Contains(Read(), AbsoluteEntry(directory)));
	}

	public Task<PathMutation> AddToUserPathAsync(string directory, CancellationToken cancellationToken = default)
	{
		cancellationToken.ThrowIfCancellationRequested();
		var change = Prepare(directory, null, out _);
		if (change is not null) Apply(change);
		return Task.FromResult(new PathMutation { Entry = AbsoluteEntry(directory), Changed = change is not null });
	}

	public Task UndoAsync(PathMutation mutation, CancellationToken cancellationToken = default) =>
		mutation.Changed ? RemoveFromUserPathAsync(mutation.Entry, cancellationToken) : Task.CompletedTask;

	public Task RemoveFromUserPathAsync(string directory, CancellationToken cancellationToken = default)
	{
		cancellationToken.ThrowIfCancellationRequested();
		var change = Prepare(null, directory, out _);
		if (change is not null) Apply(change);
		return Task.CompletedTask;
	}

	internal WindowsPathChange? Prepare(string? newEntry, string? previousOwnedEntry, out string? ownedNewEntry)
	{
		var before = Read();
		var current = before?.Text;
		newEntry = newEntry is null ? null : AbsoluteEntry(newEntry);
		previousOwnedEntry = previousOwnedEntry is null ? null : AbsoluteEntry(previousOwnedEntry);
		var keep = newEntry is not null && previousOwnedEntry is not null
			&& newEntry.Equals(previousOwnedEntry, StringComparison.OrdinalIgnoreCase);
		var add = newEntry is not null && !Contains(before, newEntry);
		ownedNewEntry = add ? newEntry
			: keep && PathList.RemoveOwnedWindowsEntry(current, previousOwnedEntry!) != current ? previousOwnedEntry : null;
		var updated = previousOwnedEntry is not null && !keep
			? PathList.RemoveOwnedWindowsEntry(current, previousOwnedEntry) : current;
		if (add)
			updated = PathList.Append(updated, newEntry!, expandVariables: before?.Kind == WindowsPathValueKind.ExpandString);
		if (updated == current) return null;
		if (updated!.Length > 32_767)
			throw new InvalidOperationException("The user PATH would exceed the Windows environment-variable limit.");
		return new(before, new(updated, before?.Kind ?? WindowsPathValueKind.String));
	}

	internal void Apply(WindowsPathChange change)
	{
		change.Validate();
		if (Read() != change.Before)
			throw new IOException("The user PATH changed before the installer could update it.")
				.WithInstallerError(InstallerError.DestinationConflict);
		Write(change.After);
	}

	internal void Undo(WindowsPathChange change)
	{
		change.Validate();
		// Only restore the exact value and type this transaction wrote.
		if (MatchesWrittenValue(change)) Write(change.Before);
	}

	internal bool MatchesWrittenValue(WindowsPathChange change) => Read() == change.After;

	private WindowsPathValue? Read()
	{
		using var key = _openEnvironment(false);
		var raw = key?.GetValue("Path", null, RegistryValueOptions.DoNotExpandEnvironmentNames);
		if (raw is null) return null;
		var kind = key!.GetValueKind("Path");
		if (raw is not string text || kind is not (RegistryValueKind.String or RegistryValueKind.ExpandString))
			throw new InvalidDataException("The user PATH registry value is not a string.");
		return new(text, kind == RegistryValueKind.ExpandString ? WindowsPathValueKind.ExpandString : WindowsPathValueKind.String);
	}

	private void Write(WindowsPathValue? value)
	{
		using var key = _openEnvironment(true) ?? throw new IOException("The user environment key is unavailable.");
		if (value is null)
			key.DeleteValue("Path", throwOnMissingValue: false);
		else
			key.SetValue("Path", value.Text,
				value.Kind == WindowsPathValueKind.ExpandString ? RegistryValueKind.ExpandString : RegistryValueKind.String);
		key.Flush();
		if (_notify) BroadcastEnvironmentChange();
	}

	private static bool Contains(WindowsPathValue? value, string directory) =>
		PathList.Contains(value?.Text, directory, expandVariables: value?.Kind == WindowsPathValueKind.ExpandString);

	private static string AbsoluteEntry(string directory) =>
		Path.GetFullPath(directory).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);

	private static void BroadcastEnvironmentChange()
	{
		if (!OperatingSystem.IsWindows())
		{
			return;
		}
		_ = SendMessageTimeout(
			new IntPtr(0xffff), 0x001A, UIntPtr.Zero, "Environment",
			0x0002, 5000, out _);
	}

	[LibraryImport("user32.dll", EntryPoint = "SendMessageTimeoutW", StringMarshalling = StringMarshalling.Utf16)]
	private static partial IntPtr SendMessageTimeout(
		IntPtr windowHandle,
		uint message,
		UIntPtr wParam,
		string lParam,
		uint flags,
		uint timeout,
		out UIntPtr result);
}
