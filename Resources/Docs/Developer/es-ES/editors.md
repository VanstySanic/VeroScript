# Mantenimiento de integraciones de editores

Esta guía establece el límite común entre los clientes de editor y los anfitriones nativos de ejecución y protocolo. La implementación específica de cada cliente y los formatos de recursos permanecen en las guías de cada módulo a continuación.

Mantén a los clientes de editor responsables de la configuración, el transporte y la presentación en el IDE; la semántica del compilador y los contratos LSP y DAP pertenecen a Tooling/Core nativo. Los catálogos nativos de enlaces son metadatos, nunca enlaces ejecutables. Las pruebas de dominio usan datos de protocolo simulados; superarlas no valida los puntos seguros reales de la VM ni un anfitrión de aplicación/UE. Instala el puente `Session` antes de la ejecución; el anfitrión serializa su único contexto de depuración activo y controla la cancelación. `jitCapability` de Core es un contrato de servicio; la ejecución normal (`Run`) puede pasar una ruta de módulo compatible explícita o heredar la selección del entorno de módulos de la CLI (sin establecer usa `auto` por defecto). LSP, Check y la depuración local en VM no cargan JIT.

Mantén juntas todas las culturas registradas de interfaz y documentación; conserva las opciones de comandos, los ID de mensaje y los valores de protocolo. Valida los marcadores de posición con el formateador real del cliente. Las guías `User` cubren el uso; las guías `Developer` cubren arquitectura del cliente, compilación y publicación. Verifica la compatibilidad declarada de SDK, Runtime y plataforma frente a las versiones seleccionadas y la evidencia real de aceptación.

## Implementación específica por cliente

- [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/Developer/es-ES/index.md)
- [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/Developer/es-ES/index.md)
- [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/Developer/es-ES/index.md)
- [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/Developer/es-ES/index.md)

<a id="vscode-localization"></a>

## Localización en VS Code

Mantén `manifest.json` y `messages.json` en `Resources/Localization/<tag>/` de cada extensión, usando la etiqueta de idioma del proyecto. El catálogo de manifiesto traduce comandos y ajustes registrados. El catálogo de mensajes proporciona las cadenas mostradas en tiempo de ejecución.

La compilación comprueba la [lista de idiomas de visualización de VS Code](../../../Tools/Packaging/VSCodeDisplayLocales.json), primero por la etiqueta completa en minúsculas y luego por el idioma principal. Genera `package.nls*.json` y `dist/l10n/bundle.l10n*.json`. Por ejemplo, `fr-FR` se asigna a `fr`, `zh-CN` se asigna a `zh-cn` y `en-US` produce los archivos sin sufijo. Un idioma anfitrión faltante o dos etiquetas asignadas al mismo idioma anfitrión detienen la compilación. Los archivos VSIX incluyen las traducciones generadas. La verificación del archivo comprueba los catálogos predeterminados en inglés, los conjuntos de idiomas coincidentes, las claves de mensaje y los marcadores de posición. Con el repositorio disponible, también comprueba los idiomas registrados y compara los bytes del catálogo con sus fuentes.

## Contratos nativos compartidos

- [Tooling / LSP / DAP](../../../../VeroScriptTooling/Resources/Docs/Developer/es-ES/workspace-and-debug.md)
- [C++ Session / DAP](../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/session-debugging.md)

<a id="acceptance-evidence"></a>

En cada ejecución de aceptación, registra sistema operativo/arquitectura, versiones de editor y Runtime, identidad completa del código fuente, hashes de paquetes, resultados reales y casos omitidos. La ejecución nativa necesita su propia aceptación de Runtime correspondiente. Los resultados históricos solo se aplican a los artefactos y al entorno registrados.

<a id="editor-icon-inputs"></a>

## Entradas compartidas de iconos

El contorno mantenido y sus familias de salida se definen en `Resources/Tools/Assets/generate-icons.cjs`. El icono de producto usa `#60A5FA`, las marcas de archivo usan `#5D75AE` y los glifos de editor conservan los colores de su tema y su alineación nativa. La regeneración completa actualiza los recursos SVG, PNG, ICO e ICNS de producto/archivo y los SVG de editor. `--brand-only` actualiza la familia de producto. Sigue el [procedimiento de regeneración de recursos](../../../Assets/icons/README.md#regeneration) para Node.js, `sharp` y `--sharp-module`. El empaquetado de Runtime consume los archivos mantenidos.

Los PNG de visualización de VS Code se actualizan desde el PNG de producto en cada compilación de extensión. Los SVG con la «V» de JetBrains proceden del generador compartido, y Gradle coloca los iconos de lista de complementos en `META-INF` conservando el resto de recursos de iconos en `Icons`. Mantén estables las rutas de recursos, sufijos de tema y referencias de manifiesto en todos los idiomas de interfaz. Los textos específicos del cliente y los detalles de empaquetado pertenecen a las guías de cada módulo.

VS Code empaqueta el README de la raíz del módulo como página de detalles de la extensión, mientras que JetBrains usa los campos de descripción y proveedor del descriptor del complemento. Mantén concisa la presentación del producto y enlaza al selector de documentación localizada. Los manuales públicos y procedimientos de mantenimiento conservan sus originales y roles de publicación existentes.

<!-- docs-navigation -->

---

[Mantenimiento de la documentación](index.md)

[en-US](../en-US/editors.md) · [de-DE](../de-DE/editors.md) · [es-ES](editors.md) · [fr-FR](../fr-FR/editors.md) · [it-IT](../it-IT/editors.md) · [ja-JP](../ja-JP/editors.md) · [ko-KR](../ko-KR/editors.md) · [pt-BR](../pt-BR/editors.md) · [ru-RU](../ru-RU/editors.md) · [zh-CN](../zh-CN/editors.md) · [zh-TW](../zh-TW/editors.md)
