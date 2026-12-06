# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import argparse
from pathlib import Path
import re
import subprocess


def constants(header):
	# bindgen does not evaluate the UINT*_C constructors in this public header.
	definitions = re.findall(r"^#define (VS_INTEROP_\w+)\s+([^\n]+)", header.replace("\\\n", " "), re.M)
	types = {}
	output = []
	for name, value in definitions:
		if name in {"VS_INTEROP_API", "VS_INTEROP_CALL"}:
			continue
		literal = re.fullmatch(r"UINT(32|64)_C\((\d+|0[xX][0-9a-fA-F]+)\)", value.strip())
		if literal:
			bits, value = literal.groups()
		else:
			terms = value.strip().removeprefix("(").removesuffix(")").split("|")
			terms = [term.strip() for term in terms]
			kinds = {types.get(term) for term in terms}
			if None in kinds or len(kinds) != 1:
				raise ValueError(f"unsupported public constant: {name} {value}")
			bits = kinds.pop()
			value = " | ".join(terms)
		types[name] = bits
		output.append(f"pub const {name}: u{bits} = {value};")
	return "\n".join(output) + "\n"


def main():
	parser = argparse.ArgumentParser()
	parser.add_argument("header", type=Path)
	parser.add_argument("--bindgen", default="bindgen")
	parser.add_argument("--check", action="store_true")
	args = parser.parse_args()
	version = subprocess.check_output([args.bindgen, "--version"], text=True).strip()
	if version != "bindgen 0.72.1":
		parser.error("bindgen-cli 0.72.1 is required")
	header = args.header.read_text(encoding="utf-8")
	output = subprocess.check_output(
	    [
	        args.bindgen, str(args.header.resolve()),
	        "--allowlist-item", "vs_interop_.*",
	        "--rust-target", "1.85",
	        "--rust-edition", "2024",
	        "--use-core", "--no-doc-comments", "--with-derive-default",
	        "--no-layout-tests", "--formatter", "prettyplease",
	        "--", "-x", "c", "-DVS_INTEROP_STATIC", "-Wno-pragma-once-outside-header",
	    ],
	    text=True,
	)
	declarations = set(re.findall(r"VS_INTEROP_CALL\s+(vs_interop_\w+)\s*\(", header))
	bindings = set(re.findall(r"pub fn (vs_interop_\w+)\(", output))
	if not declarations or declarations != bindings:
		parser.error(f"ABI symbol mismatch: {sorted(declarations ^ bindings)}")

	prefix = "// SPDX-FileCopyrightText: VanstySanic\n// SPDX-License-Identifier: MIT\n\n"
	files = {"bindings.rs": output, "constants.rs": constants(header)}
	source = Path(__file__).resolve().parents[2] / "VeroScriptRustSys/src"
	for name, body in files.items():
		path = source / name
		if args.check:
			if path.read_text(encoding="utf-8") != prefix + body:
				parser.error(f"bindings are out of date: {path}")
		else:
			path.write_bytes((prefix + body).encode("utf-8"))


if __name__ == "__main__":
	main()
