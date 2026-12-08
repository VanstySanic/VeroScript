# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Link an installed iOS SDK slice and optionally test it on one already booted simulator."""
from __future__ import annotations

import argparse
import hashlib
import io
import json
from pathlib import Path
import platform
import plistlib
import re
import shutil
import subprocess
import time
import uuid
import zipfile


PROJECT = Path(__file__).resolve().parent
SLICES = {
	"device-arm64": ("iphoneos", "arm64"),
	"simulator-arm64": ("iphonesimulator", "arm64"),
	"simulator-x86-64": ("iphonesimulator", "x86_64"),
}


def fixtures(package: Path) -> tuple[bytes, bytes]:
	data = package.read_bytes()
	# Extract the CLI's internal image as a separate regression for AOT consumers.
	with zipfile.ZipFile(io.BytesIO(data)) as archive:
		manifest = json.loads(archive.read("veroscript-app.json"))
		entry = manifest["entry"]
		if (manifest["format"] != "veroscript-application" or manifest["platform"] != "portable"
				or entry["kind"] != "compiled-image"):
			raise ValueError("Use the portable compiled ZIP from veroscript --emit-package")
		image = archive.read(entry["path"])
	if not image.startswith(b"VSPK"):
		raise ValueError("The compiled ZIP does not contain a Core image")
	return data, image


