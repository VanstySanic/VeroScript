# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Verify desktop VM selection from a relocated product and explicit paths."""
import argparse
from io import BytesIO
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "VeroScriptTooling/Private/Tests"))
from VeroScriptLspInteractionTests import frame, read_frame
from VeroScriptLspResponsivenessTest import Client
from VeroScriptScriptExtensionsInteractionTests import EXTENSION


def dap_launch(command, root):
	def request(seq, name, **arguments):
		return frame({"type": "request", "seq": seq, "command": name, "arguments": arguments})

	exchange = request(1, "initialize", adapterID="veroscript", locale="en-US")
	exchange += request(2, "launch", source="int main(){return 7;}",
		fileLabel=str(root / "debug.vs"), stopOnEntry=True)
	exchange += request(3, "disconnect", terminateDebuggee=False)
	result = subprocess.run(command, cwd=root, input=exchange, capture_output=True, timeout=30)
	assert result.returncode == 0, result.stderr
	stream = BytesIO(result.stdout)
	replies = {}
	while stream.tell() < len(result.stdout):
		message = read_frame(stream)
		if message["type"] == "response":
			replies[message["request_seq"]] = message
	assert replies[1]["success"], replies
	return replies[2]


def completions(client, root, name, source):
	uri = (root / name).as_uri()
	client.send("textDocument/didOpen", {"textDocument": {
		"uri": uri, "languageId": "veroscript", "version": 1, "text": source}})
	line = source.splitlines()[-1]
	caret = line.index("Re;") + 2
	return client.result(client.request("textDocument/completion", {
		"textDocument": {"uri": uri}, "position": {"line": source.count("\n"), "character": caret}
	}))[0]["items"]


