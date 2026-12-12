// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Collections.Concurrent;
using System.Security.Cryptography;
using System.Text;

namespace VeroScriptInstaller.Core.Platform;

internal sealed class UnixPathChange
{
	public string TargetProfilePath { get; set; } = string.Empty;
	public string? AddEntry { get; set; }
	public string? RemoveEntry { get; set; }
	public bool AddEntryExistedBefore { get; set; }
	public bool RemoveEntryExistedBefore { get; set; }
	public bool ProfileExistedBefore { get; set; }
	public string? ExpectedBeforeSha256 { get; set; }
	public bool Applied { get; set; }
	public string? AppliedSha256 { get; set; }

	internal void Validate()
	{
		if (string.IsNullOrWhiteSpace(TargetProfilePath)
			|| !Path.IsPathFullyQualified(TargetProfilePath)
			|| TargetProfilePath.Contains('\0'))
		{
			throw new InvalidDataException("Invalid Unix shell profile PATH transaction: missing target profile path.");
		}
		if (AddEntry is null && RemoveEntry is null)
		{
			throw new InvalidDataException("Invalid Unix shell profile PATH transaction: no PATH change recorded.");
		}
		if ((AddEntry is not null && (string.IsNullOrWhiteSpace(AddEntry) || AddEntry.Any(c => c is '\r' or '\n' or '\0')))
			|| (RemoveEntry is not null && (string.IsNullOrWhiteSpace(RemoveEntry) || RemoveEntry.Any(c => c is '\r' or '\n' or '\0'))))
		{
			throw new InvalidDataException("Invalid Unix shell profile PATH transaction: invalid PATH entry.");
		}
	}
}

internal sealed record UnixPathPlan(
	UnixPathChange? Change,
	string? OwnedEntry,
	string TargetProfilePath);

internal sealed class UnixShellPathIntegration : IPathIntegration
{
	private const long MaximumProfileBytes = 16L * 1024 * 1024;
	private const string StartMarker = "# >>> VeroScript PATH >>>";
	private const string EndMarker = "# <<< VeroScript PATH <<<";
	private static readonly ConcurrentDictionary<string, SemaphoreSlim> InProcessLocks = new(
		OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal);
	private readonly string? _profilePathOverride;
	private readonly Func<string?>? _shellResolver;
	private readonly Func<string>? _homeResolver;

	internal UnixShellPathIntegration(
		string? profilePathOverride = null,
		Func<string?>? shellResolver = null,
		Func<string>? homeResolver = null)
	{
		_profilePathOverride = profilePathOverride;
		_shellResolver = shellResolver;
		_homeResolver = homeResolver;
	}

	internal string ResolveRealProfilePath(string? explicitProfilePath = null)
	{
		var candidate = explicitProfilePath is not null
			? Path.GetFullPath(explicitProfilePath)
			: ResolveProfilePath();
		return ResolveRealPath(candidate);
	}

	internal string GetProfileLockPath(string? explicitProfilePath = null)
	{
		var realProfile = ResolveRealProfilePath(explicitProfilePath);
		var directory = Path.GetDirectoryName(realProfile)
			?? throw new InvalidOperationException($"Shell profile path has no parent directory: {realProfile}");
		return Path.Combine(directory, $".{Path.GetFileName(realProfile)}.veroscript.lock");
	}

	public async Task<bool> ContainsUserPathAsync(
		string directory,
		CancellationToken cancellationToken = default)
	{
		var fullPath = NormalizePathEntry(directory);
		var realProfile = ResolveRealProfilePath();
		await using var _ = await AcquireProfileLockAsync(realProfile, cancellationToken);
		return await ContainsInProfileUnlockedAsync(realProfile, fullPath, cancellationToken);
	}

	public async Task<PathMutation> AddToUserPathAsync(string directory, CancellationToken cancellationToken = default)
	{
		var fullPath = NormalizePathEntry(directory);
		var realProfile = ResolveRealProfilePath();
		await using var _ = await AcquireProfileLockAsync(realProfile, cancellationToken);
		var plan = await PrepareChangeUnlockedAsync(fullPath, null, realProfile, cancellationToken);
		if (plan.Change is null)
		{
			return new PathMutation { Entry = fullPath, Changed = false, StoragePath = realProfile };
		}
		await ApplyChangeUnlockedAsync(plan.Change, cancellationToken);
		return new PathMutation
		{
			Entry = fullPath,
			Changed = true,
			StoragePath = realProfile,
		};
	}

