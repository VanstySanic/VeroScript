#Requires -Version 5.1
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

function ConvertTo-VeroScriptSigningThumbprint([string]$Thumbprint)
{
	$Identity = ($Thumbprint -replace '[\s\u200E\u200F]', '').ToUpperInvariant()
	if ($Identity -notmatch '^[A-F0-9]{40}$')
	{
		throw 'Configure the expected code-signing certificate thumbprint.'
	}
	return $Identity
}

function Get-VeroScriptSignTool
{
	if ($env:VEROSCRIPT_SIGNTOOL)
	{
		return (Get-Item -LiteralPath $env:VEROSCRIPT_SIGNTOOL -ErrorAction Stop).FullName
	}
	$Command = Get-Command signtool.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
	if ($Command) { return $Command.Source }
	$Programs = ${env:ProgramFiles(x86)}
	if (-not $Programs) { $Programs = $env:ProgramFiles }
	$Kit = Join-Path $Programs 'Windows Kits\10\bin'
	$Architecture = switch ($env:PROCESSOR_ARCHITECTURE) { 'ARM64' { 'arm64' } 'x86' { 'x86' } default { 'x64' } }
	foreach ($Directory in (Get-ChildItem -LiteralPath $Kit -Directory -ErrorAction SilentlyContinue |
		Where-Object Name -Match '^\d+\.\d+\.\d+\.\d+$' | Sort-Object { [version]$_.Name } -Descending))
	{
		$Tool = Join-Path $Directory.FullName "$Architecture\signtool.exe"
		if (Test-Path -LiteralPath $Tool -PathType Leaf) { return $Tool }
	}
	throw 'Windows SDK SignTool is missing. Configure VEROSCRIPT_SIGNTOOL or PATH.'
}

function Read-VeroScriptEmbeddedAuthenticode([string]$Path)
{
	$File = [IO.File]::OpenRead($Path)
	try
	{
		$Reader = [IO.BinaryReader]::new($File)
		if ($File.Length -lt 64 -or $Reader.ReadUInt16() -ne 0x5A4D) { throw "Invalid PE file: $Path" }
		$File.Position = 60
		$PeOffset = [long]$Reader.ReadUInt32()
		if ($PeOffset -lt 64 -or $PeOffset + 26 -gt $File.Length) { throw "Invalid PE header offset: $Path" }
		$File.Position = $PeOffset
		if ($Reader.ReadUInt32() -ne 0x4550) { throw "Invalid PE signature: $Path" }
		$File.Position = $PeOffset + 20
		$OptionalLength = $Reader.ReadUInt16()
		$OptionalOffset = $PeOffset + 24
		if ($OptionalOffset + $OptionalLength -gt $File.Length) { throw "Truncated PE optional header: $Path" }
		$File.Position = $OptionalOffset
		$DirectoryOffset = switch ($Reader.ReadUInt16()) {
			0x10B { 96 }
			0x20B { 112 }
			default { throw "Unknown PE optional header: $Path" }
		}
		if ($OptionalLength -lt $DirectoryOffset + 40) { throw "Missing PE security directory: $Path" }
		$File.Position = $OptionalOffset + $DirectoryOffset - 4
		if ($Reader.ReadUInt32() -lt 5) { throw "Missing PE security directory: $Path" }
		$File.Position = $OptionalOffset + $DirectoryOffset + 32
		$Offset = [long]$Reader.ReadUInt32()
		$Length = [long]$Reader.ReadUInt32()
		if ($Length -lt 8 -or $Length -gt 16MB -or $Offset % 8 -ne 0 -or
			$Offset -lt $OptionalOffset + $OptionalLength -or $Offset + $Length -gt $File.Length)
		{
			throw "Missing or invalid embedded Authenticode certificate table: $Path"
		}
		$File.Position = $Offset
		$EntryLength = [long]$Reader.ReadUInt32()
		$Revision = $Reader.ReadUInt16()
		$Kind = $Reader.ReadUInt16()
		if ($EntryLength -lt 9 -or ($EntryLength + 7 -band -8L) -ne $Length -or $Revision -ne 0x200 -or $Kind -ne 2)
		{
			throw "Unexpected Authenticode certificate entry: $Path"
		}
		$Bytes = $Reader.ReadBytes([int]($EntryLength - 8))
		$CmsType = 'System.Security.Cryptography.Pkcs.SignedCms' -as [type]
		if (-not $CmsType)
		{
			if ($PSVersionTable.PSEdition -eq 'Desktop')
			{
				Add-Type -AssemblyName System.Security -ErrorAction Stop
			}
			else
			{
				Add-Type -AssemblyName System.Security.Cryptography.Pkcs -ErrorAction Stop
			}
			$CmsType = 'System.Security.Cryptography.Pkcs.SignedCms' -as [type]
		}
		$Cms = [Activator]::CreateInstance($CmsType)
		$Cms.Decode($Bytes)
		return $Cms
	}
	finally
	{
		$File.Dispose()
	}
}

