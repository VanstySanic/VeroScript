# Network: Propiedad del código fuente

Network mantiene los contextos opacos, las operaciones, las cuotas y los contratos compartidos de flujos y archivos; Http y WebSocket mantienen las fachadas y enlaces de protocolo. Boost mantiene Asio/Beast, la integración con OpenSSL y BoostRuntime; Curl mantiene el cliente HTTP y el código fuente de curl. Conserva la identidad de servicio/foundation, las anclas de ciclo de vida de la imagen creadora y los bloques de control de fachada devueltos al descargar módulos.

El gestor de paquetes publica los proveedores registrados y la configuración de servicios del proyecto en el entorno del módulo. Network, HTTP, WebSocket y P2P resuelven los backends desde el entorno activo en tiempo de ejecución. Los hosts manuales pueden publicar sus proveedores del mismo modo o suministrar una anulación mediante `FBackendCatalog::Binding()`. Para una anulación, registra todos los proveedores y después llama a `Update`. El enlace está disponible únicamente para consumidores. Recompila las imágenes participantes tras cambios en el contrato, foundation o la identidad de Core correspondiente.

`Public` · `Internal` (ganchos de proveedor versionados) · `Private` · `Resources/Docs` · `Resources/Examples` · `Resources/Localization` · `Resources/Tests` · `Resources/Tools/CMake`

`VeroScriptNetwork/Internal` → `VeroScript::NetworkProvider` (ganchos opacos de contexto/operación, cuotas, flujos y actualización).

`Modules/Network/Backend/VeroScriptBoost/Private/Runtime` → `VeroScriptBoostRuntime`; `Modules/Network/Backend/VeroScriptCurl/Private` → cliente HTTP. `VeroScriptNetwork/Resources/Tools/CMake` mantiene los auxiliares compartidos de compilación de módulos frontales y proveedores. Network, Http y WebSocket mantienen cada uno su propia plantilla de configuración de paquete bajo su respectivo `Resources/Tools/CMake`; las raíces de categoría solo coordinan objetivos CMake.

El SDK instala las cabeceras Public y los ganchos opacos explícitamente versionados bajo include/VeroScript*/Backend. Las estructuras concretas de operación y contexto permanecen privadas. Nunca incluyas el directorio Private de otro módulo. Recompila los proveedores y enlaces frente al Core correspondiente antes de publicar; la validación sigue los resultados reales de cada plataforma.

## Compilación y registro de módulos nativos

La compilación raíz deja desactivados por defecto los módulos frontales Network/Http/WebSocket mediante `VEROSCRIPT_BUILD_NETWORK`, `VEROSCRIPT_BUILD_HTTP` y `VEROSCRIPT_BUILD_WEBSOCKET`. Boost se activa por defecto cuando se selecciona una opción de red; Curl sigue la selección de HTTP. Selecciona los proveedores con `VEROSCRIPT_BUILD_BOOST` y `VEROSCRIPT_BUILD_CURL`. La compilación independiente de `Modules/Network` tiene valores predeterminados distintos: Boost, HTTP y WebSocket están habilitados. `VEROSCRIPT_NETWORK_BUILD_BINDINGS` se activa por defecto solo cuando ya existe el objetivo Core; en caso contrario habilítalo explícitamente con un SDK de Core instalado que coincida exactamente. Curl mantiene `VEROSCRIPT_CURL_USE_SYSTEM_LIBRARY` (OFF por defecto), requiere curl 8.13 o superior en ese modo y compila su biblioteca estática empaquetada con PIC. La configuración empaquetada de Linux necesita los archivos de desarrollo de OpenSSL.

Registra Network antes que los módulos de protocolo y declara las dependencias visibles. Los hosts estáticos usan `QueryModule` / `GetImplementationIdentity` de cada módulo; los cargadores dinámicos usan `veroscript_extension_query`. `ContentIdentity` estático identifica la implementación. No enlaces un segundo Core en un proveedor. BoostRuntime y la base foundation del módulo frontal deben coincidir con las imágenes participantes; los símbolos privados del backend y las opciones de compilación quedan fuera del SDK frontal.

