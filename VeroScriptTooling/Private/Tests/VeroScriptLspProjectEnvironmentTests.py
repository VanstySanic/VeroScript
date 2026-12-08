# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Check project package analysis through standalone LSP and virtual-source snapshots."""
import hashlib
import json
import os
from pathlib import Path
from queue import Empty
import subprocess
import sys
import tempfile
import time

from VeroScriptProtocolReviewTests import Wire, point


def ask(client, method, params=None):
	reply = client.request(method, params)
	assert "error" not in reply, (method, params, reply)
	return reply["result"]


def wait_for(client, method, predicate, *, timeout=None):
	deadline = None if timeout is None else time.monotonic() + timeout
	while True:
		for index, event in enumerate(client.events):
			if event.get("method") == method and predicate(event["params"]):
				return client.events.pop(index)["params"]
		try:
			if deadline is None:
				client.receive()
			else:
				remaining = deadline - time.monotonic()
				if remaining <= 0:
					raise Empty
				client.receive(timeout=remaining)
		except Empty as error:
			observed = [message["params"] for message in client.messages if message.get("method") == method]
			detail = f"Recent notifications: {observed[-4:]}"
			if timeout is not None:
				context = [(name, message["params"]) for message in client.messages
				           if (name := message.get("method")) in ("veroscript/projectEnvironment", "window/logMessage")]
				detail += f". Recent project and server status: {context[-6:]}"
			raise AssertionError(f"Timed out waiting for {method}. {detail}") from error


def diagnostics(client, uri, predicate, *, timeout=None):
	return wait_for(client, "textDocument/publishDiagnostics",
	                lambda params: params["uri"] == uri and predicate(params["diagnostics"]), timeout=timeout)


def initialize(client, roots, *, dynamic=False, **options):
	return ask(client, "initialize", {
	    "rootUri": roots[0].as_uri() if roots else None,
	    "workspaceFolders": [{"uri": root.as_uri(), "name": root.name} for root in roots],
	    "locale": "en-US",
	    "capabilities": {"experimental": {"veroscriptModuleEnvironment": {
	        "dynamicModuleSources": dynamic}}},
	    "initializationOptions": {"veroscript": options},
	})


def open_document(client, path, source, version=1):
	uri = path.as_uri() if isinstance(path, Path) else path
	client.send("textDocument/didOpen", {"textDocument": {
	    "uri": uri, "languageId": "veroscript", "version": version, "text": source}})
	return uri


def definition(client, uri, source, name):
	results = ask(client, "textDocument/definition", {
	    "textDocument": {"uri": uri}, "position": point(source, source.rindex(name) + 1)})
	assert len(results) == 1, results
	return results[0]["uri"]


def catalog(name, *, result="int"):
	return {"version": 1, "functions": [{"name": name, "returnType": result, "paramTypes": []}],
	        "types": []}


def put_json(path, value):
	path.write_text(json.dumps(value, ensure_ascii=False), encoding="utf-8")


