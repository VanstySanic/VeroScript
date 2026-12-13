# Adaptadores de linguagem

Use a coleção de lançamentos da sua versão do VeroScript para escolher os downloads para o sistema operacional e arquitetura do seu host. Para incorporação nativa, obtenha o [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md) e a [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/pt-BR/index.md) correspondentes conforme exigido pelo adaptador. O [WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md) está disponível separadamente.

<a id="javascript"></a>

## JavaScript

Use Node.js 18 ou posterior. Escolha o tarball npm `veroscript` para o seu processo Node.js e instale o arquivo baixado com `npm install`. O pacote inclui o addon Node-API 8 e a biblioteca nativa Interop correspondente. Importe `veroscript` para usar `Session`, incluindo `loadSource`, `run` e `close`.

Use a entrada `veroscript/tools` ou `veroscript-js` para análise, transpilação e geração de vinculações. Essas três ferramentas usam TypeScript 5.9.x como analisador sintático. Para AOT, use o compilador de host `veroscript-js-aot` ou passe seu caminho para `veroscript-js aot` com `--compiler`.

O comando `veroscript-js transpile` valida sua saída com o SDK nativo por padrão. Use `--no-check` apenas para conversão de código-fonte. `bindgen --catalog` também precisa do SDK nativo.

Para incorporação móvel no Android (API 26+, `arm64-v8a` / `x86_64`, alinhamento de página de 16 KiB) e iOS (15.1+, dispositivo `arm64` e simulador `arm64` / `x86_64`), instale o tarball compartilhado `veroscript-react-native` (`VeroScriptJavaScriptMobile`) Turbo Native Module (JSI) para React Native 0.76+ com o backend Bytecode VM. O tarball empacota `dist/index.cjs`, `dist/index.mjs` e as declarações TypeScript `dist/index.d.ts`, preserva viagens de ida e volta entre `bytes` (`Uint8Array`) e `string` (incluindo bytes NUL/altos e texto semelhante a Base64) e limpa sessões nativas na invalidação/recarregamento da instância React Native (`SDK-01`). No Android, aponte a propriedade Gradle `veroscriptInteropSdkDir` ou a variável de ambiente `VEROSCRIPT_MOBILE_SDK_DIR` para o Interop SDK móvel correspondente; no iOS, registre e vincule contra o Interop SDK móvel correspondente por meio de `VeroScriptReactNative.podspec`. Alvos móveis permanecem experimentais; verifique em simuladores/emuladores de destino e dispositivos físicos.

<a id="typescript"></a>

## TypeScript

Use Node.js 18.3 ou posterior. Instale o tarball npm portável `veroscript-typescript`. Para incorporação desktop, instale também o tarball nativo `veroscript` correspondente para o mesmo lançamento e host. Para incorporação móvel Android e iOS, use as declarações TypeScript empacotadas diretamente dentro de `veroscript-react-native` (`dist/index.d.ts`); as ferramentas Node desktop `veroscript-typescript` permanecem um pacote opcional do lado do host. As entradas de frontend, transpiler e gerador de vinculações funcionam independentemente do runtime nativo. Use resolução de módulos NodeNext para projetos Node.js.

`vs-typescript aot` recebe uma entrada `.vs` e um executável de host `VeroScriptTypeScriptAot` passado com `--generator`. Use o arquivo correspondente TypeScript Tools quando ele estiver listado para o seu host.

As declarações de host usam sintaxe TypeScript 5.0.

<a id="lua"></a>

## Lua

Extraia o arquivo do SDK Lua para o seu host e use PUC Lua 5.4 com inteiros de 64 bits com sinal e números de precisão dupla. Adicione o caminho `share/lua/5.4/?.lua` a `LUA_PATH` e o padrão de módulo nativo (como `lib/lua/5.4/?.dll` ou `lib/lua/5.4/?.so`) a `LUA_CPATH`, depois carregue `require("veroscript")`. No Windows, use `bin/VeroScriptLuaInterpreter.exe` do SDK para que o interpretador e o módulo usem a mesma DLL Lua.

