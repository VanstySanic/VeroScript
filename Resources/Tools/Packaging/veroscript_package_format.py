# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Release-side package manifest contract shared with the published SDK."""

from functools import cache
import json
from pathlib import Path
import re

from veroscript_paths import module_root

SDK_HEADER = 'include/PackageManager/VeroScriptPackageContracts.h'


def _header_version(data: bytes) -> str:
	matches = re.findall(rb'(?m)^\s*inline constexpr char PackageManifestFormatVersion\[\] = "([0-9]+\.[0-9]+\.[0-9]+)";\s*$', data)
	if len(matches) != 1:
		raise ValueError('Missing or ambiguous package manifest format in VeroScriptPackageContracts.h')
	return matches[0].decode('ascii')


@cache
def package_manifest_format(repo: Path | None = None) -> str:
	owner = module_root(repo) / 'VeroScriptPackageManager'
	schema = json.loads((owner / 'Resources/Schemas/veroscript-package.schema.json').read_bytes())
	properties = schema['properties']
	declared = properties['formatVersion']['const']
	if (properties['format']['const'] != 'veroscript-package' or 'formatVersion' not in schema['required']
			or declared != _header_version((owner / 'Public/VeroScriptPackageContracts.h').read_bytes())):
		raise ValueError('Package manifest schema and public SDK contract differ')
	return declared


def verify_package_contract_header(data: bytes) -> None:
	if _header_version(data) != package_manifest_format():
		raise ValueError('SDK package manifest contract differs from the release format')
