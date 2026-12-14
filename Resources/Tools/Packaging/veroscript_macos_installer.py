# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Build and audit native macOS application bundles and disk-image downloads."""
from contextlib import contextmanager
import json
import os
from pathlib import Path
import plistlib
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import threading

_VERIFIED_IMAGES={}
_VERIFIED_IMAGES_LOCK=threading.Lock()


def application_name(business):
	return 'VeroScript' + business + 'Installer.app'


def bundle_info(business, package_version, executable):
	return {'CFBundleDevelopmentRegion':'en', 'CFBundleExecutable':executable,
		'CFBundleIdentifier':'com.vanstysanic.veroscript.installer.' + business.lower(),
		'CFBundleName':'VeroScript ' + business + ' Installer',
		'CFBundleDisplayName':'VeroScript ' + business + ' Installer',
		'CFBundlePackageType':'APPL', 'CFBundleShortVersionString':package_version,
		'CFBundleVersion':package_version, 'CFBundleIconFile':'VeroScript.icns',
		'LSMinimumSystemVersion':'15.0', 'NSHighResolutionCapable':True,
		'NSPrincipalClass':'NSApplication'}


def icon_source(repo):
	from veroscript_icons import source_icon_files
	# Use the official primary application icon, never a generated build copy.
	files=source_icon_files(Path(repo))
	icons=[path for name,path in files.items() if name=='icons/veroscript-icon.icns']
	if len(icons)!=1:
		raise ValueError('The official application ICNS icon is not unique')
	return icons[0]


def build_disk_image(repo, executable, output, business, package_version, target, *, expected_payload=None):
	from veroscript_products import INSTALLER_BUSINESSES
	from veroscript_release import TARGETS, native_identity, binary_prefix, digest, host_target
	if sys.platform!='darwin' or target not in {'macos-x64','macos-arm64'} or business not in INSTALLER_BUSINESSES:
		raise ValueError('Native macOS installer creation requires macOS and a registered installer business')
	executable,output=Path(executable).resolve(),Path(output).resolve()
	if native_identity(binary_prefix(executable))!=TARGETS[target]:
		raise ValueError('macOS installer executable target mismatch')
	output.parent.mkdir(parents=True,exist_ok=True)
	with tempfile.TemporaryDirectory(prefix='veroscript-dmg-',dir=output.parent) as temporary:
		work=Path(temporary)
		volume=work/'volume'
		app=volume/application_name(business)
		macos=app/'Contents/MacOS'
		resources=app/'Contents/Resources'
		macos.mkdir(parents=True)
		resources.mkdir()
		program=macos/'VeroScriptInstaller'
		shutil.copy2(executable,program)
		program.chmod(0o755)
		shutil.copy2(icon_source(repo),resources/'VeroScript.icns')
		(app/'Contents/Info.plist').write_bytes(plistlib.dumps(bundle_info(business,package_version,program.name)))
		# Ad-hoc signing makes the application structurally valid on Apple Silicon.
		# It is distinct from Developer ID signing and notarization.
		subprocess.run(['/usr/bin/codesign','--force','--sign','-','--timestamp=none',str(app)],check=True)
		(volume/'installer-distribution.json').write_text(json.dumps({'schemaVersion':1,'business':business,
			'version':package_version,'target':target,'executableSha256':digest(program),
			'iconSha256':digest(resources/'VeroScript.icns'),'signing':'ad-hoc','notarized':False},indent=2)+'\n',encoding='utf-8')
		subprocess.run(['/usr/bin/codesign','--verify','--deep','--strict',str(app)],check=True)
		if target==host_target():
			with tempfile.TemporaryDirectory(prefix='runtime-',dir=work) as extraction:
				environment=os.environ|{'DOTNET_BUNDLE_EXTRACT_BASE_DIR':extraction}
				for argument in ('--verify-embedded-bundle','--verify-localization'):
					subprocess.run([str(program),argument],env=environment,check=True,stdout=subprocess.DEVNULL)
		subprocess.run(['/usr/bin/hdiutil','create','-ov','-fs','HFS+','-volname',('VeroScript '+business+' '+package_version)[:27],
			'-srcfolder',str(volume),'-format','UDZO',str(output)],check=True)
		subprocess.run(['/usr/bin/hdiutil','verify',str(output)],check=True)
	verify_disk_image(output,business,package_version,target,repo,expected_payload=expected_payload)
	return output


