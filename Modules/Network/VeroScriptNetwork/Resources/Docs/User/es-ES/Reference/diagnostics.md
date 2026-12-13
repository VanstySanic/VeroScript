# Diagnósticos y localización

Network, Http y WebSocket mantienen network.json/http.json/websocket.json en Resources/Localization/<locale>. FError::Id() es estable y no realiza asignaciones, está vacío en caso de éxito y vale network.unknown para una enumeración desconocida. Los transportes de protocolo comparten este dominio de errores. operation.message_id/error_code/error exponen el ID, el código y el detalle sin procesar; el trabajo pendiente también puede tener un ID vacío, así que comprueba igualmente el estado y el éxito. Los diagnósticos de flujos, SSE, multipart, intentos/historial y reconexión siguen la misma regla.

El argumento 0 es el detalle sin procesar. Las categorías están traducidas y los detalles del backend permanecen originales; nunca ramifiques la lógica según mensajes traducidos o del sistema operativo. Los fallos síncronos de enlace usan network.binding/http.binding/websocket.binding mediante FScriptError.MessageId/MessageArgs. Los errores existentes y el primer fallo sobreviven a un fallo de asignación de metadatos de visualización. Los SDK nativos independientes no tienen dependencia de Core ni de estado global de idioma.

Monta `share/VeroScript<Module>/Resources/Localization` de cada módulo instalado en el resolvedor de recursos del host. Http y WebSocket también necesitan el archivo `network.json` de su dependencia Network; no lo duplican. Un host combinado puede montar estos directorios de módulo por separado o desplegar una raíz de catálogo combinada que conserve todos los archivos de componentes necesarios.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](../../de-DE/Reference/diagnostics.md) · [es-ES](diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](../../it-IT/Reference/diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](../../pt-BR/Reference/diagnostics.md) · [ru-RU](../../ru-RU/Reference/diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