Para incorporação móvel Android (API 26+, `arm64-v8a` / `x86_64`, alinhamento de página ELF de 16 KiB via `-Wl,-z,max-page-size=16384`) e iOS (15.0+, dispositivo `arm64` e simulador `arm64` / `x86_64`), consuma o arquivo `VeroScriptLuaMobileSDK` da plataforma registrada via `find_package(VeroScriptLua CONFIG REQUIRED)` (suportando tanto Lua 5.4 incorporado quanto instalações externas relocáveis do PUC Lua 5.4, `SDK-03`), vincule `VeroScript::VeroScriptLua` e registre o módulo em cada `lua_State*` via `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` ou `veroscript_lua_register_module(L, stdlib_dir, localization_dir)`. A compilação a partir do código-fonte (`-DVEROSCRIPT_LUA_STATIC=ON`) é coberta no guia Developer.

Execute `lua "<sdk>/share/lua/5.4/vs-lua.lua"` com `check`, `transpile` ou `bindgen` para código-fonte Lua. Essas ferramentas usam Lua 5.4. O auxiliar CMake AOT precisa adicionalmente de uma CLI VeroScript correspondente, e a saída nativa requer um compilador C++.

<a id="rust"></a>

## Rust

Use Rust 1.85 ou posterior. Extraia o Cargo SDK portável e use `VeroScriptRust` como dependência de caminho. Adicione o Interop SDK nativo correspondente e defina `VEROSCRIPT_INTEROP_LIB_DIR` para seu diretório de bibliotecas. Um `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` explícito seleciona um arquivo estático específico. Os arquivos `.crate` individuais usam o formato de arquivo de registro do Cargo.

Para incorporação móvel Android (`aarch64-linux-android` / `arm64-v8a`, `x86_64-linux-android` / `x86_64`, API 26+) e iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`, iOS 15.0+) com o backend Bytecode VM, defina `VEROSCRIPT_MOBILE_SDK_DIR` para o diretório do Interop SDK móvel extraído. `veroscript-sys` seleciona a fatia correspondente e vinculará o fechamento estático (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) juntamente com o runtime C++ de destino (`c++_shared` no Android, `c++` no iOS). No Android, empacote a `libc++_shared.so` correspondente, passe `-Wl,-z,max-page-size=16384` e mantenha o alinhamento ELF/ZIP de 16 KiB. O crate de exemplo `MobileEmbedding` fica na árvore de código-fonte em `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml` (não dentro do arquivo de lançamento `.crate` portável).

A partir do workspace Cargo extraído, execute `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` para instalar `veroscript-rust`. Ele pode inspecionar código-fonte Rust, gerar vinculações ou transpilar código-fonte Rust suportado. O comando `aot` também precisa de um `--generator` de host e um `--target` de implantação.

<a id="visual-basic"></a>

## Visual Basic

Adicione `VeroScript.VisualBasic` dos pacotes NuGet de lançamento juntamente com o pacote unificado `VeroScript.CSharp` de 4 TFMs correspondente (`net8.0`, `net9.0`, `net10.0-android`, `net10.0-ios`) no feed. A biblioteca empacotada tem como destino tanto desktop (`.NET 8` e `.NET 9`) quanto mobile (`net10.0-android` para Android API 26+ `arm64-v8a` / `x86_64` e `net10.0-ios` para iOS 15.0+ dispositivo e simulador `arm64`) com Interop ABI `0x00000102`; consulte o projeto de exemplo `MobileLibrary` em `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`. No desktop, use o Interop SDK nativo correspondente e defina `VEROSCRIPT_INTEROP_LIBRARY` para seu caminho absoluto de biblioteca se necessário. O exemplo de incorporação de código-fonte aceita uma biblioteca VM compatível como primeiro argumento.

Instale o pacote NuGet `VeroScript.VisualBasicTools` como uma ferramenta .NET para obter `vs-vb`, com `analyze`, `bind`, `transpile` e `aot`. AOT precisa do executável do Runtime correspondente via `--runtime`. O projeto gerado usa `net8.0` por padrão. Use `--target-framework` se os projetos host exigirem outro framework compatível.

<a id="java"></a>

## Java

Use JDK 17 ou posterior (`--release 17`). Extraia o arquivo do Java SDK de desktop para o seu host (`win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`) e implante o JAR comum juntamente com o JAR de classificador nativo correspondente (ou bibliotecas nativas explícitas Interop `0x00000102` e Bytecode VM). O arquivo companheiro de host `VeroScriptJavaTools` fornece o frontend, BindGen, transpiler e emissor AOT. Este SDK Java de desktop não é uma distribuição móvel: para Android, use o [SDK Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/pt-BR/index.md) dedicado; o iOS não possui runtime JVM. Consulte o [guia do SDK Java](../../../../../Extensions/Language/Java/Resources/Docs/User/pt-BR/index.md).

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
