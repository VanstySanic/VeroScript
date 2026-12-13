# C# BindGen

`VeroScriptCSharpBindGen` consume el modelo semántico del frontend de C# y emite metadatos de Binding Catalog v1. Las salidas opcionales son registro en vivo sin reflexión para `VeroScriptCSharp`, una referencia de API y un puente AOT para programas C# generados.

## Elección de las salidas

La CLI requiere `--catalog`. `--registration`, `--aot-bridge`, `--api-reference` y `--api-reference-dir` seleccionan salidas adicionales; omite las opciones de registro y puente para generar únicamente metadatos. Un catálogo describe el contrato de enlaces y no instala callbacks ejecutables. Compila el registro en vivo con `VeroScript.CSharp`. Compila el puente AOT con las declaraciones administradas originales y el programa C# generado; esa ruta usa llamadas directas sin reflexión ni `VeroScriptInterop`.

La biblioteca tiene valores predeterminados distintos: `CSharpBindGenOptions.EmitRegistrationSource` y `EmitApiReference` son `true`, mientras que `EmitAotBridgeSource` es `false`. Para generar metadatos sin ninguno de los dos adaptadores ejecutables, establece explícitamente tanto `EmitRegistrationSource=false` como `EmitAotBridgeSource=false`. Una limitación de un adaptador opcional no hace automáticamente que los metadatos correspondientes del catálogo dejen de ser compatibles.

## Reglas de entrada compartidas

Las clases públicas, estructuras, enumeraciones y miembros públicos se consideran de forma predeterminada. `--require-attribute` selecciona tipos marcados con `[VeroScriptBinding]`; `[VeroScriptIgnore]` excluye declaraciones. Se rechazan los tipos o miembros genéricos del host, `async`, punteros, tipos anulables o delegados, parámetros opcionales o `params`, operadores, devoluciones por referencia, campos por referencia, indexadores, miembros `required` y sobrecargas no representables. Los constructores de clases abstractas se omiten. Más abajo se describen restricciones adicionales específicas de cada salida.

### Claves de contenedores

Las claves de mapas y mapas ordenados, y los elementos de conjuntos, pueden ser `sbyte`, `int`, `uint`, `long`, `ulong`, `string` o una enumeración declarada. `sbyte` se asigna al `char` con signo de 8 bits de VeroScript; otras formas de clave fallan antes de que un Binding Catalog llegue al importador de tiempo de ejecución.

## Límites del registro en vivo

Los contenedores generados en vivo son arreglos/listas de un solo nivel, mapas, conjuntos, colas o pilas con elementos escalares, cadenas o enumeraciones declaradas. Las claves de mapas y elementos de conjuntos también deben cumplir las reglas de claves anteriores. Este generador no admite contenedores anidados ni elementos de objeto del host. Los multimapas, multiconjuntos, colas de prioridad y colas dobles requieren la API de valores del SDK o un contenedor explícito del host.

