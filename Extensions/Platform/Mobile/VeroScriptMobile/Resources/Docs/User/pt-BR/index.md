# Incorporação móvel experimental

Os adaptadores Android e iOS permanecem experimentais. Use artefatos de SDK correspondentes ao seu alvo e valide sua aplicação no ambiente real de implantação. `FSessionOptions` fornece um diretório absoluto da biblioteca padrão e um snapshot de recursos de código-fonte. Caminhos reais ou virtuais são permitidos quando todo código-fonte virtual é fornecido por meio de `Sources`; use os mesmos rótulos absolutos para a entrada e importações relativas. Um diretório de cache opcional deve ser real, gravável e absoluto; vazio desativa-o. Recrie o executor após atualizar recursos.

```cpp
VeroScript::Mobile::FSessionOptions options;
options.StdlibDirectory = "/app/resources/stdlib";
VeroScript::Mobile::FRunner runner(std::move(options));
auto result = runner.Execute("int main(){ print(42); return 0; }", "/app/scripts/main.vs");
```

`FRunner` permite uma execução por vez e cria uma sessão nova para cada chamada, de modo que variáveis globais não persistem. Chamadas de execução são síncronas. Em plataformas Android e Apple, a execução pode usar um worker interno; callbacks do host não devem presumir a thread chamadora nem a thread de UI. Construção e execução podem ler recursos ou compilar: agende-as fora da thread de UI. Outra thread pode solicitar cancelamento enquanto o objeto permanecer vivo. Aguarde o término das chamadas de execução/cancelamento antes da destruição. Criação, chamadas comuns e destruição de `FSession` pertencem à thread criadora, para a qual o host deve fornecer pelo menos 8 MiB de pilha nativa de compilador; seu cancelamento permanece travado. Callbacks devem impor suas próprias permissões e cancelamento. O cancelamento não interrompe preventivamente a compilação nem encerra à força um callback nativo bloqueado.

Quando o cache está habilitado, o conteúdo da entrada e dos códigos-fonte importados participa da invalidação. Um acerto reutiliza bytecode, mas ainda pode carregar e analisar recursos para verificar sua identidade atual; não presuma zero trabalho de inicialização de compilação. Caches inutilizáveis ou corrompidos recorrem ao caminho normal de compilação.

Padrões: VM, 1.000.000 de instruções, 100 ms e profundidade de chamada 256. Apenas saída de console é permitida; entrada, arquivos, acesso ao ambiente, alterações de diretório e tarefas estão desativados. Saída e diagnósticos compartilham 1 MiB; erros retêm no máximo 64 KiB. Recursos de código-fonte e cada entrada têm um orçamento de 16 MiB, com no máximo 4096 recursos e caminhos de 4096 bytes. Esses são limites de entrada/saída, não uma cota de heap da VM nem um sandbox completo. Hosts móveis carregam explicitamente catálogos desempacotados com `vs_interop_locale_load_catalog_directory` e selecionam um idioma; não há descoberta de recursos por ambiente, cwd ou diretório vizinho ao executável. Sem catálogos, diagnósticos permanecem em inglês. Dispositivos e simuladores iOS proíbem bibliotecas JIT dinâmicas e emissão nativa.

Ao vincular o SDK CMake móvel, selecione o pacote para sua plataforma e use sua fatia correspondente e componentes empacotados. `mobile-native-sdk.json` registra suas versões em `bundledNativeVersions`. Um SDK C++ ou Interop pode exigir uma versão da Bytecode VM distinta da sua versão do Core. Use a versão da VM registrada pelo pacote.

## Localização móvel explícita

SDKs móveis fornecem catálogos localizados, mas não os carregam implicitamente. Desempacote/copie toda a árvore de catálogos para um diretório real de propriedade do aplicativo e carregue-a antes de criar motores ou executar scripts; não passe um caminho de recurso APK ou virtual. Recursos AAR do Android ficam em `veroscript/localization`; recursos do SDK iOS ficam em `assets/localization`. O Android expõe `VeroScriptEngine.loadCatalogDirectory(path)` e `setLanguage(tag)`; ambos retornam sucesso booleano. iOS/C++ usam `vs_interop_locale_load_catalog_directory` e `vs_interop_locale_set_language`. Libere buffers de erro com `vs_interop_buffer_destroy`. Verifique cada valor de retorno. A seleção abrange todo o processo, não por motor, e falhas preservam a seleção anterior. Sem catálogos, mensagens desconhecidas permanecem em inglês. Diagnósticos de compilação e erros de validação do adaptador usam a mesma seleção; a saída do programa permanece inalterada. Falhas de alocação podem manter seu fallback em inglês. Detalhes de erro do sistema operacional podem seguir o idioma da biblioteca do sistema mesmo quando o contexto do adaptador está traduzido.

