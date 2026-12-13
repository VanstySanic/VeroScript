# Diagnósticos y localización

Usa FError::Code/Id() y error.message_id() en script para la lógica del programa; el texto sin procesar del mensaje no es un protocolo estable. Los diagnósticos localizados se suministran en Resources/Localization/<locale>/json.json. Las categorías, la presentación de rutas y los errores de enlace están traducidos; los detalles del backend y de los convertidores de usuario permanecen en su forma original.

FScriptError.MessageId/MessageArgs pueden renderizarse mediante el servicio de diagnóstico del host. Los errores JSON ordinarios toman dos argumentos: el detalle sin procesar y el JSON Pointer de instancia (vacío en la raíz). json.mapping.declaration toma un argumento de detalle. Los catálogos o idiomas ausentes recurren al inglés de referencia sin cambiar la categoría ni la ruta. Un fallo al asignar metadatos de visualización conserva el error original.

`VS::Json::error` sin excepciones expone `message_id`, `message` e `instance_pointer` con las mismas reglas de argumentos. El SDK independiente de C++ no enlaza Core ni posee estado global de idioma. Monta el directorio instalado `share/VeroScriptJson/Resources/Localization` en el resolvedor de recursos del host; conserva `json.json` al combinarlo con los catálogos de otros módulos.

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](../../de-DE/Reference/diagnostics.md) · [es-ES](diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](../../it-IT/Reference/diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](../../pt-BR/Reference/diagnostics.md) · [ru-RU](../../ru-RU/Reference/diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