	public async Task UndoAsync(PathMutation mutation, CancellationToken cancellationToken = default)
	{
		if (!mutation.Changed || mutation.StoragePath is null)
		{
			return;
		}
		var realProfile = ResolveRealProfilePath(mutation.StoragePath);
		await using var _ = await AcquireProfileLockAsync(realProfile, cancellationToken);
		var change = new UnixPathChange
		{
			TargetProfilePath = realProfile,
			AddEntry = NormalizePathEntry(mutation.Entry),
			AddEntryExistedBefore = false,
			Applied = true,
		};
		await UndoChangeUnlockedAsync(change, cancellationToken);
	}

	public async Task RemoveFromUserPathAsync(string directory, CancellationToken cancellationToken = default)
	{
		var fullPath = NormalizePathEntry(directory);
		var realProfile = ResolveRealProfilePath();
		await using var _ = await AcquireProfileLockAsync(realProfile, cancellationToken);
		var plan = await PrepareChangeUnlockedAsync(null, fullPath, realProfile, cancellationToken);
		if (plan.Change is not null)
		{
			await ApplyChangeUnlockedAsync(plan.Change, cancellationToken);
		}
	}

	internal Task<UnixPathPlan> PrepareChangeUnlockedAsync(
		string? newEntry,
		string? previousOwnedEntry,
		string? targetProfileOverride,
		CancellationToken cancellationToken = default)
	{
		var realProfile = ResolveRealProfilePath(targetProfileOverride);
		return PrepareForResolvedProfileUnlockedAsync(newEntry, previousOwnedEntry, realProfile, cancellationToken);
	}

	internal async Task<UnixPathPlan> PrepareForResolvedProfileUnlockedAsync(
		string? newEntry,
		string? previousOwnedEntry,
		string realProfile,
		CancellationToken cancellationToken)
	{
		var normalizedNew = newEntry is null ? null : NormalizePathEntry(newEntry);
		var normalizedPrev = previousOwnedEntry is null ? null : NormalizePathEntry(previousOwnedEntry);
		var existed = File.Exists(realProfile);
		var before = existed ? await ReadProfileAsync(realProfile, cancellationToken) : string.Empty;
		var beforeSha = existed ? Sha256Hex(before) : null;
		_ = ReplaceManagedBlock(before, string.Empty, out var existingBlock);
		var existingLines = existingBlock is null ? [] : ParseManagedBlock(existingBlock);

		var newLine = normalizedNew is null ? null : BuildPathLine(normalizedNew);
		var prevLine = normalizedPrev is null ? null : BuildPathLine(normalizedPrev);
		var keepSame = normalizedNew is not null && normalizedPrev is not null
			&& string.Equals(newLine, prevLine, StringComparison.Ordinal);

		var newAlreadyPresent = newLine is not null && existingLines.Contains(newLine, StringComparer.Ordinal);
		var prevAlreadyPresent = prevLine is not null && existingLines.Contains(prevLine, StringComparer.Ordinal);

		var needAdd = normalizedNew is not null && !newAlreadyPresent;
		var needRemove = normalizedPrev is not null && !keepSame && prevAlreadyPresent;

		string? ownedNewEntry = normalizedNew is null
			? null
			: (needAdd || (keepSame && prevAlreadyPresent) ? normalizedNew : null);

		if (!needAdd && !needRemove)
		{
			return new UnixPathPlan(null, ownedNewEntry, realProfile);
		}

		var change = new UnixPathChange
		{
			TargetProfilePath = realProfile,
			AddEntry = needAdd ? normalizedNew : null,
			RemoveEntry = needRemove ? normalizedPrev : null,
			AddEntryExistedBefore = newAlreadyPresent,
			RemoveEntryExistedBefore = prevAlreadyPresent,
			ProfileExistedBefore = existed,
			ExpectedBeforeSha256 = beforeSha,
			Applied = false,
		};
		return new UnixPathPlan(change, ownedNewEntry, realProfile);
	}