def main() -> None:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--sdk", type=Path, required=True, help="Installed iOS SDK root")
	parser.add_argument("--slice", choices=SLICES, required=True)
	parser.add_argument("--vsapp", type=Path, required=True, help="CLI output for the adjacent application.vs")
	parser.add_argument("--out", type=Path, required=True)
	parser.add_argument("--peer-exchange", type=Path, help="Also exercise the shared PeerExchange.vs on a P2P-enabled SDK")
	parser.add_argument("--device-set", type=Path, help="Dedicated CoreSimulator device set")
	parser.add_argument("--udid", type=uuid.UUID, help="Explicitly selected, already booted simulator")
	args = parser.parse_args()
	sdk, arch = SLICES[args.slice]
	simulator = sdk == "iphonesimulator"
	if platform.system() != "Darwin":
		parser.error("Linking requires macOS and Xcode")
	if (args.device_set is None) != (args.udid is None) or args.udid and (not simulator or platform.machine() != arch):
		parser.error("Runtime mode needs a private device set, a UDID, and the host-native simulator slice")
	if args.device_set:
		device_set = args.device_set.resolve(strict=True)
		default_set = (Path.home() / "Library/Developer/CoreSimulator/Devices").resolve()
		if device_set == default_set or device_set.is_relative_to(default_set) or default_set.is_relative_to(device_set):
			parser.error("Use a dedicated simulator device set")
		simctl = ["xcrun", "simctl", "--set", device_set]
		udid = str(args.udid).upper()

	output = args.out.resolve()
	output.mkdir(parents=True, exist_ok=False)

	def command(name, arguments, timeout=90):
		result = subprocess.run(list(map(str, arguments)), capture_output=True, text=True, timeout=timeout)
		(output / (name + ".log")).write_text(result.stdout + result.stderr, encoding="utf-8")
		result.check_returncode()
		return result.stdout.strip()

	data, image = fixtures(args.vsapp)
	peer_script = args.peer_exchange.read_bytes() if args.peer_exchange else None
	if peer_script == b"":
		raise ValueError("PeerExchange.vs is empty")
	framework = args.sdk.resolve(strict=True) / "VeroScriptIOS.xcframework"
	info = plistlib.loads((framework / "Info.plist").read_bytes())
	library, = (item for item in info["AvailableLibraries"] if item["SupportedPlatform"] == "ios"
		and (item.get("SupportedPlatformVariant") == "simulator") == simulator and arch in item["SupportedArchitectures"])
	slice_root = framework / library["LibraryIdentifier"]
	archive = slice_root / library["LibraryPath"]
	headers = slice_root / library["HeadersPath"]
	with archive.open("rb") as stream:
		archive_sha = hashlib.file_digest(stream, "sha256").hexdigest()

	app = output / "ApplicationSmoke.app"
	app.mkdir()
	bundle = "dev.veroscript.tests.application." + uuid.uuid4().hex
	info = {
		"CFBundleIdentifier": bundle, "CFBundleExecutable": "ApplicationSmoke", "CFBundleName": "VeroScript Application Smoke",
		"CFBundleVersion": "1", "CFBundleShortVersionString": "1.0", "CFBundlePackageType": "APPL",
		"CFBundleSupportedPlatforms": ["iPhoneSimulator" if simulator else "iPhoneOS"],
		"MinimumOSVersion": "15.0", "UIDeviceFamily": [1, 2], "UILaunchScreen": {},
	}
	if peer_script is not None:
		info["NSLocalNetworkUsageDescription"] = "Verify that the test app can exchange messages between local peers."
		(app / "PeerExchange.vs").write_bytes(peer_script)
	(app / "Info.plist").write_bytes(plistlib.dumps(info))
	(app / "application.vsapp").write_bytes(data)
	(app / "application.vspk").write_bytes(image)
	shutil.copytree(args.sdk / "assets/stdlib", app / "stdlib")
	target = f"{arch}-apple-ios15.0" + ("-simulator" if simulator else "")
	root = command("sdk-root", ["xcrun", "--sdk", sdk, "--show-sdk-path"])
	command("link-objcxx", ["xcrun", "--sdk", sdk, "clang++", "-target", target, "-isysroot", root,
		"-std=c++17", "-fobjc-arc", "-I", headers, PROJECT / "Smoke.mm", archive, "-framework", "Foundation",
		"-framework", "UIKit", "-Wl,-no_adhoc_codesign", "-o", app / "ApplicationSmoke"])
	command("link-swift", ["xcrun", "--sdk", sdk, "swiftc", "-target", target, "-sdk", root, "-I", headers,
		"-module-cache-path", output / "swift-cache", PROJECT / "Consumer.swift", archive, "-framework", "Foundation",
		"-lc++", "-Xlinker", "-no_adhoc_codesign", "-o", output / "swift-consumer"])
	for binary in (app / "ApplicationSmoke", output / "swift-consumer"):
		archs = command(binary.name + "-arch", ["xcrun", "lipo", "-archs", binary])
		build = command(binary.name + "-target", ["xcrun", "vtool", "-show-build", binary])
		expected_platform = "IOSSIMULATOR" if simulator else "IOS"
		if (archs.split() != [arch] or not re.search(rf"^\s*platform\s+{expected_platform}\s*$", build, re.MULTILINE)
				or not re.search(r"^\s*minos\s+15\.0(?:\.0)?\s*$", build, re.MULTILINE)):
			raise RuntimeError("Linked consumer has an unexpected Mach-O target")
	receipt = {"slice": args.slice, "archiveSha256": archive_sha, "cliApplicationSha256": hashlib.sha256(data).hexdigest(),
		"objcxxLinked": True, "swiftLinked": True, "ranOnSimulator": False, "ranOnPhysicalDevice": False}

	expected_checks = ["cli-zip", "core-image", "invalid-zip"]
	if peer_script is not None:
		receipt["peerExchangeSha256"] = hashlib.sha256(peer_script).hexdigest()
		expected_checks.extend(("p2p-default-off", "p2p-text-binary", "p2p-reopen"))

	def save():
		(output / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")

	save()
	if args.udid:
		devices = json.loads(command("devices", [*simctl, "list", "-j", "devices", "booted"]))["devices"]
		if not any(d["udid"].upper() == udid and d["state"] == "Booted" and d.get("isAvailable")
				for runtime, entries in devices.items() if runtime.startswith("com.apple.CoreSimulator.SimRuntime.iOS-") for d in entries):
			raise RuntimeError("Expected an already booted iOS simulator in the private set")
		command("ad-hoc-sign", ["codesign", "--sign", "-", app])
		command("install", [*simctl, "install", udid, app])
		try:
			command("launch", [*simctl, "launch", udid, bundle])
			container = Path(command("container", [*simctl, "get_app_container", udid, bundle, "data"]))
			report = container / "Documents/acceptance.json"
			deadline = time.monotonic() + (60 if peer_script is not None else 30)
			while not report.is_file() and time.monotonic() < deadline:
				time.sleep(0.25)
			if not report.is_file():
				raise RuntimeError("The simulator app did not write its acceptance report")
			receipt.update(ranOnSimulator=True, result=json.loads(report.read_bytes()))
			save()
			if receipt["result"] != {"passed": True, "checks": expected_checks}:
				raise RuntimeError("The iOS runtime rejected an application fixture check")
		finally:
			command("uninstall", [*simctl, "uninstall", udid, bundle], timeout=30)


if __name__ == "__main__":
	main()
