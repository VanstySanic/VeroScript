# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build the iOS GUI/RmlUi/SDL3 verification app for one slice and optionally launch it on an iOS Simulator."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import platform
import re
import subprocess
import time
import uuid


PROJECT = Path(__file__).resolve().parent
SLICES = {
	"device-arm64": ("iphoneos", "arm64"),
	"simulator-arm64": ("iphonesimulator", "arm64"),
	"simulator-x86-64": ("iphonesimulator", "x86_64"),
}


def main() -> None:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--slice", choices=SLICES, required=True)
	parser.add_argument("--sdk-prefix", type=Path, action="append", default=[],
		help="Optional staged mobile native SDK root (Sdl3, RmlUi, FontBackend, Stb)")
	parser.add_argument("--cmake", default="cmake")
	parser.add_argument("--out", type=Path, required=True)
	parser.add_argument("--device-set", type=Path, help="Dedicated CoreSimulator device set")
	parser.add_argument("--udid", type=uuid.UUID, help="Already booted host-native simulator UDID")
	args = parser.parse_args()

	if platform.system() != "Darwin":
		parser.error("Building the iOS GUI app requires macOS and Xcode")
	sdk, arch = SLICES[args.slice]
	simulator = sdk == "iphonesimulator"
	if (args.device_set is None) != (args.udid is None):
		parser.error("--device-set and --udid must be provided together")
	if args.udid and (not simulator or platform.machine() != arch):
		parser.error("Simulator execution requires the host-native simulator slice")

	output = args.out.resolve()
	output.mkdir(parents=True, exist_ok=True)
	build = output / "build"

	cmake_args = [
		args.cmake, "-S", str(PROJECT), "-B", str(build), "-G", "Xcode",
		"-DCMAKE_SYSTEM_NAME=iOS",
		"-DCMAKE_OSX_SYSROOT=" + sdk,
		"-DCMAKE_OSX_ARCHITECTURES=" + arch,
		"-DCMAKE_OSX_DEPLOYMENT_TARGET=15.0",
		"-DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO",
		"-DCMAKE_XCODE_ATTRIBUTE_ENABLE_BITCODE=NO",
	]
	if args.sdk_prefix:
		prefixes = ";".join(str(p.resolve()) for p in args.sdk_prefix)
		cmake_args.append("-DVEROSCRIPT_MOBILE_SDK_PREFIXES=" + prefixes)

	subprocess.run(cmake_args, check=True)
	subprocess.run([args.cmake, "--build", str(build), "--config", "Release", "--target", "VeroScriptIOSGuiApp", "--parallel", "4"], check=True)

	suffix = "-iphonesimulator" if simulator else "-iphoneos"
	app = build / ("Release" + suffix) / "VeroScriptIOSGuiApp.app"
	binary = app / "VeroScriptIOSGuiApp"
	if not binary.is_file():
		raise RuntimeError(f"Expected iOS GUI app binary: {binary}")

	archs = subprocess.check_output(["xcrun", "lipo", "-archs", str(binary)], text=True).strip().split()
	vtool = subprocess.check_output(["xcrun", "vtool", "-show-build", str(binary)], text=True)
	expected_platform = "IOSSIMULATOR" if simulator else "IOS"
	if (archs != [arch]
			or not re.search(rf"^\s*platform\s+{expected_platform}\s*$", vtool, re.MULTILINE)
			or not re.search(r"^\s*minos\s+15\.0(?:\.0)?\s*$", vtool, re.MULTILINE)):
		raise RuntimeError("Unexpected Mach-O platform/arch/minos for VeroScriptIOSGuiApp")

	receipt = {
		"platform": "ios",
		"slice": args.slice,
		"binarySha256": hashlib.sha256(binary.read_bytes()).hexdigest(),
		"linked": True,
		"ranOnSimulator": False,
		"ranOnPhysicalDevice": False,
		"runtimeReceipt": None,
	}

	if args.udid:
		simctl = ["xcrun", "simctl", "--set", str(args.device_set.resolve(strict=True))]
		udid = str(args.udid).upper()
		bundle = "dev.veroscript.tests.guiapp"
		subprocess.run(["codesign", "--force", "--sign", "-", str(app)], check=True)
		subprocess.run([*simctl, "install", udid, str(app)], check=True)
		try:
			subprocess.run([*simctl, "launch", udid, bundle], check=True)
			container = Path(subprocess.check_output([*simctl, "get_app_container", udid, bundle, "data"], text=True).strip())
			report = container / "Documents/gui-acceptance.json"
			deadline = time.monotonic() + 45
			while not report.is_file() and time.monotonic() < deadline:
				time.sleep(0.25)
			if not report.is_file():
				raise RuntimeError("iOS GUI app did not write Documents/gui-acceptance.json")
			receipt["ranOnSimulator"] = True
			receipt["runtimeReceipt"] = json.loads(report.read_text(encoding="utf-8"))
		finally:
			subprocess.run([*simctl, "uninstall", udid, bundle], check=False)

	(output / "gui-app-receipt.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
	print(output / "gui-app-receipt.json")


if __name__ == "__main__":
	main()
