# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Release ownership, directory routes and distribution policy."""
from pathlib import PurePosixPath

NATIVE_TARGETS = {'win-x64': ('windows', 'x64'), 'win-x86': ('windows', 'x86'),
	'win-arm64': ('windows', 'arm64'), 'linux-x64': ('linux', 'x64'),
	'linux-arm64': ('linux', 'arm64'), 'macos-x64': ('macos', 'x64'), 'macos-arm64': ('macos', 'arm64')}
MOBILE_TARGETS = {'android': ('android', 'universal'), 'ios': ('ios', 'universal')}
RELEASE_TARGETS = {**NATIVE_TARGETS, **MOBILE_TARGETS}
WINDOWS_WHEEL_TAGS = {'win-x64': 'win_amd64', 'win-x86': 'win32', 'win-arm64': 'win_arm64'}

ASMJIT_PACKAGE_NAME = 'vs-asmjit'
BYTECODE_VM_PACKAGE_NAME = 'vs-bytecode-vm'

FEATURE_BACKEND_BUSINESSES = ('Boost', 'Curl', 'DataChannel')
FEATURE_MODULE_BUSINESSES = ('Json', 'Network', 'Http', 'WebSocket', 'P2P', *FEATURE_BACKEND_BUSINESSES)
MODULE_PACKAGE_NAMES = {'Json': 'vs-json', 'Network': 'vs-network', 'Http': 'vs-http', 'WebSocket': 'vs-websocket', 'Boost': 'vs-boost', 'Curl': 'vs-curl', 'P2P': 'vs-p2p', 'DataChannel': 'vs-datachannel'}
MODULE_ENTRY_IDS = {business: business.lower() for business in FEATURE_MODULE_BUSINESSES}
FOUNDATION_PACKAGE_NAMES = {'Platform': 'vs-platform', 'Graphics': 'vs-graphics',
							'Audio': 'vs-audio', 'Sdl3': 'vs-sdl3',
							'Image': 'vs-image', 'Font': 'vs-font', 'Stb': 'vs-stb',
							'FontBackend': 'vs-font-backend', 'Gui': 'vs-gui', 'RmlUi': 'vs-rmlui'}
FOUNDATION_BUSINESSES = tuple(FOUNDATION_PACKAGE_NAMES)
MEDIA_BROWSER_PACKAGE_NAMES = {'Media': 'vs-media', 'MediaGStreamer': 'vs-media-gstreamer',
							   'CEF': 'vs-cef', 'WebView': 'vs-webview',
							   'WebViewBackend': 'vs-webview-backend',
							   'GuiMedia': 'vs-gui-media', 'GuiCEF': 'vs-gui-cef',
							   'GuiWebView': 'vs-gui-webview'}
MEDIA_BROWSER_BUSINESSES = tuple(MEDIA_BROWSER_PACKAGE_NAMES)
ALL_FOUNDATION_PACKAGE_NAMES = {**FOUNDATION_PACKAGE_NAMES, **MEDIA_BROWSER_PACKAGE_NAMES}
ALL_FOUNDATION_BUSINESSES = tuple(ALL_FOUNDATION_PACKAGE_NAMES)
INSTALLABLE_PACKAGE_NAMES = {'Jit': ASMJIT_PACKAGE_NAME, 'Vm': BYTECODE_VM_PACKAGE_NAME,
							 **MODULE_PACKAGE_NAMES, **FOUNDATION_PACKAGE_NAMES,
							 **MEDIA_BROWSER_PACKAGE_NAMES}


def installable_archive(business, version, target):
	category = {'Jit': 'jit', 'Vm': 'vm'}.get(business, 'modules')
	return f'{category}/{INSTALLABLE_PACKAGE_NAMES[business]}-{version}-{target}.vspkg'