	internal async Task<string> ApplyChangeUnlockedAsync(
		UnixPathChange change,
		CancellationToken cancellationToken = default)
	{
		change.Validate();
		var realProfile = ResolveRealPath(change.TargetProfilePath);
		var currentExisted = File.Exists(realProfile);
		var currentContent = currentExisted
			? await ReadProfileAsync(realProfile, cancellationToken)
			: string.Empty;

		// Re-parse the live file before committing so any external user edits
		// outside the managed block (or other installer entries inside it) are
		// merged cleanly, and any corrupted managed block fails explicitly.
		_ = ReplaceManagedBlock(currentContent, string.Empty, out var existingBlock);
		var lines = existingBlock is null ? [] : ParseManagedBlock(existingBlock);

		if (change.RemoveEntry is not null)
		{
			lines.Remove(BuildPathLine(change.RemoveEntry));
		}
		if (change.AddEntry is not null)
		{
			var addLine = BuildPathLine(change.AddEntry);
			if (!lines.Contains(addLine, StringComparer.Ordinal))
			{
				lines.Add(addLine);
			}
		}

		var replacement = lines.Count == 0 ? string.Empty : BuildBlock(lines);
		var updated = ReplaceManagedBlock(currentContent, replacement, out _);
		Directory.CreateDirectory(Path.GetDirectoryName(realProfile)!);
		await WriteAtomicallyAsync(realProfile, updated, cancellationToken);
		return Sha256Hex(updated);
	}

	internal async Task UndoChangeUnlockedAsync(
		UnixPathChange change,
		CancellationToken cancellationToken = default)
	{
		change.Validate();
		var realProfile = ResolveRealPath(change.TargetProfilePath);
		var exists = File.Exists(realProfile);
		if (!exists && (change.RemoveEntry is null || !change.RemoveEntryExistedBefore))
		{
			return;
		}
		var currentContent = exists
			? await ReadProfileAsync(realProfile, cancellationToken)
			: string.Empty;
		_ = ReplaceManagedBlock(currentContent, string.Empty, out var existingBlock);
		var lines = existingBlock is null ? [] : ParseManagedBlock(existingBlock);
		var modified = false;

		if (change.AddEntry is not null && !change.AddEntryExistedBefore)
		{
			if (lines.Remove(BuildPathLine(change.AddEntry)))
			{
				modified = true;
			}
		}
		if (change.RemoveEntry is not null && change.RemoveEntryExistedBefore)
		{
			var restoreLine = BuildPathLine(change.RemoveEntry);
			if (!lines.Contains(restoreLine, StringComparer.Ordinal))
			{
				lines.Add(restoreLine);
				modified = true;
			}
		}

		if (!modified)
		{
			return;
		}
		var replacement = lines.Count == 0 ? string.Empty : BuildBlock(lines);
		var updated = ReplaceManagedBlock(currentContent, replacement, out _);
		Directory.CreateDirectory(Path.GetDirectoryName(realProfile)!);
		await WriteAtomicallyAsync(realProfile, updated, cancellationToken);
	}

	private static async Task<bool> ContainsInProfileUnlockedAsync(
		string realProfile,
		string normalizedEntry,
		CancellationToken cancellationToken)
	{
		if (!File.Exists(realProfile))
		{
			return false;
		}
		var content = await ReadProfileAsync(realProfile, cancellationToken);
		_ = ReplaceManagedBlock(content, string.Empty, out var existingBlock);
		return existingBlock is not null
			&& ParseManagedBlock(existingBlock).Contains(BuildPathLine(normalizedEntry), StringComparer.Ordinal);
	}

