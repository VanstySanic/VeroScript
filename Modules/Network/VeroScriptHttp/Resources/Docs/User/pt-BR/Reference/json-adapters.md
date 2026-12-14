# Adaptadores JSON

A composição opcional em C++ exige VeroScriptHttp COMPONENTS Json e VeroScript::HttpJson; inclua VeroScriptHttpJson.h. Os SDKs base de HTTP/Network/WebSocket não exigem Json, e esses utilitários não são métodos extras de script.

TrySetJsonBody codifica completamente antes de substituir atomicamente o corpo e Content-Type; em caso de sucesso, remove upload/factory/multipart/enquadramento anteriores, e em caso de falha preserva a requisição. TryParseJsonBody exige uma resposta completa em buffer, por padrão application/json ou +json (maiúsculas/minúsculas e parâmetros permitidos), independentemente do status HTTP. FJsonBodyError.Http identifica restrições de corpo/mídia, e .Json identifica a falha JSON. Preserve saída/status/cabeçalho/corpo em caso de falha; um cabeçalho antecipado de stream não é um corpo em buffer. TryParseJsonEvent analisa apenas os dados SSE, deixando tipo e ID no evento. Exatidão JSON, Unicode, políticas de duplicatas, limites e verificações de trabalho permanecem ativos.

## Exemplos

```cmake
find_package(VeroScriptHttp 0.8.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::HttpJson)
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](../../de-DE/Reference/json-adapters.md) · [es-ES](../../es-ES/Reference/json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](../../it-IT/Reference/json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](json-adapters.md) · [ru-RU](../../ru-RU/Reference/json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
