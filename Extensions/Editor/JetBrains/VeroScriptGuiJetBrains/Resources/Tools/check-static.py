# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Small source/resource checks, without Gradle, JVM or native process startup."""
from pathlib import Path
import json
import re
import runpy
import sys
import xml.etree.ElementTree as ET


def _active_message_placeholders(pattern):
	"""Return MessageFormat placeholders outside single-quoted literal spans; reject unclosed quotes."""
	placeholders = []
	in_quote = False
	index = 0
	length = len(pattern)
	while index < length:
		ch = pattern[index]
		if ch == "'":
			if index + 1 < length and pattern[index + 1] == "'":
				index += 2
			else:
				in_quote = not in_quote
				index += 1
			continue
		if not in_quote and ch == "{":
			match = re.match(r'\{\d+\}', pattern[index:])
			if match:
				placeholders.append(match.group(0))
				index += len(match.group(0))
				continue
		index += 1
	assert not in_quote, (pattern, "Unclosed MessageFormat quote")
	return placeholders


def check(plugin):
	repo = plugin.parents[3]
	locale_registry = json.loads((repo / "Resources/locales.json").read_text(encoding="utf-8"))
	locale_tags = [entry["tag"] for entry in locale_registry["locales"]]
	assert locale_tags and "en-US" in locale_tags, "Invalid locale registry"
	descriptor = ET.parse(plugin / "Resources/META-INF/plugin.xml").getroot()
	assert descriptor.findtext("id") == "com.vanstysanic.veroscript.gui"
	assert "com.vanstysanic.veroscript" in [node.text for node in descriptor.findall("depends")]
	classes = set()
	sources = list((plugin / "src").rglob("*.kt"))
	for path in sources:
		text = path.read_text(encoding="utf-8")
		assert text.startswith("// SPDX-FileCopyrightText: VanstySanic\n// SPDX-License-Identifier: MIT\n"), path
		package = re.search(r'^package ([\w.]+)', text, re.M)[1]
		classes.update(package + "." + name for name in re.findall(r'^(?:abstract )?(?:data )?(?:class|object) (\w+)', text, re.M))
	for element in descriptor.iter():
		for key in ("implementationClass", "implementation", "class", "className", "forClass"):
			if element.get(key):
				assert element.get(key) in classes, (key, element.get(key))
	resources = plugin / "Resources/Localization/messages"
	bundles = {}
	for path in sorted(resources.glob("*.properties")):
		pairs = [line.partition("=") for line in path.read_text(encoding="utf-8").splitlines()
				 if line and not line.startswith("#")]
		assert all(separator and value.strip() for key, separator, value in pairs), path
		keys = [key for key, _, _ in pairs]
		assert len(keys) == len(set(keys)), path
		bundles[path.name] = {key: value for key, _, value in pairs}
	expected_bundles = {
		"VeroScriptGuiBundle.properties" if tag == "en-US"
		else f"VeroScriptGuiBundle_{tag.replace('-', '_')}.properties"
		for tag in locale_tags
	}
	assert set(bundles.keys()) == expected_bundles, (sorted(bundles.keys()), sorted(expected_bundles))
	reference = bundles["VeroScriptGuiBundle.properties"]
	for filename, bundle in bundles.items():
		assert bundle.keys() == reference.keys(), filename
		for key, value in bundle.items():
			expected_placeholders = re.findall(r'\{\d+\}', reference[key])
			assert re.findall(r'\{\d+\}', value) == expected_placeholders, (filename, key)
			if expected_placeholders:
				assert _active_message_placeholders(value) == expected_placeholders, (
					filename, key, "MessageFormat quoting swallows placeholder"
				)
	for path in sources:
		for key in re.findall(r'message\("([\w.]+)"', path.read_text(encoding="utf-8")):
			assert key in reference, (path, key)
	for key in ("run.previewName", "run.checkName", "run.compileName"):
		assert key in reference
	# Inspect owned inputs only; Gradle caches/sandboxes may contain a complete SDK.
	owned = [path for root in (plugin / "src", plugin / "Resources") for path in root.rglob("*")]
	owned.extend(plugin.iterdir())
	for path in owned:
		if path.is_file() and "Licenses" not in path.parts and path.suffix in {
			".kt", ".kts", ".properties", ".md", ".xml", ".svg", ".py", ".json"
		}:
			assert all(line == line.rstrip() for line in path.read_text(encoding="utf-8").splitlines()), path
	docs_root = plugin / "Resources/Docs"
	docs = sorted(docs_root.glob("*/*/index.md"))
	expected_docs = {
		f"{section}/{tag}/index.md"
		for section in ("User", "Developer")
		for tag in locale_tags
	}
	actual_docs = {path.relative_to(docs_root).as_posix() for path in docs}
	assert actual_docs == expected_docs, (sorted(actual_docs), sorted(expected_docs))
	link_count = 0
	for path in docs + [plugin / "README.md"]:
		for target in re.findall(r'\]\(([^)]+)\)', path.read_text(encoding="utf-8")):
			if re.match(r'[\w+.-]+:', target) or target.startswith("#"):
				continue
			link_count += 1
			assert (path.parent / target.split("#")[0]).resolve().is_file(), (path, target)
	module_manifest = json.loads((plugin / "Resources/Docs/manifest.json").read_text(encoding="utf-8"))
	route = "$module/" + module_manifest["module"] + "/Resources/Docs/manifest.json"
	documentation = json.loads((repo / "Resources/Docs/documentation.json").read_text(encoding="utf-8"))
	assert documentation["modules"].count(route) == 1
	for locale in locale_tags:
		root_guide = repo / "Resources/Docs/User" / locale / "index.md"
		assert "VeroScriptGuiJetBrains/Resources/Docs/User/" + locale + "/index.md" in root_guide.read_text(encoding="utf-8"), root_guide
	generator = runpy.run_path(str(plugin / "Resources/Tools/update-catalog.py"))
	actual = json.loads((plugin / "Resources/Catalog/gui.json").read_text(encoding="utf-8"))
	assert actual["schemaVersion"] == 2
	assert generator["catalog"](plugin) == actual, "GUI source metadata changed; regenerate and review the catalog"
	names = {item["name"] for item in actual["types"]}
	assert len(names) == len(actual["types"]), "Duplicate GUI type names"
	aliases = {}
	for item in actual["types"]:
		for alias in {item["name"], item["mark"], item["qualifiedName"]}:
			assert alias and aliases.get(alias, item["name"]) == item["name"], ("Ambiguous GUI tag", alias)
			aliases[alias] = item["name"]
	assert all(not item["base"] or item["base"] in names for item in actual["types"])
	for name in ("gui.svg", "gui_dark.svg", "pluginIcon.svg", "pluginIcon_dark.svg"):
		ET.parse(plugin / "Resources/Assets/Icons" / name)
	base = plugin.parent / "VeroScriptJetBrains"
	for name in ("Gradle-LICENSE.txt", "Gradle-NOTICE.txt"):
		relative = "Resources/Licenses/" + name
		assert (base / relative).read_bytes() == (plugin / relative).read_bytes()
	assert (repo / "LICENSE").is_file()
	print(json.dumps({"kotlin_files": len(sources), "ui_keys_per_locale": len(reference),
					  "documentation_pages": len(docs), "local_links": link_count,
					  "gui_builtin_types": len(actual["types"]), "routed_events": len(actual["routedEvents"]),
					  "validation": "static only; no compilation, tests, JVM or native execution"}, indent=2))


if __name__ == "__main__":
	sys.dont_write_bytecode = True
	check(Path(__file__).resolve().parents[2])
