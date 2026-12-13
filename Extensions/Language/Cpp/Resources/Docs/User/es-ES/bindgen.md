# BindGen de C++

`VeroScriptCppBindGen` convierte el subconjunto admitido de declaraciones de C++ en un
catálogo de bindings de VeroScript. El catálogo contiene metadatos para el compilador y las herramientas. No es
una implementación en tiempo de ejecución, y los stubs de callbacks generados son stubs seguros de catálogo
en lugar de thunks de invocación nativos; el adaptador del host debe seguir registrando
las funciones C++ reales.

## Entradas y salidas

El generador proporciona `GenerateBindings` para un AST y
`GenerateBindingsFromSource`, `GenerateBindingsFromFile` y
`GenerateBindingsFromFiles` para entradas de código fuente. `GenerateBindingProject` combina
varios archivos y devuelve:

- un único `CatalogJson` autoritativo;
- `ApiReferences` opcionales por entrada para documentación humana;
- un `ManifestJson` determinista;
- diagnósticos y un resultado `Succeeded()`.

`FBindGenOptions::bEmitApiReference` controla la referencia de API opcional.
El catálogo, las referencias y el manifiesto se confirman como una única transacción. Los nombres base de entrada
que colisionan reciben hashes de ruta deterministas, de modo que la salida no depende
del orden de exploración.

`FBindGenProjectLayout` nombra el catálogo combinado, el directorio de referencias de API
y el manifiesto del proyecto. Mantén el catálogo combinado como fuente autoritativa para el compilador
y el IDE; las referencias por entrada son vistas de documentación y no sustituyen
al conjunto combinado de declaraciones.

El manifiesto del proyecto utiliza estos campos estables:

```json
{
	"version": 1,
	"kind": "veroscript.cpp-binding-project",
	"catalogRole": "merged",
	"catalog": "bindings.json",
	"inputs": ["Include/Types.hpp"],
	"apiReferences": [
		{
			"input": "Include/Types.hpp",
			"path": "api/Types.vs.txt"
		}
	]
}
```

El catálogo combinado se emite una sola vez. Las referencias de API son vistas opcionales legibles
por humanos; sus entradas `input` y `path` describen la relación generada.

## Uso desde línea de comandos

```powershell
VeroScriptCppBindGen Resources/Examples/BindingInput.hpp Resources/Examples/BindingExtras.hpp `
  --catalog build/BindingInput.bindings.json `
  --api-reference build/BindingInput.vs.txt
```

Para un catálogo a nivel de proyecto y un archivo de referencia por entrada:

```powershell
VeroScriptCppBindGen Include/Types.hpp Include/Api.hpp `
  --catalog build/bindings.json `
  --api-reference-dir build/api `
  --manifest build/bindings.manifest.json
```

El catálogo combinado es la entrada autoritativa del compilador. Los archivos de referencia de API
están destinados a personas y documentación; no los compiles como implementación.

Las opciones de la CLI son `--catalog <output.json>` (obligatoria), `--api-reference
<output.vs.txt>` para una única referencia, `--api-reference-dir <directory>` para una
referencia por entrada, `--manifest <output.json>` para el manifiesto del proyecto,
`--version` y `--help`. `--api-reference` y `--api-reference-dir` son
mutuamente excluyentes.

## Declaraciones preservadas y rechazadas

BindGen preserva nombres cualificados, la identidad de las enumeraciones y sus tipos subyacentes, tipos de
miembros, constructores, operadores, métodos `const`, parámetros `ref`/`const ref`,
alias de tipo ordinarios y plantillas de alias con parámetros de tipo. Los valores por defecto en alias se
rechazan porque no son representables en el esquema del catálogo. Acepta
expresiones de enumeración enteras y de carácter único portables que usen agrupación, enumeradores
previos, operadores unarios, aritmética, desplazamientos, operaciones a nivel de bits, booleanas, lógicas,
relacionales y de igualdad, con validación de rango comprobada.

Los atributos de C++ en tipos, enumeraciones, enumeradores, campos, funciones y parámetros
se escriben como anotaciones estructuradas. Se aceptan atributos sin ámbito y los espacios de nombres
reservados `veroscript::`/`vero::`; los espacios de nombres de otros proveedores
deben mapearse o se rechazan. Los atributos sin valor permanecen como argumentos de indicador y
los valores de atributo con nombre se conservan intactos en el catálogo.

Rechaza punteros sin procesar, retornos por referencia, herencia de host a host, miembros
eliminados (`deleted`), campos estáticos mutables, sobrecargas de métodos con nombre, funciones libres
sobrecargadas, argumentos por defecto, variables globales libres, campos de referencia,
funciones libres con enlazado interno y valores de enumeración fuera del rango subyacente
declarado. El catálogo contiene únicamente metadatos; el adaptador del host debe seguir
registrando las implementaciones nativas reales.

Consulta [Bindings de host](bindings.md) para ver la referencia completa de campos del catálogo y
el límite de registro en tiempo de ejecución.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/bindgen.md) · [de-DE](../de-DE/bindgen.md) · [es-ES](bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](../it-IT/bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](../pt-BR/bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
