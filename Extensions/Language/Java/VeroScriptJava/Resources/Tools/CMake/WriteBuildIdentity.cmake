# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

file(GLOB_RECURSE _sources RELATIVE "${JAVA_SOURCE_ROOT}" "${JAVA_SOURCE_ROOT}/*.java")
list(SORT _sources)
set(_identity "")
foreach(_source IN LISTS _sources)
	file(SHA256 "${JAVA_SOURCE_ROOT}/${_source}" _hash)
	string(APPEND _identity "${_source}:${_hash}\n")
endforeach()
string(SHA256 _identity "${_identity}")
file(READ "${JAVA_GENERATED}/org_veroscript_Native.h" _contract)
string(REPLACE "\r\n" "\n" _contract "${_contract}")
string(SHA256 _contract "${_contract}")
file(WRITE "${JAVA_GENERATED}/VeroScriptJavaContract.h"
	"// SPDX-FileCopyrightText: VanstySanic\n// SPDX-License-Identifier: MIT\n#pragma once\n#define VS_JAVA_JNI_CONTRACT \"${_contract}\"\n")
file(MAKE_DIRECTORY "${JAVA_CLASSES}/META-INF/veroscript")
file(WRITE "${JAVA_CLASSES}/META-INF/veroscript/build.properties"
	"version=${JAVA_VERSION}\nsourceIdentity=${_identity}\njniContract=${_contract}\n")