def _sevenzip():
	value=os.environ.get('VEROSCRIPT_7ZIP') or shutil.which('7zz') or shutil.which('7z')
	if not value or not Path(value).is_file():
		raise ValueError('Auditing a macOS DMG on this host requires 7-Zip (VEROSCRIPT_7ZIP or 7zz/7z on PATH)')
	return value


def _extract_with_7zip(image, output):
	tool=[_sevenzip()]
	listing=subprocess.check_output([*tool,'l','-slt','-sccUTF-8','--',str(image)],text=True,encoding='utf-8',errors='strict')
	_, marker, entries=listing.partition('\n----------\n')
	if not marker or not re.search(r'^Path = .+$',entries,re.MULTILINE):
		raise ValueError('DMG archive has no readable file inventory')
	for name in re.findall(r'^Path = (.+)$',entries,re.MULTILINE):
		parts=name.replace('\\','/').split('/')
		if name.startswith(('/','\\')) or '..' in parts or ':' in name:
			raise ValueError('Unsafe DMG archive path')
	if re.search(r'^(?:Symbolic Link|Hard Link) = .+|^Mode = [^-d\r\n]',entries,re.MULTILINE):
		raise ValueError('Links and special files are not allowed in an installer DMG')
	if sum(map(int,re.findall(r'^Size = (\d+)$',entries,re.MULTILINE)))>8*1024**3:
		raise ValueError('DMG expansion exceeds the installer audit limit')
	subprocess.run([*tool,'x','-y','-o'+str(output),'--',str(image)],check=True,stdout=subprocess.DEVNULL)


def _plain_entry(path):
	from veroscript_release import linked_path
	info=path.lstat()
	if linked_path(path) or not (stat.S_ISDIR(info.st_mode)
			or stat.S_ISREG(info.st_mode) and info.st_nlink==1):
		raise ValueError(f'Link or special file in installer DMG: {path.name}')
	return info


def _verify_in_wsl(distribution, path, business, package_version, target, repo, expected_payload, native_version):
	wsl=shutil.which('wsl.exe')
	if not wsl:
		raise ValueError('The configured WSL distribution requires wsl.exe for DMG auditing')
	prefix=[wsl,'--distribution',distribution,'--exec']
	environment=os.environ|{'WSL_UTF8':'1'}

	def linux_path(value):
		return subprocess.check_output([*prefix,'wslpath','-a',str(Path(value).resolve())],
			encoding='utf-8',env=environment).strip()

	# HFS names can end with dots, which Windows cannot reliably traverse or remove.
	# Keep the entire read-only extraction and audit in the Linux filesystem.
	code="""import json
from pathlib import Path
import sys
import tempfile
sys.path.insert(0, sys.argv[1])
tempfile.tempdir = '/tmp'
from veroscript_macos_installer import verify_disk_image
result = verify_disk_image(Path(sys.argv[2]), *sys.argv[3:6],
    Path(sys.argv[6]) if sys.argv[6] != '-' else None,
    expected_payload=sys.argv[7] if sys.argv[7] != '-' else None,
    native_version=sys.argv[8] if sys.argv[8] != '-' else None)
print(json.dumps(result))
"""
	arguments=[linux_path(Path(__file__).parent),linux_path(path),business,package_version,target,
		linux_path(repo) if repo is not None else '-',expected_payload or '-',native_version or '-']
	return json.loads(subprocess.check_output([*prefix,'python3','-I','-B','-c',code,*arguments],
		encoding='utf-8',env=environment))


