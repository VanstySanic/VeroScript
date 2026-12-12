# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build the Android GUI/RmlUi/SDL3 verification APK, verify 16 KiB alignment, and optionally run on an Android target."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time


PROJECT = Path(__file__).resolve().parent
REPO = PROJECT.parents[6]
PACKAGE = "com.vanstysanic.veroscript.guiapp"
ACTIVITY = f"{PACKAGE}/.VeroScriptGuiActivity"


def main() -> None:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--sdl3-sdk", type=Path, help="Staged VeroScriptSdl3MobileSDK root (supplies android/java and libVeroScriptSdl3.so)")
	parser.add_argument("--rmlui-sdk", type=Path, help="Staged VeroScriptRmlUiMobileSDK root")
	parser.add_argument("--font-backend-sdk", type=Path, help="Staged VeroScriptFontBackendMobileSDK root")
	parser.add_argument("--stb-sdk", type=Path, help="Staged VeroScriptStbMobileSDK root")
	parser.add_argument("--sdk", type=Path, default=os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT"))
	parser.add_argument("--gradle", default="gradle")
	parser.add_argument("--java-home", type=Path)
	parser.add_argument("--serial", help="Optional explicit adb device/emulator serial for runtime launch")
	parser.add_argument("--debug", action="store_true")
	parser.add_argument("--out", type=Path, required=True)
	args = parser.parse_args()

	if not args.sdk:
		parser.error("Provide --sdk or set ANDROID_HOME")
	gradle = shutil.which(args.gradle)
	if not gradle:
		parser.error(f"Cannot find Gradle executable: {args.gradle}")
	sdk = Path(args.sdk).resolve()
	suffix = ".exe" if os.name == "nt" else ""
	adb = sdk / "platform-tools" / ("adb" + suffix)
	zipalign = sdk / "build-tools/35.0.0" / ("zipalign" + suffix)
	if not zipalign.is_file():
		parser.error(f"Missing Android SDK zipalign: {zipalign}")

	output = args.out.resolve()
	output.mkdir(parents=True, exist_ok=True)
	env = os.environ.copy()
	env["ANDROID_HOME"] = str(sdk)
	if args.java_home:
		env["JAVA_HOME"] = str(args.java_home.resolve())

	variant = "debug" if args.debug else "release"
	cmd = [gradle, "--project-dir", str(PROJECT), "--no-daemon", "--console=plain"]
	for prop, value in (
		("veroscriptSdl3Sdk", args.sdl3_sdk),
		("veroscriptRmlUiSdk", args.rmlui_sdk),
		("veroscriptFontBackendSdk", args.font_backend_sdk),
		("veroscriptStbSdk", args.stb_sdk),
	):
		if value is not None:
			cmd.append(f"-P{prop}={value.resolve()}")
	cmd.append("assemble" + variant.capitalize())

	with (output / "build.log").open("wb") as log:
		subprocess.run(cmd, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)

	apks = list((PROJECT / "build/outputs/apk" / variant).glob("*.apk"))
	if len(apks) != 1:
		raise RuntimeError(f"Expected one {variant} APK: {apks}")
	apk = output / f"gui-app-{variant}.apk"
	shutil.copy2(apks[0], apk)

	subprocess.run([str(zipalign), "-c", "-P", "16", "-v", "4", str(apk)], check=True)
	sys.path.insert(0, str(REPO / "Resources/Tools/Packaging"))
	from veroscript_mobile_release import verify_android_zip_alignment
	alignment = verify_android_zip_alignment(apk)

	receipt = {
		"platform": "android",
		"variant": variant,
		"apkSha256": hashlib.sha256(apk.read_bytes()).hexdigest(),
		"zipAligned16K": True,
		"nativeLibraries": alignment,
		"ranOnTarget": False,
		"runtimeReceipt": None,
	}

	if args.serial:
		device = [str(adb), "-s", args.serial]
		subprocess.run(device + ["uninstall", PACKAGE], check=False)
		subprocess.run(device + ["install", str(apk)], check=True)
		subprocess.run(device + ["logcat", "-c"], check=True)
		subprocess.run(device + ["shell", "am", "start", "-n", ACTIVITY], check=True)
		deadline = time.monotonic() + 45
		runtime_json = None
		while time.monotonic() < deadline:
			logcat = subprocess.run(device + ["logcat", "-d", "-s", "VeroScriptGuiApp:I"], capture_output=True, text=True).stdout
			for line in logcat.splitlines():
				if "VEROSCRIPT_GUI_RECEIPT=" in line:
					runtime_json = json.loads(line.split("VEROSCRIPT_GUI_RECEIPT=", 1)[1].strip())
					break
			if runtime_json is not None:
				break
			time.sleep(0.5)
		if runtime_json is None:
			raise RuntimeError("Android GUI app did not emit VEROSCRIPT_GUI_RECEIPT")
		receipt["ranOnTarget"] = True
		receipt["runtimeReceipt"] = runtime_json

	(output / "gui-app-receipt.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
	print(output / "gui-app-receipt.json")


if __name__ == "__main__":
	main()
