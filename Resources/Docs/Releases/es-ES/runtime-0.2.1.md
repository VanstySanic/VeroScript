# Runtime 0.2.1

- En Windows, la CLI reconoce ahora extensiones de archivo admitidas en rutas UTF-8 incluso cuando el nombre de archivo contiene caracteres fuera de la página de códigos del sistema.
- El adaptador de depuración admite el lanzamiento preparado y la conexión remota a programa preparado cuando el anfitrión anuncia la capacidad correspondiente. Un anfitrión compatible puede informar actividad de corrutinas manteniendo abierta la conexión de depuración durante la suspensión. Consulta [depuración de anfitrión preparado](../../../../VeroScriptTooling/Resources/Docs/User/es-ES/debugging.md#prepared-host-debugging).
- El servidor de lenguaje reconoce la sintaxis de corrutinas en los contextos apropiados. Si un renombrado LSP informa de un retorno de carro aislado, convierte los documentos afectados a LF o CRLF y vuelve a intentarlo. Consulta [saltos de línea en renombrado](../../../../VeroScriptTooling/Resources/Docs/User/es-ES/lsp.md#rename-line-endings).

Para actualizar, instala o extrae el [Runtime coincidente](../../../../VeroScriptInstaller/Resources/Docs/User/es-ES/index.md) incluyendo su biblioteca estándar y el directorio `Vm/`. Comprueba el ejecutable seleccionado con `veroscript --version`. Recompila el bytecode y las aplicaciones anteriores antes de desplegar. Incluso un `.vsapp` basado en código fuente declara la versión exacta de Core en su manifiesto de aplicación. Consulta [contenedores de aplicación](../../../../VeroScriptApplication/Resources/Docs/User/es-ES/index.md) y la [referencia de la CLI](../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md).

---

[Notas de la versión](index.md) · [Guía de lanzamiento de Core 0.2.1](core-0.2.1.md)

<!-- locale-navigation -->

[English](../en-US/runtime-0.2.1.md) · [Deutsch](../de-DE/runtime-0.2.1.md) · **Español** · [Français](../fr-FR/runtime-0.2.1.md) · [Italiano](../it-IT/runtime-0.2.1.md) · [日本語](../ja-JP/runtime-0.2.1.md) · [한국어](../ko-KR/runtime-0.2.1.md) · [Português](../pt-BR/runtime-0.2.1.md) · [Русский](../ru-RU/runtime-0.2.1.md) · [简体中文](../zh-CN/runtime-0.2.1.md) · [繁體中文](../zh-TW/runtime-0.2.1.md)
