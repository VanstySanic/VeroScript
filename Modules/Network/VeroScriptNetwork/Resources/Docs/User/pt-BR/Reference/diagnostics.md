# Diagnósticos e localização

Network, Http e WebSocket mantêm network.json/http.json/websocket.json em Resources/Localization/<locale>. FError::Id() é estável e livre de alocação, vazio em caso de sucesso e network.unknown para um enum desconhecido. Os transportes de protocolo compartilham esse domínio de erro. operation.message_id/error_code/error expõem ID, código e detalhe bruto; trabalho pendente também pode ter ID vazio, portanto continue verificando estado/sucesso. Diagnósticos de stream, SSE, multipart, tentativa/histórico e reconexão seguem a mesma regra.

O argumento 0 é o detalhe bruto. Categorias são traduzidas, enquanto detalhes de backend permanecem originais; nunca crie desvios condicionais baseados em mensagens traduzidas ou do SO. Falhas síncronas de binding usam network.binding/http.binding/websocket.binding via FScriptError.MessageId/MessageArgs. Erros existentes e a primeira falha sobrevivem a falhas de alocação de metadados de exibição. SDKs nativos independentes não têm dependência do Core nem de idioma global.

Monte `share/VeroScript<Module>/Resources/Localization` de cada módulo instalado no resolvedor de recursos do host. Http e WebSocket também precisam do `network.json` de sua dependência Network; eles não o duplicam. Um host combinado pode montar esses diretórios de módulo separadamente ou implantar uma raiz de catálogo mesclada que preserve todos os arquivos de componente necessários.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](../../de-DE/Reference/diagnostics.md) · [es-ES](../../es-ES/Reference/diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](../../it-IT/Reference/diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](diagnostics.md) · [ru-RU](../../ru-RU/Reference/diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
