# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build the Visual Basic NuGet libraries, tool and symbol packages."""

import argparse
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET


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


def package(output: Path, nuget_config: Path, dotnet: str, version: str, csharp_version: str) -> None:
    if output.exists() or output.is_symlink():
        raise ValueError(f"Choose a new package output directory: {output}")
    output.parent.mkdir(parents=True, exist_ok=True)
    solution = ROOT / "VeroScript.VisualBasic.slnx"
    properties = [
        f"-p:Version={version}",
        f"-p:VeroScriptSdkVersion={csharp_version}",
        "-p:VeroScriptSourceRoot=",
        "-p:VeroScriptIncludeMobile=false",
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
        staged.rename(output)


def main() -> None:
    configured_version = ET.parse(ROOT / "Directory.Build.props").findtext("PropertyGroup/VersionPrefix", "")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True, help="New NuGet package output directory")
    parser.add_argument("--nuget-config", type=Path, required=True, help="NuGet configuration with matching C# packages")
    parser.add_argument("--dotnet", default="dotnet")
    parser.add_argument("--version", type=package_version, default=configured_version)
    parser.add_argument("--csharp-version", type=package_version)
    args = parser.parse_args()
    try:
        package(args.output.absolute(), args.nuget_config.resolve(strict=True),
                args.dotnet, args.version, args.csharp_version or args.version)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