def installed_projects(lsp, cli, area):
	def run(*args, cwd=area):
		result = subprocess.run([str(cli), *map(str, args)], cwd=cwd, capture_output=True,
		                        text=True, encoding="utf-8", timeout=30)
		assert result.returncode == 0, (args, result.stdout, result.stderr)
		return result.stdout

	host = json.loads(run("env", "--json"))["target"]
	package_target = {field: host[field] for field in ("os", "arch", "environment", "coreBuild")}
	package_target["abis"] = {"native-extension": host["abis"]["native-extension"]}
	regions = [area / "first \u4e2d\u6587 project", area / "second project"]
	nested = regions[0] / "nested project"
	roots = [*regions, nested]
	catalogs = {}
	for index, project in enumerate(roots, 1):
		project.mkdir()
		vendor = area / f"vendor-{index}"
		(vendor / "native").mkdir(parents=True)
		(vendor / "scripts").mkdir()
		version = f"0.1.{index}"
		put_json(vendor / "veroscript-package.json", {
		    "format": "veroscript-package", "formatVersion": "0.2.1",
		    "name": "example-lsp", "version": version,
		    "target": package_target,
		    "entries": {
		        "modules": {"example/api.vs": "scripts/implementation.vs"},
		        "native": [{"id": "native-analysis", "path": "native/fixture.a", "linkage": "static",
		                    "roles": ["bindings"], "componentVersion": version,
		                    "catalog": "native/catalog.json"}],
		    }
		})
		(vendor / "scripts/implementation.vs").write_text(
		    f"export int version{index}(){{return {index};}}\n"
		    f"export int shared_value(){{return version{index}();}}\n", encoding="utf-8")
		# No runnable native library exists. A correct analysis path consumes
		# the verified inventory metadata and catalog without querying native code.
		(vendor / "native/fixture.a").write_bytes(b"host-linked analysis fixture")
		put_json(vendor / "native/catalog.json", catalog(f"projectProbe{index}"))
		run("install", vendor, "--offline", f"--path={project}")
		installed = json.loads(run("list", "--json", f"--path={project}"))["packages"]
		assert len(installed) == 1 and installed[0]["version"] == version, installed
		catalogs[project] = Path(installed[0]["path"]) / "native/catalog.json"
		(project / "closed.vs").write_text(
		    f'import "example/api.vs"; int closed{index}(){{return version{index}();}}', encoding="utf-8")

	def implementation_uri(project):
		installation = catalogs[project].parents[1].name
		return (project / ".veroscript/packages/example-lsp" / installation / "scripts/implementation.vs").as_uri()

	extra = area / "configured bindings.json"
	put_json(extra, catalog("explicitProbe"))
	receipts = [path for project in roots
	            for path in (project / "veroscript-project.json", project / "veroscript.lock",
	                         project / ".veroscript/state.json")]
	before = {path: hashlib.sha256(path.read_bytes()).digest() for path in receipts}
	client = Wire(lsp, area)
	try:
		initialize(client, regions, bindingCatalogPaths=[str(extra), str(catalogs[regions[0]])])
		client.send("initialized")
		sources = {}
		generations = {}
		for index, project in enumerate(roots, 1):
			path = project / "main.vs"
			source = (f'import "example/api.vs"; int main(){{return shared_value()+'
			          f'version{index}()+projectProbe{index}()+explicitProbe();}}')
			uri = open_document(client, path, source)
			sources[project] = (uri, source)
			diagnostics(client, uri, lambda items: not items)
			environment = wait_for(client, "veroscript/projectEnvironment",
			                       lambda p: p["project"] == project.as_uri() and not p["code"])
			generations[project] = environment["generation"]
			assert generations[project], environment
			target = definition(client, uri, source, "shared_value")
			assert target == implementation_uri(project), target

		# Workspace-wide queries include unopened files from all three scopes.
		symbols = ask(client, "workspace/symbol", {"query": "closed"})
		assert {item["name"] for item in symbols if item["name"].startswith("closed")} == {
		    "closed1", "closed2", "closed3"}, symbols
		assert before == {path: hashlib.sha256(path.read_bytes()).digest() for path in receipts}

		disabled = regions[0]
		uri, source = sources[disabled]
		run("disable", "example-lsp", f"--path={disabled}")
		disabled_state = wait_for(client, "veroscript/projectEnvironment", lambda p:
		                          p["project"] == disabled.as_uri() and not p["code"] and
		                          p["generation"] != generations[disabled])
		diagnostics(client, uri, bool)
		assert ask(client, "textDocument/definition", {"textDocument": {"uri": uri},
		    "position": point(source, source.index("shared_value") + 1)}) == []
		other_uri, other_source = sources[regions[1]]
		assert definition(client, other_uri, other_source, "shared_value") == implementation_uri(regions[1])
		client.events.clear()
		run("enable", "example-lsp", f"--path={disabled}")
		wait_for(client, "veroscript/projectEnvironment", lambda p:
		         p["project"] == disabled.as_uri() and not p["code"] and
		         p["generation"] != disabled_state["generation"])
		assert definition(client, uri, source, "shared_value") == implementation_uri(disabled)

		client.events.clear()
		lock = disabled / "veroscript.lock"
		valid_lock = lock.read_bytes()
		put_json(lock, {})
		wait_for(client, "veroscript/projectEnvironment",
		         lambda params: params["project"] == disabled.as_uri() and bool(params["code"]))
		lock.write_bytes(valid_lock)
		wait_for(client, "veroscript/projectEnvironment",
		         lambda params: params["project"] == disabled.as_uri() and not params["code"])
		assert definition(client, uri, source, "shared_value")
	finally:
		client.close()

	client = Wire(lsp, regions[0])
	try:
		# An explicit empty workspace list must discover the nested document,
		# even though process cwd and rootUri point to another project.
		ask(client, "initialize", {"rootUri": regions[0].as_uri(), "workspaceFolders": [],
		    "initializationOptions": {"veroscript": {"bindingCatalogPaths": [str(extra)]}}})
		uri, source = sources[nested]
		open_document(client, uri, source)
		diagnostics(client, uri, lambda items: not items)
		assert definition(client, uri, source, "shared_value") == implementation_uri(nested)
	finally:
		client.close()

	conflicting = area / "conflicting.json"
	put_json(conflicting, catalog("projectProbe1", result="string"))
	client = Wire(lsp, area)
	try:
		initialize(client, [regions[0]], bindingCatalogPaths=[str(conflicting)])
		client.send("initialized")
		wait_for(client, "veroscript/projectEnvironment",
		         lambda params: params["project"] == regions[0].as_uri() and params["code"] == "native-catalog")
	finally:
		client.close()


