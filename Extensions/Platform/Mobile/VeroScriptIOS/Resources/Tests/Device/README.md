# Installed iOS SDK application smoke

Build the input once with the matching desktop CLI from the repository root.

```sh
veroscript --emit-package /path/to/application.vsapp Extensions/Platform/Mobile/VeroScriptIOS/Resources/Tests/Device/application.vs
```

Link each selected architecture on macOS with Xcode and an installed VeroScript iOS SDK.

```sh
python3 Extensions/Platform/Mobile/VeroScriptIOS/Resources/Tests/Device/run.py \
  --sdk /path/to/ios-sdk --vsapp /path/to/application.vsapp \
  --slice simulator-x86-64 --out /path/to/new-receipt
```

Run the same command with new output paths for `simulator-arm64` and `device-arm64`. Each invocation links independent Objective-C++ and Swift consumers and records the SDK archive and CLI artifact digests.

For a runtime result, add `--device-set /path/to/private-device-set --udid <booted-simulator-uuid>` with the host-native simulator slice. The runner installs and removes a uniquely named, ad-hoc signed test app on that device. The app checks the compiled ZIP, the internal Core image from the same ZIP, and the diagnostic for a malformed ZIP. Physical-device execution uses the linked `ApplicationSmoke.app` with a development-signed fixture and is recorded separately.

Pass the same **unchanged** `application.vsapp` to the Android [AAR device runner](../../../../VeroScriptAndroid/Resources/Tests/Device/README.md) using its `--vsapp` option. Compare the `cliApplicationSha256` receipts.

## Static P2P profile

Build a private SDK using one build tree and one target OpenSSL prefix per slice. Set `sdk` and `arch` to `iphoneos/arm64`, `iphonesimulator/arm64` or `iphonesimulator/x86_64`.

```sh
cmake -S . -B "$build" -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT="$sdk" \
  -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
  -DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON -DVEROSCRIPT_BUILD_MOBILE_ADAPTERS=ON \
  -DVEROSCRIPT_MOBILE_ENABLE_P2P=ON -DVEROSCRIPT_INTEROP_STATIC=ON \
  -DVEROSCRIPT_INTEROP_DEFAULT_VM=ON -DVEROSCRIPT_BUILD_APPLICATION=ON \
  -DVEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF -DVEROSCRIPT_ENABLE_ASMJIT=OFF \
  -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO -DBUILD_TESTING=OFF \
  -DOPENSSL_ROOT_DIR="$openssl" -DOPENSSL_INCLUDE_DIR="$openssl/include" \
  -DOPENSSL_SSL_LIBRARY="$openssl/lib/libssl.a" -DOPENSSL_CRYPTO_LIBRARY="$openssl/lib/libcrypto.a"
cmake --build "$build" --config Release --parallel 1 --target VeroScriptIOS
```

Compose each SDK slice with the normal iOS adapter archives plus Network, P2P and DataChannel, their three binding archives, and the corresponding static RTC, ICE, SCTP, SSL and Crypto archives. Then assemble the XCFramework with the existing iOS packaging rules. Use the canonical script from that same source revision for both mobile hosts.

```sh
python3 Extensions/Platform/Mobile/VeroScriptIOS/Resources/Tests/Device/run.py \
  --sdk /path/to/ios-p2p-sdk --vsapp /path/to/application.vsapp \
  --peer-exchange Modules/Network/VeroScriptP2P/Resources/Tests/PeerExchange.vs \
  --slice simulator-x86-64 --out /path/to/new-receipt
```

Objective-C and Swift set `configuration.enableP2P` to `YES` and `true` respectively before creating `VSMEngine`. The default is off. The engine copies the option, and an SDK that lacks the static provider reports the unsupported request at initialization.

This profile adds a runtime check for the default-off policy, the Network URL binding, two in-process DataChannel peers exchanging text and NUL-containing binary data, and a second session after closing both peers. The fixture relays signalling in the script and uses no STUN or TURN service. The receipt records the script digest. Use a fresh output path for each device and simulator slice.

The P2P test app supplies a Local Network usage description. On a physical device, sign the fixture for development, allow the system Local Network prompt and relaunch if necessary. Retain `Documents/acceptance.json` with the link receipt. Keep the simulator, signed-device and separate LAN-peer/TURN results distinct.