FOUNDATION_MODULE_DIRECTORIES = {'Platform': 'Modules/Multimedia/VeroScriptPlatform',
								 'Graphics': 'Modules/Multimedia/VeroScriptGraphics',
								 'Audio': 'Modules/Multimedia/VeroScriptAudio',
								 'Sdl3': 'Modules/Multimedia/Backend/VeroScriptSdl3',
								 'Image': 'Modules/Multimedia/VeroScriptImage',
								 'Font': 'Modules/Multimedia/VeroScriptFont',
								 'Stb': 'Modules/Multimedia/Backend/VeroScriptStb',
								 'FontBackend': 'Modules/Multimedia/Backend/VeroScriptFontBackend',
								 'Gui': 'Modules/Multimedia/VeroScriptGui',
								 'RmlUi': 'Modules/Multimedia/Backend/VeroScriptRmlUi'}
MEDIA_BROWSER_MODULE_DIRECTORIES = {'Media': 'Modules/Multimedia/VeroScriptMedia',
									'MediaGStreamer': 'Modules/Multimedia/Backend/VeroScriptMediaGStreamer',
									'CEF': 'Modules/Multimedia/VeroScriptCEF',
									'WebView': 'Modules/Multimedia/VeroScriptWebView',
									'WebViewBackend': 'Modules/Multimedia/Backend/VeroScriptWebViewBackend',
									'GuiMedia': 'Modules/Multimedia/VeroScriptGuiMedia',
									'GuiCEF': 'Modules/Multimedia/VeroScriptGuiCEF',
									'GuiWebView': 'Modules/Multimedia/VeroScriptGuiWebView'}
ALL_FOUNDATION_MODULE_DIRECTORIES = {**FOUNDATION_MODULE_DIRECTORIES, **MEDIA_BROWSER_MODULE_DIRECTORIES}
MODULE_SOURCE_DIRECTORIES = {
	'Jit': 'Modules/Execution/VeroScriptAsmJit', 'Vm': 'Modules/Execution/VeroScriptBytecodeVm',
	**{name: 'Modules/Network/VeroScript' + name for name in ('Json', 'Network', 'Http', 'WebSocket', 'P2P')},
	**{name: 'Modules/Network/Backend/VeroScript' + name for name in FEATURE_BACKEND_BUSINESSES},
	**FOUNDATION_MODULE_DIRECTORIES,
	**MEDIA_BROWSER_MODULE_DIRECTORIES,
}
SDK_MODULE_BUSINESSES = (*FEATURE_MODULE_BUSINESSES, *FOUNDATION_BUSINESSES)
OPTIONAL_SDK_MODULE_BUSINESSES = MEDIA_BROWSER_BUSINESSES
ALL_SDK_MODULE_BUSINESSES = (*SDK_MODULE_BUSINESSES, *MEDIA_BROWSER_BUSINESSES)
MODULE_BUSINESSES = ('Jit', 'Vm', *SDK_MODULE_BUSINESSES, *MEDIA_BROWSER_BUSINESSES)
BUSINESSES = ('Runtime', 'CoreSDK', 'Interop', 'Cpp', 'CSharp', 'Python', 'WebAssembly', 'Resources', 'Jit', 'Vm', *SDK_MODULE_BUSINESSES)
IDE_PRODUCTS = {
	'VSCode': {'family': 'vscode', 'source': 'Extensions/Editor/VSCode/VeroScriptVSCode',
			   'artifact': 'VeroScriptVSCode', 'package': 'veroscript', 'id': 'VanstySanic.veroscript'},
	'JetBrains': {'family': 'jetbrains', 'source': 'Extensions/Editor/JetBrains/VeroScriptJetBrains',
				  'artifact': 'VeroScriptJetBrains', 'id': 'com.vanstysanic.veroscript',
				  'namespace': 'com/vanstysanic/veroscript/'},
	'GuiVSCode': {'family': 'vscode', 'source': 'Extensions/Editor/VSCode/VeroScriptGuiVSCode',
				  'artifact': 'VeroScriptGuiVSCode', 'package': 'veroscript-gui',
				  'id': 'VanstySanic.veroscript-gui', 'base': 'VSCode'},
	'GuiJetBrains': {'family': 'jetbrains', 'source': 'Extensions/Editor/JetBrains/VeroScriptGuiJetBrains',
					 'artifact': 'VeroScriptGuiJetBrains', 'id': 'com.vanstysanic.veroscript.gui',
					 'namespace': 'com/vanstysanic/veroscript/gui/jetbrains/', 'base': 'JetBrains'},
}
IDE_BUSINESSES = tuple(IDE_PRODUCTS)
DESKTOP_BUSINESSES = (*BUSINESSES, *IDE_BUSINESSES)
OPTIONAL_DESKTOP_BUSINESSES = MEDIA_BROWSER_BUSINESSES
SELECTABLE_DESKTOP_BUSINESSES = (*DESKTOP_BUSINESSES, *OPTIONAL_DESKTOP_BUSINESSES)
# Ecosystem packages are collected separately from the desktop CMake installer set.
LANGUAGE_DISTRIBUTIONS = ('JavaScript', 'TypeScript', 'Lua', 'Rust', 'VisualBasic', 'Java')
MOBILE_PRODUCTS = {'android': 'Android', 'ios': 'iOS'}
MOBILE_SOURCE_DIRECTORIES = {'Android': 'Extensions/Platform/Mobile/VeroScriptAndroid',
	'iOS': 'Extensions/Platform/Mobile/VeroScriptIOS'}
