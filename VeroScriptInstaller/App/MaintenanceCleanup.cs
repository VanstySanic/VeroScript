// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Diagnostics;
using System.Text;
using System.Text.Json;
using VeroScriptInstaller.Core;

namespace VeroScriptInstaller;

// The native apphost can still be mapped when the uninstall transaction commits.
internal static class MaintenanceCleanup
{
	internal static void ValidateRecord(InstallationRecord record)
	{
		if (!OperatingSystem.IsWindows() || Environment.ProcessPath is not { } path) return;
		var parent = Path.GetDirectoryName(path);
		if (parent is null || !Guid.TryParseExact(Path.GetFileName(parent), "N", out var installedId)
			|| !string.Equals(path, ExecutablePath(installedId), StringComparison.OrdinalIgnoreCase)) return;
		if (record.MaintenanceExecutableSha256 is not { } expected || Guid.Parse(record.InstallationId) != installedId)
			throw new InvalidDataException("This maintenance program belongs to a different installation.");
		using var file = File.OpenRead(path);
		if (!Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(file)).Equals(expected, StringComparison.OrdinalIgnoreCase))
			throw new InvalidDataException("The installed maintenance program does not match its record.");
	}

	private static string ExecutablePath(Guid id) => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
		"VeroScript", "Installer", "Maintenance", id.ToString("N"), "VeroScriptInstaller.Maintenance.exe");

	internal static void StartAfterExit(InstallationRecord record, IReadOnlyDictionary<string, string>? journals)
	{
		if (!OperatingSystem.IsWindows() || record.MaintenanceExecutableSha256 is not { } sha
			|| sha.Length != 64 || !sha.All(Uri.IsHexDigit) || !Guid.TryParse(record.InstallationId, out var id))
			return;
		var executable = ExecutablePath(id);
		if (!string.Equals(executable, Environment.ProcessPath, StringComparison.OrdinalIgnoreCase)) return;

		try
		{
			// The transaction retains its committed journals until the worker clears
			// the exact maintenance file and any still-matching journal copies.
			var literal = executable.Replace("'", "''", StringComparison.Ordinal);
			var journalData = Convert.ToBase64String(JsonSerializer.SerializeToUtf8Bytes(
				journals?.Select(pair => new { Path = pair.Key, Sha256 = pair.Value })));
			var command = $$"""
				$ErrorActionPreference = 'Stop'
				function Assert-PlainPath([string]$Path) {
					while ($Path) {
						if (([IO.File]::GetAttributes($Path) -band [IO.FileAttributes]::ReparsePoint) -ne 0) { throw 'Unexpected reparse point' }
						$Path = [IO.Path]::GetDirectoryName($Path)
					}
				}
				function Assert-FileHash([string]$Path, [string]$Expected) {
					$Digest = [Security.Cryptography.SHA256]::Create()
					$Stream = $null
					try {
						$Stream = [IO.File]::OpenRead($Path)
						$Actual = [BitConverter]::ToString($Digest.ComputeHash($Stream)).Replace('-', '')
						if ($Actual -ne $Expected) { throw 'File changed' }
					} finally {
						if ($Stream) { $Stream.Dispose() }
						$Digest.Dispose()
					}
				}
				$File = '{{literal}}'
				$Journals = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String('{{journalData}}')) | ConvertFrom-Json
				$Process = Get-Process -Id {{Environment.ProcessId}} -ErrorAction SilentlyContinue
				if ($Process) { Wait-Process -InputObject $Process -Timeout 45 }
				$Locks = [Collections.Generic.List[IO.FileStream]]::new()
				$Verified = [Collections.Generic.List[string]]::new()
				try {
					foreach ($Entry in $Journals) {
						if (-not [IO.File]::Exists($Entry.Path)) { continue }
						$Lock = [IO.Path]::Combine([IO.Path]::GetDirectoryName($Entry.Path), '.veroscript-installer.lock')
						Assert-PlainPath $Lock
						$Locks.Add([IO.File]::Open($Lock, 'Open', 'ReadWrite', 'None'))
						Assert-PlainPath $Entry.Path
						Assert-FileHash $Entry.Path $Entry.Sha256
						$Verified.Add($Entry.Path)
					}
					if ([IO.File]::Exists($File)) {
						Assert-PlainPath $File
						Assert-FileHash $File '{{sha}}'
						[IO.File]::Delete($File)
					}
					$Directory = [IO.Path]::GetDirectoryName($File)
					if ([IO.Directory]::Exists($Directory)) {
						Assert-PlainPath $Directory
						if (-not [IO.Directory]::EnumerateFileSystemEntries($Directory).GetEnumerator().MoveNext()) {
							[IO.Directory]::Delete($Directory)
						}
					}
					foreach ($Path in $Verified) { [IO.File]::Delete($Path) }
				} finally {
					foreach ($Lock in $Locks) { $Lock.Dispose() }
				}
				""";
			var start = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory, "WindowsPowerShell", "v1.0", "powershell.exe"))
			{
				UseShellExecute = false,
				CreateNoWindow = true,
				WorkingDirectory = Environment.SystemDirectory,
			};
			foreach (var argument in new[] { "-NoLogo", "-NoProfile", "-NonInteractive", "-EncodedCommand",
				Convert.ToBase64String(Encoding.Unicode.GetBytes(command)) })
				start.ArgumentList.Add(argument);
			using var worker = Process.Start(start);
		}
		catch (Exception error) when (error is IOException or InvalidOperationException or System.ComponentModel.Win32Exception)
		{
			Trace.TraceWarning("Installer maintenance cleanup is pending: {0}", error.Message);
		}
	}
}