@contextmanager
def mounted_contents(path):
	with tempfile.TemporaryDirectory(prefix='veroscript-dmg-audit-') as temporary:
		work=Path(temporary)
		if sys.platform=='darwin':
			mount=work/'mount'
			mount.mkdir()
			subprocess.run(['/usr/bin/hdiutil','attach','-readonly','-nobrowse','-mountpoint',str(mount),str(path)],check=True,stdout=subprocess.DEVNULL)
			try:
				yield mount
			finally:
				subprocess.run(['/usr/bin/hdiutil','detach',str(mount)],check=True,stdout=subprocess.DEVNULL)
		else:
			outer=work/'outer'
			outer.mkdir()
			_extract_with_7zip(path,outer)
			apps=list(outer.rglob('*.app'))
			if not apps:
				files=[p for p in outer.rglob('*') if p.suffix.casefold() in {'.hfs','.hfsx','.img'}
					and stat.S_ISREG(_plain_entry(p).st_mode)]
				if len(files)!=1:
					raise ValueError('DMG has no unique HFS installer filesystem')
				inner=work/'inner'
				inner.mkdir()
				_extract_with_7zip(files[0],inner)
				yield inner
			else:
				yield outer


def verify_disk_image(path,business,package_version,target,repo=None,*,expected_payload=None,native_version=None,file_digest=None):
	from veroscript_release import TARGETS,binary_prefix,digest,native_identity
	from veroscript_products import INSTALLER_BUSINESSES
	from veroscript_installer import verify_apphost
	if business not in INSTALLER_BUSINESSES or target not in {'macos-x64','macos-arm64'}:
		raise ValueError('Invalid macOS installer product/target')
	image_digest=file_digest.lower() if file_digest else digest(Path(path))
	key=(image_digest,business,package_version,target,digest(icon_source(repo)) if repo else None,expected_payload,native_version)
	with _VERIFIED_IMAGES_LOCK:
		cached=_VERIFIED_IMAGES.get(key)
	if cached is not None:
		return dict(cached)
	distribution=os.environ.get('VEROSCRIPT_7ZIP_WSL_DISTRO')
	if sys.platform=='win32' and distribution:
		record=_verify_in_wsl(distribution,path,business,package_version,target,repo,expected_payload,native_version)
		with _VERIFIED_IMAGES_LOCK:
			_VERIFIED_IMAGES[key]=dict(record)
		return record
	with Path(path).open('rb') as stream:
		stream.seek(-512,2)
		if stream.read(4)!=b'koly':
			raise ValueError('Installer is not a UDIF disk image')
	with mounted_contents(Path(path).resolve()) as contents:
		apps=list(contents.rglob('*.app'))
		if len(apps)!=1 or apps[0].name!=application_name(business):
			raise ValueError('DMG does not contain exactly the expected installer application')
		app=apps[0]
		program=app/'Contents/MacOS/VeroScriptInstaller'
		resources=app/'Contents/Resources'
		metadata=app.parent/'installer-distribution.json'
		plist=app/'Contents/Info.plist'
		for directory in app.relative_to(contents).parents:
			_plain_entry(contents/directory)
		_plain_entry(app)
		for entry in app.rglob('*'):
			_plain_entry(entry)
		for file in (metadata,plist):
			if not 0 < _plain_entry(file).st_size <= 65536:
				raise ValueError('Missing or oversized installer DMG metadata')
		info=plistlib.loads(plist.read_bytes())
		if info!=bundle_info(business,package_version,program.name):
			raise ValueError('Installer application Info.plist differs from its product contract')
		if native_identity(binary_prefix(program))!=TARGETS[target]:
			raise ValueError('DMG installer architecture mismatch')
		if sys.platform=='darwin' and not _plain_entry(program).st_mode&0o111:
			raise ValueError('Application executable is not executable')
		record=json.loads(metadata.read_text(encoding='utf-8'))
		if record!={'schemaVersion':1,'business':business,'version':package_version,'target':target,
			'executableSha256':digest(program),'iconSha256':digest(resources/'VeroScript.icns'),'signing':'ad-hoc','notarized':False}:
			raise ValueError('Installer application inventory/hash mismatch')
		if repo and digest(resources/'VeroScript.icns')!=digest(icon_source(repo)):
			raise ValueError('Installer application icon differs from the official source icon')
		verify_apphost(program,target,expected_payload,product=(business,package_version,native_version))
		if sys.platform=='darwin':
			# Static disk-image verification never executes code from the download.
			subprocess.run(['/usr/bin/codesign','--verify','--deep','--strict',str(app)],check=True,stdout=subprocess.DEVNULL)
	with _VERIFIED_IMAGES_LOCK:
		_VERIFIED_IMAGES[key]=dict(record)
	return record
