// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

namespace VeroScriptInstaller.Core;

public static class InstallationDiscovery
{
	private const int CandidateLimit = 128;

	public static async Task<IReadOnlyList<InstallationProbe>> FindAsync(
		InstallerEngine engine, InstallerManifest manifest, IEnumerable<string> installRoots,
		IEnumerable<string> exactRecords, string? userPath = null, CancellationToken cancellationToken = default)
	{
		var paths = new HashSet<string>(PathSafety.RelativePathComparer);
		paths.UnionWith(exactRecords.Take(CandidateLimit));
		foreach (var component in manifest.Components)
		{
			// A release version occupies one segment of each built-in component route.
			var segments = component.InstallDirectory.Split('/');
			var versionIndex = Array.IndexOf(segments, manifest.ProductVersion);
			if (versionIndex < 0)
			{
				continue;
			}
			foreach (var root in installRoots)
			{
				var parent = Path.GetFullPath(Path.Combine(root, Path.Combine(segments.Take(versionIndex).ToArray())));
				try
				{
					PathSafety.EnsureUnlinkedAncestors(parent);
					if (!Directory.Exists(parent)) continue;
					foreach (var directory in Directory.EnumerateDirectories(parent).Take(CandidateLimit))
					{
						cancellationToken.ThrowIfCancellationRequested();
						if (Version.TryParse(Path.GetFileName(directory), out _))
						{
							var componentRoot = Path.Combine(directory, Path.Combine(segments.Skip(versionIndex + 1).ToArray()));
							paths.Add(Path.Combine(componentRoot, InstallerConstants.InstallRecordFileName));
						}
						if (paths.Count >= CandidateLimit) break;
					}
				}
				catch (Exception error) when (error is IOException or InvalidDataException or UnauthorizedAccessException)
				{
					// Other explicit and bounded sources remain available.
				}
			}
		}
		if (OperatingSystem.IsWindows() && manifest.ProductId == InstallerConstants.ProductId && userPath is not null)
		{
			foreach (var entry in userPath.Split(Path.PathSeparator).Take(CandidateLimit))
			{
				var folder = Environment.ExpandEnvironmentVariables(entry.Trim().Trim('"'));
				if (!Path.IsPathFullyQualified(folder) || folder.Length < 3 || folder[1] != ':') continue;
				try
				{
					var drive = new DriveInfo(Path.GetPathRoot(folder)!);
					if (drive.DriveType is DriveType.Fixed or DriveType.Removable)
					{
						PathSafety.EnsureUnlinkedAncestors(folder);
						var record = Path.Combine(folder, InstallerConstants.InstallRecordFileName);
						if (File.Exists(record)) paths.Add(record);
					}
				}
				catch (Exception error) when (error is IOException or InvalidDataException or ArgumentException or UnauthorizedAccessException)
				{
				}
			}
		}
		paths.UnionWith(InstalledApplications.RecordCandidates());
		var result = new List<InstallationProbe>();
		foreach (var path in paths.Take(CandidateLimit))
		{
			cancellationToken.ThrowIfCancellationRequested();
			var probe = await engine.ProbeInstallationAsync(path, cancellationToken);
			if (probe.State == InstallationProbeState.Missing) continue;
			if (probe.Record is { } record && (record.ProductId != manifest.ProductId || record.Platform != manifest.Platform)) continue;
			result.Add(probe);
		}
		return result;
	}
}
