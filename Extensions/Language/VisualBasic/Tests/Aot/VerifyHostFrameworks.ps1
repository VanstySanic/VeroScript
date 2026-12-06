# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

param(
	[Parameter(Mandatory)][string]$ToolAssembly,
	[Parameter(Mandatory)][string]$RuntimeExecutable,
	[Parameter(Mandatory)][string]$OfflineFeed,
	[Parameter(Mandatory)][string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$ToolAssembly = (Resolve-Path -LiteralPath $ToolAssembly).Path
$RuntimeExecutable = (Resolve-Path -LiteralPath $RuntimeExecutable).Path
$OfflineFeed = (Resolve-Path -LiteralPath $OfflineFeed).Path
if (Test-Path -LiteralPath $OutputDirectory) {
	throw "AOT test output already exists: $OutputDirectory"
}
$root = (New-Item -ItemType Directory -Path $OutputDirectory).FullName
$bindings = Join-Path $root 'bindings'
$hostSource = Join-Path $PSScriptRoot 'Bindings/Scalar.vb'
$scriptSource = Join-Path $PSScriptRoot 'BoundEntry.vs'

function Invoke-Dotnet {
	& dotnet @args
	if ($LASTEXITCODE -ne 0) {
		throw "dotnet exited with code $LASTEXITCODE."
	}
}

Invoke-Dotnet $ToolAssembly bind --catalog-only --aot-bridge --out $bindings $hostSource
$catalog = Join-Path $bindings 'bindings.json'
$bridge = Join-Path $bindings 'Bindings.Aot.g.cs'

foreach ($framework in 'net8.0', 'net9.0', 'net10.0') {
	$directory = Join-Path $root $framework
	$hostDirectory = (New-Item -ItemType Directory -Path "$directory/host" -Force).FullName
	$consumer = (New-Item -ItemType Directory -Path "$directory/consumer").FullName
	$generated = Join-Path $directory 'generated'
	$hostProject = Join-Path $hostDirectory 'Scalar.vbproj'
	$consumerProject = Join-Path $consumer 'Consumer.vbproj'
	Copy-Item -LiteralPath $hostSource -Destination $hostDirectory
	@"
<Project Sdk="Microsoft.NET.Sdk">
	<PropertyGroup>
		<TargetFramework>$framework</TargetFramework>
		<RootNamespace></RootNamespace>
		<OptionStrict>On</OptionStrict>
	</PropertyGroup>
</Project>
"@ | Set-Content -LiteralPath $hostProject -Encoding utf8
	$selection = @()
	if ($framework -ne 'net8.0') {
		$selection = @('--target-framework', $framework)
	}
	$arguments = @($ToolAssembly, 'aot', '--runtime', $RuntimeExecutable, '--out', $generated,
		'--name', 'HostedScript', '--binding-catalog', $catalog, '--bridge', $bridge,
		'--host-project', $hostProject) + $selection + @($scriptSource)
	Invoke-Dotnet @arguments

	$project = [xml](Get-Content -LiteralPath "$generated/VeroScript.HostedScript.csproj" -Raw)
	if ($project.Project.PropertyGroup.TargetFramework -ne $framework) {
		throw "The generated AOT project did not target $framework."
	}
	@"
<Project Sdk="Microsoft.NET.Sdk">
	<PropertyGroup>
		<TargetFramework>$framework</TargetFramework>
		<OutputType>Exe</OutputType>
		<OptionStrict>On</OptionStrict>
	</PropertyGroup>
	<ItemGroup>
		<ProjectReference Include="../generated/VeroScript.HostedScript.csproj" />
	</ItemGroup>
</Project>
"@ | Set-Content -LiteralPath $consumerProject -Encoding utf8
	@'
Imports VeroScript.Generated
Module Program
	Function Main() As Integer
		Dim input = Console.InputEncoding
		Dim output = Console.OutputEncoding
		Try
			Console.InputEncoding = Text.Encoding.Unicode
			Console.OutputEncoding = Text.Encoding.Unicode
			Return If(HostedScriptEntry.Run() = 42 AndAlso HostCounter.Existing().Current = 14, 0, 1)
		Finally
			Console.InputEncoding = input
			Console.OutputEncoding = output
		End Try
	End Function
End Module
'@ | Set-Content -LiteralPath "$consumer/Program.vb" -Encoding utf8

	Invoke-Dotnet restore $consumerProject --source $OfflineFeed '-p:NuGetAudit=false' '-m:1' --verbosity quiet
	Invoke-Dotnet build $consumerProject --no-restore -c Release '-m:1' --nologo --verbosity quiet
	Invoke-Dotnet "$consumer/bin/Release/$framework/Consumer.dll"
	Write-Output "VB AOT host project and consumer passed on $framework."
}

foreach ($framework in 'net7.0', 'net8.0;net9.0') {
	$rejected = Join-Path $root 'invalid'
	& dotnet $ToolAssembly aot --runtime $RuntimeExecutable --out $rejected --target-framework $framework $scriptSource
	if ($LASTEXITCODE -ne 2 -or (Test-Path -LiteralPath $rejected)) {
		throw "Invalid target framework was accepted: $framework"
	}
}
exit 0