MOBILE_BUSINESSES = tuple(MOBILE_PRODUCTS.values())
ALL_BUSINESSES = (*DESKTOP_BUSINESSES, *LANGUAGE_DISTRIBUTIONS, *MEDIA_BROWSER_BUSINESSES, *MOBILE_BUSINESSES)
MOBILE_EMBEDDING_BUSINESSES = ('CoreSDK', 'Cpp', 'Interop', 'Vm')
# Mobile modules expose their native CMake SDKs. Desktop dynamic script/package
# formats are not valid substitutes for iOS static registration or Android ABIs.
MOBILE_SDK_MODULE_BUSINESSES = tuple(SDK_MODULE_BUSINESSES)
MOBILE_NATIVE_BUSINESSES = (*MOBILE_EMBEDDING_BUSINESSES, *MOBILE_SDK_MODULE_BUSINESSES)
MOBILE_NATIVE_PREFIXES = {name: 'VeroScript' + name + 'MobileSDK' for name in MOBILE_NATIVE_BUSINESSES}
MOBILE_NATIVE_PREFIXES['CoreSDK'] = 'VeroScriptCoreMobileSDK'
MOBILE_LANGUAGE_BUSINESSES = ('JavaScript', 'TypeScript', 'Lua', 'Rust', 'VisualBasic')
MOBILE_EXCLUSIONS = {
	'Runtime': 'The desktop CLI/launcher is replaced by an application embedding the native platform SDK.',
	'Resources': 'Authored documentation/assets have no mobile executable ABI; use the Resources distribution.',
	'WebAssembly': 'The WebAssembly SDK targets a WebAssembly host, not the Android/iOS native ABI.',
	'Java': 'Desktop Java SDK targets desktop JVMs; Android uses VeroScriptAndroid and iOS has no JVM runtime.',
	**{name: 'Editor plugins run in desktop VS Code/JetBrains hosts.' for name in IDE_BUSINESSES},
	**{name: 'Optional desktop media/browser service or GUI extension.' for name in MEDIA_BROWSER_BUSINESSES},
}
EXTENSION_BUSINESSES = ('Cpp', 'CSharp', 'Python', 'WebAssembly', *LANGUAGE_DISTRIBUTIONS, *IDE_BUSINESSES, *MOBILE_BUSINESSES)
# Product packages carry functionality and legal notices; authored guides and
# examples are published separately through Resources.
BUSINESS_GROUPS = {name: ('Extensions' if name in EXTENSION_BUSINESSES else
						 'Modules' if name in MODULE_BUSINESSES else '') for name in ALL_BUSINESSES}
