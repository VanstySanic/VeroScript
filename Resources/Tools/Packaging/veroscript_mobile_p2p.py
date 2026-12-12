# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Offline inputs, dependency closure, and evidence for mobile P2P and DataChannel SDKs."""
import hashlib
from pathlib import Path
import re


P2P_MODULES = ('Network', 'P2P', 'DataChannel')
P2P_PROFILE = 'private-mobile-p2p'
P2P_BRIDGE = 'vs_mobile_apply_p2p_config'
P2P_ANDROID_JNI = 'Java_com_vanstysanic_veroscript_android_VeroScriptEngine_nativeCreateWithOptions'
P2P_IOS_LINK_SYMBOLS = {'rtcCreatePeerConnection', 'juice_create', 'usrsctp_init', 'SSL_new', 'OPENSSL_init_crypto'}
P2P_PROVIDER = 'Modules/Network/Backend/VeroScriptDataChannel'
P2P_RTC = P2P_PROVIDER + '/ThirdParty/libdatachannel'
P2P_NOTICES = {
	'DATACHANNEL-SOURCES.json': P2P_PROVIDER + '/ThirdParty/sources.json',
	'LIBDATACHANNEL-LICENSE.txt': P2P_RTC + '/LICENSE',
	'LIBJUICE-LICENSE.txt': P2P_RTC + '/deps/libjuice/LICENSE',
	'USRSCTP-LICENSE.md': P2P_RTC + '/deps/usrsctp/LICENSE.md',
	'USRSCTP-NOTICES.txt': P2P_PROVIDER + '/Resources/Licenses/usrsctp-NOTICES.txt',
	'PLOG-LICENSE.txt': P2P_RTC + '/deps/plog/LICENSE',
	'OPENSSL-LICENSE.txt': P2P_PROVIDER + '/Resources/Licenses/OpenSSL-LICENSE.txt',
}
P2P_RTC_LIBRARIES = ('datachannel-static', 'juice-static', 'usrsctp')
P2P_ADAPTER_LIBRARIES = tuple('VeroScript' + module + suffix for module in P2P_MODULES
	for suffix in ('', 'Bindings')) + P2P_RTC_LIBRARIES
OPENSSL_FILES = ('include/openssl/ssl.h', 'include/openssl/opensslv.h',
	'include/openssl/configuration.h', 'lib/libssl.a', 'lib/libcrypto.a')


def openssl_settings(prefix: Path) -> dict[str, str]:
	return {
		'OPENSSL_USE_STATIC_LIBS': 'ON',
		'OPENSSL_ROOT_DIR': str(prefix),
		'OPENSSL_INCLUDE_DIR': str(prefix / 'include'),
		'OPENSSL_SSL_LIBRARY': str(prefix / 'lib/libssl.a'),
		'OPENSSL_CRYPTO_LIBRARY': str(prefix / 'lib/libcrypto.a'),
	}


def openssl_record(prefix: Path, target: str, slice_name: str) -> dict[str, str]:
	from veroscript_mobile import verify_ios_object
	from veroscript_mobile_native import SLICES, ar_objects, verify_android_archive
	arch, variant = SLICES[target][slice_name]
	record = {}
	for name in OPENSSL_FILES:
		path = prefix / name
		if not path.is_file() or not (data := path.read_bytes()):
			raise ValueError(f'Missing OpenSSL input for {slice_name}: {path}')
		if path.suffix == '.a':
			if target == 'android':
				verify_android_archive(data, arch)
			else:
				for member in ar_objects(data):
					verify_ios_object(member, arch, variant == 'simulator')
		record[name] = hashlib.sha256(data).hexdigest()
	return record


def openssl_matrix(prefixes: dict, target: str) -> dict:
	from veroscript_mobile_native import SLICES
	if set(prefixes) != set(SLICES[target]):
		raise ValueError('Mobile P2P requires OpenSSL for every target slice')
	return {name: openssl_record(prefixes[name], target, name) for name in SLICES[target]}


def verify_openssl_matrix(records, target: str) -> None:
	from veroscript_mobile_native import SLICES
	if (not isinstance(records, dict) or set(records) != set(SLICES[target])
			or any(not isinstance(record, dict) or set(record) != set(OPENSSL_FILES)
				or any(not isinstance(digest, str) or not re.fullmatch('[0-9a-f]{64}', digest)
					for digest in record.values()) for record in records.values())):
		raise ValueError('Incomplete mobile P2P OpenSSL slice identities')
