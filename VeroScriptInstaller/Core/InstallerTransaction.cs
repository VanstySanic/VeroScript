// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Microsoft.Win32.SafeHandles;
using VeroScriptInstaller.Core.Platform;

namespace VeroScriptInstaller.Core;

internal sealed record InstallerTransactionComponent(
	string Destination,
	string OriginalDestination,
	string StagePath,
	string BackupPath,
	bool OriginalExisted,
	bool RemoveDestinationIfEmpty = false);

internal sealed partial class InstallerTransaction : IAsyncDisposable
{
	private const int StageOwnershipVersion = 2;
	private const string PreparedState = "prepared";
	private const string CommittedState = "committed";
	private const string RolledBackState = "rolledback";
	private readonly FileStream[] _lockStreams;
	private readonly string[] _journalPaths;
	private bool _disposed;

	private InstallerTransaction(
		TransactionJournal journal,
		FileStream[] lockStreams,
		string[] journalPaths)
	{
		Journal = journal;
		_lockStreams = lockStreams;
		_journalPaths = journalPaths;
	}

	private TransactionJournal Journal { get; }

	internal static async Task<InstallerTransaction> BeginAsync(
		string transactionId,
		string operation,
		IReadOnlyList<InstallerTransactionComponent> components,
		CancellationToken cancellationToken, Func<Task>? validateUnderLock = null, IPathIntegration? pathIntegration = null,
		string? unixProfileHint = null)
	{
		if (!Guid.TryParseExact(transactionId, "N", out _)
			|| operation is not ("install" or "uninstall")
			|| components.Count == 0)
		{
			throw new ArgumentException("Invalid installer transaction metadata.");
		}
		var entries = components.Select(component => new TransactionEntry
		{
			Destination = Path.GetFullPath(component.Destination),
			OriginalDestination = Path.GetFullPath(component.OriginalDestination),
			StagePath = Path.GetFullPath(component.StagePath),
			BackupPath = Path.GetFullPath(component.BackupPath),
			OriginalExisted = component.OriginalExisted,
			RemoveDestinationIfEmpty = component.RemoveDestinationIfEmpty,
		}).ToList();
		var journal = new TransactionJournal
		{
			SchemaVersion = InstallerConstants.TransactionJournalSchemaVersion,
			TransactionId = transactionId,
			Operation = operation,
			State = PreparedState,
			StageOwnershipVersion = StageOwnershipVersion,
			Entries = entries,
		};
		Validate(journal);
		var journalPaths = GetJournalPaths(journal);
		var lockPaths = GetLockPaths(journal, pathIntegration, unixProfileHint);
		var lockStreams = AcquireLocks(lockPaths);
		try
		{
			var roots = entries.SelectMany(entry => new[] { entry.Destination, entry.OriginalDestination })
				.Distinct(TransactionPathComparer);
			foreach (var root in roots)
			{
				if (await FindRecoveryAsync(root, cancellationToken) is not null)
					throw RecoveryRequiredException();
			}
			if (validateUnderLock is not null) await validateUnderLock();
		}
		catch
		{
			foreach (var stream in lockStreams) await stream.DisposeAsync();
			throw;
		}
		var transaction = new InstallerTransaction(journal, lockStreams, journalPaths);
		try
		{
			await transaction.SaveAsync(cancellationToken);
			return transaction;
		}
		catch
		{
			foreach (var journalPath in journalPaths)
			{
				await FileSystemRetry.TryDeleteFileAsync(journalPath);
			}
			await transaction.DisposeAsync();
			throw;
		}
	}

	internal async Task RecordAddedPathIntentAsync(string path, CancellationToken cancellationToken)
	{
		Journal.AddedPathEntry = Path.GetFullPath(path);
		await SaveAsync(cancellationToken);
	}

	internal async Task RecordRemovedPathIntentAsync(string path, CancellationToken cancellationToken)
	{
		Journal.RemovedPathEntry = Path.GetFullPath(path);
		await SaveAsync(cancellationToken);
	}

	internal async Task RecordFileAssociationsIntentAsync(FileAssociationChange change, CancellationToken cancellationToken)
	{
		FileAssociationRegistration.ValidateChange(change);
		Journal.FileAssociations = change;
		await SaveAsync(cancellationToken);
	}

	internal async Task ApplyUnixPathAsync(
		UnixShellPathIntegration integration,
		UnixPathChange change,
		CancellationToken cancellationToken)
	{
		change.Validate();
		Journal.UnixPath = change;
		await SaveAsync(cancellationToken);
		cancellationToken.ThrowIfCancellationRequested();
		var appliedSha = await integration.ApplyChangeUnlockedAsync(change, cancellationToken);
		change.Applied = true;
		change.AppliedSha256 = appliedSha;
		await SaveAsync(CancellationToken.None);
	}

	internal async Task ApplyWindowsPathAsync(WindowsPathIntegration integration, WindowsPathChange change,
		CancellationToken cancellationToken)
	{
		if (!OperatingSystem.IsWindows()) throw new PlatformNotSupportedException();
		change.Validate();
		Journal.WindowsPath = change;
		await SaveAsync(cancellationToken);
		cancellationToken.ThrowIfCancellationRequested();
		integration.Apply(change);
		// Without this receipt, even an exact match can be a later user edit.
		Journal.WindowsPathApplied = true;
		await SaveAsync(CancellationToken.None);
	}

	internal async Task RecordInstalledApplicationIntentAsync(InstalledApplicationChange change, CancellationToken cancellationToken)
	{
		InstalledApplications.Validate(change);
		Journal.InstalledApplication = change;
		await SaveAsync(cancellationToken);
	}

	internal void CreateStage(string stage, CancellationToken cancellationToken)
	{
		stage = GetStageEntry(stage).StagePath;
		cancellationToken.ThrowIfCancellationRequested();
		PathSafety.EnsureUnlinkedAncestors(stage);
		CreateNewStageDirectory(stage);

		// After allocation, complete the short marker write even if cancellation
		// was requested so a normal cancellation can prove cleanup ownership.
		var marker = OwnershipMarker(stage, Journal.TransactionId);
		PathSafety.EnsureUnlinkedAncestors(marker);
		using var file = new FileStream(marker, FileMode.CreateNew, FileAccess.Write, FileShare.None,
			4096, FileOptions.WriteThrough);
		file.Write(Encoding.ASCII.GetBytes(Journal.TransactionId));
		file.Flush(flushToDisk: true);
	}

