# Adaptadores JSON

La composición opcional en C++ requiere VeroScriptHttp COMPONENTS Json y VeroScript::HttpJson; incluye VeroScriptHttpJson.h. Los SDK base de HTTP/Network/WebSocket no requieren Json, y estos auxiliares no son métodos de script adicionales.

TrySetJsonBody codifica por completo antes de reemplazar de forma atómica el cuerpo y Content-Type; el éxito elimina cargas/fábricas/multipart/entramados anteriores, mientras que el fallo conserva la petición. TryParseJsonBody requiere una respuesta completa en búfer, por defecto application/json o +json (se permiten mayúsculas/minúsculas y parámetros), con independencia del estado HTTP. FJsonBodyError.Http identifica restricciones de cuerpo o tipo de medio, y .Json el fallo de JSON. Conserva la salida, estado, cabecera y cuerpo en caso de fallo; una cabecera temprana de flujo no es un cuerpo en búfer. TryParseJsonEvent analiza únicamente los datos SSE, dejando el tipo y el ID en el evento. La exactitud de JSON, Unicode, las políticas de duplicados, los límites y las comprobaciones de trabajo permanecen activos.

## Ejemplos

```cmake
find_package(VeroScriptHttp 0.8.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::HttpJson)
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](../../de-DE/Reference/json-adapters.md) · [es-ES](json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](../../it-IT/Reference/json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](../../pt-BR/Reference/json-adapters.md) · [ru-RU](../../ru-RU/Reference/json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