def virtual_sources(fixture, area):
	roots = [area / "first & \u4e2d\u6587", area / "second"]
	for root, generation in zip(roots, ("17", "23")):
		root.mkdir()
		(root / "generation.txt").write_text(generation, encoding="ascii")

	source = 'import "dep"; void main(){print(dep_value());}'
	client = Wire(fixture, area, arguments=["--project-lsp"])
	try:
		response = initialize(client, roots, dynamic=True)
		metadata = response["capabilities"]["experimental"]["veroscriptModuleEnvironment"]
		assert metadata["dynamicModuleSources"] and metadata["moduleSourceMethod"] == "veroscript/moduleSource"
		client.send("initialized")
		targets = []
		for root, generation in zip(roots, ("17", "23")):
			uri = open_document(client, root / "main.vs", source)
			diagnostics(client, uri, lambda items: not items)
			target = definition(client, uri, source, "dep_value")
			module = ask(client, metadata["moduleSourceMethod"], {"uri": target})
			assert module["uri"] == target and module["readOnly"] and module["generation"] == generation
			assert Path(module["project"]).samefile(root) and f"return {generation}" in module["text"], module
			targets.append((uri, target))

		assert targets[0][1] != targets[1][1]
		first_uri, old_target = targets[0]
		client.send("textDocument/didOpen", {"textDocument": {"uri": old_target,
		    "languageId": "veroscript", "version": 1, "text": "tampered"}})
		echoed = ask(client, metadata["moduleSourceMethod"], {"uri": old_target})
		assert "tampered" not in echoed["text"]
		client.events.clear()
		(roots[0] / "generation.txt").write_text("38", encoding="ascii")
		client.send("workspace/didChangeWatchedFiles", {"changes": [
		    {"uri": (roots[0] / "generation.txt").as_uri(), "type": 2}]})
		old = client.request(metadata["moduleSourceMethod"], {"uri": old_target})
		assert old["error"]["code"] == -32801, old
		assert ask(client, metadata["moduleSourceMethod"], {"uri": targets[1][1]})["generation"] == "23"
		wait_for(client, "veroscript/projectEnvironment",
		         lambda params: params["project"] == roots[0].as_uri() and params["generation"] == "38")
		fresh = definition(client, first_uri, source, "dep_value")
		assert fresh != old_target
		assert ask(client, metadata["moduleSourceMethod"], {"uri": fresh})["generation"] == "38"
	finally:
		client.close()

	client = Wire(fixture, area, arguments=["--project-lsp"])
	try:
		response = initialize(client, roots)
		assert "veroscriptModuleEnvironment" not in response["capabilities"].get("experimental", {})
		client.send("initialized")
		uri = open_document(client, roots[0] / "main.vs", source)
		diagnostics(client, uri, lambda items: not items)
		assert ask(client, "textDocument/definition", {"textDocument": {"uri": uri},
		    "position": point(source, source.rindex("dep_value") + 1)}) == []
	finally:
		client.close()



def close_document(client, uri):
	client.send("textDocument/didClose", {"textDocument": {"uri": uri}})


def document_symbols(client, uri):
	return {symbol["name"] for symbol in ask(client, "textDocument/documentSymbol", {
	    "textDocument": {"uri": uri}})}


def link_directory(alias, target):
	try:
		alias.symlink_to(target, target_is_directory=True)
	except OSError:
		if sys.platform != "win32":
			raise
		# Directory junctions do not require Windows Developer Mode.
		subprocess.run(["cmd", "/d", "/c", "mklink", "/J", str(alias), str(target)],
		               check=True, capture_output=True, timeout=15)


def replace_directory_link(alias, target):
	if sys.platform == "win32":
		alias.rmdir()
	else:
		alias.unlink()
	link_directory(alias, target)


def document_aliases(fixture, area):
	project = area / "project"
	other_project = area / "other project"
	real = project / "src"
	other = other_project / "src"
	real.mkdir(parents=True)
	other.mkdir(parents=True)
	(other_project / "generation.txt").write_text("23", encoding="ascii")
	(other / "main.vs").write_text("export int other_disk(){return 0;}", encoding="utf-8")
	(project / "generation.txt").write_text("17", encoding="ascii")
	(real / "main.vs").write_text("export int on_disk(){return 0;}", encoding="utf-8")
	alias = area / "alias"
	link_directory(alias, real)
	real_uri = (real / "main.vs").as_uri()
	alias_uri = (alias / "main.vs").as_uri().replace("/alias/", "/%61lias/")
	client = Wire(fixture, area, arguments=["--project-lsp"])
	try:
		initialize(client, [project, other_project], dynamic=True)
		client.send("initialized")
		alias_source = 'import "dep"; export int alias_first(){return alias_missing();}'
		open_document(client, alias_uri, alias_source, version=6)
		reported = diagnostics(client, alias_uri, lambda items: any("alias_missing" in x["message"] for x in items))
		assert reported["version"] == 6, reported

		open_document(client, real_uri, "export int real_kept(){return 21;}", version=50)
		reported = diagnostics(client, real_uri, lambda items: not items)
		assert reported["version"] == 50, reported
		assert "alias_first" in document_symbols(client, alias_uri)
		assert "real_kept" in document_symbols(client, real_uri)

		# Both buffers share the package imports, and outdated changes are
		# compared with the version of the incoming URI.
		new_alias = 'import "dep"; export int alias_next(){return dep_value();}'
		client.send("textDocument/didChange", {"textDocument": {"uri": alias_uri, "version": 7},
		    "contentChanges": [{"text": new_alias}]})
		reported = diagnostics(client, alias_uri, lambda items: not items)
		assert reported["version"] == 7, reported
		assert "alias_next" in document_symbols(client, alias_uri)
		assert "real_kept" in document_symbols(client, real_uri)

		close_document(client, alias_uri)
		reported = wait_for(client, "textDocument/publishDiagnostics",
		                    lambda p: p["uri"] == alias_uri and "version" not in p)
		assert reported["diagnostics"] == [], reported
		assert "real_kept" in document_symbols(client, real_uri)
		importer = open_document(client, real / "dependent.vs",
		                         'import "main.vs"; int use(){return real_kept();}')
		diagnostics(client, importer, lambda items: not items)

		# Retarget an open link, then close it. The original workspace must
		# release the alias overlay even though the URI now resolves elsewhere.
		open_document(client, alias_uri, new_alias, version=8)
		diagnostics(client, alias_uri, lambda items: not items)
		replace_directory_link(alias, other)
		reply = client.request("textDocument/documentSymbol", {"textDocument": {"uri": alias_uri}})
		assert reply["error"]["code"] == -32801, reply
		close_document(client, alias_uri)
		wait_for(client, "textDocument/publishDiagnostics",
		         lambda p: p["uri"] == alias_uri and "version" not in p)
		replace_directory_link(alias, real)
		# Document outlines require an open overlay. The closed alias must
		# have none even while the real URI remains open.
		closed_outline = ask(client, "textDocument/documentSymbol", {"textDocument": {"uri": alias_uri}})
		assert closed_outline is None, closed_outline
		assert "real_kept" in document_symbols(client, real_uri)

		# A missing leaf under a linked parent still belongs to the pinned
		# project and aliases must agree for dependency refresh and navigation.
		future_source = 'import "./future.vs"; int use(){return future_value();}'
		future_caller = open_document(client, alias / "future-caller.vs", future_source)
		diagnostics(client, future_caller, lambda items: any("future.vs" in i["message"] for i in items))
		future_path = alias / "future.vs"
		future = open_document(client, future_path, "export int future_value(){return 9;}")
		assert diagnostics(client, future_caller, lambda items: not items)["version"] == 1
		assert definition(client, future_caller, future_source, "future_value") == future
		assert not future_path.exists()
		close_document(client, future)
		diagnostics(client, future_caller, lambda items: any("future.vs" in i["message"] for i in items))
		close_document(client, future_caller)

		replace_directory_link(alias, other)
		open_document(client, alias_uri, new_alias, version=1)
		diagnostics(client, alias_uri, lambda items: not items)
		target = definition(client, alias_uri, new_alias, "dep_value")
		assert ask(client, "veroscript/moduleSource", {"uri": target})["generation"] == "23"
	finally:
		client.close()


