// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using Microsoft.Win32;
using System.Security.Cryptography;
using VeroScriptInstaller.Core.Platform;

namespace VeroScriptInstaller.Core;

public sealed record InstallerMaintenanceSource(string ExecutablePath, string Sha256);

internal sealed record InstalledApplicationEntry(string InstallationId, string ProductName,
	string ProductVersion, string RecordPath, string ExecutableSha256);

internal sealed record InstalledApplicationChange(InstalledApplicationEntry? Previous,
	InstalledApplicationEntry? Next, string[] PreviouslyOwnedValues);

internal static class InstalledApplications
{
	internal const string ExecutableName = "VeroScriptInstaller.Maintenance.exe";
	private const string Prefix = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\VeroScript-";
	private const string Owner = "VeroScriptInstallationId";

	internal static InstalledApplicationEntry? Entry(InstallationRecord? record) =>
		record?.MaintenanceExecutableSha256 is { } hash
			? new(record.InstallationId, record.ProductName, record.ProductVersion,
				Path.Combine(record.Components.Select(component => component.RootPath)
					.Order(StringComparer.OrdinalIgnoreCase).First(), InstallerConstants.InstallRecordFileName), hash)
			: null;

	internal static IEnumerable<string> RecordCandidates()
	{
		if (!OperatingSystem.IsWindows()) yield break;
		const string rootPath = @"Software\Microsoft\Windows\CurrentVersion\Uninstall";
		using var user = RegistryKey.OpenBaseKey(RegistryHive.CurrentUser,
			Environment.Is64BitOperatingSystem ? RegistryView.Registry64 : RegistryView.Registry32);
		using var root = user.OpenSubKey(rootPath);
		if (root is null) yield break;
		foreach (var name in root.GetSubKeyNames().Where(name => name.StartsWith("VeroScript-", StringComparison.OrdinalIgnoreCase)).Take(128))
		{
			var id = name["VeroScript-".Length..];
			if (!Guid.TryParseExact(id, "N", out var keyId)) continue;
			using var entry = root.OpenSubKey(name);
			if (entry?.GetValue(Owner) is string owner && Guid.TryParse(owner, out var ownerId) && ownerId == keyId
				&& entry.GetValue("VeroScriptRecordPath", null, RegistryValueOptions.DoNotExpandEnvironmentNames) is string marker
				&& Path.IsPathFullyQualified(marker) && marker.Length > 3 && marker[1] == ':'
				&& Path.GetFileName(marker).Equals(InstallerConstants.InstallRecordFileName, StringComparison.OrdinalIgnoreCase))
				yield return marker;
		}
	}

	internal static string DirectoryPath(string id) => Path.Combine(
		Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "VeroScript",
		"Installer", "Maintenance", Guid.Parse(id).ToString("N"));

	internal static string ExecutablePath(string id) => Path.Combine(DirectoryPath(id), ExecutableName);

	internal static InstalledApplicationChange? Prepare(IFileAssociationRegistry registry,
		InstalledApplicationEntry? previous, InstalledApplicationEntry? next)
	{
		if (previous is null && next is null) return null;
		if (!registry.IsSupported) throw new PlatformNotSupportedException("Installed Apps registration requires Windows.");
		var owned = previous is not null && OwnsKey(registry, previous)
			? Values(previous).Where(value => ReadEquals(registry, Key(previous), value.Key, value.Value))
				.Select(value => value.Key).ToArray()
			: [];
		var change = new InstalledApplicationChange(previous, next, owned);
		Validate(change);
		return change;
	}

	internal static void Validate(InstalledApplicationChange change)
	{
		if (change.Previous is null && change.Next is null || change.PreviouslyOwnedValues is null)
			throw new InvalidDataException("Invalid installed application transition.");
		if (change.Previous is { } previous) Validate(previous);
		if (change.Next is { } next) Validate(next);
		if (change.Previous?.InstallationId == change.Next?.InstallationId
			|| change.PreviouslyOwnedValues.Distinct(StringComparer.Ordinal).Count() != change.PreviouslyOwnedValues.Length
			|| (change.Previous is null ? change.PreviouslyOwnedValues.Length != 0
				: change.PreviouslyOwnedValues.Any(name => !Values(change.Previous).ContainsKey(name))
					|| change.PreviouslyOwnedValues.Length > 0 && !change.PreviouslyOwnedValues.Contains(Owner)))
			throw new InvalidDataException("Invalid installed application ownership.");
	}

	private static void Validate(InstalledApplicationEntry entry)
	{
		if (!Guid.TryParse(entry.InstallationId, out _) || !Version.TryParse(entry.ProductVersion, out _)
			|| string.IsNullOrWhiteSpace(entry.ProductName) || entry.ProductName.Length > 128
			|| string.IsNullOrWhiteSpace(entry.RecordPath) || !Path.IsPathFullyQualified(entry.RecordPath)
			|| entry.RecordPath.Contains('"') || !Path.GetFileName(entry.RecordPath).Equals(
				InstallerConstants.InstallRecordFileName, StringComparison.OrdinalIgnoreCase)
			|| !IsHash(entry.ExecutableSha256))
			throw new InvalidDataException("Invalid installed application record.");
	}

	internal static bool IsHash(string? value) => value?.Length == 64 && value.All(Uri.IsHexDigit);

	internal static void Apply(IFileAssociationRegistry registry, InstalledApplicationChange change)
	{
		Validate(change);
		if (change.Next is { } next)
		{
			Write(registry, next, Values(next).Keys, rejectConflict: true);
		}
		if (change.Previous is { } previous && change.PreviouslyOwnedValues.Length > 0)
		{
			Remove(registry, previous, change.PreviouslyOwnedValues.Where(name => name != Owner));
		}
	}

