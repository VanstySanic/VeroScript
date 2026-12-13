# Network

Instale os pacotes de frontend para as APIs que você usa e os backends nativos selecionados. `vs-boost` fornece `network` e seus serviços habilitados de servidor HTTP e WebSocket; `vs-curl` fornece `http-client`. A instalação de frontend por si só não fornece transporte. Serviços ausentes ou incompatíveis relatam um erro.

<a id="backend-selection"></a>

Em scripts, `VS::Network::create_context_with_backend("boost", false)` seleciona o executor explicitamente. As opções de cliente/servidor HTTP, SSE e WebSocket usam `set_backend` para substituir o padrão do ambiente. Uma requisição vazia herda `services.<service>.backend`; se estiver ausente, `auto` tenta os provedores habilitados em ordem de ID de backend. `auto` explícito substitui um padrão configurado; `none` ou um valor de configuração explicitamente vazio desabilita o serviço. Serviços obrigatórios ausentes falham claramente; falhas em tempo de execução não reproduzem operações em outro backend. `boost` e `curl` são IDs de provedor, não padrões fixos. Consumidores C++ fornecem instâncias de serviço tipadas; esses tokens de seleção em script não substituem o contrato de correspondência de instância das opções C++.

`vs-network` · `VeroScript::Network`

- [Conclusão e tempo de vida do programa](Reference/completion.md)
- [Diagnósticos e localização](Reference/diagnostics.md)
- [Arquivos e saída atômica](Reference/files.md)
- [Referência de rede](Reference/README.md)
- [Fluxos de bytes limitados](Reference/streaming.md)
- [Configuração TLS](Reference/tls.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/pt-BR/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/pt-BR/index.md) · [P2P](../../../../../VeroScriptP2P/Resources/Docs/User/pt-BR/index.md) · [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/pt-BR/index.md)

## Resolução do backend `"auto"` em script (0.6.1)

Quando chamadas de cliente/servidor HTTP, SSE ou WebSocket em script solicitam `set_backend("auto")`, o ID de descritor real do provedor resolvido é gravado na cópia das opções por chamada antes da construção nativa (`NET-01`), evitando erros literais de incompatibilidade de backend com `"auto"` enquanto preserva a correspondência explícita de ID de backend e a semântica de desativação de `"none"`.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
