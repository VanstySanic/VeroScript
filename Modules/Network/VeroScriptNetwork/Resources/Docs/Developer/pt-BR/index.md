# Network: Propriedade de código-fonte

Network mantém contextos opacos, operações, cotas e contratos compartilhados de stream/arquivo; Http e WebSocket mantêm fachadas de protocolo e bindings. Boost mantém Asio/Beast, integração com OpenSSL e BoostRuntime; Curl mantém o cliente HTTP e o código-fonte do curl. Preserve a identidade de serviço/fundação, as âncoras de tempo de vida da imagem criadora e os blocos de controle das fachadas retornadas durante o descarregamento do módulo.

O gerenciador de pacotes publica provedores registrados e configurações de serviço do projeto no ambiente do módulo. Network, HTTP, WebSocket e P2P resolvem backends a partir do ambiente ativo em tempo de execução. Hosts manuais podem publicar seus provedores da mesma maneira ou fornecer uma substituição com `FBackendCatalog::Binding()`. Para uma substituição, registre todos os provedores e então chame `Update`. O binding está disponível apenas para consumidores. Recompile as imagens participantes após alterações em contratos, fundação ou identidade Core correspondente.

`Public` · `Internal` (hooks versionados de provedor) · `Private` · `Resources/Docs` · `Resources/Examples` · `Resources/Localization` · `Resources/Tests` · `Resources/Tools/CMake`

`VeroScriptNetwork/Internal` → `VeroScript::NetworkProvider` (hooks opacos de contexto/operação, cota, stream e upgrade).

`Modules/Network/Backend/VeroScriptBoost/Private/Runtime` → `VeroScriptBoostRuntime`; `Modules/Network/Backend/VeroScriptCurl/Private` → cliente HTTP. `VeroScriptNetwork/Resources/Tools/CMake` mantém os utilitários compartilhados de compilação de frontend/provedor. Network, Http e WebSocket mantêm cada um seu próprio template de configuração de pacote em seu respectivo `Resources/Tools/CMake`; as raízes de categoria apenas coordenam alvos CMake.

O SDK instala cabeçalhos Public e hooks opacos explicitamente versionados em include/VeroScript*/Backend. Os layouts concretos de operação e contexto permanecem privados. Nunca inclua o diretório Private de outro módulo. Recompile provedores e bindings contra o Core correspondente antes da publicação; a qualificação segue os resultados reais de plataforma.

## Compilação e registro de módulos nativos

A compilação raiz define os frontends Network/Http/WebSocket como OFF por padrão por meio de `VEROSCRIPT_BUILD_NETWORK`, `VEROSCRIPT_BUILD_HTTP` e `VEROSCRIPT_BUILD_WEBSOCKET`. Boost tem padrão ON quando uma opção de rede é selecionada; Curl segue a seleção de HTTP. Selecione provedores com `VEROSCRIPT_BUILD_BOOST` e `VEROSCRIPT_BUILD_CURL`. O módulo autônomo `Modules/Network` tem padrões diferentes: Boost, HTTP e WebSocket ficam habilitados. `VEROSCRIPT_NETWORK_BUILD_BINDINGS` tem padrão ON apenas quando o alvo Core já existe; caso contrário, habilite-o explicitamente com um SDK Core instalado exatamente correspondente. Curl mantém `VEROSCRIPT_CURL_USE_SYSTEM_LIBRARY` (OFF por padrão), exige curl 8.13 ou mais recente nesse modo e compila sua biblioteca estática embutida com PIC. A configuração embutida no Linux precisa dos arquivos de desenvolvimento do OpenSSL.

Registre Network antes dos módulos de protocolo e declare as dependências visíveis. Hosts estáticos usam `QueryModule` / `GetImplementationIdentity` de cada módulo; carregadores dinâmicos usam `veroscript_extension_query`. `ContentIdentity` estático identifica a implementação. Não vincule um segundo Core a um provedor. BoostRuntime e a fundação do frontend devem corresponder às imagens participantes; símbolos privados de backend e configurações de compilação permanecem fora do SDK de frontend.

