#Requires -Version 5.1
# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

# Builds a tiny unsigned apphost fixture. No installation or release publication is performed.
param([string]$PythonExecutable = 'python')
$ErrorActionPreference = 'Stop'
$Repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../../../..'))
$Installer = Join-Path $Repo 'VeroScriptInstaller'
$Fixture = Join-Path $Repo ('.tmp/installer-host-identity-' + [guid]::NewGuid().ToString('N'))
$Source = Join-Path $Fixture 'source'
$Bundle = Join-Path $Fixture 'bundle'
$Archive = Join-Path $Fixture 'bundle.zip'
$Maintenance = Join-Path $Fixture 'maintenance'
$Download = Join-Path $Fixture 'download'
$ProductVersion = '8.4.2'
$App = Join-Path $Installer 'App/VeroScriptInstaller.csproj'
$Tool = Join-Path $Installer 'Tool/VeroScriptInstaller.Tool.csproj'
$Definition = Join-Path $Installer 'Resources/Examples/Products/custom-product.example.json'
$ExpectedAssemblyVersion = ([xml](Get-Content -LiteralPath $App -Raw)).Project.PropertyGroup.Version | Select-Object -First 1
New-Item -ItemType Directory -Path $Source -ErrorAction Stop | Out-Null
[IO.File]::WriteAllText((Join-Path $Source 'product.dat'), 'test payload')

function Invoke-CheckedDotNet([string[]]$Arguments)
{
	& dotnet @Arguments
	if ($LASTEXITCODE -ne 0) { throw "dotnet $($Arguments[0]) failed." }
}

Push-Location -LiteralPath $Installer
try
{
	$SDK = ((& dotnet --version) | Out-String).Trim()
	if ($LASTEXITCODE -ne 0 -or $SDK -notlike '10.*') { throw 'Fixture requires the installer .NET 10 SDK.' }
	$Serial = @('-m:1','-p:UseSharedCompilation=false','-p:RestoreDisableParallel=true','--disable-build-servers')
	Invoke-CheckedDotNet (@('build',$Tool,'-c','Release') + $Serial)
	$ToolDll = Join-Path $Installer 'Tool/bin/Release/net10.0/veroscript-installer-tool.dll'
	Invoke-CheckedDotNet @($ToolDll,'build-bundle','--output',$Bundle,'--version',$ProductVersion,
		'--definition',$Definition,'--source-core',$Source,'--platform','windows','--architecture','x64')
	Invoke-CheckedDotNet @($ToolDll,'pack-bundle','--bundle',$Bundle,'--output',$Archive)
	$Publish = @('publish',$App,'-c','Release','-r','win-x64','--self-contained','true') + $Serial
	Invoke-CheckedDotNet ($Publish + @('-o',$Maintenance))
	$Helper = Join-Path $Maintenance 'VeroScriptInstaller.exe'
	Invoke-CheckedDotNet ($Publish + @("-p:InstallerBundleArchive=$Archive","-p:InstallerMaintenanceExecutable=$Helper",'-o',$Download))
	$Outer = Join-Path $Download 'VeroScriptInstaller.exe'
	foreach ($TestArgument in @('--verify-localization','--verify-embedded-bundle'))
	{
		$Process = Start-Process -FilePath $Outer -ArgumentList $TestArgument -PassThru -Wait -WindowStyle Hidden
		if ($Process.ExitCode -ne 0) { throw "Installer fixture $TestArgument failed ($($Process.ExitCode))." }
	}
	$AssemblyVersion = (Get-Item -LiteralPath $Outer).VersionInfo.ProductVersion
	$Manifest = Get-Content -LiteralPath (Join-Path $Bundle 'manifest.json') -Raw | ConvertFrom-Json
	if ($AssemblyVersion -ne $ExpectedAssemblyVersion -or $AssemblyVersion -eq $ProductVersion -or
		$Manifest.productVersion -ne $ProductVersion) { throw 'Installer and payload version identities were conflated.' }
	$Verifier = Join-Path $PSScriptRoot '../veroscript_installer.py'
	$Extracted = Join-Path $Fixture 'verified-maintenance.exe'
	& $PythonExecutable -B $Verifier $Outer win-x64 $Extracted --required
	if ($LASTEXITCODE -ne 0) { throw 'Independent apphost verification failed.' }
	$HelperHash = (Get-FileHash -LiteralPath $Helper -Algorithm SHA256).Hash
	if ((Get-FileHash -LiteralPath $Extracted -Algorithm SHA256).Hash -ne $HelperHash) { throw 'Maintenance executable changed inside the apphost.' }
	$Evidence = [ordered]@{
		sdk=$SDK; target='win-x64'; installerAssemblyVersion=$AssemblyVersion; payloadVersion=$Manifest.productVersion
		installerBytes=(Get-Item -LiteralPath $Outer).Length
		installerSha256=(Get-FileHash -LiteralPath $Outer -Algorithm SHA256).Hash.ToLowerInvariant()
		maintenanceSha256=$HelperHash.ToLowerInvariant(); fixturePath=$Fixture
	}
	$Evidence | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $Fixture 'evidence.json') -Encoding UTF8
	$Evidence | ConvertTo-Json -Compress
}
finally
{
	Pop-Location
}