	internal async Task SealStageAsync(string stage, CancellationToken cancellationToken)
	{
		var entry = GetStageEntry(stage);
		await RequireStageOwnershipAsync(entry.StagePath, Journal.TransactionId);
		entry.StageTreeSha256 = await HashStageTreeAsync(entry.StagePath, Journal.TransactionId, cancellationToken);
		await SaveAsync(cancellationToken);
	}

	internal async Task RecordBackupOwnershipAsync(string stage, IEnumerable<string> ownedFiles, CancellationToken cancellationToken)
	{
		var entry = GetStageEntry(stage);
		var record = Path.Combine(entry.OriginalDestination, InstallerConstants.InstallRecordFileName);
		PathSafety.EnsureUnlinkedAncestors(record);
		await using var stream = File.OpenRead(record);
		entry.Backup = new(Convert.ToHexString(await SHA256.HashDataAsync(stream, cancellationToken)),
			ownedFiles.Order(StringComparer.Ordinal).ToArray());
		await SaveAsync(cancellationToken);
	}

	private TransactionEntry GetStageEntry(string stage) =>
		Journal.Entries.SingleOrDefault(entry => PathsEqual(entry.StagePath, stage))
			?? throw new InvalidOperationException("The stage is not part of this installer transaction.");

	private static void CreateNewStageDirectory(string stage)
	{
		// Directory.CreateDirectory accepts a directory that already exists.
		// The transaction must acquire this exact name exclusively.
		const int defaultUnixMode = 0x1ff; // 0777, restricted by the process umask.
		var created = OperatingSystem.IsWindows()
			? CreateDirectoryWindows(WindowsDirectoryPath(stage), IntPtr.Zero)
			: OperatingSystem.IsMacOS() ? CreateDirectoryMacOS(stage, defaultUnixMode) == 0
				: CreateDirectoryUnix(stage, defaultUnixMode) == 0;
		if (created) return;

		var error = Marshal.GetLastPInvokeError();
		if (Path.Exists(stage)) throw StageOwnershipUncertain(stage);
		throw new IOException($"Could not create installer staging directory '{stage}'.", new Win32Exception(error));
	}