<a id="network-execution-assembly"></a>

Core expone el contrato de ejecución; la VM oficial de bytecode es un backend separado. Los hosts que seleccionan ejecución en bytecode deben suministrar una fábrica compatible mediante `LoadVmBackend` / `SetVmBackendFactory`, incluido `FCompileOptions::ScriptCompileExtensions.VmBackendFactory` cuando la compilación ejecuta extensiones de script. Las pruebas independientes de enlaces requieren `-DVEROSCRIPT_TEST_VM_LIBRARY=<biblioteca VM absoluta>`; un SDK completo de Core incluye la biblioteca de plataforma bajo `bin/Vm`. `BUILD_TESTING=OFF` compila los enlaces sin ejecutar pruebas; las compilaciones solo de datos no requieren VM.

Verifica por separado los SDK frontales sin backend, las capacidades habilitadas/deshabilitadas, los servicios ausentes o incompatibles, la selección explícita, las concesiones (*leases*) dinámicas/estáticas, los resultados retenidos, los SDK reubicados y los fijados de dependencias de paquetes. Ejecuta las puertas nativas de protocolo/dispositivo/plataforma cuando la ejecución esté autorizada; las comprobaciones estáticas de documentación no establecen aceptación en tiempo de ejecución.

<a id="cross-image-results"></a>

Los resultados de operación se extraen en la imagen productora mediante `CreateTypedResult`/`OwnResult`, que retiene `FOwnedResult`, su contexto y la propiedad de la carga útil. `FOperation::Result<T>()` comprueba la coincidencia del nombre de tipo, tamaño y alineación del productor; no depende de la identidad de dirección RTTI de `std::any_cast` entre imágenes. Esto sigue requiriendo compilaciones compatibles de ABI C++ y foundation, y no constituye una ABI C portable. Recompila todos los consumidores y proveedores tras cambios en cabeceras o almacenamiento de resultados. Conserva la extracción de callbacks por intercambio (*swap*) para que una transición terminal libere cada callback una sola vez.

La salida atómica POSIX sin reemplazo prefiere `renameat2(RENAME_NOREPLACE)` cuando está disponible y recurre a enlace duro solo en casos de llamada al sistema o sistema de archivos no compatibles; conserva el fallo explícito y la limpieza de temporales.

<a id="provider-facade-ownership"></a>

El envoltorio de fachada del proveedor recibe el contexto opaco propietario y conserva su ancla de ciclo de vida de la imagen creadora. El módulo frontal HTTP suministra la fábrica tipada de intercambios para que `shared_from_this()` y la propiedad de actualización HTTP usen el mismo bloque de control. Un bloque de control asignado por el proveedor que solo almacena un miembro de contexto es insuficiente para una descarga segura. Los objetos devueltos y resultados retenidos deben usar las fábricas y auxiliares de propiedad compartidos. El catálogo de backends almacena en caché las fábricas con referencias débiles para que la propiedad del entorno no forme un ciclo de referencias; no retengas ese catálogo en los registros de proveedores.

## Preparación de localización

El auxiliar de código fuente `Resources/Tools/CMake/VeroScriptLocalization.cmake` selecciona `network`, `http`, `websocket`, `network-all` y el perfil independiente `json`. Los perfiles HTTP y WebSocket incluyen Network; `network-all` combina Network, HTTP y WebSocket. El SDK y el paquete de P2P incluyen sus propios recursos de localización. Estas son entradas de compilación y despliegue, no una API de SDK en tiempo de ejecución. La preparación (*staging*) reemplaza el perfil de destino y elimina entradas obsoletas; selecciona el conjunto completo de raíces de recursos antes de preparar en lugar de superponer perfiles sucesivamente. El montaje de recursos del consumidor está documentado en la referencia de diagnósticos del usuario.

[P2P](../../../../../VeroScriptP2P/Resources/Docs/Developer/es-ES/index.md) · [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/es-ES/index.md)

<!-- docs-navigation -->

---

[Usuario](../../User/es-ES/index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
