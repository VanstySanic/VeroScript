# Arquitectura del grupo C++

## Dirección de dependencias

El grupo C++ es una capa de adaptadores y herramientas sobre `VeroScript/`.
`VeroScriptCpp` proporciona operaciones de integración y sesión. `VeroScriptCppAot`
depende directamente del núcleo. `VeroScriptCppFrontend` posee el modelo compartido de
declaraciones C++17; `VeroScriptCppBindGen` y `VeroScriptCppTranspiler` consumen
ese modelo de forma independiente. Ningún consumidor tiene permitido modificar el AST
del frontend para facilitar su propia política de descenso.

El núcleo no incluye cabeceras de herramientas de C++. `VeroScriptInterop` es una ABI C
estable separada y no es una dependencia de implementación del frontend de C++,
BindGen ni Transpiler. La capa de integración de C++ puede utilizar las interfaces públicas
de ejecución y bindings del núcleo.

## Límite de depuración nativa

`VeroScriptSessionDebug.h` define el puente de Session en C++ consumido por un host o un
dominio en vivo de Tooling. Session posee el registro del puente y acota la propiedad del
depurador compartido alrededor de sus VMs de ejecución reales. El reemplazo/reversión de código y el desmontaje
notifican al puente; las VMs de desmontaje deliberadamente no heredan su depurador.
El límite exporta datos prestados de programa/bindings/código fuente y contexto de ejecución.
El host copia metadatos sincronizados y atiende los comandos de depuración encolados en el
hilo de ejecución en un punto seguro detenido. No existe dependencia de Cpp hacia Tooling.
Tooling posee el registro de dominios, el adaptador DAP y el ciclo de vida del transporte; UE posee
el editor/PIE, la integración de tiempo de vida de objetos y la política de pausa del hilo de juego.

`VeroScriptCppSessionDebugTests` verifica la mutación de argumentos en vivo, llamadas a objetos,
callbacks retenidos, selección de intérprete, reversión de recarga, limpieza de excepciones,
eliminación/sustitución del puente y planificación de comandos desde el hilo de protocolo. Este límite
público cambia el diseño C++ de Session: recompila los hosts nativos con el SDK.
`VeroScriptCppJitContractTests` utiliza una implementación de fábrica pública independiente
para verificar la selección explícita de backend mediante configuración y entradas de flujo,
y las transiciones desde código precalentado hacia depuración real en VM y de vuelta tras la desconexión.
No depende de una implementación JIT concreta.
El consumidor del SDK instalado ejercita la conexión del depurador, la mutación de variables locales en vivo
y la ejecución posterior tras la desconexión usando las cabeceras y bibliotecas exportadas.
Las pruebas de ejemplo TCP utilizan un proceso hijo aislado con E/S y cierre acotados;
no desvinculan un hilo de servidor que tome prestado estado local de Session.

## Disposición del código fuente

Cada módulo nativo expone cabeceras admitidas desde `Public/` y mantiene las
implementaciones y pruebas bajo `Private/`. CMake descubre recursivamente
las fuentes privadas, excluye las fuentes de pruebas específicas del objetivo de biblioteca y
crea ejecutables de prueba por separado. Una cabecera pública debe compilar en las pruebas
de cabeceras públicas sin depender de una ruta de inclusión privada.

## Modelo de salida compartido

El frontend informa de diagnósticos con un código, mensaje, ubicación de código fuente y
datos de tokens/declaraciones. BindGen y Transpiler preservan esos diagnósticos en
sus objetos de resultado. Las operaciones de proyecto recopilan todas las entradas antes de producir
catálogos, referencias, mapas de código fuente o manifiestos. Los ayudantes de salida rechazan rutas
que apunten al mismo archivo y sustituyen archivos solo después de que la operación completa
tenga éxito.

## Reglas de cambio

Los cambios en una estructura pública, enumeración, ubicación de código fuente, formato de archivo generado, objetivo CMake
o regla del subconjunto admitido requieren actualizaciones en las pruebas específicas correspondientes
y en la página temática pertinente. Un README puede explicar un comando, pero la
cabecera pública y las pruebas son la referencia autoritativa del comportamiento.

<!-- docs-navigation -->

---

[Documentación de desarrollo](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/architecture.md) · [de-DE](../de-DE/architecture.md) · [es-ES](architecture.md) · [fr-FR](../fr-FR/architecture.md) · [it-IT](../it-IT/architecture.md) · [ja-JP](../ja-JP/architecture.md) · [ko-KR](../ko-KR/architecture.md) · [pt-BR](../pt-BR/architecture.md) · [ru-RU](../ru-RU/architecture.md) · [zh-CN](../zh-CN/architecture.md) · [zh-TW](../zh-TW/architecture.md)
