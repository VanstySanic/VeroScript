# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build the Visual Basic NuGet libraries, tool and symbol packages."""

import argparse
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile


ROOT = Path(__file__).resolve().parents[3]
PACKAGE_IDS = (
	"VeroScript.VisualBasic",
	"VeroScript.VisualBasicAot",
	"VeroScript.VisualBasicBindGen",
	"VeroScript.VisualBasicFrontend",
	"VeroScript.VisualBasicTools",
	"VeroScript.VisualBasicTranspiler",
)


def package_version(value: str) -> str:
	if not re.fullmatch(r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)", value):
		raise argparse.ArgumentTypeError(f"Expected a stable package version, got {value!r}.")
	return value


def verify_mobile_nuget(path: Path, version: str, csharp_version: str, include_mobile: bool) -> None:
	with zipfile.ZipFile(path) as archive:
		names = set(archive.namelist())
		nuspecs = [name for name in names if name.endswith(".nuspec") and "/" not in name]
		if len(nuspecs) != 1:
			raise ValueError(f"Expected one .nuspec in {path.name}")
		document = ET.fromstring(archive.read(nuspecs[0]))
		groups = [node for node in document.iter() if node.tag.split("}")[-1] == "group"]
		frameworks = [group.get("targetFramework", "") for group in groups]
		if "net8.0" not in frameworks or "net9.0" not in frameworks:
			raise ValueError(f"{path.name} must include net8.0 and net9.0 target frameworks")
		if include_mobile:
			android = [fw for fw in frameworks if re.fullmatch(r"net10\.0-android(?:\d+(?:\.\d+)*)?", fw)]
			ios = [fw for fw in frameworks if re.fullmatch(r"net10\.0-ios(?:\d+(?:\.\d+)*)?", fw)]
			if len(android) != 1 or len(ios) != 1 or len(frameworks) != 4:
				raise ValueError(f"{path.name} must include net8.0, net9.0, net10.0-android and net10.0-ios")
		for group in groups:
			framework = group.get("targetFramework", "")
			if not any(name.startswith(f"lib/{framework}/") and name.endswith(".dll") for name in names):
				raise ValueError(f"Missing assembly for {framework} in {path.name}")
			pins = {
				node.get("id"): node.get("version")
				for node in group
				if (node.get("id") or "") == "VeroScript.CSharp"
			}
			if pins != {"VeroScript.CSharp": f"[{csharp_version}]"}:
				raise ValueError(f"{path.name} ({framework}) must pin VeroScript.CSharp [{csharp_version}]")


def package(output: Path, nuget_config: Path, dotnet: str, version: str, csharp_version: str,
			include_mobile: bool = True) -> None:
	if output.exists() or output.is_symlink():
		raise ValueError(f"Choose a new package output directory: {output}")
	output.parent.mkdir(parents=True, exist_ok=True)
	solution = ROOT / "VeroScript.VisualBasic.slnx"
	properties = [
		f"-p:Version={version}",
		f"-p:VeroScriptSdkVersion={csharp_version}",
		"-p:VeroScriptSourceRoot=",
		f"-p:VeroScriptIncludeMobile={'true' if include_mobile else 'false'}",
		"-p:UseSharedCompilation=false",
		"-m:1",
	]
	with tempfile.TemporaryDirectory(prefix=".visualbasic-pack-", dir=output.parent) as path:
		work = Path(path)
		staged = work / "packages"
		build = ["--artifacts-path", str(work / "build"), "--disable-build-servers", *properties]
		subprocess.run(
			[dotnet, "restore", str(solution), "--configfile", str(nuget_config),
			 "--packages", str(work / "nuget"), *build],
			cwd=ROOT, check=True,
		)
		subprocess.run(
			[dotnet, "pack", str(solution), "--no-restore", "--configuration", "Release",
			 "--output", str(staged), *build],
			cwd=ROOT, check=True,
		)
		expected = {
			f"{package_id}.{version}.{suffix}"
			for package_id in PACKAGE_IDS
			for suffix in ("nupkg", "snupkg")
		}
		actual = {entry.name for entry in staged.iterdir() if entry.is_file()}
		if actual != expected:
			raise ValueError(
				f"Unexpected package inventory. Missing: {sorted(expected - actual)}. "
				f"Extra: {sorted(actual - expected)}."
			)
		verify_mobile_nuget(staged / f"VeroScript.VisualBasic.{version}.nupkg", version, csharp_version, include_mobile)
		staged.rename(output)


def main() -> None:
	configured_version = ET.parse(ROOT / "Directory.Build.props").findtext("PropertyGroup/VersionPrefix", "")
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--output", type=Path, required=True, help="New NuGet package output directory")
	parser.add_argument("--nuget-config", type=Path, required=True, help="NuGet configuration with matching C# packages")
	parser.add_argument("--dotnet", default="dotnet")
	parser.add_argument("--version", type=package_version, default=configured_version)
	parser.add_argument("--csharp-version", type=package_version)
	parser.add_argument("--no-mobile", action="store_true",
		help="Disable net10.0-android and net10.0-ios targets (desktop-only build)")
	args = parser.parse_args()
	try:
		package(args.output.absolute(), args.nuget_config.resolve(strict=True),
				args.dotnet, args.version, args.csharp_version or args.version,
				include_mobile=not args.no_mobile)
	except (OSError, ValueError, subprocess.CalledProcessError) as error:
		parser.exit(1, f"{error}\n")


if __name__ == "__main__":
	main()