BUSINESS_ROUTES = {
	**{name: name for name in ('Runtime', 'CoreSDK', 'Interop', 'Resources')},
	**{name: 'Modules/Execution/' + name for name in ('Jit', 'Vm')},
	**{name: 'Modules/Network/' + name for name in ('Json', 'Network', 'Http', 'WebSocket', 'P2P')},
	**{name: 'Modules/Network/Backend/' + name for name in FEATURE_BACKEND_BUSINESSES},
	**{name: 'Modules/Multimedia/' + name for name in ('Platform', 'Graphics', 'Audio', 'Image', 'Font', 'Gui', 'Media', 'CEF', 'WebView', 'GuiMedia', 'GuiCEF', 'GuiWebView')},
	**{name: 'Modules/Multimedia/Backend/' + name for name in ('Sdl3', 'Stb', 'FontBackend', 'RmlUi', 'MediaGStreamer', 'WebViewBackend')},
	**{name: 'Extensions/Language/' + name for name in ('Cpp', 'CSharp', 'Python', *LANGUAGE_DISTRIBUTIONS)},
	**{name: 'Extensions/Editor/VSCode/' + name for name in ('VSCode', 'GuiVSCode')},
	**{name: 'Extensions/Editor/JetBrains/' + name for name in ('JetBrains', 'GuiJetBrains')},
	**{name: 'Extensions/Platform/Mobile/' + name for name in ('Android', 'iOS')},
	'WebAssembly': 'Extensions/Platform/WebAssembly',
}
if set(BUSINESS_ROUTES) != set(ALL_BUSINESSES) or len(set(BUSINESS_ROUTES.values())) != len(ALL_BUSINESSES):
	raise ValueError('Each registered business requires one unique classified release route')
# These language sources may be present in a development checkout before release registration.
STAGED_LANGUAGE_SOURCE_DIRECTORIES = frozenset()
DISTRIBUTION_SCOPES = (*RELEASE_TARGETS, 'any', 'wasm32')
ARTIFACT_CATEGORIES = ('archives', 'sdks', 'packages', 'installers', 'symbols')

# New Modules are archive/package distributions and never installer products.
INSTALLER_BUSINESSES = tuple(name for name in BUSINESSES
							if name != 'Resources' and BUSINESS_GROUPS[name] != 'Modules')


def installer_filename(business: str, version: str, target: str) -> str:
	if business not in INSTALLER_BUSINESSES or target not in NATIVE_TARGETS:
		raise ValueError('No installer for the requested business and target')
	suffix = {'windows': '.exe', 'linux': '.tar.gz', 'macos': '.dmg'}[NATIVE_TARGETS[target][0]]
	return f'VeroScript{business}Installer-{version}-{target}{suffix}'


def target_businesses(target: str, *, optional: bool = False) -> tuple[str, ...]:
	"""Universal mobile SDKs have a different completeness contract to desktop."""
	if target in MOBILE_PRODUCTS:
		return (MOBILE_PRODUCTS[target], *MOBILE_EMBEDDING_BUSINESSES, 'CSharp', 'Python',
			*(MOBILE_SDK_MODULE_BUSINESSES if optional else ()),
			*(MOBILE_LANGUAGE_BUSINESSES if optional else ()),
			*(('Jit',) if optional and target == 'android' else ()))
	if target in NATIVE_TARGETS:
		return (*DESKTOP_BUSINESSES, *LANGUAGE_DISTRIBUTIONS, *MEDIA_BROWSER_BUSINESSES) if optional else DESKTOP_BUSINESSES
	raise ValueError(f'Unknown release target: {target}')


def standard_optional_businesses(target: str) -> tuple[str, ...]:
	"""Optional businesses included in a full standard release for a target.

	Desktop targets include all language distributions and optional media/browser
	modules. Mobile targets include mobile language SDKs (and Android Jit), while
	opt-in mobile C++ module CMake SDKs remain explicitly selectable via
	--require-business or --expect-plan.
	"""
	if target in MOBILE_PRODUCTS:
		return (*MOBILE_LANGUAGE_BUSINESSES, *(('Jit',) if target == 'android' else ()))
	if target in NATIVE_TARGETS:
		return (*LANGUAGE_DISTRIBUTIONS, *MEDIA_BROWSER_BUSINESSES)
	raise ValueError(f'Unknown release target: {target}')