def addon_diagnostic(client, generation):
	return wait_for(client, "textDocument/publishDiagnostics",
	                lambda p: p["uri"].startswith("veroscript-module:") and any(
	                    f"missing_{generation}" in item["message"] for item in p["diagnostics"]))


def package_diagnostic_ownership(fixture, area):
	first, second = area / "first", area / "second"
	for project, generation in ((first, "17"), (second, "23")):
		project.mkdir()
		(project / "generation.txt").write_text(generation, encoding="ascii")
	source = 'import "broken"; int use(){return broken_value();}'
	client = Wire(fixture, area, arguments=["--project-lsp"])
	try:
		initialize(client, [first, second], dynamic=True)
		client.send("initialized")
		a = open_document(client, first / "a.vs", source)
		first_source = addon_diagnostic(client, "17")["uri"]
		b = open_document(client, second / "b.vs", source)
		second_source = addon_diagnostic(client, "23")["uri"]
		assert first_source != second_source and first_source.split("?")[0] == second_source.split("?")[0]
		for uri, project, generation in ((first_source, first, "17"), (second_source, second, "23")):
			module = ask(client, "veroscript/moduleSource", {"uri": uri})
			assert Path(module["project"]).samefile(project) and f"missing_{generation}" in module["text"], module

		extra = open_document(client, first / "extra.vs", source)
		assert addon_diagnostic(client, "17")["uri"] == first_source
		client.events.clear()
		close_document(client, a)
		assert addon_diagnostic(client, "17")["uri"] == first_source
		close_document(client, extra)
		diagnostics(client, first_source, lambda items: not items)
		assert not any(message.get("method") == "textDocument/publishDiagnostics" and
		               message["params"]["uri"] in (b, second_source) for message in client.events), client.events

		# A nearer project appears without an editor watch event. The old
		# navigation result must fail immediately while the second project stays usable.
		nested = first / "nested"
		nested.mkdir()
		open_document(client, nested / "entry.vs", source)
		assert addon_diagnostic(client, "17")["uri"] == first_source
		client.events.clear()
		(nested / "generation.txt").write_text("41", encoding="ascii")
		(nested / "nested-project.marker").touch()
		stale = client.request("veroscript/moduleSource", {"uri": first_source})
		assert stale["error"]["code"] == -32801, stale
		diagnostics(client, first_source, lambda items: not items)
		nested_source = addon_diagnostic(client, "41")["uri"]
		assert nested_source != first_source
		module = ask(client, "veroscript/moduleSource", {"uri": nested_source})
		assert Path(module["project"]).samefile(nested), module
		assert ask(client, "veroscript/moduleSource", {"uri": second_source})["generation"] == "23"
		assert not any(message.get("method") == "textDocument/publishDiagnostics" and
		               message["params"]["uri"] in (b, second_source) for message in client.events), client.events
	finally:
		client.close()

	# A client without virtual navigation receives an actionable diagnostic
	# on the importer, with the package identity and original position.
	client = Wire(fixture, area, arguments=["--project-lsp"])
	try:
		initialize(client, [first])
		client.send("initialized")
		importer = open_document(client, first / "standalone.vs", source)
		reported = diagnostics(client, importer, lambda items: any(
		    "Imported module broken" in item["message"] and "missing_17" in item["message"]
		    for item in items))
		assert reported["version"] == 1, reported
		assert any(item["range"]["start"] == point(source, source.index('"')) and
		           "Imported module broken" in item["message"] for item in reported["diagnostics"]), reported
	finally:
		client.close()



def wait_for_selector(directory):
	deadline = time.monotonic() + 3
	while not (directory / "selector-entered.txt").exists():
		if time.monotonic() >= deadline:
			raise AssertionError(f"Selector was not invoked for {directory}")
		time.sleep(0.01)