def lsp_checks(command, root, expected_extension, diagnostic=None):
	client = Client(command, root)
	try:
		client.result(client.request("initialize", {"rootUri": root.as_uri(), "locale": "en-US"}))
		client.send("initialized")
		plain = "struct Sample { int Read(){return 7;} };\nvoid main(){Sample value=Sample();value.Re;}"
		assert any(item["label"] == "Read" for item in completions(client, root, "plain.vs", plain))
		source = 'import compiler "./extension.vs";\nvoid main(){Generated value=Generated();value.Re;}'
		items = completions(client, root, "processed.vs", source)
		assert any(item["label"] == "Read" for item in items) == expected_extension, items
		if diagnostic:
			uri = (root / "processed.vs").as_uri()
			messages = [item["message"] for entry in client.diagnostics if entry["uri"] == uri
				for item in entry["diagnostics"]]
			assert any(diagnostic in message for message in messages), messages
	finally:
		try:
			client.close()
		finally:
			if client.process.poll() is None:
				client.process.kill()
				client.process.wait(timeout=5)


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	for name in ("cli", "dap", "lsp", "vm", "incompatible", "hooks", "stdlib"):
		parser.add_argument("--" + name, type=Path, required=True)
	args = parser.parse_args()
	with tempfile.TemporaryDirectory(prefix="vero-desktop-vm-") as directory:
		root = Path(directory)
		product, project = root / "relocated product", root / "project"
		product.mkdir()
		project.mkdir()
		(product / "Vm").mkdir()
		shutil.copytree(args.stdlib, product / "stdlib")
		cli, dap, lsp = (str(shutil.copy2(path, product / path.name)) for path in (args.cli, args.dap, args.lsp))
		vm = product / "Vm" / args.vm.name
		explicit = root / "VM 显式"
		explicit.mkdir()
		explicit_vm = Path(shutil.copy2(args.vm, explicit / args.vm.name))
		literal_none = project / "none"
		literal_none.mkdir()
		shutil.copy2(args.vm, literal_none / args.vm.name)
		(project / "extension.vs").write_text(EXTENSION, encoding="utf-8")
		hooks, archive = root / "hooks", root / "hooks.vspkg"
		shutil.copytree(args.hooks, hooks)
		manifest_path = hooks / "veroscript-package.json"
		manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
		manifest["install"]["hooks"].append({"phase": "pre-uninstall", "path": "install.vs", "entry": "uninstall"})
		manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
		with (hooks / "install.vs").open("a", encoding="utf-8") as source:
			source.write("\nexport void uninstall(std::package::install_context context){}\n")

		def run(*command, success=True, cwd=project):
			result = subprocess.run([cli, *map(str, command)], cwd=cwd,
				capture_output=True, text=True, encoding="utf-8", timeout=40)
			assert (result.returncode == 0) == success, (command, result.stdout, result.stderr)
			return result

		def install(*options, success=True):
			return run("install", archive, "--offline", "--allow-hooks", '--input=title="VM fixture"',
				*options, success=success)

		def check_recovery():
			assert not (project / "veroscript-project.json").exists()
			assert not (project / "veroscript.lock").exists()

		(project / "ordinary.vs").write_text("int main(){return 0;}", encoding="utf-8")
		(project / "library.vs").write_text("export int answer(){return 42;}", encoding="utf-8")
		(project / "compile-processed.vs").write_text(
			'import compiler "./extension.vs";\nint main(){return Generated().Read() - 7;}', encoding="utf-8")
		run("env", "--json")
		run("--check", "ordinary.vs")
		run("--emit-package", "ordinary.vslib", "library.vs")
		assert (project / "ordinary.vslib").is_file()
		assert "VM backend path" in run("ordinary.vs", success=False).stderr
		assert "VM backend path" in run("--check", "compile-processed.vs", success=False).stderr
		run("pack", hooks, "--output", archive)
		assert "[hook-vm]" in install(success=False).stderr
		check_recovery()
		missing = dap_launch([dap], project)
		assert not missing["success"] and "VM backend path" in str(missing), missing
		lsp_checks([lsp], project, False)

		shutil.copy2(args.incompatible, vm)
		run("--check", "ordinary.vs")
		mismatch = install(success=False).stderr
		assert "[hook-vm]" in mismatch and "ABI is incompatible" in mismatch, mismatch
		check_recovery()
		mismatch = dap_launch([dap], project)
		assert not mismatch["success"] and "ABI is incompatible" in str(mismatch), mismatch
		lsp_checks([lsp], project, False)

		disabled = install("--vm-backend=none", success=False).stderr
		assert "[hook-vm]" in disabled and "VM backend is disabled" in disabled, disabled
		check_recovery()
		disabled = dap_launch([dap, "--vm-backend", "none"], project)
		assert not disabled["success"] and "VM backend is disabled" in str(disabled), disabled
		lsp_checks([lsp, "--vm-backend=none"], project, False, "VM backend is disabled")

		install("--vm-backend", Path("..") / explicit_vm.relative_to(root))
		generated = project / ".veroscript/generated"
		assert any(path.read_text(encoding="utf-8").strip() == "VM fixture" for path in generated.rglob("title.txt"))
		assert dap_launch([dap, f"--vm-backend={explicit_vm}"], project)["success"]
		lsp_checks([lsp, "--vm-backend", str(explicit)], project, True)

		lock = (project / "veroscript.lock").read_bytes()
		uninstall = ("uninstall", manifest["name"], "--offline", "--allow-hooks")
		assert "ABI is incompatible" in run(*uninstall, success=False).stderr
		assert (project / "veroscript.lock").read_bytes() == lock
		disabled = run(*uninstall, "--vm-backend", "none", success=False).stderr
		assert "[hook-vm]" in disabled and "VM backend is disabled" in disabled, disabled
		assert (project / "veroscript.lock").read_bytes() == lock
		run(*uninstall, "--vm-backend=./none")
		assert dap_launch([dap, "--vm-backend=./none"], project)["success"]
		lsp_checks([lsp, "--vm-backend=./none"], project, True)

		shutil.copy2(args.vm, vm)
		install("--vm-backend=none", "--vm-backend", "auto")
		run(*uninstall, "--vm-backend=vs-bytecode")
		install()
		assert dap_launch([dap], project)["success"]
		assert dap_launch([dap, "--vm-backend=none", "--vm-backend=auto"], project)["success"]
		lsp_checks([lsp, "--vm-backend=vs-bytecode"], project, True)
		run("--check", "compile-processed.vs")
		run("ordinary.vs")

		plain_archive = root / "plain.vspkg"
		plain_manifest = dict(manifest, name="example-vm-free")
		del plain_manifest["install"]
		manifest_path.write_text(json.dumps(plain_manifest), encoding="utf-8")
		run("pack", hooks, "--output", plain_archive)
		plain_project = root / "plain project"
		plain_project.mkdir()
		run("install", plain_archive, "--offline", "--allow-hooks", "--vm-backend=none", cwd=plain_project)
		run("uninstall", plain_manifest["name"], "--offline", "--allow-hooks", "--vm-backend=none", cwd=plain_project)

		# A project may select an installed VM whose actual library is incompatible.
		# Preserve the selection, but resolve it only if the compilation needs it.
		target = json.loads(run("env", "--json").stdout)["target"]
		identity = {key: target[key] for key in ("os", "arch", "environment", "coreBuild")}
		identity["abis"] = {"vm": target["abis"]["vm"]}
		shutil.copy2(args.incompatible, vm)
		for package_name, backend_id, library in (("bad-vm-package", "test-bad-vm", args.incompatible),
				("good-vm-package", "vs-bytecode", args.vm)):
			package, installed_project = root / package_name, root / f"{package_name}-project"
			package.mkdir()
			installed_project.mkdir()
			shutil.copy2(library, package / library.name)
			(package / "veroscript-package.json").write_text(json.dumps({
				"format": "veroscript-package", "formatVersion": "0.2.1", "name": package_name,
				"version": "0.1.1", "target": identity,
				"entries": {"backends": [{"service": "vm", "id": backend_id, "contract": "vm", "path": library.name}]},
			}), encoding="utf-8")
			archive = root / f"{package_name}.vspkg"
			run("pack", package, "--output", archive)
			run("install", archive, "--offline", cwd=installed_project)
			settings_path = installed_project / "veroscript-project.json"
			settings = json.loads(settings_path.read_text(encoding="utf-8"))
			settings["services"] = {"vm": {"backend": backend_id}}
			settings_path.write_text(json.dumps(settings), encoding="utf-8")
			for source in ("ordinary.vs", "extension.vs", "compile-processed.vs"):
				shutil.copy2(project / source, installed_project / source)
			run("--check", "ordinary.vs", cwd=installed_project)
			if library == args.incompatible:
				for options in (("--check", "compile-processed.vs"),
						("--vm-backend=test-bad-vm", "--check", "ordinary.vs"), ("ordinary.vs",)):
					failed = run(*options, success=False, cwd=installed_project)
					assert "ABI is incompatible" in failed.stderr, failed.stderr
			else:
				run("--check", "compile-processed.vs", cwd=installed_project)
			failed = run("--vm-backend=not-installed", "--check", "ordinary.vs", success=False, cwd=installed_project)
			assert "backend ID is not present" in failed.stderr, failed.stderr


if __name__ == "__main__":
	main()