def locked_target_businesses(target: str, *, include_optional: bool = False, extra_businesses=()) -> tuple[str, ...]:
	"""Return the locked required businesses for a target, validating optional deliverables."""
	supported = target_businesses(target, optional=True)
	extra = tuple(extra_businesses or ())
	unknown = sorted(set(extra) - set(supported))
	if unknown:
		raise ValueError(f'Locked businesses not supported on target {target}: {", ".join(unknown)}')
	ordered = list(target_businesses(target))
	if include_optional:
		for business in standard_optional_businesses(target):
			if business not in ordered:
				ordered.append(business)
	for business in extra:
		if business not in ordered:
			ordered.append(business)
	return tuple(ordered)


def mobile_coverage(target: str) -> dict:
	"""Account for every product, so adding a business cannot silently omit mobile."""
	if target not in MOBILE_PRODUCTS:
		raise ValueError('Expected a mobile release target')
	default, supported = set(target_businesses(target)), set(target_businesses(target, optional=True))
	excluded = {**MOBILE_EXCLUSIONS, MOBILE_PRODUCTS['ios' if target == 'android' else 'android']:
		'Platform adapter belongs to the other mobile operating system.'}
	if target == 'ios':
		excluded['Jit'] = 'Native AsmJit machine-code backend is unavailable on iOS; use VM/static AOT.'
	if set(ALL_BUSINESSES) != supported | set(excluded) or supported & set(excluded):
		raise ValueError('Every release product must have an explicit mobile distribution policy')
	return {name: {'status': 'default' if name in default else 'optional-language-sdk' if name in MOBILE_LANGUAGE_BUSINESSES else 'optional-native-sdk' if name in supported else 'excluded',
		**({'reason': excluded[name]} if name in excluded else {})} for name in ALL_BUSINESSES}


def business_route(business: str) -> str:
	if business not in BUSINESS_GROUPS:
		raise ValueError(f'Unknown release business: {business}')
	return BUSINESS_ROUTES[business]


def check_product_inventory(repo):
	"""Catch new module/editor products that are missing from release coverage."""
	from veroscript_paths import module_root
	root = module_root(repo)
	found = set()
	for family, marker in (('VSCode', 'package.json'), ('JetBrains', 'gradle.properties')):
		found.update(path.parent.relative_to(root).as_posix()
					 for path in (root / 'Extensions/Editor' / family).glob('*/' + marker))
	modules = root / 'Modules'
	if modules.is_dir():
		for group in modules.iterdir():
			if not group.is_dir():
				continue
			for directory in group.iterdir():
				candidates = list(directory.iterdir()) if directory.is_dir() and directory.name == 'Backend' else [directory]
				for candidate in candidates:
					if (candidate / 'Public').is_dir() and (candidate / 'CMakeLists.txt').is_file():
						found.add(candidate.relative_to(root).as_posix())
	registered = set(MODULE_SOURCE_DIRECTORIES.values()) | {info['source'] for info in IDE_PRODUCTS.values()}
	mobile = root / 'Extensions/Platform/Mobile'
	for candidate in mobile.iterdir() if mobile.is_dir() else ():
		if candidate.name != 'VeroScriptMobile' and (candidate / 'CMakeLists.txt').is_file():
			found.add(candidate.relative_to(root).as_posix())
	registered.update(MOBILE_SOURCE_DIRECTORIES.values())
	# The language SDK family is also a product source, even when only its
	# runtime participates in an embedded build (the original Cpp coverage gap).
	languages = root / 'Extensions/Language'
	found.update(path.relative_to(root).as_posix() for path in (languages.iterdir() if languages.is_dir() else ()) if path.is_dir())
	released_languages = {route for route in BUSINESS_ROUTES.values() if route.startswith('Extensions/Language/')}
	if released_languages & STAGED_LANGUAGE_SOURCE_DIRECTORIES:
		raise ValueError('Released language sources must be removed from the staging inventory')
	registered.update(released_languages)
	unregistered = found - registered - STAGED_LANGUAGE_SOURCE_DIRECTORIES
	if unregistered:
		raise ValueError('Unregistered release product sources: ' + ', '.join(sorted(unregistered)))
	classified_sources = {**MODULE_SOURCE_DIRECTORIES, **MOBILE_SOURCE_DIRECTORIES,
		**{name: product['source'] for name, product in IDE_PRODUCTS.items()}}
	for business, source in classified_sources.items():
		expected = str(PurePosixPath(source).parent / business)
		if business_route(business) != expected:
			raise ValueError('Release classification diverges from its source category: ' + business)
	for target in MOBILE_PRODUCTS:
		mobile_coverage(target)
	return {'businesses': len(ALL_BUSINESSES), 'moduleSources': len(MODULE_SOURCE_DIRECTORIES),
			'editorSources': len(IDE_PRODUCTS)}


