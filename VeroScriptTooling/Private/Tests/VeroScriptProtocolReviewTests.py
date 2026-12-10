# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Preserve literal contents, refresh binding snapshots and honor DAP stack paging."""
import hashlib
import json
import os
from pathlib import Path
import queue
import subprocess
import sys
import tempfile
import threading

from VeroScriptLspInteractionTests import frame, read_frame


class Wire:
	def __init__(self, executable, root, dap=False, arguments=()):
		self.process = subprocess.Popen([str(executable), *arguments], cwd=root, stdin=subprocess.PIPE,
			stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
		self.dap, self.sequence = dap, 0
		self.incoming, self.events, self.messages, self.requests = queue.Queue(), [], [], []
		threading.Thread(target=self.read, daemon=True).start()

	def read(self):
		try:
			while True:
				message = read_frame(self.process.stdout)
				if message is None:
					raise RuntimeError("Server closed stdout")
				self.incoming.put(message)
		except Exception as error:
			self.incoming.put(error)

	def write(self, message):
		self.process.stdin.write(frame(message))
		self.process.stdin.flush()

	def send(self, method, params=None):
		assert not self.dap
		message = {"jsonrpc": "2.0", "method": method, "params": params or {}}
		self.requests.append(message)
		self.write(message)

	def receive(self, timeout=20):
		message = self.incoming.get(timeout=timeout)
		if isinstance(message, Exception):
			raise message
		self.messages.append(message)
		if not self.dap and message.get("method", "").startswith("client/") and "id" in message:
			self.write({"jsonrpc": "2.0", "id": message["id"], "result": None})
		else:
			self.events.append(message)
		return message

	def request(self, method, params=None):
		self.sequence += 1
		message = ({"seq": self.sequence, "type": "request", "command": method,
					"arguments": params or {}} if self.dap else
				   {"jsonrpc": "2.0", "id": self.sequence, "method": method, "params": params or {}})
		self.requests.append(message)
		self.write(message)
		while True:
			reply = self.receive()
			if (self.dap and reply.get("request_seq") == self.sequence
					or not self.dap and reply.get("id") == self.sequence):
				return reply

	def event(self, name):
		while True:
			for index, message in enumerate(self.events):
				if message.get("event") == name:
					return self.events.pop(index)
			self.receive()

	def close(self):
		if self.process.poll() is None:
			if self.dap:
				assert self.request("disconnect", {"terminateDebuggee": False})["success"]
				self.process.stdin.close()
			else:
				assert "error" not in self.request("shutdown")
				self.send("exit")
			self.process.wait(timeout=10)
		assert self.process.returncode == 0, self.process.returncode


def point(source, offset):
	prefix = source[:offset]
	return {"line": prefix.count("\n"),
			"character": len(prefix.rsplit("\n", 1)[-1].encode("utf-16-le")) // 2}


def apply_edits(source, edits):
	lines = source.splitlines(keepends=True)

	def offset(position):
		line, column = position["line"], position["character"]
		assert 0 <= line <= len(lines), position
		if line == len(lines):
			assert column == 0 and source.endswith("\n"), position
			return len(source)
		current = lines[line]
		for index in range(len(current) + 1):
			if len(current[:index].encode("utf-16-le")) // 2 == column:
				return sum(map(len, lines[:line])) + index
		raise AssertionError(position)

	replacements = []
	for edit in edits:
		start, end = offset(edit["range"]["start"]), offset(edit["range"]["end"])
		assert start <= end
		replacements.append((start, end, edit["newText"]))
	for start, end, text in sorted(replacements, reverse=True):
		source = source[:start] + text + source[end:]
	return source


def run(lsp, dap, destination):
	records, documents, sessions = [], {}, []
	binaries = {name: {"path": str(path), "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}
				for name, path in (("lsp", lsp), ("dap", dap))}
	with tempfile.TemporaryDirectory(prefix="vero protocol review ") as directory:
		root = Path(directory).resolve()
		catalog = root / "bindings [host].json"

		def catalog_text(target):
			return json.dumps({"version": 1, "functions": [], "types": [],
				"typeAliases": [{"name": "HostAlias", "typeParams": [], "targetTypeName": target}]})

		catalog.write_text(catalog_text("int"), encoding="utf-8")
		(root / "shared.vs").write_text("", encoding="utf-8")
		(root / "a😀.vs").write_text("", encoding="utf-8")
		(root / "macros.vs").write_text("#define_export import print(1);\n", encoding="utf-8")
		client = Wire(lsp, root)
		sessions.append(client)

		def save():
			destination.parent.mkdir(parents=True, exist_ok=True)
			destination.write_text(json.dumps({"binaries": binaries, "cases": records,
				"messages": [c.messages for c in sessions], "requests": [c.requests for c in sessions]},
				ensure_ascii=False, indent=2), encoding="utf-8")

		def ask(name, method, params=None, server=None, success=True):
			server = server or client
			response = server.request(method, params)
			records.append({"name": name, "request": server.requests[-1], "response": response,
				"documents": dict(documents),
				"catalog": catalog.read_text(encoding="utf-8") if catalog.exists() else None,
				"catalogFiles": {str(p): p.read_text(encoding="utf-8") for p in root.glob("*.json")}})
			save()
			if server.dap:
				assert response.get("success") == success, (name, response)
				return response.get("body", {})
			assert ("error" not in response) == success, (name, response)
			return response["result"] if success else response["error"]

		def open_uri(uri, source, language_id="veroscript"):
			documents[uri] = source
			client.send("textDocument/didOpen", {"textDocument": {"uri": uri,
				"languageId": language_id, "version": 1, "text": source}})
			return uri

		def open_doc(name, source):
			return open_uri((root / (name + ".vs")).as_uri(), source)

		def change_doc(uri, source, version):
			documents[uri] = source
			client.send("textDocument/didChange", {"textDocument": {"uri": uri, "version": version},
				"contentChanges": [{"text": source}]})

		def watched():
			client.send("workspace/didChangeWatchedFiles",
				{"changes": [{"uri": catalog.as_uri(), "type": 2}]})

		def wait_diagnostics(uri, matches):
			while True:
				for index, message in enumerate(client.events):
					if message.get("method") != "textDocument/publishDiagnostics":
						continue
					notice = message["params"]
					if notice["uri"] == uri and matches(notice["diagnostics"]):
						client.events.pop(index)
						save()
						return notice
				client.receive()

		try:
			ask("initialize", "initialize", {"rootUri": root.as_uri(), "locale": "en-US",
				"capabilities": {"workspace": {"didChangeWatchedFiles": {
					"dynamicRegistration": True, "relativePatternSupport": True}}}})
			catalog_paths = [catalog.name, str(catalog), str(root) + "/./" + catalog.name]
			if sys.platform == "win32":
				catalog_paths.append(str(catalog).upper())
			client.send("workspace/didChangeConfiguration",
				{"settings": {"veroscript": {"bindingCatalogPaths": catalog_paths}}})
			client.send("initialized")
			# Organizing imports must preserve physical source, including code
			# which the current preprocessor branch does not happen to execute.
			imp = 'import "shared.vs";'
			organize_cases = [
				("simple", imp + "\n" + imp + "\nvoid main(){}\n", imp + "\nvoid main(){}\n"),
				("crlf-tabs", imp + "\r\n\t" + imp + "\r\n", imp + "\r\n"),
				("mixed-line-endings", "// first\r// second\n" + imp + '\nimport "a😀.vs";\n' + imp + "\n", None),
				("eof", imp + "\n" + imp, imp + "\n"),
				("optional-semicolon", 'import "shared.vs"\nimport "shared.vs"\n', 'import "shared.vs"\n'),
				("bom-unicode", '\ufeffimport "a😀.vs";\nimport "a😀.vs";\n', '\ufeffimport "a😀.vs";\n'),
				("reexport", imp + "\nexport " + imp + "\nexport " + imp + "\n", imp + "\nexport " + imp + "\n"),
				("branches", "#if 0\n" + imp + "\n#else\n" + imp + "\n#endif\n", None),
				("within-branches", "#if 0\n" + imp + "\n" + imp + "\n#else\n" + imp + "\n" + imp + "\n#endif\n",
					"#if 0\n" + imp + "\n" + imp + "\n#else\n" + imp + "\n#endif\n"),
				("macro-change", '#define PATH "a.vs"\nimport PATH;\n#undef PATH\n#define PATH "b.vs"\nimport PATH;\n', None),
				("keyword-macro", '#define import print(1);\n' + imp + "\n" + imp + "\n", None),
				("export-macro", '#define export print(1);\nexport ' + imp + "\nexport " + imp + "\n", None),
				("imported-keyword-macro", 'import "macros.vs";\n' * 3, None),
				("undefined-keyword-macro", '#define import print(1);\n' + imp + "\n" + imp + "\n#undef import\n" + imp + "\n" + imp + "\n",
					'#define import print(1);\n' + imp + "\n" + imp + "\n#undef import\n" + imp + "\n"),
				("inactive-keyword-macro", '#if 0\n#define import print(1);\n#endif\n' + imp + "\n" + imp + "\n",
					'#if 0\n#define import print(1);\n#endif\n' + imp + "\n"),
				("unresolved", 'import "missing.vs";\n' * 2, None),
				("other-statements", imp + " print(1);\n" + imp + " print(1);\n", None),
				("raw-string", 'void main(){string text=r"\nimport module;\nimport module;\n";print(text);}\n', None),
				("block-comment", "/*\n" + imp + "\n" + imp + "\n*/\n", None),
				("after-comment", "/* keep */\n" + imp + "\n" + imp + "\n", "/* keep */\n" + imp + "\n"),
				("trailing-comment", imp + " // keep\n" + imp + " // keep\n", None),
				("inline-comment", 'import /* keep */ "shared.vs";\nimport /* keep */ "shared.vs";\n', None),
				("scopes", "namespace A{\n" + imp + "\n}\nnamespace B{\n" + imp + "\n}\n", None),
				("function-body", "void main(){\n" + imp + "\n" + imp + "\n}\n", None),
				("continued-comment", "// continued \\\n" + imp + "\n" + imp + "\n", None),
				("unfinished", imp + "\n" + imp + '\nstring text="unfinished', None),
			]
			for tag, original, expected in organize_cases:
				uri = open_doc("organize-" + tag, original)
				params = {"textDocument": {"uri": uri}, "range": {"start": {"line": 0, "character": 0},
					"end": {"line": 0, "character": 0}}, "context": {"diagnostics": [], "only": ["source.organizeImports"]}}
				actions = ask("organize-" + tag, "textDocument/codeAction", params)
				if expected is None:
					assert actions == [], (tag, actions)
					continue
				assert len(actions) == 1 and actions[0]["kind"] == "source.organizeImports", actions
				if tag == "simple":
					assert ask("resolve-script-organize", "codeAction/resolve", actions[0]) == actions[0]
				edits = actions[0]["edit"]["changes"][uri]
				assert all(e["newText"] == "" and e["range"]["start"]["line"] > 0 for e in edits), edits
				applied = apply_edits(original, edits)
				assert applied == expected, (tag, applied, expected)
				change_doc(uri, applied, 2)
				assert ask("organize-idempotent-" + tag, "textDocument/codeAction", params) == [], tag
			# Core uses LF-based token coordinates. No partial edit may use those
			# coordinates directly when the physical buffer contains a standalone CR.
			provider = "export int counter(){return 3;}\r\n"
			provider_uri = open_doc("rename-cr-provider", provider)
			caller = 'import "rename-cr-provider.vs";\rvoid main(){print(counter());}\r'
			caller_uri = open_doc("rename-cr-caller", caller)
			selection = {"textDocument": {"uri": provider_uri}, "position": point(provider, provider.index("counter"))}
			request = {**selection, "newName": "renamedCounter"}
			error = ask("rename-cross-file-bare-cr", "textDocument/rename", request, success=False)
			assert error["code"] == -32602 and "LF or CRLF" in error["message"], error
			caller = caller.replace("\r", "\r\n")
			change_doc(caller_uri, caller, 2)
			changes = ask("rename-cross-file-crlf", "textDocument/rename", request)["changes"]
			assert set(changes) == {provider_uri, caller_uri}, changes
			assert apply_edits(provider, changes[provider_uri]) == provider.replace("counter", "renamedCounter"), changes
			assert apply_edits(caller, changes[caller_uri]) == caller.replace("counter", "renamedCounter"), changes

			original = "int getter(){return 1;}\rint main(){return getter();}\r"
			uri = open_doc("rename-bare-cr", original)
			selection = {"textDocument": {"uri": uri}, "position": point(original, original.index("getter"))}
			error = ask("prepare-rename-bare-cr", "textDocument/prepareRename", selection, success=False)
			assert error["code"] == -32602 and "LF or CRLF" in error["message"], error
			error = ask("rename-bare-cr", "textDocument/rename", {**selection, "newName": "read"}, success=False)
			assert error["code"] == -32602 and "LF or CRLF" in error["message"], error
			for closed in (provider_uri, caller_uri, uri):
				client.send("textDocument/didClose", {"textDocument": {"uri": closed}})
				del documents[closed]

			# Use a script-like buffer so any routed script formatter or rename
			# would have a valid edit. The GUI compiler has its own integration.
			markup_path = root / "gui edit.VSWML"
			markup_uri = markup_path.as_uri().replace(".VSWML", "%2EVSWML")
			unsaved = "untitled:GuiPage"
			pseudo_source = "export int   gui_factory ( int value ){return value+1;}\n"
			markup_path.write_text(pseudo_source, encoding="utf-8")
			open_uri(markup_uri, pseudo_source)
			open_uri(unsaved, pseudo_source, "veroscript-gui-markup")
			options = {"tabSize": 4, "insertSpaces": True}
			start = {"line": 0, "character": 0}
			end = point(pseudo_source, pseudo_source.index("}"))
			for name, uri in (("escaped-extension", markup_uri), ("unsaved-markup", unsaved)):
				doc = {"textDocument": {"uri": uri}}
				caret = {**doc, "position": point(pseudo_source, pseudo_source.index("gui_factory"))}
				assert ask(name + "-format", "textDocument/formatting", {**doc, "options": options}) == []
				assert ask(name + "-range-format", "textDocument/rangeFormatting",
					{**doc, "range": {"start": start, "end": end}, "options": options}) == []
				assert ask(name + "-on-type-format", "textDocument/onTypeFormatting",
					{**doc, "position": end, "ch": ";", "options": options}) == []
				assert ask(name + "-source-actions", "textDocument/codeAction",
					{**doc, "range": {"start": start, "end": start}, "context": {"diagnostics": []}}) == []
				assert ask(name + "-prepare-rename", "textDocument/prepareRename", caret) is None
				error = ask(name + "-rename", "textDocument/rename", {**caret, "newName": "changed"}, success=False)
				assert error["code"] == -32602 and "GUI markup" in error["message"], error
				assert ask(name + "-script-completion", "textDocument/completion", caret) == {
					"isIncomplete": False, "items": []}
				edit = {"range": {"start": start, "end": end}, "newText": "unexpected"}
				for shape in ({"changes": {uri: [edit]}},
							  {"documentChanges": [{"textDocument": {"uri": uri, "version": 1}, "edits": [edit]}]}):
					error = ask(name + "-resolve-script-action", "codeAction/resolve",
						{"title": "Script action", "edit": shape}, success=False)
					assert error["code"] == -32602 and "GUI markup" in error["message"], error

			client.send("textDocument/didClose", {"textDocument": {"uri": unsaved}})
			del documents[unsaved]
			open_uri(unsaved, pseudo_source)
			result = ask("reopened-as-script", "textDocument/formatting",
				{"textDocument": {"uri": unsaved}, "options": options})
			assert result and apply_edits(pseudo_source, result) != pseudo_source, result
			client.send("textDocument/didClose", {"textDocument": {"uri": unsaved}})
			del documents[unsaved]

			caller = 'import "gui edit.VSWML";\nint call(){return gui_factory(2); }\n'
			caller_uri = open_doc("gui-import-edit-routing", caller)
			moved_source = "// unsaved dependency\n" + pseudo_source
			change_doc(markup_uri, moved_source, 2)
			target = {"textDocument": {"uri": caller_uri}, "position": point(caller, caller.index("gui_factory"))}
			definition = ask("script-to-gui-definition", "textDocument/definition", target)
			assert len(definition) == 1 and definition[0]["range"]["start"]["line"] == 1, definition
			assert definition[0]["uri"].replace("%2E", ".") == markup_path.as_uri(), definition
			for method, rename_params in (("textDocument/prepareRename", target),
					("textDocument/rename", {**target, "newName": "changed"})):
				error = ask("script-to-gui-" + method, method, rename_params, success=False)
				assert error["code"] == -32602 and "GUI markup" in error["message"], error

			provider = "export int script_factory() {return 1;}\n"
			(root / "gui-rename-provider.vs").write_text(provider, encoding="utf-8")
			provider_uri = open_doc("gui-rename-provider", provider)
			consumer = 'import "gui-rename-provider.vs";\nint make(){return script_factory();}\n'
			change_doc(markup_uri, consumer, 3)
			request = {"textDocument": {"uri": provider_uri},
				"position": point(provider, provider.index("script_factory")), "newName": "changed"}
			error = ask("script-rename-with-gui-reference", "textDocument/rename", request, success=False)
			assert error["code"] == -32602 and "GUI markup" in error["message"], error
			for closed in (markup_uri, caller_uri, provider_uri):
				client.send("textDocument/didClose", {"textDocument": {"uri": closed}})
				del documents[closed]

			# Use a real import graph with an unsaved dependency. Keeping the
			# caller open proves its diagnostics were refreshed by the import edit.
			for extension in ("vs", "vswml"):
				area = root / ("dependency-" + extension)
				area.mkdir()
				dep = area / ("source." + extension)
				original = "export int old_value(){return 1;}\n"
				dep.write_text(original, encoding="utf-8")
				dep_uri = open_uri(dep.as_uri(), original)
				bridge = area / "bridge.vs"
				bridge.write_text(f'export import "{dep.name}";\n', encoding="utf-8")
				caller = 'import "bridge.vs";\nint read(){ return next_value(); }\n'
				caller_uri = open_uri((area / "use.vs").as_uri(), caller)
				unrelated = open_uri((area / "unrelated.vs").as_uri(), "int independent(){return 3;}\n")
				missing = lambda items: any("next_value" in item["message"] for item in items)
				wait_diagnostics(caller_uri, missing)
				wait_diagnostics(unrelated, lambda items: not items)
				after_open = len(client.messages)
				change_doc(dep_uri, original.replace("old_value", "in_progress"), 2)
				updated = "// unsaved definition\n" + original.replace("old_value", "next_value")
				change_doc(dep_uri, updated, 3)
				client.send("textDocument/didChange", {"textDocument": {"uri": dep_uri, "version": 2},
					"contentChanges": [{"text": original}]})
				target = {"textDocument": {"uri": caller_uri}, "position": point(caller, caller.index("next_value"))}
				definition = ask("dependency-overlay-definition-" + extension, "textDocument/definition", target)
				assert len(definition) == 1 and definition[0]["uri"] == dep_uri, definition
				assert definition[0]["range"]["start"]["line"] == 1, definition
				assert wait_diagnostics(caller_uri, lambda items: not items)["version"] == 1
				assert dep.read_text(encoding="utf-8") == original
				client.send("textDocument/didClose", {"textDocument": {"uri": dep_uri}})
				del documents[dep_uri]
				assert wait_diagnostics(caller_uri, missing)["version"] == 1
				assert ask("dependency-disk-definition-" + extension, "textDocument/definition", target) == []
				assert not any(message.get("method") == "textDocument/publishDiagnostics" and
					message["params"]["uri"] == unrelated for message in client.messages[after_open:])
				for closed in (caller_uri, unrelated):
					client.send("textDocument/didClose", {"textDocument": {"uri": closed}})
					del documents[closed]

			future = root / "future.vs"
			caller = 'import "./future.vs";\nint read(){return future_value();}\n'
			caller_uri = open_doc("future-importer", caller)
			wait_diagnostics(caller_uri, lambda items: any("future.vs" in item["message"] for item in items))
			future_uri = open_uri(future.as_uri(), "export int future_value(){return 4;}\n")
			assert wait_diagnostics(caller_uri, lambda items: not items)["version"] == 1
			target = {"textDocument": {"uri": caller_uri}, "position": point(caller, caller.index("future_value"))}
			locations = ask("missing-import-overlay-definition", "textDocument/definition", target)
			assert len(locations) == 1 and locations[0]["uri"] == future_uri and not future.exists(), locations
			for closed in (caller_uri, future_uri):
				client.send("textDocument/didClose", {"textDocument": {"uri": closed}})
				del documents[closed]

			uri = open_doc("completion-mixed-line-endings", "// first\r// second comment\nvoid main(){ pr; }\n")
			completion = ask("completion-mixed-line-endings", "textDocument/completion",
				{"textDocument": {"uri": uri}, "position": {"line": 1, "character": 15}})
			assert completion == {"isIncomplete": False, "items": []}, completion
			client.send("textDocument/didClose", {"textDocument": {"uri": uri}})
			del documents[uri]
			for name, settings, changed in (
					("host-keyword", {"defines": ["import=print(1);"]}, False),
					("host-function-keyword", {"defines": [], "predefinedMacros": [
						{"name": "import", "parameters": [], "body": "print(1);"}]}, True)):
				client.send("workspace/didChangeConfiguration", {"settings": {"veroscript": settings}})
				original = imp + "\n" + imp + "\n"
				uri = open_doc("organize-" + name, original)
				params["textDocument"]["uri"] = uri
				actions = ask("organize-" + name, "textDocument/codeAction", params)
				if changed:
					assert len(actions) == 1, actions
					assert apply_edits(original, actions[0]["edit"]["changes"][uri]) == imp + "\n"
				else:
					assert actions == [], actions
			client.send("workspace/didChangeConfiguration", {"settings": {"veroscript": {"defines": [], "predefinedMacros": []}}})
			uri = open_doc("organize-overlay-macros", 'import "overlay-macros.vs";\n' * 3)
			(root / "overlay-macros.vs").write_text("", encoding="utf-8")
			open_doc("overlay-macros", "#define_export import print(1);\n")
			params["textDocument"]["uri"] = uri
			assert ask("organize-overlay-macros", "textDocument/codeAction", params) == []
			for newline, tag in (("\n", "lf"), ("\r\n", "crlf")):
				for incomplete in (False, True):
					name = tag + ("-unfinished" if incomplete else "-complete")
					source = 'void main(){string text=r"start' + newline + "  int   x=1;}" + newline
					if not incomplete:
						source += 'tail\\";' + newline + "int   y=2;" + newline + "}"
					uri = open_doc("raw-" + name, source)
					doc = {"textDocument": {"uri": uri}}
					selection = {"start": {"line": 1, "character": 0},
								 "end": {"line": 2, "character": 0}}
					edits = ask("raw-range-" + name, "textDocument/rangeFormatting",
						{**doc, "range": selection, "options": {"tabSize": 4, "insertSpaces": True}})
					assert edits == [], edits
					for trigger, position in (("\n", {"line": 2, "character": 0}),
							(";", {"line": 1, "character": 12}), ("}", {"line": 1, "character": 13})):
						edits = ask("raw-on-type-" + name + repr(trigger), "textDocument/onTypeFormatting",
							{**doc, "position": position, "ch": trigger,
							 "options": {"tabSize": 4, "insertSpaces": True}})
						assert edits == [] and apply_edits(source, edits) == source, edits
					if incomplete:
						continue
					edits = ask("raw-following-code-" + tag, "textDocument/rangeFormatting",
						{**doc, "range": {"start": {"line": 3, "character": 0},
							"end": {"line": 4, "character": 0}},
						 "options": {"tabSize": 4, "insertSpaces": True}})
					assert edits and "int y = 2;" in edits[0]["newText"], edits
					formatted = apply_edits(source, edits)
					assert 'r"start' + newline + "  int   x=1;}" + newline + 'tail\\";' in formatted, formatted
					change_doc(uri, formatted, 2)
					repeated = ask("raw-following-idempotent-" + tag, "textDocument/rangeFormatting",
						{**doc, "range": {"start": {"line": 3, "character": 0},
							"end": {"line": 4, "character": 0}},
						 "options": {"tabSize": 4, "insertSpaces": True}})
					assert apply_edits(formatted, repeated) == formatted, repeated

				# Enter has already added the newline before this request is sent.
				entered = "void main(){" + newline + "  int value=1;" + newline + newline + "}"
				uri = open_doc("enter-" + tag, entered)
				params = {"textDocument": {"uri": uri}, "position": {"line": 2, "character": 0},
					"ch": "\n", "options": {"tabSize": 2, "insertSpaces": True}}
				edits = ask("enter-preserved-" + tag, "textDocument/onTypeFormatting", params)
				formatted = apply_edits(entered, edits)
				assert formatted.count(newline) == entered.count(newline) and "int value = 1;" in formatted, formatted
				change_doc(uri, formatted, 2)
				repeated = ask("enter-idempotent-" + tag, "textDocument/onTypeFormatting", params)
				assert apply_edits(formatted, repeated) == formatted, repeated

			source = "void main(){HostAlias value=1;}"
			uri = open_doc("catalog-consumer", source)
			params = {"textDocument": {"uri": uri}, "position": {"line": 0, "character": 17}}

			def hover(name, expected):
				value = ask(name, "textDocument/hover", params)
				text = value["contents"]["value"]
				assert expected in text, (name, text)
				return text

			hover("catalog-initial", "int")
			assert not any(m.get("method") == "window/logMessage" and m["params"]["type"] == 2
						   for m in client.messages), client.messages
			registrations = [m for m in client.messages if m.get("method") == "client/registerCapability"]
			patterns = registrations[-1]["params"]["registrations"][0]["registerOptions"]["watchers"]
			catalog_patterns = [w["globPattern"] for w in patterns if isinstance(w["globPattern"], dict)]
			assert len(catalog_patterns) == 1 and catalog_patterns[0]["baseUri"] == root.as_uri(), patterns
			assert "[[]" in catalog_patterns[0]["pattern"] and "host" in catalog_patterns[0]["pattern"], patterns
			stamp = catalog.stat()
			catalog.write_text(catalog_text("any"), encoding="utf-8")
			os.utime(catalog, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
			assert catalog.stat().st_size == stamp.st_size
			watched()
			hover("catalog-same-stamp-notified", "any")
			catalog.write_text(catalog_text("bool"), encoding="utf-8")
			os.utime(catalog, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
			hover("catalog-size-change-no-event", "bool")
			catalog.write_text("{invalid catalog}", encoding="utf-8")
			watched()
			hover("catalog-invalid-retains-last", "bool")
			assert any(m.get("method") == "window/logMessage" and m["params"]["type"] == 2
					   for m in client.messages)
			# The LSP publishes one warning per stale episode. Restore a different
			# valid alias first and wait until hover observes it.
			catalog.write_text(catalog_text("any"), encoding="utf-8")
			watched()
			hover("catalog-valid-before-versionless", "any")
			before_versionless = len(client.messages)
			versionless = json.loads(catalog_text("int"))
			del versionless["version"]
			catalog.write_text(json.dumps(versionless), encoding="utf-8")
			watched()
			hover("catalog-missing-version-retains-last", "any")
			notices = client.messages[before_versionless:]
			assert any(m.get("method") == "window/logMessage" and m["params"]["type"] == 2 and
					   "missing binding catalog version" in m["params"]["message"] for m in notices), notices
			catalog.write_text(catalog_text("int"), encoding="utf-8")
			watched()
			hover("catalog-recovered", "int")
			catalog.unlink()
			watched()
			hover("catalog-deleted-retains-last", "int")
			catalog.write_text(catalog_text("any"), encoding="utf-8")
			watched()
			hover("catalog-recreated", "any")
			replacement = root / "replacement.json"
			replacement.write_text(catalog_text("bool"), encoding="utf-8")
			client.send("workspace/didChangeConfiguration",
				{"settings": {"veroscript": {"bindingCatalogPaths": [str(replacement)]}}})
			hover("catalog-reconfigured", "bool")
			assert any(m.get("method") == "client/unregisterCapability" for m in client.messages)
			registrations = [m for m in client.messages if m.get("method") == "client/registerCapability"]
			patterns = registrations[-1]["params"]["registrations"][0]["registerOptions"]["watchers"]
			catalog_patterns = [w["globPattern"] for w in patterns if isinstance(w["globPattern"], dict)]
			assert len(catalog_patterns) == 1 and catalog_patterns[0]["pattern"] == "replacement.json", patterns
			ids = [m["id"] for m in client.messages if m.get("method", "").startswith("client/")]
			assert len(ids) == len(set(ids)), ids

			# Unopened disk dependency modified with identical byte size and identical
			# mtime (without didChangeWatchedFiles) must invalidate cached snapshots
			# across definition, references, and rename.
			dep_path = root / "same_stamp_dep.vs"
			dep_v1 = "export int named() { return 1; }\n  \n"
			dep_v2 = "  export int named() { return 1; }\n\n"
			assert len(dep_v1.encode("utf-8")) == len(dep_v2.encode("utf-8"))
			dep_path.write_text(dep_v1, encoding="utf-8")
			dep_stat = dep_path.stat()
			entry_source = 'import "same_stamp_dep.vs";\nint main() {\n\tint x = named();\n\tx = x + 1;\n\treturn x;\n}\n'
			entry_uri = open_doc("same_stamp_entry", entry_source)
			call_pos = point(entry_source, entry_source.index("named()"))
			# Warm semantic snapshot cache.
			warm_tokens = ask("same-stamp-warm-tokens", "textDocument/semanticTokens/full",
				{"textDocument": {"uri": entry_uri}})
			assert warm_tokens["data"], warm_tokens
			# Document highlights reuse validated entry tree and report exact write/read/text kinds.
			x_pos = point(entry_source, entry_source.index("x = named"))
			highlights = ask("same-stamp-highlights", "textDocument/documentHighlight",
				{"textDocument": {"uri": entry_uri}, "position": x_pos})
			assert len(highlights) == 4, highlights
			assert any(h.get("kind") == 3 for h in highlights), highlights
			assert any(h.get("kind") == 2 for h in highlights), highlights
			def_v1 = ask("same-stamp-def-v1", "textDocument/definition",
				{"textDocument": {"uri": entry_uri}, "position": call_pos})
			assert len(def_v1) == 1 and def_v1[0]["uri"] == dep_path.as_uri(), def_v1
			v1_def_col = def_v1[0]["range"]["start"]["character"]
			refs_v1 = ask("same-stamp-refs-v1", "textDocument/references",
				{"textDocument": {"uri": entry_uri}, "position": call_pos,
				 "context": {"includeDeclaration": True}})
			dep_refs_v1 = [r for r in refs_v1 if r["uri"] == dep_path.as_uri()]
			assert len(dep_refs_v1) == 1, refs_v1
			v1_ref_col = dep_refs_v1[0]["range"]["start"]["character"]
			rename_v1 = ask("same-stamp-rename-v1", "textDocument/rename",
				{"textDocument": {"uri": entry_uri}, "position": call_pos, "newName": "renamed"})
			dep_edits_v1 = rename_v1["changes"].get(dep_path.as_uri(), [])
			assert len(dep_edits_v1) == 1 and dep_edits_v1[0]["range"]["start"]["character"] == v1_ref_col, rename_v1

			# Overwrite unopened dependency with same byte size and exact original mtime.
			dep_path.write_text(dep_v2, encoding="utf-8")
			os.utime(dep_path, ns=(dep_stat.st_atime_ns, dep_stat.st_mtime_ns))
			assert dep_path.stat().st_size == dep_stat.st_size
			assert dep_path.stat().st_mtime_ns == dep_stat.st_mtime_ns

			def_v2 = ask("same-stamp-def-v2", "textDocument/definition",
				{"textDocument": {"uri": entry_uri}, "position": call_pos})
			assert len(def_v2) == 1 and def_v2[0]["uri"] == dep_path.as_uri(), def_v2
			assert def_v2[0]["range"]["start"]["character"] == v1_def_col + 2, (def_v1, def_v2)
			refs_v2 = ask("same-stamp-refs-v2", "textDocument/references",
				{"textDocument": {"uri": entry_uri}, "position": call_pos,
				 "context": {"includeDeclaration": True}})
			dep_refs_v2 = [r for r in refs_v2 if r["uri"] == dep_path.as_uri()]
			assert len(dep_refs_v2) == 1 and dep_refs_v2[0]["range"]["start"]["character"] == v1_ref_col + 2, (refs_v1, refs_v2)
			rename_v2 = ask("same-stamp-rename-v2", "textDocument/rename",
				{"textDocument": {"uri": entry_uri}, "position": call_pos, "newName": "renamed"})
			dep_edits_v2 = rename_v2["changes"].get(dep_path.as_uri(), [])
			assert len(dep_edits_v2) == 1 and dep_edits_v2[0]["range"]["start"]["character"] == v1_ref_col + 2, rename_v2

			# Code actions outside type bodies skip override member completion while
			# type bodies continue to offer inherited override/interface actions.
			override_source = (
				"class Base {\n\tpublic:\n\tvirtual int Value() { return 1; }\n};\n"
				"class Derived : public Base {\n\tpublic:\n\t\n};\n"
				"int main() {\n\treturn 0;\n}\n")
			override_uri = open_doc("code_action_scope", override_source)
			outside_pos = point(override_source, override_source.index("return 0;"))
			outside_actions = ask("code-action-outside-type-body", "textDocument/codeAction",
				{"textDocument": {"uri": override_uri},
				 "range": {"start": outside_pos, "end": outside_pos},
				 "context": {"diagnostics": [], "only": ["refactor.rewrite"]}})
			assert outside_actions == [], outside_actions
			inside_pos = point(override_source, override_source.index("\t\n};") + 1)
			inside_actions = ask("code-action-inside-type-body", "textDocument/codeAction",
				{"textDocument": {"uri": override_uri},
				 "range": {"start": inside_pos, "end": inside_pos},
				 "context": {"diagnostics": [], "only": ["refactor.rewrite"]}})
			assert any("Value" in a.get("title", "") for a in inside_actions), inside_actions

			# W1 definite-assignment LSP diagnostics: report at read site, clear on fix.
			da_bad = (
				"int Compute(bool flag) {\n"
				"\tint value;\n"
				"\tif (flag) { value = 1; }\n"
				"\treturn value;\n"
				"}\n")
			da_uri = open_doc("w1_definite_assignment", da_bad)
			_ = ask("w1-da-barrier-bad", "textDocument/documentSymbol", {"textDocument": {"uri": da_uri}})
			da_bad_diags = [
				m["params"]["diagnostics"]
				for m in client.messages
				if m.get("method") == "textDocument/publishDiagnostics"
				and m["params"].get("uri") == da_uri
			]
			assert da_bad_diags and da_bad_diags[-1], da_bad_diags
			assert any(d["range"]["start"]["line"] == 3 for d in da_bad_diags[-1]), da_bad_diags[-1]
			da_good = da_bad.replace("if (flag) { value = 1; }", "if (flag) { value = 1; } else { value = 2; }")
			documents[da_uri] = da_good
			client.send("textDocument/didChange", {
				"textDocument": {"uri": da_uri, "version": 2},
				"contentChanges": [{"text": da_good}]})
			_ = ask("w1-da-barrier-good", "textDocument/documentSymbol", {"textDocument": {"uri": da_uri}})
			da_good_diags = [
				m["params"]["diagnostics"]
				for m in client.messages
				if m.get("method") == "textDocument/publishDiagnostics"
				and m["params"].get("uri") == da_uri
			]
			assert da_good_diags and da_good_diags[-1] == [], da_good_diags[-1]

			# W6 Phase 2: unsaved-edit semantic refresh + cross-file reference/rename reuse
			# with UTF-16 CJK & surrogate pair offsets across LSP requests.
			utf16_dep_v1 = (
				'/* 中文😀 */ export int helper(int count) {\n'
				'\treturn count + 1;\n'
				'}\n')
			utf16_dep_uri = open_doc("utf16_dep", utf16_dep_v1)
			utf16_entry_v1 = (
				'import "utf16_dep.vs";\n'
				'int main() {\n'
				'\tstring label = "中文😀"; int r = helper(1);\n'
				'\treturn r;\n'
				'}\n')
			utf16_entry_uri = open_doc("utf16_entry", utf16_entry_v1)
			sem_full_v1 = ask("utf16-sem-full-v1", "textDocument/semanticTokens/full",
				{"textDocument": {"uri": utf16_entry_uri}})
			assert sem_full_v1["data"] and sem_full_v1.get("resultId"), sem_full_v1
			# Apply unsaved edit adding extra surrogate pair before helper(1).
			utf16_entry_v2 = utf16_entry_v1.replace('"中文😀"', '"中文😀🚀"')
			documents[utf16_entry_uri] = utf16_entry_v2
			client.send("textDocument/didChange", {
				"textDocument": {"uri": utf16_entry_uri, "version": 2},
				"contentChanges": [{"text": utf16_entry_v2}]})
			sem_delta = ask("utf16-sem-delta-v2", "textDocument/semanticTokens/full/delta",
				{"textDocument": {"uri": utf16_entry_uri}, "previousResultId": sem_full_v1["resultId"]})
			assert "edits" in sem_delta or "data" in sem_delta, sem_delta
			utf16_call_pos = point(utf16_entry_v2, utf16_entry_v2.index("helper(1)"))
			utf16_def = ask("utf16-def-v2", "textDocument/definition",
				{"textDocument": {"uri": utf16_entry_uri}, "position": utf16_call_pos})
			assert len(utf16_def) == 1 and utf16_def[0]["uri"] == utf16_dep_uri, utf16_def
			utf16_refs = ask("utf16-refs-v2", "textDocument/references",
				{"textDocument": {"uri": utf16_entry_uri}, "position": utf16_call_pos,
				 "context": {"includeDeclaration": True}})
			assert any(r["uri"] == utf16_dep_uri for r in utf16_refs), utf16_refs
			assert any(r["uri"] == utf16_entry_uri and r["range"]["start"] == utf16_call_pos for r in utf16_refs), utf16_refs
			utf16_rename = ask("utf16-rename-v2", "textDocument/rename",
				{"textDocument": {"uri": utf16_entry_uri}, "position": utf16_call_pos, "newName": "helper_renamed"})
			assert utf16_dep_uri in utf16_rename["changes"] and utf16_entry_uri in utf16_rename["changes"], utf16_rename
			utf16_sig_pos = point(utf16_entry_v2, utf16_entry_v2.index("helper(1)") + len("helper("))
			utf16_sig = ask("utf16-sig-v2", "textDocument/signatureHelp",
				{"textDocument": {"uri": utf16_entry_uri}, "position": utf16_sig_pos})
			assert utf16_sig and utf16_sig.get("signatures"), utf16_sig
			utf16_comp = ask("utf16-comp-v2", "textDocument/completion",
				{"textDocument": {"uri": utf16_entry_uri}, "position": utf16_call_pos})
			assert any(item["label"] == "helper" for item in utf16_comp["items"]), utf16_comp
			utf16_outline = ask("utf16-outline-v2", "textDocument/documentSymbol",
				{"textDocument": {"uri": utf16_entry_uri}})
			assert {s["name"] for s in utf16_outline} == {"utf16_dep.vs", "main"}, utf16_outline

			# W2 + W3 + W4 LSP coverage: generic type aliases (`typedef Type Alias;` & `using`),
			# `null` literal, two-level `const` + `handle<T>` direct method forwarding, and
			# enum member & parameter annotations.
			w234_source = (
				"class Counter { public: int count; int Read() const { return count; } };\n"
				"template<typename T> typedef array<T> List;\n"
				"template<typename T> using Box = handle<T>;\n"
				"enum Mode { @Primary Fast = 1, Slow = 2 };\n"
				"int Run(@Tag int x, Box<Counter> h) {\n"
				"\tCounter empty = null;\n"
				"\tList<int> items = List<int>();\n"
				"\titems.push(x);\n"
				"\treturn h.Read();\n"
				"}\n")
			w234_uri = open_doc("w234_sync", w234_source)
			w234_outline = ask("w234-outline", "textDocument/documentSymbol",
				{"textDocument": {"uri": w234_uri}})
			list_sym = next(s for s in w234_outline if s["name"] == "List")
			assert "template" in list_sym.get("detail", "") and "array<T>" in list_sym.get("detail", ""), list_sym
			# Hover on generic typedef preserves `template<...>` and `typedef` keyword + order.
			list_hover = ask("w234-typedef-hover", "textDocument/hover", {
				"textDocument": {"uri": w234_uri},
				"position": point(w234_source, w234_source.index("List<int> items") + 1)})
			assert "template" in str(list_hover) and "typedef" in str(list_hover) and "array<T>" in str(list_hover), list_hover
			# Direct method forwarding `h.Read()` on `Box<Counter>` (`handle<Counter>`) resolves to Counter::Read.
			read_pos = point(w234_source, w234_source.index("h.Read()") + 2)
			read_def = ask("w234-handle-forward-def", "textDocument/definition", {
				"textDocument": {"uri": w234_uri}, "position": read_pos})
			assert len(read_def) == 1 and read_def[0]["range"]["start"]["line"] == 0, read_def
			read_hover = ask("w234-handle-forward-hover", "textDocument/hover", {
				"textDocument": {"uri": w234_uri}, "position": read_pos})
			assert "Read" in str(read_hover) and "int" in str(read_hover), read_hover
			# Generic alias expansion member completion on `items.` offers `push`.
			items_push_pos = point(w234_source, w234_source.index("items.push") + len("items."))
			items_comp = ask("w234-generic-alias-member-comp", "textDocument/completion", {
				"textDocument": {"uri": w234_uri}, "position": items_push_pos})
			assert any(item["label"] == "push" for item in items_comp["items"]), items_comp
			# Semantic tokens succeed with `null`, generic `typedef`, and enum/parameter annotations.
			w234_tokens = ask("w234-semantic-tokens", "textDocument/semanticTokens/full",
				{"textDocument": {"uri": w234_uri}})
			assert w234_tokens["data"], w234_tokens
		finally:
			client.close()
			save()

		# Older clients use string glob patterns, with the same event semantics.
		documents = {}
		client = Wire(lsp, root)
		sessions.append(client)
		try:
			ask("legacy-watch-initialize", "initialize", {"rootUri": root.as_uri(), "locale": "en-US",
				"capabilities": {"workspace": {"didChangeWatchedFiles": {"dynamicRegistration": True}}}})
			client.send("workspace/didChangeConfiguration",
				{"settings": {"veroscript": {"bindingCatalogPaths": [str(catalog)]}}})
			client.send("initialized")
			uri = open_doc("legacy-catalog-consumer", source)
			params = {"textDocument": {"uri": uri}, "position": {"line": 0, "character": 17}}
			hover("legacy-watch-catalog", "any")
			registration = next(m for m in client.messages if m.get("method") == "client/registerCapability")
			patterns = registration["params"]["registrations"][0]["registerOptions"]["watchers"]
			assert all(isinstance(w["globPattern"], str) for w in patterns), patterns
			assert any("[[]" in w["globPattern"] and "host" in w["globPattern"] for w in patterns), patterns
			stamp = catalog.stat()
			catalog.write_text(catalog_text("int"), encoding="utf-8")
			os.utime(catalog, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
			watched()
			hover("legacy-watch-catalog-refreshed", "int")
		finally:
			client.close()
			save()

		# DAP uses the same path identities as LSP, and a rejected launch must
		# retain the registry referenced by the already compiled program.
		catalog.write_text(catalog_text("int"), encoding="utf-8")
		catalog_paths = [catalog.name, str(catalog), str(root) + "/./" + catalog.name]
		if sys.platform == "win32":
			catalog_paths.append(str(catalog).upper())
		source = 'void main(){HostAlias value=42;print(value);}'
		documents = {(root / "dap-alias.vs").as_uri(): source}
		for command in ("launch", "attach"):
			debugger = Wire(dap, root, dap=True)
			sessions.append(debugger)
			try:
				ask("dap-alias-initialize-" + command, "initialize", {}, debugger)
				ask("dap-alias-" + command, command, {"source": source, "fileLabel": "dap-alias.vs",
					"bindingCatalogPaths": catalog_paths}, debugger)
				ask("dap-alias-configured-" + command, "configurationDone", {}, debugger)
				debugger.event("terminated")
				assert any(m.get("event") == "output" and m["body"].get("output") == "42\n"
					for m in debugger.messages), debugger.messages
				assert any(m.get("event") == "exited" and m["body"]["exitCode"] == 0
					for m in debugger.messages), debugger.messages
			finally:
				debugger.close()
				save()

		other_catalog = root / "dap-other.json"
		other_catalog.write_text(catalog_text("float").replace("HostAlias", "HostOther"), encoding="utf-8")
		source = 'void main(){HostAlias value=42;HostOther other=0.5;print(value);print(other);}'
		documents = {(root / "dap-distinct.vs").as_uri(): source}
		debugger = Wire(dap, root, dap=True)
		sessions.append(debugger)
		try:
			ask("dap-distinct-initialize", "initialize", {}, debugger)
			ask("dap-distinct-launch", "launch", {"source": source, "fileLabel": "dap-distinct.vs",
				"bindingCatalogPaths": [str(catalog), str(other_catalog)]}, debugger)
			ask("dap-distinct-configured", "configurationDone", {}, debugger)
			debugger.event("terminated")
			outputs = [m["body"].get("output") for m in debugger.messages if m.get("event") == "output"]
			assert "42\n" in outputs and "0.5\n" in outputs, outputs
		finally:
			debugger.close()
			save()

		functions = root / "dap-functions.json"
		function_catalog = {"version": 1, "functions": [
			{"name": "hostProbe", "returnType": "int", "paramTypes": []}], "types": [],
			"typeAliases": [{"name": "HostAlias", "typeParams": [], "targetTypeName": "int"}]}
		functions.write_text(json.dumps(function_catalog), encoding="utf-8")
		partial = root / "dap-partial.json"
		partial.write_text(json.dumps({**function_catalog, "functions": [
			{"name": "otherProbe", "returnType": "int", "paramTypes": []}]}), encoding="utf-8")
		versionless = root / "dap-versionless.json"
		versionless.write_text(json.dumps({"functions": []}), encoding="utf-8")
		failures = {
			"partial-catalog": {"bindingCatalogPaths": [str(partial), str(root / "missing.json")]},
			"missing-catalog-version": {"bindingCatalogPaths": [str(partial), str(versionless)]},
			"distinct-duplicate": {"bindingCatalogPaths": [str(functions), str(catalog)]},
			"environment": {"bindingCatalogPaths": [str(partial)], "env": {"bad=name": "value"}},
			"directory": {"bindingCatalogPaths": [str(partial)], "cwd": str(root / "missing-directory")}}
		source = 'void main(){print("before");print(hostProbe());print("after");}'
		documents = {(root / "dap-retained.vs").as_uri(): source}
		for name, arguments in failures.items():
			debugger = Wire(dap, root, dap=True)
			sessions.append(debugger)
			try:
				ask("dap-retained-initialize-" + name, "initialize", {"locale": "en-US"}, debugger)
				ask("dap-retained-launch-" + name, "launch", {"source": source,
					"fileLabel": "dap-retained.vs", "bindingCatalogPaths": [str(functions)]}, debugger)
				ask("dap-rejected-launch-" + name, "launch", {"source": "void main(){}", **arguments},
					debugger, False)
				if name == "missing-catalog-version":
					assert "missing binding catalog version" in records[-1]["response"]["message"], records[-1]
				threads = ask("dap-retained-threads-" + name, "threads", {}, debugger)
				assert [t["id"] for t in threads["threads"]] == [1], threads
				ask("dap-retained-configured-" + name, "configurationDone", {}, debugger)
				debugger.event("terminated")
				outputs = [m["body"] for m in debugger.messages if m.get("event") == "output"]
				assert any(o.get("category") == "stderr" and "not linked for execution" in o["output"]
					for o in outputs), outputs
				assert any(o.get("output") == "before\n" for o in outputs), outputs
				assert not any(o.get("output") == "after\n" for o in outputs), outputs
				assert any(m.get("event") == "exited" and m["body"]["exitCode"] == 1
					for m in debugger.messages), debugger.messages
			finally:
				debugger.close()
				save()

		source = 'int inner(){\nint value=1;\nreturn value;\n}\nint outer(){return inner();}\nint main(){print("中文😀");return outer();}\n'
		program = root / "stack.vs"
		program.write_text(source, encoding="utf-8")
		documents = {program.as_uri(): source}
		debugger = Wire(dap, root, dap=True)
		sessions.append(debugger)
		try:
			ask("dap-initialize", "initialize", {"adapterID": "veroscript"}, debugger)
			ask("dap-launch", "launch", {"program": str(program)}, debugger)
			ask("dap-breakpoints", "setBreakpoints", {"source": {"path": str(program)},
				"breakpoints": [{"line": 2}]}, debugger)
			ask("dap-configured", "configurationDone", {}, debugger)
			debugger.event("stopped")
			# Columns must describe the loaded version even after a disk edit.
			program.write_text(source.replace("中文😀", "changed"), encoding="utf-8")
			full = ask("dap-stack-full", "stackTrace", {"threadId": 1}, debugger)
			assert full["totalFrames"] == 3 and len(full["stackFrames"]) == 3, full
			main = next(f for f in full["stackFrames"] if f["name"] == "main")
			prefix = source.splitlines()[5].split("outer")[0]
			assert main["column"] == len(prefix.encode("utf-16-le")) // 2 + 1, main
			for start, levels in ((0, 1), (1, 1), (1, 0), (2, 9), (3, 1), (2147483647, 2147483647),
					(0, 4294967295), (4294967295, 4294967295)):
				page = ask(f"dap-stack-page-{start}-{levels}", "stackTrace",
					{"threadId": 1, "startFrame": start, "levels": levels}, debugger)
				expected = full["stackFrames"][start:] if levels == 0 else full["stackFrames"][start:start + levels]
				assert page["stackFrames"] == expected and page["totalFrames"] == 3, page
			for key in ("startFrame", "levels"):
				ask("dap-negative-" + key, "stackTrace", {"threadId": 1, key: -1}, debugger, False)
				for index, value in enumerate(("1", True, 0.5, 1e100, 4294967296)):
					ask(f"dap-malformed-{key}-{index}", "stackTrace",
						{"threadId": 1, key: value}, debugger, False)
			for command in ("stackTrace", "continue", "next", "stepIn", "stepOut", "pause"):
				ask("dap-wrong-thread-" + command, command, {"threadId": 42}, debugger, False)
			for index, value in enumerate(("1", True, 1.5, 1e100)):
				ask(f"dap-malformed-thread-{index}", "continue", {"threadId": value}, debugger, False)
			current = ask("dap-stack-after-rejections", "stackTrace", {"threadId": 1}, debugger)
			assert current == full, current
			scopes = ask("dap-scopes-after-rejections", "scopes",
				{"frameId": full["stackFrames"][0]["id"]}, debugger)
			assert scopes["scopes"], scopes
		finally:
			debugger.close()
			save()
		imported = root / "unicode-library.vs"
		imported_source = 'int inner(){\r\nint value=1;\r\nreturn value;\r\n}\r\nexport int outer(){print("中文😀");return inner();}\r\n'
		imported.write_text(imported_source, encoding="utf-8")
		source = 'import "unicode-library.vs";\r\nint main(){return outer();}\r\n'
		program.write_text(source, encoding="utf-8")
		documents = {program.as_uri(): source, imported.as_uri(): imported_source}
		debugger = Wire(dap, root, dap=True)
		sessions.append(debugger)
		try:
			ask("dap-zero-initialize", "initialize",
				{"adapterID": "veroscript", "linesStartAt1": False, "columnsStartAt1": False}, debugger)
			ask("dap-zero-launch", "launch", {"program": str(program)}, debugger)
			ask("dap-zero-breakpoints", "setBreakpoints", {"source": {"path": str(imported)},
				"breakpoints": [{"line": 1}]}, debugger)
			ask("dap-zero-configured", "configurationDone", {}, debugger)
			debugger.event("stopped")
			imported.write_text(imported_source.replace("中文😀", "changed"), encoding="utf-8")
			frames = ask("dap-zero-imported-columns", "stackTrace", {"threadId": 1}, debugger)["stackFrames"]
			outer = next(f for f in frames if f["name"] == "outer")
			prefix = imported_source.splitlines()[4].split("inner")[0]
			assert outer["column"] == len(prefix.encode("utf-16-le")) // 2 and outer["line"] == 4, outer
		finally:
			debugger.close()
			save()
		source = '\ufeffint main(){print("中文😀");return inner();}\nint inner(){\nint value=1;\nreturn value;\n}\n'
		program.write_text(source, encoding="utf-8")
		documents = {program.as_uri(): source}
		debugger = Wire(dap, root, dap=True)
		sessions.append(debugger)
		try:
			ask("dap-bom-initialize", "initialize", {"adapterID": "veroscript"}, debugger)
			ask("dap-bom-launch", "launch", {"program": str(program)}, debugger)
			ask("dap-bom-breakpoints", "setBreakpoints", {"source": {"path": str(program)},
				"breakpoints": [{"line": 3}]}, debugger)
			ask("dap-bom-configured", "configurationDone", {}, debugger)
			debugger.event("stopped")
			frames = ask("dap-bom-columns", "stackTrace", {"threadId": 1}, debugger)["stackFrames"]
			main = next(f for f in frames if f["name"] == "main")
			prefix = source.splitlines()[0].lstrip('\ufeff').split("inner")[0]
			assert main["column"] == len(prefix.encode("utf-16-le")) // 2 + 1, main
		finally:
			debugger.close()
			save()
	print(f"Protocol review: {len(records)} cases passed.")


if __name__ == "__main__":
	run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(sys.argv[3]).resolve())