def background_diagnostics(fixture, area, evidence):
	project, ordinary = area / "gui-project", area / "ordinary"
	other_project = area / "other-gui-project"
	for root in (project, ordinary, other_project):
		root.mkdir()
		(root / "generation.txt").write_text("17", encoding="ascii")
	(project / "background-diagnostics").touch()
	(other_project / "background-diagnostics").touch()
	entered, gate = project / "diagnostic-entered", project / "diagnostic-gate"
	resource_entered, resource_gate = project / "resource-entered", project / "resource-gate"
	recheck_entered = project / "resource-recheck-entered"
	style_recheck_gate = project / "style.vswcss.recheck-gate"
	second_recheck_gate = project / "zesty.vswcss.recheck-gate"
	diagnostic_prepare_gate = project / "diagnostic-prepare-gate"
	semantic_prepare_gate = project / "semantic-prepare-gate"
	environment_gate = project / "environment-gate"
	gate.touch()
	environment_gate.touch()
	dep = project / "dep-source.vs"
	dep.write_text("export int old_dep(){return 1;}\n", encoding="utf-8")
	blocked = "int block_background(){return stale_error();}\n"
	current = 'import "./dep-source.vs";\nint use(){return new_dep();}\n'
	client = Wire(fixture, area, arguments=["--project-lsp"])
	resource_changes = []
	resource_cancellation = {}

	def wait_entered(marker=entered):
		deadline = time.monotonic() + 6
		while not marker.exists():
			assert time.monotonic() < deadline, "diagnostic analysis did not enter the gate"
			time.sleep(0.01)

	def check_formatting(uri):
		assert ask(client, "textDocument/formatting", {"textDocument": {"uri": uri},
		    "options": {"tabSize": 4, "insertSpaces": True}})

	def open_during_recheck(name, recheck_gate, function="style_from_resource"):
		resource_entered.unlink(missing_ok=True)
		recheck_entered.unlink(missing_ok=True)
		recheck_gate.touch()
		uri = open_document(client, project / name, f"int {function}(){{return 1;}}\n")
		wait_entered(recheck_entered)
		return uri

	def close_and_wait(uri):
		close_document(client, uri)
		wait_for(client, "textDocument/publishDiagnostics", lambda p: p["uri"] == uri and "version" not in p)

	def expect_generated_queries(uri, source, value_type, root=project, return_type=None):
		document = {"textDocument": {"uri": uri}}
		offset = source.index("generated_cache_probe")
		selected = {**document, "position": point(source, offset + 3)}
		semantic_gate = root / "semantic-reload-gate"
		semantic_gate.touch()
		try:
			assert ask(client, "textDocument/semanticTokens/full", document)["data"]
			assert ask(client, "textDocument/definition", selected)
			hover = ask(client, "textDocument/hover", selected)
			assert f"{return_type or value_type}({value_type} value)" in hover["contents"]["value"], hover
			completion = ask(client, "textDocument/completion", selected)
			assert any(item["label"] == "generated_cache_probe" for item in completion["items"]), completion
			call = {**document, "position": point(source, offset + len("generated_cache_probe("))}
			signature = ask(client, "textDocument/signatureHelp", call)
			assert any(f"{value_type} value" in sig["label"] for sig in signature["signatures"]), signature
		finally:
			semantic_gate.unlink()

	try:
		initialize(client, [project, ordinary, other_project], dynamic=True, lspTraceAnalysis=True)
		client.send("initialized")
		slow = open_document(client, project / "slow.vs", blocked)
		same_project = open_document(client, project / "fast.vs", "int fast(){return 1;}\n")
		check_formatting(same_project)
		environment_gate.unlink()
		wait_for(client, "veroscript/projectEnvironment", lambda p: p["project"] == project.as_uri())
		wait_for(client, "veroscript/projectEnvironment", lambda p: p["project"] == other_project.as_uri())
		wait_entered()
		check_formatting(same_project)
		light = open_document(client, ordinary / "plain.vs", "int plain(){return 2;}\n")
		diagnostics(client, light, lambda items: not items)
		assert gate.exists()

		client.send("textDocument/didChange", {"textDocument": {"uri": slow, "version": 2},
		                                      "contentChanges": [{"text": current}]})
		diagnostics(client, same_project, lambda items: not items)
		missing_dep = lambda items: any("new_dep" in item["message"] for item in items)
		assert diagnostics(client, slow, missing_dep)["version"] == 2
		overlay = open_document(client, dep, "export int new_dep(){return 3;}\n")
		assert diagnostics(client, slow, lambda items: not items)["version"] == 2
		close_document(client, overlay)
		assert diagnostics(client, slow, missing_dep)["version"] == 2
		client.send("textDocument/didSave", {"textDocument": {"uri": slow},
		                                    "text": "int use(){return 4;}\n"})
		assert diagnostics(client, slow, lambda items: not items)["version"] == 2
		for message in client.messages:
			if message.get("method") == "textDocument/publishDiagnostics" and message["params"]["uri"] == slow:
				assert message["params"].get("version") == 2, message

		# Once diagnostics finish, the prepared tree must answer exact-source
		# queries even when a second attempt to load modules would block.
		source = "int use(){return generated_cache_probe(1);}\n"
		uri = open_document(client, project / "generated-reuse.vs", source)
		assert diagnostics(client, uri, lambda items: True)["diagnostics"] == []
		expect_generated_queries(uri, source, "int")
		unrelated = open_document(client, project / "unrelated.vs", "int other(){return 1;}\n")
		diagnostics(client, unrelated, lambda items: not items)
		expect_generated_queries(uri, source, "int")
		close_and_wait(unrelated)

		alternate = "bool use(){return generated_cache_probe(false);}\n"
		second = open_document(client, project / "generated-second.vs", alternate)
		diagnostics(client, second, lambda items: not items)
		expect_generated_queries(second, alternate, "bool")
		expect_generated_queries(uri, source, "int")

		third = open_document(client, other_project / "generated-reuse.vs", alternate)
		diagnostics(client, third, lambda items: not items)
		expect_generated_queries(third, alternate, "bool", other_project)
		expect_generated_queries(uri, source, "int")
		close_and_wait(third)
		close_and_wait(second)

		# A token request already running when diagnostics finish can return
		# its own result. Its completion must preserve the prepared query tree.
		diagnostic_prepare_gate.touch()
		semantic_prepare_gate.touch()
		racing = open_document(client, project / "generated-racing.vs", source)
		client.sequence += 1
		token_request = {"jsonrpc": "2.0", "id": client.sequence, "method": "textDocument/semanticTokens/full",
		                 "params": {"textDocument": {"uri": racing}}}
		client.requests.append(token_request)
		client.write(token_request)
		wait_entered(project / "semantic-prepare-entered")
		diagnostic_prepare_gate.unlink()
		diagnostics(client, racing, lambda items: not items)
		semantic_prepare_gate.unlink()
		while True:
			reply = client.receive()
			if reply.get("id") == token_request["id"]:
				assert reply.get("result", {}).get("data"), reply
				break
		expect_generated_queries(racing, source, "int")
		close_and_wait(racing)

		source = "bool use(){return generated_cache_probe(false);}\n"
		client.send("textDocument/didChange", {"textDocument": {"uri": uri, "version": 2},
		                                      "contentChanges": [{"text": source}]})
		revised = wait_for(client, "textDocument/publishDiagnostics",
		                   lambda p: p["uri"] == uri and p.get("version") == 2)
		assert revised["diagnostics"] == []
		expect_generated_queries(uri, source, "bool")
		close_and_wait(uri)

		source = "void check_generation(){auto result = generated_cache_probe(1);}\n"
		generation_probe = open_document(client, project / "generated-package.vs", source)
		diagnostics(client, generation_probe, lambda items: not items)
		expect_generated_queries(generation_probe, source, "int")
		selection = project / "generation.txt"
		selection.write_text("38", encoding="ascii")
		client.send("workspace/didChangeWatchedFiles", {"changes": [{"uri": selection.as_uri(), "type": 2}]})
		wait_for(client, "veroscript/projectEnvironment",
		         lambda p: p["project"] == project.as_uri() and p["generation"] == "38")
		diagnostics(client, generation_probe, lambda items: not items)
		expect_generated_queries(generation_probe, source, "int", return_type="bool")
		close_and_wait(generation_probe)

		# The generated declaration reads a local style file just as a markup
		# importer does. The reload gate proves that these are warm queries.
		query_style = project / "query.vswcss"
		query_style.write_bytes(b"1")
		source = "void style_for_generated_query(){generated_cache_probe(1);}\n"
		uri = open_document(client, project / "generated-style.vs", source)
		diagnostics(client, uri, lambda items: not items)
		expect_generated_queries(uri, source, "int")

		def expect_updated_style(source):
			hover = ask(client, "textDocument/hover", {"textDocument": {"uri": uri},
			    "position": point(source, source.index("generated_cache_probe") + 3)})
			assert "bool(int value)" in hover["contents"]["value"], hover

		# With the same size and timestamp, only content comparison detects this change.
		prior = query_style.stat()
		query_style.write_bytes(b"2")
		os.utime(query_style, ns=(prior.st_atime_ns, prior.st_mtime_ns))
		after = query_style.stat()
		assert (after.st_size, after.st_mtime_ns) == (prior.st_size, prior.st_mtime_ns)
		expect_updated_style(source)

		# A cached absent read must also be invalidated when the file is created.
		query_style.unlink()
		source = "\n" + source
		client.send("textDocument/didChange", {"textDocument": {"uri": uri, "version": 2},
		                                      "contentChanges": [{"text": source}]})
		revised = wait_for(client, "textDocument/publishDiagnostics",
		                   lambda p: p["uri"] == uri and p.get("version") == 2)
		assert revised["diagnostics"] == [], revised
		expect_generated_queries(uri, source, "int")
		query_style.write_bytes(b"2")
		expect_updated_style(source)
		close_and_wait(uri)

		# No editor or watcher notification is sent for the closed stylesheet.
		# The processor has already read it when the test changes the disk.
		style = project / "style.vswcss"
		for scheme in ("path", "resource"):
			for exists in (True, False):
				style.unlink(missing_ok=True)
				if exists:
					style.write_bytes(b"invalid")
					prior = style.stat()
				resource_entered.unlink(missing_ok=True)
				resource_gate.touch()
				name = f"{scheme}-{'changed' if exists else 'created'}"
				uri = open_document(client, project / f"{name}.vs",
				                    f"int style_from_{scheme}(){{return 1;}}\n")
				wait_entered(resource_entered)
				style.write_bytes(b"correct")
				if exists:
					os.utime(style, ns=(prior.st_atime_ns, prior.st_mtime_ns))
					after = style.stat()
					assert (after.st_size, after.st_mtime_ns) == (prior.st_size, prior.st_mtime_ns)
				resource_changes.append({"uri": uri, "file": str(style),
				    "before": "invalid" if exists else None, "after": "correct",
				    "mtime_ns": prior.st_mtime_ns if exists else None})
				resource_gate.unlink()
				first = diagnostics(client, uri, lambda items: True)
				assert first["version"] == 1 and not first["diagnostics"], first
				close_document(client, uri)

		# The worker has already verified the first file while the provider
		# waits on the second resource. The publishing worker must spot the change.
		style.write_bytes(b"obsolete")
		(project / "zesty.vswcss").write_bytes(b"correct")
		pair = open_during_recheck("resource-pair.vs", second_recheck_gate, "style_from_resource_pair")
		style.write_bytes(b"correct")
		resource_changes.append({"uri": pair, "file": str(style), "before": "obsolete", "after": "correct",
		                         "stage": "after first resource recheck"})
		second_recheck_gate.unlink()
		first = diagnostics(client, pair, lambda items: True)
		assert first["version"] == 1 and not first["diagnostics"], first
		close_and_wait(pair)

		# A client-supplied analysis limit also bounds the background path.
		client.send("workspace/didChangeConfiguration", {"settings": {"veroscript": {
		    "lspAnalysisTimeoutMs": 250}}})
		close_and_wait(slow)
		entered.unlink()
		open_document(client, project / "slow.vs", blocked)
		wait_entered()
		wait_for(client, "window/logMessage", lambda p: "slow.vs: Diagnostic analysis timed out." in p["message"])
		close_and_wait(slow)

		# Stop compilation in the raw processor so the second provider call
		# comes from verification. The provider reports cancellation as a failure.
		style.write_bytes(b"invalid")
		timed_out = open_during_recheck("recheck-timeout.vs", style_recheck_gate)
		warning = wait_for(client, "window/logMessage",
		                   lambda p: "recheck-timeout.vs: Diagnostic analysis timed out." in p["message"])
		assert style_recheck_gate.exists()
		resource_cancellation["timeout"] = warning
		close_and_wait(timed_out)
		style_recheck_gate.unlink()

		# EOF also reaches a provider blocked on revalidation with a long deadline.
		client.send("workspace/didChangeConfiguration", {"settings": {"veroscript": {
		    "lspAnalysisTimeoutMs": 10000}}})
		eof = open_during_recheck("recheck-eof.vs", style_recheck_gate)
		start = time.monotonic()
		client.process.stdin.close()
		assert client.process.wait(timeout=5) == 0
		assert style_recheck_gate.exists()
		resource_cancellation["eof"] = {"uri": eof, "elapsed_ms": (time.monotonic() - start) * 1000,
		                                "returncode": client.process.returncode}
	finally:
		gate.unlink(missing_ok=True)
		resource_gate.unlink(missing_ok=True)
		style_recheck_gate.unlink(missing_ok=True)
		second_recheck_gate.unlink(missing_ok=True)
		diagnostic_prepare_gate.unlink(missing_ok=True)
		semantic_prepare_gate.unlink(missing_ok=True)
		environment_gate.unlink(missing_ok=True)
		if client.process.poll() is None:
			client.close()
		evidence.parent.mkdir(parents=True, exist_ok=True)
		evidence.write_text(json.dumps({"binary": str(fixture.resolve()),
		    "sha256": hashlib.sha256(fixture.read_bytes()).hexdigest(),
		    "resource_changes": resource_changes,
		    "resource_cancellation": resource_cancellation,
		    "requests": client.requests, "messages": client.messages}, ensure_ascii=False, indent=2), encoding="utf-8")


