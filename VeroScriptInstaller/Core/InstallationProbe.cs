// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

namespace VeroScriptInstaller.Core;

public enum InstallationProbeState
{
	Missing,
	Installed,
	RecoveryRequired,
	Busy,
	Invalid,
	UnsupportedDataSchema,
}

public sealed record InstallationProbe(
	string RecordPath, InstallationProbeState State, InstallationRecord? Record = null)
{
	internal InstallationRecovery? Recovery { get; init; }
}

internal sealed record InstallationRecovery(string Root, string JournalPath, string Fingerprint);
