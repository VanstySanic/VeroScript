# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

# Gradle invokes separate CMake configurations with a common set of arguments.
# Select the archives after the NDK toolchain has set ANDROID_ABI.
if(NOT VEROSCRIPT_MOBILE_ENABLE_P2P)
	return()
endif()
if(NOT ANDROID OR NOT ANDROID_ABI MATCHES "^(arm64-v8a|x86_64)$")
	message(FATAL_ERROR "Android P2P requires the arm64-v8a or x86_64 NDK target")
endif()
if(NOT IS_ABSOLUTE "${VEROSCRIPT_ANDROID_P2P_OPENSSL_ROOT}")
	message(FATAL_ERROR "Specify the absolute Android P2P OpenSSL root")
endif()
set(_vs_android_ssl "${VEROSCRIPT_ANDROID_P2P_OPENSSL_ROOT}/${ANDROID_ABI}")
foreach(_vs_ssl_input IN ITEMS include/openssl/ssl.h lib/libssl.a lib/libcrypto.a)
	if(NOT EXISTS "${_vs_android_ssl}/${_vs_ssl_input}" OR IS_DIRECTORY "${_vs_android_ssl}/${_vs_ssl_input}")
		message(FATAL_ERROR "Missing Android ${ANDROID_ABI} OpenSSL input: ${_vs_android_ssl}/${_vs_ssl_input}")
	endif()
endforeach()
set(OPENSSL_ROOT_DIR "${_vs_android_ssl}" CACHE PATH "Android target OpenSSL" FORCE)
set(OPENSSL_INCLUDE_DIR "${_vs_android_ssl}/include" CACHE PATH "Android target OpenSSL headers" FORCE)
set(OPENSSL_SSL_LIBRARY "${_vs_android_ssl}/lib/libssl.a" CACHE FILEPATH "Android target OpenSSL SSL archive" FORCE)
set(OPENSSL_CRYPTO_LIBRARY "${_vs_android_ssl}/lib/libcrypto.a" CACHE FILEPATH "Android target OpenSSL Crypto archive" FORCE)
unset(_vs_android_ssl)
unset(_vs_ssl_input)