El registro en vivo rechaza los campos, propiedades y métodos de contenedores estáticos con `VSCB3004`. También rechaza las estructuras que exponen campos de instancia públicos, propiedades o métodos que no sean constructores con `VSCB3001`, incluidos los miembros de instancia de solo lectura. Estas son restricciones del generador en vivo: la generación de solo metadatos y el puente AOT tienen sus propias comprobaciones. El puente AOT rechaza los métodos de instancia públicos de estructuras, los campos de instancia escribibles y los establecedores públicos ordinarios con `VSCB3006`, porque no puede preservar la escritura de vuelta en un receptor encapsulado (boxed); consulta [C# AOT](aot.md).

## Comando de un solo archivo

```powershell
veroscript-csharp-bindgen HostApi.cs `
  --catalog generated/bindings.json `
  --registration generated/Bindings.g.cs `
  --aot-bridge generated/Bindings.Aot.g.cs `
  --api-reference generated/Bindings.vs.txt
```

## Comando de proyecto y salidas

```powershell
veroscript-csharp-bindgen Models/A.cs Models/B.cs `
  --catalog generated/bindings.json `
  --registration generated/Bindings.g.cs `
  --aot-bridge generated/Bindings.Aot.g.cs `
  --api-reference-dir generated/api `
  --manifest generated/bindings.manifest.json
```

El modo proyecto fusiona declaraciones parciales, asigna referencias estables a las entradas y prepara todas las salidas seleccionadas antes de reemplazarlas. Un error de generación deja intactas las salidas existentes; un fallo de escritura activa una restauración de mejor esfuerzo. `--reference` es repetible. `--language-version` selecciona la versión de sintaxis de C# y por defecto es `latest`. `--api-reference` y `--api-reference-dir` son mutuamente excluyentes. Para combinar archivos de referencia de API con `--manifest`, usa `--api-reference-dir`; `--manifest` por sí solo no requiere salida de referencia de API.

## Límites de ejecución

Los callbacks en vivo pueden ejecutarse de forma concurrente en trabajadores de la VM; sincroniza el estado compartido del host. El puente AOT llama directamente a las declaraciones administradas. Mantén juntos el catálogo, el puente, las declaraciones originales y el programa generado de la misma generación.

## Límites de contenedores generados

Los metadatos de Binding Catalog pueden describir mapas ordenados. El registro en vivo rechaza `SortedDictionary<TKey, TValue>` con `VSCB3002`, y el puente AOT generado lo rechaza con `VSCB3003`; usa un contenedor explícito del host para la integración ejecutable. El marshaling de contenedores en vivo crea instantáneas administradas: solo los parámetros `ref`/`out` se escriben de vuelta tras un callback exitoso. Las mutaciones de contenedores por valor no actualizan el contenedor del script. Los puentes AOT pasan directamente los contenedores administrados admitidos y preservan su identidad de objeto.

## Rutas de salida enlazadas

En Windows, los alias de ruta `\\?\`, `\\.\` y GUID de volumen se comparan por su ubicación final en el sistema de archivos. Estos alias no pueden eludir las mismas comprobaciones; las rutas de salida distintas siguen siendo compatibles.

Las CLI de BindGen y del transpilador resuelven los enlaces existentes de directorios y archivos antes de preparar la salida. Las rutas a través de enlaces simbólicos o junctions de Windows no pueden sobrescribir una fuente de entrada ni nombrar dos veces la misma salida. Las salidas distintas dentro de directorios enlazados siguen siendo compatibles.

Las clases abstractas del host conservan los métodos admitidos y las instancias devueltas por fábricas; sus constructores se omiten del catálogo, del registro en vivo y del puente AOT. Los tipos anidados que dependen de un tipo externo genérico se rechazan con `VSCB1001`, incluidas las exportaciones seleccionadas por atributo.

Los parámetros AOT `ref`, `out`, `in` y `ref readonly` preservan el almacenamiento compartido para escalares directamente compatibles y contenedores admitidos. Los parámetros por referencia que requieren conversión de representación de cadenas, caracteres, enumeraciones u objetos del host fallan con `VSCB3007`; genera el catálogo con `EmitRegistrationSource=false` y `EmitAotBridgeSource=false` para suministrar un puente parcial explícito.

## Colisiones de nombres de salida

Los nombres de referencia de API de BindGen se comparan sin distinción entre mayúsculas y minúsculas en todos los hosts. Las entradas con el mismo nombre base reciben hashes de ruta estables; cualquier colisión restante recibe un sufijo numérico. La asignación sigue el orden de las rutas de entrada, por lo que reordenar la lista de entradas no cambia estos nombres. Usa los registros de referencia de API devueltos o el manifiesto para localizar los archivos `.api.vs.txt` generados.

<a id="binding-marker-attributes"></a>

Los atributos marcadores pertenecen a las declaraciones de entrada; el SDK no inyecta sus definiciones. Las opciones de la biblioteca tienen como valores predeterminados `BindingAttributeName="VeroScriptBindingAttribute"` e `IgnoreAttributeName="VeroScriptIgnoreAttribute"`, y pueden seleccionar nombres equivalentes. El registro en vivo generado usa de forma predeterminada `VeroScript.GeneratedBindings.VeroScriptCSharpBindings`; `RegistrationNamespace` y `RegistrationClassName` lo personalizan. Estos nombres no habilitan el registro cuando esa salida está deshabilitada.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/bindgen.md) · [de-DE](../de-DE/bindgen.md) · [es-ES](bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](../it-IT/bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](../pt-BR/bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
