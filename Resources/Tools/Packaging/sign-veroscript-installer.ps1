#Requires -Version 5.1
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

[CmdletBinding()]
param(
	[Parameter(Mandatory = $true)]
	[string]$Path,

	[string]$CertificateThumbprint = $env:VEROSCRIPT_SIGNING_CERTIFICATE_THUMBPRINT,

	[string]$TimestampServer = $env:VEROSCRIPT_TIMESTAMP_SERVER,

	[switch]$VerifyOnly,
	[switch]$RequireSignature
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'veroscript-authenticode.ps1')
$fullPath = (Get-Item -LiteralPath $Path -ErrorAction Stop).FullName
if ($VerifyOnly) {
	Assert-VeroScriptAuthenticode $fullPath $CertificateThumbprint
	return
}
if ([string]::IsNullOrWhiteSpace($CertificateThumbprint)) {
	if ($RequireSignature) {
		throw 'A code-signing certificate thumbprint is required for this release.'
	}
	Write-Warning "Installer is unsigned because no code-signing certificate was configured: $fullPath"
	return
}
if ([string]::IsNullOrWhiteSpace($TimestampServer)) {
	throw 'An RFC 3161 timestamp server is required for installer signing.'
}
$NormalizedThumbprint = ConvertTo-VeroScriptSigningThumbprint $CertificateThumbprint
$StoreArguments = @()
$Certificate = Get-Item -LiteralPath "Cert:\CurrentUser\My\$NormalizedThumbprint" -ErrorAction SilentlyContinue
if (-not $Certificate -or -not $Certificate.HasPrivateKey) {
	$Certificate = Get-Item -LiteralPath "Cert:\LocalMachine\My\$NormalizedThumbprint" -ErrorAction SilentlyContinue
	$StoreArguments = @('/sm')
}
if (-not $Certificate -or -not $Certificate.HasPrivateKey -or
	-not @($Certificate.EnhancedKeyUsageList | Where-Object { $_.ObjectId.Value -eq '1.3.6.1.5.5.7.3.3' })) {
	throw "Eligible code-signing certificate with private key not found: $NormalizedThumbprint"
}
$SignTool = Get-VeroScriptSignTool
& $SignTool sign /s My @StoreArguments /sha1 $NormalizedThumbprint /fd SHA256 /tr $TimestampServer /td SHA256 $fullPath | Out-Host
if ($LASTEXITCODE -ne 0) {
	throw "SignTool did not produce a timestamped installer signature: $fullPath"
}
Assert-VeroScriptAuthenticode $fullPath $NormalizedThumbprint
Write-Host "Signed installer: $fullPath" -ForegroundColor Green
