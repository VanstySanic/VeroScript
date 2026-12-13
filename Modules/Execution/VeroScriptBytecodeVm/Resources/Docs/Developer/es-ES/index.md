# Mantenimiento de la VM de bytecode

Core es propietario de las operaciones del lenguaje, los valores, los marcos lógicos, la gobernanza, la limpieza y los contratos de despacho. Este módulo es propietario del intérprete completo en `Private/VeroScriptBytecodeVmExecution.cpp`, la ejecución de miembros y el diagnóstico. La biblioteca estática y el módulo dinámico enlazan el contrato solo de encabezados `VeroScriptExecutionContract`, no un segundo binario de Core. `BytecodeVm::CreateFactory` recibe servicios del Core propietario real.

`FVmInvocation` recibe marcos de Core ya preparados. Preserva su generación de dominio/contexto/programa, el token de llamada y el límite de marco; no prepares argumentos ni entres al marco dos veces. Establece `bEntered` antes de la primera operación semántica. `NotEntered` es válido únicamente mientras no haya entrado ninguna ejecución. Las continuaciones, la instrumentación, la gobernanza y el comportamiento de limpieza incompleta/reinicio siguen siendo contratos de Core.

Cada contexto activo tiene una instancia; la reentrada síncrona usa su instancia activa. El backend oficial admite la revinculación en estado inactivo dentro del mismo dominio/hilo. Desvincula los programas obsoletos antes de la sustitución y retiene la fábrica/módulo mientras existan instancias. La fábrica asignadora destruye sus instancias; el descriptor de consulta proporciona la destrucción de la fábrica en el módulo asignador.

El punto de entrada dinámico es `veroscript_vm_query`. Valida el `CoreVersion` del producto, el tamaño del descriptor, `BuildVmModuleAbi()`, el ID/versión y las capacidades antes de usar la fábrica. La codificación del producto es major:8/minor:8/patch:16; es distinta de la codificación de versión de la ABI de C. La identidad de implementación generada realiza un seguimiento de las fuentes del módulo. La coincidencia de encabezados públicos/compilador/STL/CRT/plataforma/disposición es obligatoria incluso cuando coinciden las cadenas de versión del producto.

`VS_VEROSCRIPT_VM_VERSION` es el parámetro de caché de CMake numérico `major.minor.patch` para el producto VM independiente; su valor predeterminado es `0.7.1`. Proporciona el `VEROSCRIPT_VM_VERSION` generado, los descriptores de versión de fábrica/módulo y la versión instalada del paquete CMake. Los empaquetadores completos pasan la versión registrada de negocio `Vm` y rechazan una caché obsoleta o un artefacto que no coincida. Mantén esta versión del producto separada de `CoreVersion`, la ABI de servicio y las huellas de implementación/encabezados; cambiar la versión no hace utilizables los binarios incompatibles.

El proyecto CMake independiente consume un `VeroScriptExecutionContract` instalado; la integración raíz también proporciona el Core real para las pruebas. `VeroScriptVmBackendStaticTests` y la suite opcional `VeroScriptVmBackendDynamicTests` ejercitan ambas formas. `Resources/Tests/Contract.cpp` y `Package.py` cubren el consumo de contratos y paquetes. Los cambios requieren comprobar capacidades, respaldo antes de la entrada, reentrada, gobernanza, limpieza/reinicio, tiempos de vida de propietarios y consumidores instalados. iOS y Web compilan un ensamblado estático; los resultados en escritorio no establecen validación de dispositivo ni plataforma.

[Core](../../../../../../../VeroScript/Resources/Docs/Developer/es-ES/vm-backends.md)

<!-- docs-navigation -->

---

[Desarrollador](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