def environment_timeout_retry(fixture, area, evidence):
	project = area / "nested" / "project"
	project.mkdir(parents=True)
	(project / "nested-project.marker").touch()
	(project / "generation.txt").write_text("17", encoding="ascii")
	gate = project / "environment-gate"
	attempts = project / "environment-attempts.txt"
	gate.touch()
	source = 'import "dep"; int use(){return dep_value();}'
	client = Wire(fixture, area, arguments=["--project-lsp"])
	starts = []
	starts_at_close = []

	def attempt_starts():
		if not attempts.exists():
			return []
		with attempts.open(encoding="ascii") as observations:
			return [int(line) for line in observations if line.endswith("\n")]

	try:
		initialize(client, [], dynamic=True, lspAnalysisTimeoutMs=300)
		client.send("initialized")
		uri = open_document(client, project / "main.vs", source)
		timed_out = wait_for(client, "veroscript/projectEnvironment", lambda p:
		                     p["project"] == project.as_uri() and p["code"] == "environment-timeout", timeout=10)

		source = "\n" + source
		client.send("textDocument/didChange", {"textDocument": {"uri": uri, "version": 2},
		    "contentChanges": [{"text": source}]})
		client.send("textDocument/didSave", {"textDocument": {"uri": uri}})
		close_document(client, uri)
		wait_for(client, "textDocument/publishDiagnostics", lambda p:
		         p["uri"] == uri and "version" not in p and not p["diagnostics"], timeout=10)
		starts_at_close = attempt_starts()
		assert starts_at_close, "the first timed-out preparation was not recorded"
		# Keep the project closed past the first retry delay and a polling interval.
		time.sleep(1.25)
		starts = attempt_starts()
		assert starts == starts_at_close, (starts_at_close, starts)
		open_document(client, uri, source, version=3)

		# Hold the worker through two deadlines and observe successive starts.
		# Project inputs remain unchanged throughout the retries.
		deadline = time.monotonic() + 12
		while len(starts) < 3:
			assert time.monotonic() < deadline, starts
			starts = attempt_starts()
			if len(starts) < 3:
				time.sleep(0.01)
		assert starts[1] - starts[0] >= 500 and starts[2] - starts[1] >= 1000, starts
		gate.unlink()

		ready = wait_for(client, "veroscript/projectEnvironment", lambda p:
		                 p["project"] == project.as_uri() and not p["code"] and p["generation"] == "17", timeout=12)
		assert int(ready["snapshot"]) > int(timed_out["snapshot"]), (timed_out, ready)
		diagnostics_before_ready = [p for message in client.messages
		                            if message.get("method") == "textDocument/publishDiagnostics"
		                            and (p := message["params"])["uri"] == uri and p["diagnostics"]]
		assert not diagnostics_before_ready, diagnostics_before_ready
		client.events.clear()
		cleared = diagnostics(client, uri, lambda items: not items, timeout=10)
		assert cleared["version"] == 3, cleared
		target = definition(client, uri, source, "dep_value")
		assert ask(client, "veroscript/moduleSource", {"uri": target})["generation"] == "17"
	finally:
		gate.unlink(missing_ok=True)
		client.close()
		evidence.parent.mkdir(parents=True, exist_ok=True)
		evidence.write_text(json.dumps({"binary": str(fixture.resolve()), "attemptStartsMs": starts,
		    "attemptStartsAtCloseMs": starts_at_close,
		    "requests": client.requests, "messages": client.messages}, ensure_ascii=False, indent=2), encoding="utf-8")