<a id="network-execution-assembly"></a>

O Core expõe o contrato de execução; a VM oficial de bytecode é um backend separado. Hosts que selecionam execução em bytecode devem fornecer uma fábrica correspondente por meio de `LoadVmBackend` / `SetVmBackendFactory`, incluindo `FCompileOptions::ScriptCompileExtensions.VmBackendFactory` quando a compilação executa extensões de script. Testes autônomos de binding exigem `-DVEROSCRIPT_TEST_VM_LIBRARY=<absolute VM library>`; um SDK Core completo inclui a biblioteca de plataforma em `bin/Vm`. `BUILD_TESTING=OFF` compila bindings sem executar testes; compilações somente de dados não exigem VM.

Verifique separadamente SDKs de frontend sem backend, recursos habilitados/desabilitados, serviços ausentes/incompatíveis, seleção explícita, leases dinâmicos/estáticos, resultados retidos, SDKs realocados e fixações de dependência de pacotes. Execute verificações nativas de protocolo/dispositivo/plataforma quando a execução for autorizada; verificações estáticas de documentação não estabelecem aceitação em tempo de execução.

<a id="cross-image-results"></a>

Os resultados de operação são desencapsulados na imagem produtora por `CreateTypedResult`/`OwnResult`, que retém `FOwnedResult`, seu contexto e a propriedade do payload. `FOperation::Result<T>()` verifica a correspondência de nome de tipo, tamanho e alinhamento do produtor; não depende de identidade de endereço RTTI de `std::any_cast` entre imagens. Isso ainda exige compilações compatíveis de ABI C++/fundação e não constitui uma ABI C portável. Recompile todos os consumidores e provedores após alterações em cabeçalhos ou armazenamento de resultados. Preserve a extração de callbacks por troca (swap) para que uma transição terminal libere cada callback uma única vez.

A saída atômica sem substituição em POSIX prefere `renameat2(RENAME_NOREPLACE)` quando disponível e recorre a hard link apenas em casos de syscall/sistema de arquivos não suportado; preserve a falha explícita e a limpeza de arquivos temporários.

<a id="provider-facade-ownership"></a>

O encapsulamento de fachada do provedor recebe o contexto opaco proprietário e preserva a âncora de tempo de vida da imagem criadora. O frontend HTTP fornece a fábrica tipada de exchange para que `shared_from_this()` e a propriedade de upgrade HTTP usem o mesmo bloco de controle. Um bloco de controle alocado pelo provedor que apenas armazena um membro de contexto é insuficiente para descarregamento seguro. Objetos retornados e resultados retidos devem usar as fábricas e utilitários de propriedade compartilhados. O catálogo de backends armazena fábricas em cache fracamente para que a propriedade do ambiente não forme um ciclo de referências; não retenha esse catálogo nos registros de provedor.

## Staging de localização

O utilitário de código-fonte `Resources/Tools/CMake/VeroScriptLocalization.cmake` seleciona os perfis `network`, `http`, `websocket`, `network-all` e o perfil independente `json`. Os perfis HTTP e WebSocket incluem Network; `network-all` combina Network, HTTP e WebSocket. O SDK e o pacote P2P distribuem seus próprios recursos de localização. Esses são insumos de compilação/implantação, não API de SDK em tempo de execução. O staging substitui o perfil de destino e remove entradas obsoletas; selecione o conjunto completo de raízes de recursos antes do staging em vez de sobrepor perfis sucessivamente. A montagem de recursos pelo consumidor está documentada na referência de diagnósticos do Usuário.

[P2P](../../../../../VeroScriptP2P/Resources/Docs/Developer/pt-BR/index.md) · [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/pt-BR/index.md)

<!-- docs-navigation -->

---

[Usuário](../../User/pt-BR/index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
