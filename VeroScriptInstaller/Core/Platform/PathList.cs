// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

namespace VeroScriptInstaller.Core.Platform;

internal static class PathList
{
	internal static bool Contains(string? value, string directory, bool expandVariables = true)
	{
		var normalized = Normalize(directory, expandVariables: false);
		return Split(value).Any(entry => PathEquals(Normalize(entry, expandVariables), normalized));
	}

	internal static string Append(string? value, string directory, bool expandVariables = true)
	{
		if (Contains(value, directory, expandVariables))
		{
			return value ?? string.Empty;
		}
		var entry = Path.GetFullPath(directory).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
		if (string.IsNullOrEmpty(value))
		{
			return entry;
		}
		// Add a separate delimiter even when PATH already ends in one. This
		// preserves an existing empty entry instead of consuming its meaning.
		return value + Path.PathSeparator + entry;
	}

	internal static string Remove(string? value, string directory)
	{
		var normalized = Normalize(directory);
		return string.Join(Path.PathSeparator,
			SplitPreservingEmptyEntries(value).Where(entry => string.IsNullOrWhiteSpace(entry)
				|| !PathEquals(Normalize(entry), normalized)));
	}

	internal static string? RemoveOwnedWindowsEntry(string? value, string directory)
	{
		if (value is null) return null;
		// The installer inserts this exact spelling. A hand-edited alias or
		// two indistinguishable exact copies cannot be attributed to us.
		var owned = Path.GetFullPath(directory).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
		var entries = SplitPreservingEmptyEntries(value).ToList();
		var index = entries.FindIndex(entry => entry.Equals(owned, StringComparison.Ordinal));
		if (index < 0 || entries.FindLastIndex(entry => entry.Equals(owned, StringComparison.Ordinal)) != index)
		{
			return value;
		}
		entries.RemoveAt(index);
		return string.Join(Path.PathSeparator, entries);
	}

	private static IEnumerable<string> Split(string? value) => SplitPreservingEmptyEntries(value)
		.Where(entry => !string.IsNullOrWhiteSpace(entry));

	private static IEnumerable<string> SplitPreservingEmptyEntries(string? value) => (value ?? string.Empty)
		.Split(Path.PathSeparator, StringSplitOptions.None);

	private static string Normalize(string value, bool expandVariables = true)
	{
		var trimmed = value.Trim().Trim('"');
		if (OperatingSystem.IsWindows() && expandVariables)
		{
			trimmed = Environment.ExpandEnvironmentVariables(trimmed);
		}
		try
		{
			return Path.GetFullPath(trimmed).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
		}
		catch
		{
			return trimmed.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
		}
	}

	private static bool PathEquals(string left, string right) => string.Equals(
		left, right, OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);
}
