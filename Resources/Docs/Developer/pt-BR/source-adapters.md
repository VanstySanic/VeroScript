# Manutenção de adaptadores de linguagem de código-fonte

Use estas entradas para builds a partir de `Extensions/Language`. Mantenha o [guia do consumidor](../../User/pt-BR/toolchain/source-adapters.md) alinhado com os pacotes exportados e interfaces de CLI. O registro do produto é independente do projeto de código-fonte e das versões de pacotes do ecossistema.

<a id="javascript"></a>

## JavaScript

Configure [o addon](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt) com CMake 3.25 ou posterior, C++17, um Interop SDK correspondente e `VEROSCRIPT_NODE_INCLUDE_DIR` apontando para os cabeçalhos do Node.js. O Windows também precisa da biblioteca de importação em `VEROSCRIPT_NODE_LIBRARY` para a arquitetura alvo do Node. O addon verifica a ABI do Interop e a versão mínima do runtime ao ser carregado. Compile o compilador AOT do host a partir do projeto irmão [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) contra o Core. Selecione-o com `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER` para empacotá-lo com o addon.

Para builds móveis React Native 0.76+ (`veroscript-react-native`, compartilhado por JavaScript e TypeScript no Android API 26+ `arm64-v8a` / `x86_64` com alinhamento de página de 16 KiB e iOS 15.1+ dispositivo `arm64` / simulador `arm64` e `x86_64`), compile e verifique o Turbo Native Module (JSI) em C++ puro em [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md) contra o Interop SDK móvel correspondente e o backend Bytecode VM.

<a id="typescript"></a>

## TypeScript

O [manifesto de pacote](../../../../Extensions/Language/TypeScript/package.json) controla as exportações separadas de host, frontend, transpilação, geração de vinculações e AOT. Sua dependência TypeScript declarada lida com as ferramentas de código-fonte. A importação de host nativo verifica tanto a versão quanto as capacidades do SDK JavaScript. Compile o [gerador AOT](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt) no host com CMake 3.25 ou posterior, C++17 e Core SDK 0.8.1 ou posterior. As fontes AOT ficam no diretório `Private` do gerador.

<a id="lua"></a>

## Lua

Configure [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt) com CMake 3.25 ou posterior, C++17, arquivos de desenvolvimento do PUC Lua 5.4 e o Interop SDK correspondente em `CMAKE_PREFIX_PATH`. No Windows, configure `VEROSCRIPT_LUA_SOURCE_DIR` para o diretório `src` do PUC Lua 5.4 para compilar e instalar um interpretador correspondente e a DLL Lua juntos no componente `VeroScriptLua`. Mantenha o layout público `vs-lua.lua` e `veroscript_tools` ao instalar as ferramentas de código-fonte e o auxiliar CMake AOT.

O componente instala o aviso de licença do Lua em `share/licenses/VeroScriptLua`.

Para builds móveis Android (API 26+, `arm64-v8a` / `x86_64`) e iOS (15.0+, dispositivo `arm64` / simulador `arm64` e `x86_64`), configure `VeroScriptLua` com `-DVEROSCRIPT_LUA_STATIC=ON`, `-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>` (ou uma biblioteca Lua 5.4 de destino correspondente) e `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>`. Verifique a integração estática móvel e o alinhamento de página ELF de 16 KiB no Android (`-Wl,-z,max-page-size=16384`) contra `Extensions/Language/Lua/Resources/Examples/MobileEmbedding`.

<a id="rust"></a>

## Rust

O [workspace Cargo](../../../../Extensions/Language/Rust/Cargo.toml) usa edition 2024 e Rust 1.85 ou posterior. Sua entrada CMake requer CMake 3.26 ou posterior e um Interop SDK compartilhado. Use `cargo build -p veroscript-rust-tools` para as ferramentas de código-fonte autônomas. O [projeto AOT](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt) do host usa `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`. Para configuração autônoma, forneça `VeroScript_DIR`, `VEROSCRIPT_RUST_CPP_AOT_LIBRARY` e `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR` a partir dos builds de host correspondentes. Instale o componente `VeroScriptRustAot`. Compile o código gerado com o auxiliar CMake instalado `veroscript_add_rust_aot_archive` e corresponda ao destino Interop de implantação, compilador, padrão C++, biblioteca de runtime e identidade de build.

Defina `VEROSCRIPT_RUST_TEST_CLI`, `VEROSCRIPT_RUST_STDLIB`, `VEROSCRIPT_RUST_TEST_VM` e `VEROSCRIPT_RUST_TEST_JIT` para exercitar os caminhos de integração opcionais correspondentes.

Para builds móveis Android (`aarch64-linux-android`, `x86_64-linux-android`) e iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`), defina `VEROSCRIPT_MOBILE_SDK_DIR` para o Interop SDK móvel extraído para que `veroscript-sys` valide os metadados da fatia e vincule o fechamento estático (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) mais o runtime C++ de destino (`c++_shared` no Android com `-Wl,-z,max-page-size=16384`, `c++` no iOS). Verifique a vinculação móvel com `Extensions/Language/Rust/Resources/Examples/MobileEmbedding`.

<a id="visual-basic"></a>

## Visual Basic

Use a [solução](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx) e um .NET SDK com os pacotes de destino obrigatórios. Os projetos desktop têm como destino `net8.0` e `net9.0`. O projeto de comando tem como destino `net8.0`. Configure `VeroScriptSourceRoot` para referências de projeto para C# na mesma árvore. Caso contrário, restaure os pacotes C# correspondentes selecionados por `VeroScriptSdkVersion`. `VeroScriptIncludeMobile=true` adiciona os destinos móveis .NET 10 ao projeto host. Workloads instalados e entradas nativas C# correspondentes são obrigatórios para esses destinos. Reutilize o exemplo de incorporação de código-fonte e `Tests/Aot/VerifyHostFrameworks.ps1` ao alterar dependências de host ou a seleção de target-framework gerada.

<a id="java"></a>

## Java

Configure [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt) com CMake 3.25 ou posterior, C++17, JDK 17+ (`--release 17`) e os destinos Core e Interop (`0x00000102`) correspondentes. Execute os destinos de teste JNI e AOT com `-Xcheck:jni`. `Java` é registrado como o 40º negócio em `LANGUAGE_DISTRIBUTIONS` e excluído de mobile em `MOBILE_EXCLUSIONS`. Consulte [Manutenção do VeroScript Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/pt-BR/index.md).

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [de-DE](../de-DE/source-adapters.md) · [es-ES](../es-ES/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [it-IT](../it-IT/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [pt-BR](source-adapters.md) · [ru-RU](../ru-RU/source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