	private static async Task<IAsyncDisposable> AcquireProfileLockAsync(
		string realProfile,
		CancellationToken cancellationToken)
	{
		var directory = Path.GetDirectoryName(realProfile)
			?? throw new InvalidOperationException($"Shell profile path has no parent directory: {realProfile}");
		Directory.CreateDirectory(directory);
		var lockPath = Path.Combine(directory, $".{Path.GetFileName(realProfile)}.veroscript.lock");
		var gate = InProcessLocks.GetOrAdd(lockPath, static _ => new SemaphoreSlim(1, 1));
		await gate.WaitAsync(cancellationToken);
		FileStream? stream = null;
		try
		{
			const int maxAttempts = 200;
			for (var attempt = 0; attempt < maxAttempts; ++attempt)
			{
				cancellationToken.ThrowIfCancellationRequested();
				try
				{
					stream = new FileStream(lockPath, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
					return new ProfileLockLease(gate, stream);
				}
				catch (IOException) when (attempt + 1 < maxAttempts)
				{
					await Task.Delay(15, cancellationToken);
				}
			}
			throw new InvalidOperationException("Another installer process is already updating the shell profile.")
				.WithInstallerError(InstallerError.Busy);
		}
		catch
		{
			stream?.Dispose();
			gate.Release();
			throw;
		}
	}

	private sealed class ProfileLockLease(SemaphoreSlim gate, FileStream stream) : IAsyncDisposable
	{
		public ValueTask DisposeAsync()
		{
			stream.Dispose();
			gate.Release();
			return ValueTask.CompletedTask;
		}
	}

	private static string NormalizePathEntry(string directory)
	{
		var fullPath = Path.GetFullPath(directory).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
		if (fullPath.Any(character => character is '\r' or '\n' or '\0'))
		{
			throw new InvalidOperationException("A PATH entry cannot contain a line break or NUL.");
		}
		return fullPath;
	}

	private string ResolveProfilePath()
	{
		if (_profilePathOverride is not null)
		{
			return Path.GetFullPath(_profilePathOverride);
		}
		return ResolveDefaultProfilePath();
	}

	private string ResolveDefaultProfilePath()
	{
		var home = _homeResolver is not null
			? _homeResolver()
			: Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
		if (string.IsNullOrWhiteSpace(home))
		{
			throw new InvalidOperationException("The current user's home directory is unavailable.");
		}
		var shell = _shellResolver is not null
			? (_shellResolver() ?? string.Empty)
			: (Environment.GetEnvironmentVariable("SHELL") ?? string.Empty);
		var shellName = Path.GetFileName(shell);
		if (shellName.Equals("zsh", StringComparison.Ordinal))
		{
			return Path.Combine(home, ".zprofile");
		}
		if (shellName.Equals("bash", StringComparison.Ordinal))
		{
			return Path.Combine(home, OperatingSystem.IsMacOS() ? ".bash_profile" : ".bashrc");
		}
		return Path.Combine(home, ".profile");
	}

	internal static string ResolveRealPath(string path)
	{
		var fullPath = Path.GetFullPath(path);
		var pendingSegments = new Stack<string>();
		var current = fullPath;

		while (!Path.Exists(current))
		{
			var fileInfo = new FileInfo(current);
			if (fileInfo.LinkTarget is not null)
			{
				// Broken symlink: do not silently fall back to the symlink path.
				throw new IOException($"Cannot resolve shell profile symbolic link: {current}");
			}
			var parent = Path.GetDirectoryName(current);
			if (string.IsNullOrEmpty(parent) || string.Equals(parent, current, StringComparison.Ordinal))
			{
				break;
			}
			pendingSegments.Push(Path.GetFileName(current));
			current = parent;
		}

		// Resolve symlinks from root down on the existing prefix.
		var resolved = ResolveExistingPrefixSymlinks(current);
		while (pendingSegments.Count > 0)
		{
			resolved = Path.Combine(resolved, pendingSegments.Pop());
		}
		return Path.GetFullPath(resolved);
	}

	private static string ResolveExistingPrefixSymlinks(string existingPath, int depth = 0)
	{
		const int maxSymlinkDepth = 40;
		if (depth > maxSymlinkDepth)
		{
			throw new IOException($"Symbolic link loop detected while resolving shell profile path: {existingPath}");
		}
		var full = Path.GetFullPath(existingPath);
		var root = Path.GetPathRoot(full);
		if (string.IsNullOrEmpty(root))
		{
			return full;
		}
		var relative = Path.GetRelativePath(root, full);
		if (relative == ".")
		{
			return root;
		}
		var parts = relative.Split([Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar],
			StringSplitOptions.RemoveEmptyEntries);
		var current = root;
		foreach (var part in parts)
		{
			current = Path.Combine(current, part);
			FileSystemInfo info = Directory.Exists(current)
				? new DirectoryInfo(current)
				: new FileInfo(current);
			if (info.LinkTarget is not null)
			{
				var target = info.ResolveLinkTarget(returnFinalTarget: true)
					?? throw new IOException($"Cannot resolve shell profile symbolic link: {current}");
				current = ResolveExistingPrefixSymlinks(target.FullName, depth + 1);
			}
		}
		return Path.GetFullPath(current);
	}

	private static string Sha256Hex(string content) =>
		Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(content)));

	private static string BuildBlock(IReadOnlyList<string> pathLines) =>
		StartMarker + Environment.NewLine
		+ string.Join(Environment.NewLine, pathLines) + Environment.NewLine
		+ EndMarker;

	private static string BuildPathLine(string directory) =>
		$"export PATH={ShellQuote(NormalizePathEntry(directory))}:\"$PATH\"";

	private static string ShellQuote(string value) => "'" + value.Replace("'", "'\"'\"'", StringComparison.Ordinal) + "'";

	private static string ReplaceManagedBlock(string content, string replacement, out string? existingBlock)
	{
		var start = content.IndexOf(StartMarker, StringComparison.Ordinal);
		if (start < 0)
		{
			existingBlock = null;
			if (replacement.Length == 0)
			{
				return content;
			}
			var separator = content.Length == 0 || content.EndsWith('\n') ? string.Empty : Environment.NewLine;
			return content + separator + replacement + Environment.NewLine;
		}
		var end = content.IndexOf(EndMarker, start, StringComparison.Ordinal);
		if (end < 0)
		{
			throw new InvalidDataException("The shell profile contains an incomplete VeroScript PATH block.");
		}
		end += EndMarker.Length;
		existingBlock = content[start..end];
		if (content.IndexOf(StartMarker, end, StringComparison.Ordinal) >= 0
			|| content.IndexOf(EndMarker, end, StringComparison.Ordinal) >= 0)
		{
			throw new InvalidDataException("The shell profile contains multiple VeroScript PATH blocks.");
		}
		if (content.IndexOf(EndMarker, 0, start, StringComparison.Ordinal) >= 0)
		{
			throw new InvalidDataException("The shell profile contains an unmatched VeroScript PATH marker.");
		}
		return content[..start] + replacement + content[end..];
	}

	private static List<string> ParseManagedBlock(string block)
	{
		var lines = block.Replace("\r\n", "\n", StringComparison.Ordinal).Split('\n').ToList();
		if (lines.Count < 2 || lines[0] != StartMarker || lines[^1] != EndMarker)
		{
			throw new InvalidDataException("The shell profile contains an invalid VeroScript PATH block.");
		}
		lines.RemoveAt(lines.Count - 1);
		lines.RemoveAt(0);
		if (lines.Any(line => !line.StartsWith("export PATH=", StringComparison.Ordinal)
			|| !line.EndsWith(":\"$PATH\"", StringComparison.Ordinal))
			|| lines.Distinct(StringComparer.Ordinal).Count() != lines.Count)
		{
			throw new InvalidDataException("The shell profile contains an invalid VeroScript PATH entry.");
		}
		return lines;
	}

	private static async Task<string> ReadProfileAsync(string path, CancellationToken cancellationToken)
	{
		var info = new FileInfo(path);
		if (info.Length > MaximumProfileBytes)
		{
			throw new InvalidDataException("The shell profile is too large to update safely.");
		}
		return await File.ReadAllTextAsync(path, cancellationToken);
	}

	private static async Task WriteAtomicallyAsync(string path, string content, CancellationToken cancellationToken)
	{
		var realPath = ResolveRealPath(path);
		var directory = Path.GetDirectoryName(realPath)!;
		Directory.CreateDirectory(directory);
		var temporary = Path.Combine(directory, $".{Path.GetFileName(realPath)}.veroscript-{Guid.NewGuid():N}.tmp");
		try
		{
			await File.WriteAllTextAsync(temporary, content, new UTF8Encoding(false), cancellationToken);
			if (!OperatingSystem.IsWindows() && File.Exists(realPath))
			{
				File.SetUnixFileMode(temporary, File.GetUnixFileMode(realPath));
			}
			File.Move(temporary, realPath, overwrite: true);
		}
		finally
		{
			if (File.Exists(temporary))
			{
				File.Delete(temporary);
			}
		}
	}
}
