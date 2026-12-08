#Requires -Version 5.1
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

param([string]$PythonExecutable = 'python')
$ErrorActionPreference = 'Stop'
$Packaging = Split-Path -Parent $PSScriptRoot
$Repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../../../..'))
$Fixture = Join-Path $Repo ('.tmp/installer-signing-gate-' + [guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Fixture) | Out-Null
. (Join-Path $Packaging 'veroscript-authenticode.ps1')
. (Join-Path $Packaging 'veroscript-output.ps1')

$Sample = (Get-Command dotnet.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$Signature = Get-AuthenticodeSignature -LiteralPath $Sample
if ($Signature.Status -ne 'Valid') { throw 'A valid existing signed dotnet.exe is required.' }
$Thumbprint = $Signature.SignerCertificate.Thumbprint

$BuildFixture = @'
from pathlib import Path
import sys

packaging, fixtures, sample, root = map(Path, sys.argv[1:])
sys.path[:0] = [str(packaging), str(fixtures)]
from installer_fixtures import installer_apphost
from veroscript_release import native_identity

signed = sample.read_bytes()
platform, architecture = native_identity(signed[:4096])
if platform != 'windows':
    raise ValueError('The signature fixture must be a Windows executable.')
(root / 'outer-with-maintenance.exe').write_bytes(installer_apphost(b'fixture', maintenance=signed))
(root / 'outer-without-maintenance.exe').write_bytes(installer_apphost(b'fixture'))
print('win-' + architecture)
'@
$Target = ($BuildFixture | & $PythonExecutable -B - $Packaging $PSScriptRoot $Sample $Fixture)
if ($LASTEXITCODE -ne 0) { throw 'Could not prepare the signature fixtures.' }
$Outer = Join-Path $Fixture 'outer-with-maintenance.exe'
$Missing = Join-Path $Fixture 'outer-without-maintenance.exe'
$VerifyExistingAuthenticode = ${function:Assert-VeroScriptAuthenticode}
$Checks = [Collections.Generic.List[string]]::new()

# Stand in for the outer signing operation. The extracted inner bytes run
# through the real WinVerifyTrust, publisher, timestamp and SignTool checks.
function Assert-VeroScriptAuthenticode([string]$Path, [string]$CertificateThumbprint)
{
	$Checks.Add($Path)
	if ($Path -ne $Outer -and $Path -ne $Missing)
	{
		& $VerifyExistingAuthenticode $Path $CertificateThumbprint
	}
}

Assert-VeroScriptSignedInstaller -Path $Outer -Target $Target -CertificateThumbprint $Thumbprint -PythonExecutable $PythonExecutable -RequireMaintenance
if ($Checks.Count -ne 2 -or $Checks[0] -ne $Outer -or (Test-Path -LiteralPath $Checks[1]))
{
	throw 'The gate did not verify both files or did not clean its extracted copy.'
}
$MissingBlocked = $false
try
{
	Assert-VeroScriptSignedInstaller -Path $Missing -Target $Target -CertificateThumbprint $Thumbprint -PythonExecutable $PythonExecutable -RequireMaintenance
}
catch { $MissingBlocked = $_.Exception.Message -like '*missing or invalid embedded maintenance executable*' }
if (-not $MissingBlocked) { throw 'A missing signed maintenance executable was accepted.' }
Assert-VeroScriptSignedInstaller -Path $Missing -Target $Target -CertificateThumbprint $Thumbprint -PythonExecutable $PythonExecutable

$WrongSignerBlocked = $false
try
{
	Assert-VeroScriptSignedInstaller -Path $Outer -Target $Target -CertificateThumbprint ('0' * 40) -PythonExecutable $PythonExecutable -RequireMaintenance
}
catch { $WrongSignerBlocked = $_.Exception.Message -like '*expected signer*' }
if (-not $WrongSignerBlocked -or (Test-Path -LiteralPath $Checks[$Checks.Count - 1]))
{
	throw 'The gate accepted the wrong maintenance publisher or retained its extracted copy.'
}
Assert-VeroScriptPublishedInstallerSignatures -Path (Join-Path $Fixture 'absent.exe') -Target $Target -SigningCertificateThumbprint ''

foreach ($Script in @('package-veroscript-installer.ps1','package-veroscript-product-installer.ps1','package-veroscript-sdk-installer.ps1'))
{
	$Tokens = $null
	$Errors = $null
	$Ast = [Management.Automation.Language.Parser]::ParseFile((Join-Path $Packaging $Script), [ref]$Tokens, [ref]$Errors)
	if ($Errors) { throw ($Errors | Out-String) }
	$Commands = $Ast.FindAll({ param($Node) $Node -is [Management.Automation.Language.CommandAst] }, $true)
	$Gate = @($Commands | Where-Object { $_.GetCommandName() -eq 'Assert-VeroScriptPublishedInstallerSignatures' })
	$Publish = @($Commands | Where-Object { $_.GetCommandName() -eq 'Move-Item' })
	if ($Gate.Count -ne 1 -or $Publish.Count -ne 1 -or $Gate[0].Extent.EndOffset -ge $Publish[0].Extent.StartOffset)
	{
		throw "Final signature gate must run before publishing $Script."
	}
}
[ordered]@{
	target = $Target; existingSignedHelperVerified = $true; syntheticOuter = $true
	missingRequiredHelperBlocked = $MissingBlocked; wrongHelperSignerBlocked = $WrongSignerBlocked
	unsignedDevelopmentAllowed = $true; signingPerformed = $false; fixturePath = $Fixture
} | ConvertTo-Json -Compress