def selector_cancellation(fixture, area):
	first, second = area / "first", area / "second"
	for project, generation in ((first, "17"), (second, "23")):
		project.mkdir()
		(project / "generation.txt").write_text(generation, encoding="ascii")
	nested = first / "nested"
	nested.mkdir()
	source = 'import "dep"; int use(){return dep_value();}'
	client = Wire(fixture, area, arguments=["--project-lsp"])
	try:
		initialize(client, [first, second], dynamic=True)
		client.send("initialized")
		a = open_document(client, nested / "a.vs", source)
		diagnostics(client, a, lambda items: not items)
		old_a = definition(client, a, source, "dep_value")
		b = open_document(client, second / "b.vs", source)
		diagnostics(client, b, lambda items: not items)
		old_b = definition(client, b, source, "dep_value")
		client.send("workspace/didChangeConfiguration", {"settings": {"veroscript": {
		    "lspAnalysisTimeoutMs": 150}}})
		assert ask(client, "veroscript/moduleSource", {"uri": old_b})["generation"] == "23"

		# Force the periodic selector to run out of budget after it has staged
		# earlier roots. The previous proof still makes A's old source stale.
		(nested / "selector-control.txt").write_text("timeout", encoding="ascii")
		(nested / "generation.txt").write_text("41", encoding="ascii")
		(nested / "nested-project.marker").touch()
		wait_for_selector(nested)
		stale = client.request("veroscript/moduleSource", {"uri": old_a})
		assert stale["error"]["code"] == -32801, stale
		assert ask(client, "veroscript/moduleSource", {"uri": old_b})["generation"] == "23"
		client.send("workspace/didChangeConfiguration", {"settings": {"veroscript": {
		    "lspRequestTimeoutMs": 5000, "lspAnalysisTimeoutMs": 5000}}})
		(nested / "selector-control.txt").unlink()
		wait_for(client, "veroscript/projectEnvironment",
		         lambda p: p["project"] == nested.as_uri() and p["generation"] == "41")
		new_a = definition(client, a, source, "dep_value")
		assert ask(client, "veroscript/moduleSource", {"uri": new_a})["generation"] == "41"
		assert client.request("veroscript/moduleSource", {"uri": old_a})["error"]["code"] == -32801

		# The SDK selector catches the next request's cancellation and returns
		# a failure. It must never poison the live routing cache.
		late = second / "late"
		late.mkdir()
		(late / "selector-control.txt").write_text("swallow-once", encoding="ascii")
		path = late / "main.vs"
		path.write_text(source, encoding="utf-8")
		params = {"textDocument": {"uri": path.as_uri()}}
		client.sequence += 1
		request_id = client.sequence
		client.write({"jsonrpc": "2.0", "id": request_id, "method": "textDocument/documentLink",
		              "params": params})
		wait_for_selector(late)
		client.send("$/cancelRequest", {"id": request_id})
		while True:
			cancelled = client.receive()
			if cancelled.get("id") == request_id:
				break
		assert cancelled["error"]["code"] == -32800, cancelled

		links = ask(client, "textDocument/documentLink", params)
		assert any(link["target"] == old_b for link in links), links
	finally:
		client.close()


if __name__ == "__main__":
	with tempfile.TemporaryDirectory(prefix="vero lsp packages ") as directory:
		area = Path(directory).resolve()
		if sys.argv[1] == "installed":
			installed_projects(Path(sys.argv[2]), Path(sys.argv[3]), area)
		elif sys.argv[1] == "virtual":
			virtual_sources(Path(sys.argv[2]), area)
		elif sys.argv[1] == "aliases":
			document_aliases(Path(sys.argv[2]), area)
		elif sys.argv[1] == "diagnostics":
			package_diagnostic_ownership(Path(sys.argv[2]), area)
		elif sys.argv[1] == "background-diagnostics":
			background_diagnostics(Path(sys.argv[2]).resolve(), area, Path(sys.argv[3]))
		elif sys.argv[1] == "environment-timeout-retry":
			environment_timeout_retry(Path(sys.argv[2]), area, Path(sys.argv[3]))
		elif sys.argv[1] == "selector-cancellation":
			selector_cancellation(Path(sys.argv[2]), area)
		else:
			raise ValueError(f"Unknown scenario: {sys.argv[1]}")
