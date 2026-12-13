# Diagnósticos e localização

Use FError::Code/Id() e error.message_id() no script para lógica de programa; o texto bruto da mensagem não é um protocolo estável. Diagnósticos localizados são fornecidos em Resources/Localization/<locale>/json.json. Categorias, apresentação de caminho e erros de binding são traduzidos; detalhes do backend e de conversores do usuário permanecem em sua forma original.

FScriptError.MessageId/MessageArgs podem ser renderizados pelo serviço de diagnóstico do host. Erros comuns de JSON recebem dois argumentos: detalhe bruto e JSON Pointer da instância (vazio na raiz). json.mapping.declaration recebe um argumento de detalhe. Catálogos ou idiomas ausentes fazem fallback para o inglês autoritativo sem alterar categoria/caminho. A falha ao alocar metadados de exibição preserva o erro original.

`VS::Json::error` sem lançamento de exceção expõe `message_id`, `message` e `instance_pointer` com as mesmas regras de argumentos. O SDK C++ independente não vincula o Core nem possui estado global de idioma. Monte o diretório instalado `share/VeroScriptJson/Resources/Localization` no resolvedor de recursos do host; preserve `json.json` ao combiná-lo com catálogos de outros módulos.

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](../../de-DE/Reference/diagnostics.md) · [es-ES](../../es-ES/Reference/diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](../../it-IT/Reference/diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](diagnostics.md) · [ru-RU](../../ru-RU/Reference/diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
