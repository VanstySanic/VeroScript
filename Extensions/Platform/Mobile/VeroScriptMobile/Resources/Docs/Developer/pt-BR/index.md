# Mobile — Documentação do desenvolvedor

Mantenha o despacho de UI e o ciclo de vida da aplicação no adaptador/host da plataforma; o Core permanece neutro quanto à plataforma. Compilações somente embarcadas excluem a CLI/ferramentas desktop e exportadores de linguagem. O Interop estático pertence ao grafo de dependências de código-fonte ou ao arquivo iOS mesclado; o pacote Interop desktop permanece compartilhado. A identidade de plataforma deve distinguir Android/Linux, iOS/macOS e dispositivo/simulador. A permissão da plataforma não é prova de um backend compilado/selecionado nem de aceitação em dispositivo. Teste importações de recursos, invalidação/corrupção de cache, limites de entrada/saída, cancelamento e destruição.

```text
cmake -S . -B build/embedded -DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON -DVEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF -DBUILD_TESTING=ON
cmake --build build/embedded --config Release --target VeroScriptMobileTests
```

`package-veroscript-mobile.py` produz saída experimental separada e recusa um destino já existente; ele não publica na coleção de lançamento desktop.

Versões de ferramentas e aceitação específica por plataforma são mantidas em [Android](../../../../../VeroScriptAndroid/Resources/Docs/Developer/pt-BR/index.md) e [iOS](../../../../../VeroScriptIOS/Resources/Docs/Developer/pt-BR/index.md).

[Documentação do usuário](../../User/pt-BR/index.md)


## Recursos móveis e localização

<a id="mobile-localization"></a>

O perfil de localização `mobile` reúne Core, C++ Session, Interop e `Extensions/Platform/Mobile/VeroScriptMobile/Resources/Localization`; ele exclui catálogos desktop de Tooling/UI. O Gradle do Android prepara catálogos idênticos nos recursos AAR e o empacotador verifica bytes exatos e inventário. O iOS copia-os para `assets/localization`. Aplicações desempacotam/carregam explicitamente antes de selecionar um idioma; a implantação não deve introduzir descoberta de ambiente/recursos em dispositivos móveis. Pacotes móveis contêm arquivos funcionais, recursos de tempo de execução e avisos legais. Eles omitem README, manuais e exemplos; obtenha a documentação integrada do Usuário a partir da distribuição separada Resources. Caminhos nativos de recursos e requisitos de aceitação em dispositivo permanecem inalterados.

`TranslateMessage` no Mobile delega através da C ABI pública. A propriedade de buffers de tradução e o comportamento de erros são especificados em [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/pt-BR/abi-and-lifetime.md); a codificação JNI do Android é mantida em [Android](../../../../../VeroScriptAndroid/Resources/Docs/Developer/pt-BR/index.md).

Impressões digitais de implementação de Core e AOT de destino incluem `Shared/Private/VeroScriptFloatParsing.h`, `VeroScriptFloatFormatting.h` e `VeroScriptJsonString.h`. Distribuições de código-fonte Python carregam todas as entradas `Shared/Private` obrigatórias, incluindo `VeroScriptDarwinPaths.h` para o runtime de Application/pacotes. O resumo de código-fonte Python do Android também cobre Application e suas fontes C. Essas são entradas privadas de compilação, não cabeçalhos públicos do SDK nem evidência de aceitação em dispositivo.

<a id="mobile-execution-worker"></a>

`Private/VeroScriptMobile.cpp::WithCompilerStack` verifica a pilha do chamador no Android/Apple. Abaixo de 8 MiB, ele cria uma pthread de 8 MiB e faz join sincronamente; caso contrário, a execução permanece no chamador. O worker detém a criação, execução e destruição de toda a FSession, não apenas a análise sintática. Ele captura exceções e relança após o join. Preserve a limpeza do ponteiro de sessão ativa sob o mutex de cancelamento antes da destruição da sessão e a limpeza do estado externo de execução em toda saída. Chamadas diretas a FSession não usam esse auxiliar; o host fornece sua pilha. O orçamento não eleva limites de aninhamento da linguagem, profundidade de chamada nem limites de execução. Teste entrada válida com pilha pequena, diagnósticos de limite do analisador, propagação de exceções, cancelamento e reutilização. A fixture Android inclui recuperação de aninhamento limitado; regressões Apple fixam explicitamente a pilha do chamador em 512 KiB.

<a id="mobile-message-coverage"></a>

Mantenha o catálogo Mobile completo para erros de sessão/executor C++, validação AOT/Java Android e erros de fábrica/backend iOS. Validação nativa C++ e Java usam os pontos de entrada de tradução existentes; JNI/NSError traduzem exceções do adaptador em sua fronteira. Para `std::system_error`, traduza o contexto do projeto sem substituir seu código/categoria de erro; o sufixo do SO segue o idioma da biblioteca do sistema. Falhas de recursos mantêm o fallback existente. Chaves de catálogo e conjuntos de placeholders devem corresponder em todos os idiomas registrados.

Hosts puros de código-fonte Core/C++/C podem desativar adaptadores com `VEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF`. `VEROSCRIPT_INTEROP_STATIC=ON` é uma opção de compilação de código-fonte/móvel estática, não uma alteração na distribuição Interop compartilhada desktop.

Um SDK móvel oficial registra os valores exatos de `bundledNativeVersions` das exportações CMake instaladas. O mapa de componentes deve concordar em todas as fatias. A versão de um componente pode diferir da versão do SDK que o contém ou da versão do Core.

Exportações do SDK Mobile Core com o contrato de extensão nativa fornecem a versão nativa e identidades de compilação para seleção de código-fonte CMake. C++ e Interop resolvem `VeroScriptBytecodeVm` na versão exata de produto da VM selecionada por `VS_VEROSCRIPT_VM_VERSION`. Alvos móveis importados rejeitam uma identidade de origem do Core ou versão de componente conflitante na mesma configuração CMake. [Seleção do Core SDK](../../../../../../../../VeroScript/Resources/Docs/Developer/pt-BR/build-and-assets.md#source-core-sdk-selection)

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