	private static string WindowsDirectoryPath(string path)
	{
		// CreateDirectoryW needs an extended path for long directory names
		// when the host process has not enabled long paths.
		if (path.Length < 248 || path.StartsWith(@"\\?\", StringComparison.Ordinal)
			|| path.StartsWith(@"\\.\", StringComparison.Ordinal))
			return path;
		return path.StartsWith(@"\\", StringComparison.Ordinal) ? @"\\?\UNC\" + path[2..] : @"\\?\" + path;
	}

	[LibraryImport("kernel32.dll", EntryPoint = "CreateDirectoryW", StringMarshalling = StringMarshalling.Utf16, SetLastError = true)]
	[return: MarshalAs(UnmanagedType.Bool)]
	private static partial bool CreateDirectoryWindows(string path, IntPtr securityAttributes);

	[LibraryImport("/usr/lib/libSystem.B.dylib", EntryPoint = "mkdir", StringMarshalling = StringMarshalling.Utf8, SetLastError = true)]
	private static partial int CreateDirectoryMacOS(string path, ushort mode);

	[LibraryImport("libc", EntryPoint = "mkdir", StringMarshalling = StringMarshalling.Utf8, SetLastError = true)]
	private static partial int CreateDirectoryUnix(string path, uint mode);

	private static string OwnershipMarker(string directory, string transactionId) =>
		Path.Combine(directory, $".veroscript-stage-owner-{transactionId}");

	private static async Task<bool> OwnsLiveDirectoryAsync(string destination, string transactionId)
	{
		var marker = OwnershipMarker(destination, transactionId);
		PathSafety.EnsureUnlinkedAncestors(marker);
		if (!File.Exists(marker) || new FileInfo(marker).Length != transactionId.Length) return false;
		return await File.ReadAllTextAsync(marker) == transactionId;
	}

	private static async Task<string> HashStageTreeAsync(string root, string transactionId, CancellationToken cancellationToken)
	{
		using var digest = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
		var marker = OwnershipMarker(root, transactionId);
		var pending = new Stack<DirectoryInfo>();
		pending.Push(new DirectoryInfo(root));
		while (pending.TryPop(out var directory))
		{
			PathSafety.EnsureNotLink(directory);
			foreach (var item in directory.EnumerateFileSystemInfos().OrderBy(item => item.Name, StringComparer.Ordinal))
			{
				cancellationToken.ThrowIfCancellationRequested();
				PathSafety.EnsureNotLink(item);
				if (PathsEqual(item.FullName, marker)) continue;
				var isDirectory = item is DirectoryInfo;
				var relative = Path.GetRelativePath(root, item.FullName);
				// Paths cannot contain NUL. File digests have a fixed length.
				digest.AppendData(Encoding.UTF8.GetBytes((isDirectory ? "d" : "f") + relative + "\0"));
				if (item is DirectoryInfo child)
				{
					pending.Push(child);
				}
				else
				{
					// An empty entry needs no stream, including an unexpected Unix FIFO.
					if (item is FileInfo file && file.Length == 0)
					{
						digest.AppendData(SHA256.HashData(ReadOnlySpan<byte>.Empty));
						continue;
					}
					await using var content = File.OpenRead(item.FullName);
					digest.AppendData(await SHA256.HashDataAsync(content, cancellationToken));
				}
			}
		}
		return Convert.ToHexString(digest.GetHashAndReset());
	}

	private static async Task VerifyStageTreeAsync(TransactionEntry entry, string path, string transactionId)
	{
		try
		{
			if (await OwnsLiveDirectoryAsync(path, transactionId)
				&& await HashStageTreeAsync(path, transactionId, CancellationToken.None) == entry.StageTreeSha256)
				return;
		}
		catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException)
		{
			throw RollbackContentsChanged(path, error);
		}
		throw RollbackContentsChanged(path);
	}

	private static IOException RollbackContentsChanged(string path, Exception? cause = null) =>
		new IOException($"Rollback could not verify unchanged contents at '{path}'. The files and recovery journal were kept.", cause)
			.WithInstallerError(InstallerError.RollbackContentsChanged);

	internal async Task MarkCommittedAsync(CancellationToken cancellationToken)
	{
		await PersistTerminalStateAsync(
			Journal, _journalPaths, CommittedState, cancellationToken);
	}

	private static async Task PersistTerminalStateAsync(
		TransactionJournal journal,
		IReadOnlyList<string> journalPaths,
		string state,
		CancellationToken cancellationToken)
	{
		var previousState = journal.State;
		journal.State = state;
		try
		{
			Validate(journal);
			// The first, deterministically ordered copy is the canonical
			// durable terminal marker and is always deleted last.
			await InstallerJson.WriteAtomicAsync(journalPaths[0], journal, cancellationToken);
		}
		catch
		{
			journal.State = previousState;
			throw;
		}
		foreach (var path in journalPaths.Skip(1))
		{
			try
			{
				await InstallerJson.WriteAtomicAsync(path, journal, CancellationToken.None);
			}
			catch
			{
				// The canonical terminal copy remains authoritative. Recovery
				// reconciles it with any older prepared sibling copy.
			}
		}
	}

	internal async Task<UninstallResult> FinishCommittedAsync(IFileAssociationRegistry registry, bool deferMaintenanceRetirement = false)
	{
		try
		{
			var preserved = await FinalizeCommittedAsync(Journal, registry, deferMaintenanceRetirement);
			if (deferMaintenanceRetirement)
			{
				var files = new Dictionary<string, string>(TransactionPathComparer);
				// The worker may discard the journals only after the maintenance file
				// is retired, and only while they still match these committed copies.
				foreach (var path in _journalPaths.Skip(1).Append(_journalPaths[0]))
				{
					PathSafety.EnsureUnlinkedAncestors(path);
					await using var file = File.OpenRead(path);
					files.Add(path, Convert.ToHexString(await System.Security.Cryptography.SHA256.HashDataAsync(file)));
				}
				return new(true, files) { PreservedBackupPaths = preserved };
			}
			await DeleteJournalsAsync(Journal);
			return new(false, null) { PreservedBackupPaths = preserved };
		}
		catch
		{
			// The live generation is already committed. Retain any surviving
			// journal so a later run can finish non-critical cleanup.
			return new(true, null) { PreservedBackupPaths = Journal.Entries.Select(entry => entry.BackupPath).Where(Path.Exists).ToArray() };
		}
		finally
		{
			await DisposeAsync();
		}
	}

	internal async Task TryRollbackAsync(IPathIntegration pathIntegration, IFileAssociationRegistry? fileAssociations = null)
	{
		try
		{
			await FinishRecoveryAsync(Journal, pathIntegration, fileAssociations);
			await DisposeAsync();
		}
		catch
		{
			await DisposeAsync();
			// Keep the journal and any backup for recovery by the next run.
		}
	}

	internal Task SettleRollbackAsync(IPathIntegration pathIntegration, IFileAssociationRegistry fileAssociations) =>
		SettleRollbackAsync(Journal, pathIntegration, fileAssociations);

	private static async Task SettleRollbackAsync(TransactionJournal journal, IPathIntegration pathIntegration,
		IFileAssociationRegistry fileAssociations)
	{
		if (journal.State != PreparedState)
			throw new InvalidOperationException("Only a prepared installer transaction can be rolled back.");
		var stages = await RollbackAsync(journal, pathIntegration, fileAssociations);
		journal.RollbackCleanupStages = stages.Length == 0 ? null : stages;
		try
		{
			await PersistTerminalStateAsync(journal, GetJournalPaths(journal), RolledBackState, CancellationToken.None);
		}
		catch
		{
			journal.RollbackCleanupStages = null;
			throw;
		}
	}

	private static async Task<IReadOnlyList<string>> FinishRecoveryAsync(TransactionJournal journal, IPathIntegration pathIntegration,
		IFileAssociationRegistry? fileAssociations)
	{
		IReadOnlyList<string> preserved = [];
		if (journal.State == CommittedState)
		{
			preserved = await FinalizeCommittedAsync(journal, fileAssociations ?? FileAssociationRegistryFactory.Create());
		}
		else
		{
			if (journal.State == PreparedState)
				await SettleRollbackAsync(journal, pathIntegration, fileAssociations ?? FileAssociationRegistryFactory.Create());
			await FinalizeRolledBackAsync(journal);
		}
		await DeleteJournalsAsync(journal);
		return preserved;
	}

	internal static async Task<(InstallationProbeState State, InstallationRecovery? Recovery)> ProbeRootAsync(
		string root, CancellationToken cancellationToken)
	{
		var parent = Path.GetDirectoryName(Path.GetFullPath(root));
		if (parent is null || !Directory.Exists(parent))
		{
			return (InstallationProbeState.Missing, null);
		}
		PathSafety.EnsureUnlinkedAncestors(parent);
		var lockPath = Path.Combine(parent, ".veroscript-installer.lock");
		if (File.Exists(lockPath))
		{
			PathSafety.EnsureUnlinkedAncestors(lockPath);
			try
			{
				using var read = new FileStream(lockPath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
			}
			catch (IOException)
			{
				return (InstallationProbeState.Busy, null);
			}
		}
		var recovery = await FindRecoveryAsync(root, cancellationToken);
		return (recovery is null ? InstallationProbeState.Missing : InstallationProbeState.RecoveryRequired, recovery);
	}

	internal static IOException RecoveryRequiredException() =>
		new IOException("An installation transaction is pending. Select it in the installer's location page and recover it before retrying.")
			.WithInstallerError(InstallerError.RecoveryRequired);

	private static async Task<InstallationRecovery?> FindRecoveryAsync(string root, CancellationToken cancellationToken)
	{
		var parent = Path.GetDirectoryName(root);
		if (parent is null || !Directory.Exists(parent)) return null;
		PathSafety.EnsureUnlinkedAncestors(parent);
		foreach (var path in Directory.EnumerateFiles(parent, ".veroscript-transaction-*.json"))
		{
			cancellationToken.ThrowIfCancellationRequested();
			PathSafety.EnsureUnlinkedAncestors(path);
			var journal = await InstallerJson.ReadAsync<TransactionJournal>(path, cancellationToken);
			if (IsDisjointLegacyJournal(journal, path, [root])) continue;
			Validate(journal);
			if (journal.Entries.Any(entry => PathsEqual(entry.Destination, root) || PathsEqual(entry.OriginalDestination, root)))
			{
				var authoritative = await LoadAuthoritativeJournalAsync(path, cancellationToken);
				return new(root, path, RecoveryFingerprint(authoritative));
			}
		}
		return null;
	}

	private static string RecoveryFingerprint(TransactionJournal journal) =>
		Convert.ToHexString(SHA256.HashData(JsonSerializer.SerializeToUtf8Bytes(journal, InstallerJson.Options)));

	internal static async Task<IReadOnlyList<string>> RecoverForRootsAsync(
		IEnumerable<string> roots,
		IPathIntegration pathIntegration,
		CancellationToken cancellationToken,
		IFileAssociationRegistry? fileAssociations = null, InstallationRecovery? recovery = null)
	{
		var selected = roots.Select(Path.GetFullPath).ToArray();
		foreach (var root in selected) PathSafety.EnsureUnlinkedAncestors(root);
		var journalFiles = recovery is not null ? [recovery.JournalPath] : selected
			.Select(Path.GetDirectoryName)
			.Where(parent => parent is not null && Directory.Exists(parent))
			.Distinct(TransactionPathComparer)
			.SelectMany(parent => Directory.EnumerateFiles(parent!, ".veroscript-transaction-*.json",
				SearchOption.TopDirectoryOnly))
			.Distinct(TransactionPathComparer)
			.ToArray();
		var recovered = new HashSet<string>(StringComparer.Ordinal);
		var preserved = new List<string>();
		foreach (var journalPath in journalFiles)
		{
			cancellationToken.ThrowIfCancellationRequested();
			if (!File.Exists(journalPath))
			{
				if (recovery is not null) throw RecoveryRequiredException();
				continue;
			}
			PathSafety.EnsureUnlinkedAncestors(journalPath);
			var probe = await InstallerJson.ReadAsync<TransactionJournal>(journalPath, cancellationToken);
			if (recovery is null && IsDisjointLegacyJournal(probe, journalPath, selected)) continue;
			Validate(probe);
			if (!probe.Entries.Any(entry => selected.Any(root => PathsEqual(entry.Destination, root) || PathsEqual(entry.OriginalDestination, root))))
			{
				if (recovery is not null) throw RecoveryRequiredException();
				continue;
			}
			var journal = await LoadAuthoritativeJournalAsync(journalPath, cancellationToken);
			if (recovered.Contains(journal.TransactionId))
			{
				continue;
			}
			if (recovery is not null && RecoveryFingerprint(journal) != recovery.Fingerprint)
				throw RecoveryRequiredException();
			await CheckRecoveryRecordSchemasAsync(journal, cancellationToken);
			var lockPaths = GetLockPaths(journal, pathIntegration);
			var lockStreams = AcquireLocks(lockPaths);
			try
			{
				if (!File.Exists(journalPath))
				{
					if (recovery is not null) throw RecoveryRequiredException();
					continue;
				}
				var current = await LoadAuthoritativeJournalAsync(journalPath, cancellationToken);
				if (!JournalsDescribeSameTransaction(journal, current)
					|| recovery is not null && RecoveryFingerprint(current) != recovery.Fingerprint)
					throw RecoveryRequiredException();
				await CheckRecoveryRecordSchemasAsync(current, cancellationToken);
				foreach (var entry in current.Entries)
				{
					PathSafety.EnsureUnlinkedAncestors(entry.Destination);
					PathSafety.EnsureUnlinkedAncestors(entry.OriginalDestination);
					PathSafety.EnsureUnlinkedAncestors(entry.StagePath);
					PathSafety.EnsureUnlinkedAncestors(entry.BackupPath);
				}
				journal = current;
				recovered.Add(journal.TransactionId);
				preserved.AddRange(await FinishRecoveryAsync(journal, pathIntegration, fileAssociations));
			}
			finally
			{
				foreach (var stream in lockStreams)
				{
					await stream.DisposeAsync();
				}
			}
		}
		return preserved;
	}

	private static async Task CheckRecoveryRecordSchemasAsync(TransactionJournal journal, CancellationToken cancellationToken)
	{
		foreach (var root in journal.Entries.SelectMany(entry => new[] { entry.Destination, entry.OriginalDestination })
			.Distinct(TransactionPathComparer))
		{
			var marker = Path.Combine(root, InstallerConstants.InstallRecordFileName);
			await InstallerJson.CheckRecoveryRecordSchemaAsync(marker, cancellationToken);
		}
	}

	private async Task SaveAsync(CancellationToken cancellationToken)
	{
		Validate(Journal);
		foreach (var path in _journalPaths)
		{
			await InstallerJson.WriteAtomicAsync(path, Journal, cancellationToken);
		}
	}

	private static async Task<TransactionJournal> LoadAuthoritativeJournalAsync(
		string journalPath,
		CancellationToken cancellationToken)
	{
		var journal = await InstallerJson.ReadAsync<TransactionJournal>(journalPath, cancellationToken);
		Validate(journal);
		var expectedPaths = GetJournalPaths(journal);
		if (!expectedPaths.Any(path => PathsEqual(path, journalPath)))
		{
			throw new InvalidDataException("Installer transaction journal is not stored beside a protected root.");
		}
		foreach (var copyPath in expectedPaths)
		{
			if (!File.Exists(copyPath))
			{
				if (journal.State is CommittedState or RolledBackState)
				{
					// Terminal cleanup may have removed some copies before a
					// transient failure. A surviving durable terminal marker
					// is authoritative and cannot replay the operation.
					continue;
				}
				throw new InvalidDataException("Installer transaction journal is missing a protected-root copy.");
			}
			if (PathsEqual(copyPath, journalPath))
			{
				continue;
			}
			PathSafety.EnsureUnlinkedAncestors(copyPath);
			var copy = await InstallerJson.ReadAsync<TransactionJournal>(copyPath, cancellationToken);
			Validate(copy);
			if (!JournalsDescribeSameTransaction(journal, copy))
			{
				throw new InvalidDataException("Installer transaction journal copies disagree on protected paths.");
			}
			journal.State = MergeState(journal.State, copy.State);
			if (journal.RollbackCleanupStages is { } cleanup && copy.RollbackCleanupStages is { } copyCleanup
				&& !cleanup.SequenceEqual(copyCleanup))
				throw new InvalidDataException("Installer transaction journal copies disagree on rollback cleanup.");
			journal.RollbackCleanupStages ??= copy.RollbackCleanupStages;
			for (var index = 0; index < journal.Entries.Count; ++index)
			{
				var entry = journal.Entries[index];
				var copyHash = copy.Entries[index].StageTreeSha256;
				if (entry.StageTreeSha256 is not null && copyHash is not null && entry.StageTreeSha256 != copyHash)
					throw new InvalidDataException("Installer transaction journal copies disagree on staged contents.");
				entry.StageTreeSha256 ??= copyHash;
				var copyBackup = copy.Entries[index].Backup;
				if (entry.Backup is { } backup && copyBackup is not null
					&& (backup.RecordSha256 != copyBackup.RecordSha256 || !backup.Files.SequenceEqual(copyBackup.Files)))
					throw new InvalidDataException("Installer transaction journal copies disagree on backup ownership.");
				entry.Backup ??= copyBackup;
			}
			journal.AddedPathEntry = MergeOptionalPath(
				journal.AddedPathEntry, copy.AddedPathEntry, "added PATH entry");
			journal.RemovedPathEntry = MergeOptionalPath(
				journal.RemovedPathEntry, copy.RemovedPathEntry, "removed PATH entry");
			if (journal.WindowsPath is not null && copy.WindowsPath is not null && journal.WindowsPath != copy.WindowsPath)
				throw new InvalidDataException("Installer transaction journal copies disagree on the user PATH change.");
			journal.WindowsPath ??= copy.WindowsPath;
			journal.WindowsPathApplied ??= copy.WindowsPathApplied;
			if (journal.InstalledApplication is null)
			{
				journal.InstalledApplication = copy.InstalledApplication;
			}
			else if (copy.InstalledApplication is not null
				&& System.Text.Json.JsonSerializer.Serialize(journal.InstalledApplication, InstallerJson.Options)
					!= System.Text.Json.JsonSerializer.Serialize(copy.InstalledApplication, InstallerJson.Options))
			{
				throw new InvalidDataException("Installer transaction journal copies disagree on Installed Apps registration.");
			}
			if (journal.FileAssociations is null)
			{
				journal.FileAssociations = copy.FileAssociations;
			}
			else if (copy.FileAssociations is not null
				&& System.Text.Json.JsonSerializer.Serialize(journal.FileAssociations, InstallerJson.Options)
					!= System.Text.Json.JsonSerializer.Serialize(copy.FileAssociations, InstallerJson.Options))
			{
				throw new InvalidDataException("Installer transaction journal copies disagree on file associations.");
			}
		}
		Validate(journal);
		return journal;
	}

	private static bool JournalsDescribeSameTransaction(TransactionJournal left, TransactionJournal right)
	{
		if (left.TransactionId != right.TransactionId
			|| left.Operation != right.Operation
			|| left.StageOwnershipVersion != right.StageOwnershipVersion
			|| left.Entries.Count != right.Entries.Count)
		{
			return false;
		}
		for (var index = 0; index < left.Entries.Count; ++index)
		{
			var leftEntry = left.Entries[index];
			var rightEntry = right.Entries[index];
			if (!PathsEqual(leftEntry.Destination, rightEntry.Destination)
				|| !PathsEqual(leftEntry.OriginalDestination, rightEntry.OriginalDestination)
				|| !PathsEqual(leftEntry.StagePath, rightEntry.StagePath)
				|| !PathsEqual(leftEntry.BackupPath, rightEntry.BackupPath)
				|| leftEntry.OriginalExisted != rightEntry.OriginalExisted
				|| leftEntry.RemoveDestinationIfEmpty != rightEntry.RemoveDestinationIfEmpty)
			{
				return false;
			}
		}
		return true;
	}

	private static string? MergeOptionalPath(string? left, string? right, string field)
	{
		if (left is null)
		{
			return right;
		}
		if (right is null || PathsEqual(left, right))
		{
			return left;
		}
		throw new InvalidDataException($"Installer transaction journal copies disagree on {field}.");
	}

	private static string MergeState(string left, string right)
	{
		if ((left == CommittedState && right == RolledBackState)
			|| (left == RolledBackState && right == CommittedState))
		{
			throw new InvalidDataException("Installer transaction journal copies disagree on the terminal state.");
		}
		if (left == CommittedState || right == CommittedState)
		{
			return CommittedState;
		}
		return left == RolledBackState || right == RolledBackState
			? RolledBackState
			: PreparedState;
	}

	private static async Task<int[]> RollbackAsync(TransactionJournal journal, IPathIntegration pathIntegration, IFileAssociationRegistry fileAssociations)
	{
		if (OperatingSystem.IsWindows() && pathIntegration is WindowsPathIntegration pendingPath)
		{
			// The original Windows journal recorded the intended entry but never
			// established whether the registry write took place.
			if (journal.RemovedPathEntry is not null || journal.AddedPathEntry is not null)
			{
				throw new IOException("The legacy journal does not show whether its user PATH change was applied. "
					+ "The PATH, installation directories and journal were kept. Check the recorded entry before using the installer that started the transaction.")
					.WithInstallerError(InstallerError.LegacyPathRecoveryUncertain);
			}
			if (journal.WindowsPath is { } intendedPath && journal.WindowsPathApplied != true
				&& pendingPath.MatchesWrittenValue(intendedPath))
			{
				throw new IOException("Recovery could not confirm an interrupted change to the user PATH. "
					+ "The PATH and journal were kept. Check the PATH against the values recorded in the journal before retrying recovery.")
					.WithInstallerError(InstallerError.PathRecoveryUncertain);
			}
		}
		// Check all occupied stage slots and every sealed live directory before
		// changing registry values or moving any files.
		foreach (var entry in journal.Entries)
		{
			if (Path.Exists(entry.StagePath))
			{
				await RequireStageOwnershipAsync(entry.StagePath, journal.TransactionId);
				if (entry.StageTreeSha256 is not null)
					await VerifyStageTreeAsync(entry, entry.StagePath, journal.TransactionId);
			}
			else if (entry.StageTreeSha256 is not null && MayHavePublishedStage(entry))
				await VerifyStageTreeAsync(entry, entry.Destination, journal.TransactionId);
		}
		if (journal.InstalledApplication is { } application) InstalledApplications.Undo(fileAssociations, application);
		if (journal.FileAssociations is { } associations)
		{
			await Task.Run(() => FileAssociationRegistration.Undo(fileAssociations, associations, notify: false));
		}
		var cleanupStages = new List<int>();
		for (var index = journal.Entries.Count - 1; index >= 0; --index)
		{
			var entry = journal.Entries[index];
			if (entry.StageTreeSha256 is not null && MayHavePublishedStage(entry))
			{
				// Vacate the live name before the final content check. A crash here
				// leaves the sealed tree at StagePath for the next recovery.
				await FileSystemRetry.MoveDirectoryAsync(entry.Destination, entry.StagePath, CancellationToken.None);
				try
				{
					await VerifyStageTreeAsync(entry, entry.StagePath, journal.TransactionId);
				}
				catch
				{
					if (!Directory.Exists(entry.Destination) && !File.Exists(entry.Destination))
						await FileSystemRetry.MoveDirectoryAsync(entry.StagePath, entry.Destination, CancellationToken.None);
					throw;
				}
			}
			else if (entry.StageTreeSha256 is not null && Directory.Exists(entry.StagePath))
			{
				await VerifyStageTreeAsync(entry, entry.StagePath, journal.TransactionId);
			}
			if (Directory.Exists(entry.BackupPath))
			{
				if (Directory.Exists(entry.OriginalDestination))
				{
					throw new IOException(
						$"Cannot restore installer backup because its original path is occupied: {entry.OriginalDestination}");
				}
				await FileSystemRetry.MoveDirectoryAsync(
					entry.BackupPath, entry.OriginalDestination, CancellationToken.None);
			}
			if (Path.Exists(entry.StagePath))
			{
				await RequireStageOwnershipAsync(entry.StagePath, journal.TransactionId);
				cleanupStages.Add(index);
			}
		}
		if (OperatingSystem.IsWindows() && pathIntegration is WindowsPathIntegration windowsPath)
		{
			if (journal.WindowsPath is { } change && journal.WindowsPathApplied == true) windowsPath.Undo(change);
		}
		else if (pathIntegration is UnixShellPathIntegration unixPath)
		{
			if (journal.UnixPath is { } unixChange)
			{
				await unixPath.UndoChangeUnlockedAsync(unixChange, CancellationToken.None);
			}
			else if (journal.RemovedPathEntry is not null || journal.AddedPathEntry is not null)
			{
				// Legacy journal without recorded target profile or pre-write ownership:
				// retain the shell profile untouched and report the uncertain ownership.
				throw new IOException(
					"Cannot safely recover legacy Unix PATH transaction without a recorded target shell profile; the shell profile was left unchanged.");
			}
		}
		else
		{
			if (journal.RemovedPathEntry is not null)
				await pathIntegration.AddToUserPathAsync(journal.RemovedPathEntry, CancellationToken.None);
			if (journal.AddedPathEntry is not null)
				await pathIntegration.RemoveFromUserPathAsync(journal.AddedPathEntry, CancellationToken.None);
		}
		// Relocation may restore icons to a different root. Notify only when the
		// registry references and their original files are both usable again.
		if (journal.FileAssociations is { Values.Count: > 0 })
		{
			await Task.Run(fileAssociations.NotifyChanged);
		}
		return cleanupStages.ToArray();
	}

	private static bool MayHavePublishedStage(TransactionEntry entry) =>
		Directory.Exists(entry.Destination) && !Directory.Exists(entry.StagePath)
		&& (!entry.OriginalExisted || Directory.Exists(entry.BackupPath));

	private static async Task FinalizeRolledBackAsync(TransactionJournal journal)
	{
		// Contents can be partly deleted during a previous attempt. The marker
		// still has to identify the directory currently occupying each slot.
		foreach (var index in journal.RollbackCleanupStages ?? [])
			await DeleteOwnedStageAsync(journal.Entries[index].StagePath, journal.TransactionId);
	}

	private static async Task DeleteOwnedStageAsync(string stage, string transactionId)
	{
		PathSafety.EnsureUnlinkedAncestors(stage);
		if (!Path.Exists(stage)) return;
		await RequireStageOwnershipAsync(stage, transactionId);

		var marker = OwnershipMarker(stage, transactionId);
		foreach (var item in new DirectoryInfo(stage).GetFileSystemInfos())
		{
			if (PathsEqual(item.FullName, marker)) continue;
			if (item is DirectoryInfo)
				await FileSystemRetry.DeleteDirectoryAsync(item.FullName, CancellationToken.None);
			else
				await FileSystemRetry.DeleteFileAsync(item.FullName, CancellationToken.None);
		}
		using var deleteAccess = OperatingSystem.IsWindows() ? OpenDirectoryForDelete(stage) : null;
		await RequireStageOwnershipAsync(stage, transactionId);
		if (Directory.EnumerateFileSystemEntries(stage).Any(item => !PathsEqual(item, marker)))
			throw StageOwnershipUncertain(stage);

		// Keep the proof through any partial deletion. If interrupted after
		// removing it, a later attempt must keep a directory it cannot identify.
		await FileSystemRetry.DeleteFileAsync(marker, CancellationToken.None);
		Directory.Delete(stage);
	}

	private static SafeFileHandle OpenDirectoryForDelete(string directory)
	{
		// Reserve delete access before removing the marker. Incompatible Windows
		// directory handles then fail while a retry can still prove ownership.
		const uint deleteAccess = 0x10000, shareReadWriteDelete = 7, openExisting = 3, backupSemantics = 0x02000000;
		var handle = CreateFileWindows(WindowsDirectoryPath(directory), deleteAccess, shareReadWriteDelete,
			IntPtr.Zero, openExisting, backupSemantics, IntPtr.Zero);
		if (!handle.IsInvalid) return handle;
		var error = Marshal.GetLastPInvokeError();
		handle.Dispose();
		throw new IOException($"Could not reserve delete access to the installer staging directory '{directory}'.", new Win32Exception(error));
	}

	[LibraryImport("kernel32.dll", EntryPoint = "CreateFileW", StringMarshalling = StringMarshalling.Utf16, SetLastError = true)]
	private static partial SafeFileHandle CreateFileWindows(string path, uint access, uint share, IntPtr security,
		uint disposition, uint flags, IntPtr template);

	private static async Task RequireStageOwnershipAsync(string stage, string transactionId)
	{
		if (!Directory.Exists(stage) || !await OwnsLiveDirectoryAsync(stage, transactionId))
			throw StageOwnershipUncertain(stage);
	}

	private static IOException StageOwnershipUncertain(string stage) =>
		new IOException($"Could not verify this transaction owns the temporary path '{stage}'. The path and recovery journal were kept.")
			.WithInstallerError(InstallerError.RollbackStageOwnershipUncertain);

	private static async Task<IReadOnlyList<string>> FinalizeCommittedAsync(TransactionJournal journal,
		IFileAssociationRegistry registry, bool deferMaintenanceRetirement = false)
	{
		var preserved = new List<string>();
		foreach (var entry in journal.Entries)
		{
			await DeleteOwnedStageAsync(entry.StagePath, journal.TransactionId);
			if (Path.Exists(entry.BackupPath) && !await DeleteOwnedBackupFilesAsync(entry))
				preserved.Add(entry.BackupPath);
			if (await OwnsLiveDirectoryAsync(entry.Destination, journal.TransactionId))
			{
				await FileSystemRetry.DeleteFileAsync(OwnershipMarker(entry.Destination, journal.TransactionId), CancellationToken.None);
				if (entry.RemoveDestinationIfEmpty && !Directory.EnumerateFileSystemEntries(entry.Destination).Any())
					Directory.Delete(entry.Destination);
			}
		}
		if (journal.InstalledApplication is { } application)
			InstalledApplications.FinishRemoval(registry, application);
		if (!deferMaintenanceRetirement && journal.InstalledApplication?.Previous is { } retired)
			await InstalledApplications.RetireFileAsync(retired);
		return preserved;
	}

	private static async Task<bool> DeleteOwnedBackupFilesAsync(TransactionEntry entry)
	{
		var root = entry.BackupPath;
		PathSafety.EnsureUnlinkedAncestors(root);
		var record = Path.Combine(root, InstallerConstants.InstallRecordFileName);
		PathSafety.EnsureUnlinkedAncestors(record);
		if (entry.Backup is not { } backup || !File.Exists(record)) return false;
		await using (var stream = File.OpenRead(record))
			if (Convert.ToHexString(await SHA256.HashDataAsync(stream)) != backup.RecordSha256) return false;
		var directories = new HashSet<string>(TransactionPathComparer);
		foreach (var relative in backup.Files)
		{
			if (PathSafety.RelativePathComparer.Equals(relative, InstallerConstants.InstallRecordFileName)) continue;
			var path = PathSafety.ResolveUnderRoot(root, relative);
			PathSafety.EnsureUnlinkedAncestors(path);
			if (File.Exists(path)) await FileSystemRetry.DeleteFileAsync(path, CancellationToken.None);
			for (var parent = Path.GetDirectoryName(path)!; !PathsEqual(parent, root); parent = Path.GetDirectoryName(parent)!)
				directories.Add(parent);
		}
		foreach (var directory in directories.OrderByDescending(path => path.Length))
			if (Directory.Exists(directory) && !Directory.EnumerateFileSystemEntries(directory).Any())
				Directory.Delete(directory);
		await FileSystemRetry.DeleteFileAsync(record, CancellationToken.None);
		// Never delete an unmanaged original. A renamed file may still be held
		// open and receive writes that cannot be ruled out by a checksum.
		if (Directory.EnumerateFileSystemEntries(root).Any()) return false;
		Directory.Delete(root);
		return true;
	}

	private static void Validate(TransactionJournal journal)
	{
		if (journal.SchemaVersion != InstallerConstants.TransactionJournalSchemaVersion
			|| journal.StageOwnershipVersion != StageOwnershipVersion)
			throw InstallerErrors.UnsupportedSchema("transaction journal");
		ValidateJournalHeader(journal);
		ValidateJournalPaths(journal);
		if (journal.WindowsPathApplied is not null && (journal.WindowsPathApplied != true || journal.WindowsPath is null)
			|| journal.WindowsPath is not null && (journal.RemovedPathEntry is not null || journal.AddedPathEntry is not null))
			throw new InvalidDataException("Invalid user PATH transaction state.");
		if (journal.RollbackCleanupStages is { } stages && (journal.State != RolledBackState
			|| stages.Any(index => index < 0 || index >= journal.Entries.Count) || stages.Distinct().Count() != stages.Length))
			throw new InvalidDataException("Invalid installer rollback cleanup scope.");
		journal.WindowsPath?.Validate();
		if (journal.FileAssociations is not null)
		{
			FileAssociationRegistration.ValidateChange(journal.FileAssociations);
		}
		if (journal.InstalledApplication is { } application)
		{
			InstalledApplications.Validate(application);
			foreach (var registration in new[] { application.Previous, application.Next }.OfType<InstalledApplicationEntry>())
			{
				var root = Path.GetDirectoryName(registration.RecordPath)!;
				if (!journal.Entries.Any(entry => PathsEqual(root, entry.Destination) || PathsEqual(root, entry.OriginalDestination)))
					throw new InvalidDataException("Installed Apps registration is outside this transaction.");
			}
		}
		foreach (var entry in journal.Entries)
		{
			if (entry.StageTreeSha256 is not null && !InstalledApplications.IsHash(entry.StageTreeSha256))
				throw new InvalidDataException("Invalid installer stage content digest.");
			if (entry.Backup is { } backup && (!entry.OriginalExisted || !InstalledApplications.IsHash(backup.RecordSha256)
				|| backup.Files is null || !backup.Files.Contains(InstallerConstants.InstallRecordFileName, PathSafety.RelativePathComparer)
				|| backup.Files.Any(path => path != PathSafety.NormalizeRelativePath(path))
				|| backup.Files.Distinct(PathSafety.RelativePathComparer).Count() != backup.Files.Length))
				throw new InvalidDataException("Invalid installer backup ownership.");
		}
	}

	private static void ValidateJournalHeader(TransactionJournal journal)
	{
		if (!Guid.TryParseExact(journal.TransactionId, "N", out _)
			|| journal.Operation is not ("install" or "uninstall")
			|| journal.State is not (PreparedState or CommittedState or RolledBackState)
			|| journal.Entries is null || journal.Entries.Count is < 1 or > 128 || journal.Entries.Any(entry => entry is null))
		{
			throw new InvalidDataException("Invalid installer transaction journal.");
		}
	}

	private static void ValidateJournalPaths(TransactionJournal journal)
	{
		foreach (var entry in journal.Entries)
		{
			ValidateTransactionPath(entry.Destination);
			ValidateTransactionPath(entry.OriginalDestination);
			ValidateTransactionPath(entry.StagePath);
			ValidateTransactionPath(entry.BackupPath);
			var destinationParent = Path.GetDirectoryName(entry.Destination)!;
			var originalParent = Path.GetDirectoryName(entry.OriginalDestination)!;
			var destinationLeaf = Path.GetFileName(entry.Destination.TrimEnd(
				Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar));
			var originalLeaf = Path.GetFileName(entry.OriginalDestination.TrimEnd(
				Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar));
			if (!PathsEqual(destinationParent, Path.GetDirectoryName(entry.StagePath)!)
				|| !PathsEqual(originalParent, Path.GetDirectoryName(entry.BackupPath)!)
				|| Path.GetFileName(entry.StagePath) != $".{destinationLeaf}.veroscript-stage-{journal.TransactionId}"
				|| Path.GetFileName(entry.BackupPath) != $".{originalLeaf}.veroscript-backup-{journal.TransactionId}")
			{
				throw new InvalidDataException("Installer transaction paths do not match their protected roots.");
			}
		}
	}

	private static bool IsDisjointLegacyJournal(TransactionJournal journal, string path, IReadOnlyList<string> selected)
	{
		if (journal.SchemaVersion != 1 || journal.StageOwnershipVersion is not (null or 1 or 2)) return false;
		try
		{
			// Schema 1 has a known path layout. This proof only permits skipping
			// an unrelated file; the current validator still forbids recovering it.
			ValidateJournalHeader(journal);
			ValidateJournalPaths(journal);
			if (!GetJournalPaths(journal).Any(expected => PathsEqual(expected, path))) return false;
			foreach (var protectedPath in journal.Entries.SelectMany(entry => new[]
				{ entry.Destination, entry.OriginalDestination, entry.StagePath, entry.BackupPath }))
			{
				PathSafety.EnsureUnlinkedAncestors(protectedPath);
				if (selected.Any(root => PathSafety.IsWithinRoot(root, protectedPath)
					|| PathSafety.IsWithinRoot(protectedPath, root))) return false;
			}
			return true;
		}
		catch (Exception error) when (error is IOException or InvalidDataException or ArgumentException
			or UnauthorizedAccessException or NotSupportedException)
		{
			return false;
		}
	}

	private static void ValidateTransactionPath(string path)
	{
		if (string.IsNullOrWhiteSpace(path) || !Path.IsPathFullyQualified(path))
		{
			throw new InvalidDataException("Installer transaction contains a non-absolute path.");
		}
		var fullPath = Path.GetFullPath(path);
		if (PathsEqual(fullPath, Path.GetPathRoot(fullPath)!))
		{
			throw new InvalidDataException("Installer transaction cannot target a filesystem root.");
		}
	}

	private static string[] GetJournalPaths(TransactionJournal journal) => journal.Entries
		.SelectMany(entry => new[] { Path.GetDirectoryName(entry.StagePath)!, Path.GetDirectoryName(entry.BackupPath)! })
		.Distinct(TransactionPathComparer)
		.OrderBy(path => path, TransactionPathComparer)
		.Select(parent => Path.Combine(parent, $".veroscript-transaction-{journal.TransactionId}.json"))
		.ToArray();

	private static IEnumerable<string> GetLockPaths(
		TransactionJournal journal,
		IPathIntegration? pathIntegration,
		string? unixProfileHint = null)
	{
		if (OperatingSystem.IsWindows() && pathIntegration is WindowsPathIntegration windowsPath)
			yield return windowsPath.LockPath;
		else if (pathIntegration is UnixShellPathIntegration unixPath)
		{
			var locks = new HashSet<string>(TransactionPathComparer);
			if (journal.UnixPath?.TargetProfilePath is { Length: > 0 } recordedProfile)
			{
				locks.Add(unixPath.GetProfileLockPath(recordedProfile));
			}
			if (!string.IsNullOrWhiteSpace(unixProfileHint))
			{
				locks.Add(unixPath.GetProfileLockPath(unixProfileHint));
			}
			if (locks.Count == 0)
			{
				locks.Add(unixPath.GetProfileLockPath());
			}
			foreach (var profileLock in locks.OrderBy(p => p, TransactionPathComparer))
			{
				yield return profileLock;
			}
		}
		foreach (var journalPath in GetJournalPaths(journal))
			yield return Path.Combine(Path.GetDirectoryName(journalPath)!, ".veroscript-installer.lock");
	}

	private static FileStream[] AcquireLocks(IEnumerable<string> lockPaths)
	{
		var streams = new List<FileStream>();
		try
		{
			foreach (var lockPath in lockPaths)
			{
				PathSafety.EnsureUnlinkedAncestors(lockPath);
				Directory.CreateDirectory(Path.GetDirectoryName(lockPath)!);
				streams.Add(new FileStream(
					lockPath, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None));
			}
			return streams.ToArray();
		}
		catch (IOException exception)
		{
			foreach (var stream in streams)
			{
				stream.Dispose();
			}
			throw new InvalidOperationException(
				"Another installer process is already modifying this installation.", exception)
				.WithInstallerError(InstallerError.Busy);
		}
		catch
		{
			foreach (var stream in streams)
			{
				stream.Dispose();
			}
			throw;
		}
	}

	private static async Task DeleteJournalsAsync(TransactionJournal journal)
	{
		var paths = GetJournalPaths(journal);
		foreach (var path in paths.Skip(1).Append(paths[0]))
		{
			await FileSystemRetry.DeleteFileAsync(path, CancellationToken.None);
		}
	}

	public ValueTask DisposeAsync()
	{
		if (!_disposed)
		{
			_disposed = true;
			foreach (var stream in _lockStreams)
			{
				stream.Dispose();
			}
		}
		return ValueTask.CompletedTask;
	}

	private static bool PathsEqual(string left, string right) => string.Equals(
		Path.GetFullPath(left).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar),
		Path.GetFullPath(right).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar),
		OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);

	private static StringComparer TransactionPathComparer => OperatingSystem.IsWindows()
		? StringComparer.OrdinalIgnoreCase
		: StringComparer.Ordinal;

	private sealed class TransactionJournal
	{
		public int SchemaVersion { get; set; }
		public string TransactionId { get; set; } = string.Empty;
		public string Operation { get; set; } = string.Empty;
		public int? StageOwnershipVersion { get; set; }
		public string State { get; set; } = PreparedState;
		public List<TransactionEntry> Entries { get; set; } = [];
		public string? AddedPathEntry { get; set; }
		public string? RemovedPathEntry { get; set; }
		public WindowsPathChange? WindowsPath { get; set; }
		public bool? WindowsPathApplied { get; set; }
		public UnixPathChange? UnixPath { get; set; }
		public int[]? RollbackCleanupStages { get; set; }
		public FileAssociationChange? FileAssociations { get; set; }
		public InstalledApplicationChange? InstalledApplication { get; set; }
	}

	private sealed class TransactionEntry
	{
		public string Destination { get; set; } = string.Empty;
		public string OriginalDestination { get; set; } = string.Empty;
		public string StagePath { get; set; } = string.Empty;
		public string BackupPath { get; set; } = string.Empty;
		public string? StageTreeSha256 { get; set; }
		public BackupOwnership? Backup { get; set; }
		public bool OriginalExisted { get; set; }
		public bool RemoveDestinationIfEmpty { get; set; }
	}

	private sealed record BackupOwnership(string RecordSha256, string[] Files);
}