def auxiliary_content(name: str) -> bool:
	"""Classify optional authored content, preserving licenses and runtime data."""
	directories = {'doc', 'docs', 'documentation', 'tutorial', 'tutorials', 'example', 'examples',
				   'sample', 'samples', 'test', 'tests', 'benchmark', 'benchmarks', 'history', 'standards'}
	documents = {'readme', 'changelog', 'changes', 'contributing'}
	parts = PurePosixPath(name).parts
	if not parts:
		return False
	filename = parts[-1].casefold()
	return (any(part.casefold() in directories for part in parts[:-1])
			or any(filename == word or filename.startswith(tuple(word + suffix for suffix in ('.', '-', '_')))
				   for word in documents))


def verify_functional_payload(paths) -> None:
	for name in paths:
		if auxiliary_content(name):
			raise ValueError(f'Non-functional content in product package: {name}')


def _is_internal_framework_dir_symlink(path, root) -> bool:
	if getattr(path, 'is_junction', lambda: False)() or not (path.is_symlink() and path.is_dir()):
		return False
	relative = path.relative_to(root)
	if not any('.framework' in part for part in relative.parts[:-1]):
		return False
	try:
		resolved = path.resolve(strict=True)
	except OSError:
		return False
	return resolved.is_relative_to(root)


def clean_functional_payload(root) -> None:
	"""Clean a dedicated packaging stage after consumer tests, never source inputs."""
	from pathlib import Path
	root = Path(root).resolve()
	if not root.is_dir() or (root / 'CMakeCache.txt').exists() or (root / '.git').exists():
		raise ValueError(f'Not a packaging stage: {root}')
	paths = list(root.rglob('*'))
	if any(getattr(path, 'is_junction', lambda: False)()
		   or (path.is_symlink() and path.is_dir() and not _is_internal_framework_dir_symlink(path, root))
		   for path in paths):
		raise ValueError('Linked directory in packaging stage')
	if any(path.is_symlink() for path in paths):
		# Native .so links are functional and are retained; never follow them.
		if any((path.is_symlink() or getattr(path, 'is_junction', lambda: False)())
			   and auxiliary_content(path.relative_to(root).as_posix()) for path in paths):
			raise ValueError('Linked optional content in packaging stage')
	for path in paths:
		if path.is_file() and not path.is_symlink() and auxiliary_content(path.relative_to(root).as_posix()):
			if not path.resolve().is_relative_to(root):
				raise ValueError('Packaging cleanup escapes its staging directory')
			path.unlink()
	for path in sorted(paths, key=lambda item: len(item.parts), reverse=True):
		if path.is_dir() and not path.is_symlink() and not any(path.iterdir()):
			path.rmdir()


def verify_module_payload(paths) -> None:
	"""Modules also exclude debug symbols; those have their own distribution."""
	for name in paths:
		parts = PurePosixPath(name).parts
		if (auxiliary_content(name)
				or any(part.casefold() == 'symbols' or part.casefold().endswith('.dsym') for part in parts[:-1])
				or PurePosixPath(parts[-1]).suffix.casefold() in {'.pdb', '.debug', '.dsym'}):
			raise ValueError(f'Non-functional content in module package: {name}')


if __name__ == '__main__':
	import argparse
	from pathlib import Path
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('command', choices=('clean',))
	parser.add_argument('--directory', type=Path, required=True)
	args = parser.parse_args()
	from veroscript_paths import repository_root
	from veroscript_release import safe_output
	clean_functional_payload(safe_output(repository_root(), args.directory, component=True))