function Read-VeroScriptDerValue([byte[]]$Bytes, [ref]$Cursor, [int]$Limit, [int]$Tag)
{
	$Offset = [int]$Cursor.Value
	if ($Offset + 2 -gt $Limit -or $Bytes[$Offset++] -ne $Tag) { throw 'Unexpected timestamp DER tag.' }
	$Size = [long]$Bytes[$Offset++]
	if ($Size -ge 128)
	{
		$Count = $Size - 128
		if ($Count -lt 1 -or $Count -gt 4 -or $Offset + $Count -gt $Limit -or $Bytes[$Offset] -eq 0)
		{
			throw 'Invalid timestamp DER length.'
		}
		$Size = 0L
		for ($I = 0; $I -lt $Count; $I++) { $Size = ($Size -shl 8) -bor $Bytes[$Offset++] }
		if ($Size -lt 128) { throw 'Noncanonical timestamp DER length.' }
	}
	if ($Offset + $Size -gt $Limit) { throw 'Truncated timestamp DER value.' }
	$Cursor.Value = [int]($Offset + $Size)
	return @{ Start = $Offset; End = [int]($Cursor.Value) }
}

function Assert-VeroScriptTimestampImprint([byte[]]$Bytes)
{
	$Offset = 0
	$Info = Read-VeroScriptDerValue $Bytes ([ref]$Offset) $Bytes.Length 0x30
	if ($Offset -ne $Bytes.Length) { throw 'Unexpected bytes after RFC 3161 TSTInfo.' }
	$Offset = $Info.Start
	$null = Read-VeroScriptDerValue $Bytes ([ref]$Offset) $Info.End 0x02
	$null = Read-VeroScriptDerValue $Bytes ([ref]$Offset) $Info.End 0x06
	$Imprint = Read-VeroScriptDerValue $Bytes ([ref]$Offset) $Info.End 0x30
	$Offset = $Imprint.Start
	$Algorithm = Read-VeroScriptDerValue $Bytes ([ref]$Offset) $Imprint.End 0x30
	$Hash = Read-VeroScriptDerValue $Bytes ([ref]$Offset) $Imprint.End 0x04
	if ($Hash.End - $Hash.Start -ne 32 -or $Offset -ne $Imprint.End) { throw 'Invalid SHA-256 timestamp imprint.' }
	$Offset = $Algorithm.Start
	$Oid = Read-VeroScriptDerValue $Bytes ([ref]$Offset) $Algorithm.End 0x06
	if ($Oid.End - $Oid.Start -ne 9 -or
		[BitConverter]::ToString($Bytes, $Oid.Start, 9) -ne '60-86-48-01-65-03-04-02-01')
	{
		throw 'The RFC 3161 timestamp message imprint must use SHA-256.'
	}
	if ($Offset -ne $Algorithm.End)
	{
		$NullParameter = Read-VeroScriptDerValue $Bytes ([ref]$Offset) $Algorithm.End 0x05
		if ($NullParameter.Start -ne $NullParameter.End -or $Offset -ne $Algorithm.End)
		{
			throw 'Invalid SHA-256 timestamp algorithm parameters.'
		}
	}
}