## Limites de armazenamento gerenciado de bytes

O padrão é 16 MiB por buffer e 32 MiB de bytes retidos. As opções móveis do Core expõem `MaxBufferBytes` e `MaxRetainedBytes`; zero significa ilimitado. Essas cotas cobrem capacidade própria e armazenamento externo de bytes, incluindo picos de crescimento, não todo o heap da VM. Endereços nativos são desativados pela política padrão somente console.

## Execução nativa controlada e AOT estático

<a id="mobile-jit-selection"></a>

VM permanece o padrão móvel. O Android pode selecionar explicitamente um AAR `vs-asmjit` opcional com um arquivo/diretório JIT. Mantenha exatamente um `libc++_shared.so` correspondente; um aplicativo que usa um caminho JIT no sistema de arquivos deve extrair bibliotecas nativas (`jniLibs.useLegacyPackaging = true` no aplicativo). Dispositivos e simuladores iOS proíbem JIT dinâmico.

<a id="mobile-core-aot"></a>

`CompileSourceToCoreAot` / `GenerateCoreAotSourceBundle` em `VeroScriptCppCoreAot.h` produzem C++ de destino, bytes exatos `.vsapp` / `.vsbc` e JSON de cobertura. Compile a saída com o SDK alvo, selecione Mixed e execute o pacote exato. Funções sem suporte e inicialização de módulos e campos usam VM; o modo nativo estrito rejeita trabalho não coberto. Esse perfil mantém a semântica do Core e difere da exportação autônoma de código-fonte.

API de plataforma: [Android](../../../../../VeroScriptAndroid/Resources/Docs/User/pt-BR/index.md#android-native-selection) · [iOS](../../../../../VeroScriptIOS/Resources/Docs/User/pt-BR/index.md#ios-native-selection).

Consulte [Backend JIT opcional — Execução nativa controlada e AOT estático](../../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/pt-BR/index.md#controlled-native-execution).

O pacote completo do SDK móvel fornece `aot/include` para compilar C++ gerado: cabeçalhos públicos de serviço do Core e a identidade de compilação de destino correspondente. Adicione-o junto aos cabeçalhos do Interop. Este é um pacote de cabeçalhos; mantenha um único runtime Interop vinculado. Uma instalação apenas com AAR precisa desse pacote correspondente separadamente.

A seleção da VM independe de `ExecutionBackend` e JIT. `FSessionOptions.VmBackendPath` vazio mantém a VM estática montada explicitamente; um valor não vazio deve nomear um arquivo/diretório de biblioteca nativa absoluto, e falhas nunca recorrem a fallback. O construtor completo do Android aceita `vmBackendPath`; o iOS expõe `VSMConfiguration.vmBackendPath` e mantém a montagem estática por padrão.

## Incorporação móvel multilíngue

Além de hosts nativos C++, Android e iOS, a incorporação móvel está disponível para outras linguagens host:

- **C# / MAUI**: [C# / MAUI no Android e iOS](../../../../../../../Language/CSharp/Resources/Docs/User/pt-BR/mobile.md) (`VeroScript.CSharp` em `net10.0-android` e `net10.0-ios`).
- **Python**: [Python no Android e iOS](../../../../../../../Language/Python/Resources/Docs/User/pt-BR/mobile.md) (SDK de incorporação móvel CPython 3.13/3.14/3.15).
- **JavaScript / TypeScript, Lua, Rust e Visual Basic**: [Adaptadores de linguagem](../../../../../../../../Resources/Docs/User/pt-BR/toolchain/source-adapters.md) ([JavaScript](../../../../../../../../Resources/Docs/User/pt-BR/toolchain/source-adapters.md#javascript) / [TypeScript](../../../../../../../../Resources/Docs/User/pt-BR/toolchain/source-adapters.md#typescript) via `veroscript-react-native`, [Lua](../../../../../../../../Resources/Docs/User/pt-BR/toolchain/source-adapters.md#lua) CMake estático, [Rust](../../../../../../../../Resources/Docs/User/pt-BR/toolchain/source-adapters.md#rust) `veroscript-sys` e [Visual Basic](../../../../../../../../Resources/Docs/User/pt-BR/toolchain/source-adapters.md#visual-basic) `net10.0-android` / `net10.0-ios`).
- **Java**: O SDK Java desktop não é uma distribuição móvel. Para Android, use [VeroScriptAndroid](../../../../../VeroScriptAndroid/Resources/Docs/User/pt-BR/index.md); o iOS não possui runtime JVM.

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