	internal static void Undo(IFileAssociationRegistry registry, InstalledApplicationChange change)
	{
		Validate(change);
		if (change.Next is { } next) Remove(registry, next, Values(next).Keys);
		if (change.Previous is { } previous && change.PreviouslyOwnedValues.Length > 0)
		{
			Write(registry, previous, change.PreviouslyOwnedValues, rejectConflict: false);
		}
	}

	internal static void FinishRemoval(IFileAssociationRegistry registry, InstalledApplicationChange change)
	{
		if (change.Previous is { } previous && change.PreviouslyOwnedValues.Length > 0)
			Remove(registry, previous, [Owner]);
	}

	private static void Write(IFileAssociationRegistry registry, InstalledApplicationEntry entry,
		IEnumerable<string> names, bool rejectConflict)
	{
		var key = Key(entry);
		if (registry.KeyExists(key) && !OwnsKey(registry, entry))
		{
			if (rejectConflict) throw new IOException("The installed application key already belongs to another owner.");
			throw new IOException("The previous Installed Apps registration no longer has its ownership marker.")
				.WithInstallerError(InstallerError.InstalledApplicationRecoveryUncertain);
		}
		var values = Values(entry);
		foreach (var name in names.OrderBy(name => name == Owner ? 0 : 1))
		{
			if (!OwnsKey(registry, entry) && name != Owner)
				throw new IOException("The installed application registration changed while writing it.")
					.WithInstallerError(InstallerError.InstalledApplicationRecoveryUncertain);
			if (registry.Read(key, name) is null)
			{
				registry.WriteString(key, name, values[name]);
			}
			else if (rejectConflict && !ReadEquals(registry, key, name, values[name]))
			{
				throw new IOException("The installed application registration changed while writing it.");
			}
		}
	}

	private static void Remove(IFileAssociationRegistry registry, InstalledApplicationEntry entry, IEnumerable<string> names)
	{
		var key = Key(entry);
		var values = Values(entry);
		foreach (var name in names.OrderBy(name => name == Owner ? 1 : 0))
		{
			if (!OwnsKey(registry, entry)) return;
			if (ReadEquals(registry, key, name, values[name])) registry.DeleteValue(key, name);
		}
		registry.DeleteKeyIfEmpty(key);
	}

	internal static async Task StageAsync(InstallerMaintenanceSource source, string stage, CancellationToken cancellationToken)
	{
		if (!IsHash(source.Sha256) || !Path.IsPathFullyQualified(source.ExecutablePath))
			throw new InvalidDataException("Invalid maintenance executable source.");
		PathSafety.EnsureUnlinkedAncestors(source.ExecutablePath);
		var destination = Path.Combine(stage, ExecutableName);
		await using (var input = File.OpenRead(source.ExecutablePath))
		await using (var output = new FileStream(destination, FileMode.CreateNew, FileAccess.Write))
			await input.CopyToAsync(output, cancellationToken);
		await VerifyFileAsync(destination, source.Sha256, cancellationToken);
	}

	internal static async Task VerifyFileAsync(string path, string sha, CancellationToken cancellationToken)
	{
		PathSafety.EnsureUnlinkedAncestors(path);
		await using var file = File.OpenRead(path);
		if (!Convert.ToHexString(await SHA256.HashDataAsync(file, cancellationToken)).Equals(sha, StringComparison.OrdinalIgnoreCase))
			throw new InvalidDataException("The installed application maintenance executable does not match its SHA-256.");
	}

	internal static async Task RetireFileAsync(InstalledApplicationEntry entry)
	{
		var path = ExecutablePath(entry.InstallationId);
		PathSafety.EnsureUnlinkedAncestors(path);
		if (File.Exists(path))
		{
			try
			{
				await VerifyFileAsync(path, entry.ExecutableSha256, CancellationToken.None);
			}
			catch (InvalidDataException)
			{
				// The owner replaced the installed executable. Preserve the replacement.
				return;
			}
			await FileSystemRetry.DeleteFileAsync(path, CancellationToken.None);
		}
		var parent = Path.GetDirectoryName(path)!;
		if (Directory.Exists(parent) && !Directory.EnumerateFileSystemEntries(parent).Any()) Directory.Delete(parent);
	}

	private static string Key(InstalledApplicationEntry entry) => Prefix + Guid.Parse(entry.InstallationId).ToString("N");

	private static bool OwnsKey(IFileAssociationRegistry registry, InstalledApplicationEntry entry) =>
		ReadEquals(registry, Key(entry), Owner, entry.InstallationId);

	private static bool ReadEquals(IFileAssociationRegistry registry, string key, string name, string value) =>
		registry.Read(key, name) == AssociationRegistryValue.String(value);

	private static Dictionary<string, string> Values(InstalledApplicationEntry entry) => new(StringComparer.Ordinal)
	{
		[Owner] = entry.InstallationId,
		["VeroScriptRecordPath"] = entry.RecordPath,
		["DisplayName"] = entry.ProductName,
		["DisplayVersion"] = entry.ProductVersion,
		["Publisher"] = "VanstySanic",
		["InstallLocation"] = Path.GetDirectoryName(entry.RecordPath)!,
		["UninstallString"] = $"\"{ExecutablePath(entry.InstallationId)}\" --uninstall-record \"{entry.RecordPath}\"",
	};
}