function Assert-VeroScriptAuthenticode([string]$Path, [string]$CertificateThumbprint)
{
	$Expected = ConvertTo-VeroScriptSigningThumbprint $CertificateThumbprint
	$Signature = Get-AuthenticodeSignature -LiteralPath $Path
	if ($Signature.Status -ne 'Valid' -or $Signature.SignatureType -ne 'Authenticode' -or
		$Signature.SignerCertificate.Thumbprint -ne $Expected -or -not $Signature.TimeStamperCertificate)
	{
		throw "Installer lacks a valid embedded Authenticode signature with the expected signer and timestamp: $Path"
	}
	$Cms = Read-VeroScriptEmbeddedAuthenticode $Path
	if ($Cms.SignerInfos.Count -ne 1) { throw "Unexpected number of installer signers: $Path" }
	$Signer = $Cms.SignerInfos[0]
	$Timestamps = @($Signer.UnsignedAttributes | Where-Object { $_.Oid.Value -eq '1.3.6.1.4.1.311.3.3.1' })
	if ($Signer.Certificate.Thumbprint -ne $Expected -or $Signer.DigestAlgorithm.Value -ne '2.16.840.1.101.3.4.2.1' -or
		$Signer.CounterSignerInfos.Count -ne 0 -or $Timestamps.Count -ne 1 -or $Timestamps[0].Values.Count -ne 1)
	{
		throw "Installer requires a SHA-256 Authenticode signature and one RFC 3161 timestamp: $Path"
	}
	$Timestamp = [Activator]::CreateInstance($Cms.GetType())
	$Timestamp.Decode($Timestamps[0].Values[0].RawData)
	if ($Timestamp.ContentInfo.ContentType.Value -ne '1.2.840.113549.1.9.16.1.4' -or
		$Timestamp.SignerInfos.Count -ne 1 -or
		$Timestamp.SignerInfos[0].Certificate.Thumbprint -ne $Signature.TimeStamperCertificate.Thumbprint)
	{
		throw "Installer timestamp is not the expected RFC 3161 signed token: $Path"
	}
	Assert-VeroScriptTimestampImprint $Timestamp.ContentInfo.Content
	$SignTool = Get-VeroScriptSignTool
	& $SignTool verify /pa /all /tw /v $Path | Out-Host
	if ($LASTEXITCODE -ne 0) { throw "SignTool rejected the installer signature or timestamp: $Path" }
}

function Assert-VeroScriptSignedInstaller(
	[string]$Path,
	[ValidateSet('win-x64','win-x86','win-arm64')][string]$Target,
	[string]$CertificateThumbprint,
	[string]$PythonExecutable = '',
	[switch]$RequireMaintenance)
{
	Assert-VeroScriptAuthenticode $Path $CertificateThumbprint
	if (-not $PythonExecutable)
	{
		$Commands = @(Get-Command python3, python -All -CommandType Application -ErrorAction SilentlyContinue)
		$Python = $Commands | Where-Object { $_.Source -notmatch '[/\\]Microsoft[/\\]WindowsApps[/\\]' } | Select-Object -First 1
		if (-not $Python) { $Python = $Commands | Select-Object -First 1 }
		if (-not $Python) { throw 'Python is required to verify the embedded signed maintenance executable.' }
		$PythonExecutable = $Python.Source
	}

	$Inner = Join-Path ([IO.Path]::GetTempPath()) ('veroscript-maintenance-' + [guid]::NewGuid().ToString('N') + '.exe')
	try
	{
		$Arguments = @($Path, $Target, $Inner)
		if ($RequireMaintenance) { $Arguments += '--required' }
		& $PythonExecutable -B (Join-Path $PSScriptRoot 'veroscript_installer.py') @Arguments
		if ($LASTEXITCODE -ne 0) { throw "Missing or invalid embedded maintenance executable: $Path" }
		if (Test-Path -LiteralPath $Inner -PathType Leaf)
		{
			Assert-VeroScriptAuthenticode $Inner $CertificateThumbprint
		}
		elseif ($RequireMaintenance)
		{
			throw "Missing embedded maintenance executable: $Path"
		}
	}
	finally
	{
		[IO.File]::Delete($Inner)
	}
}
