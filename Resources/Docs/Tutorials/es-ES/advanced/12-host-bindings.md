# 12: Enlaces del anfitrión e integración de scripts

Uno de los principales casos de uso de VeroScript es integrarlo en un anfitrión C++. El anfitrión crea un motor o sesión y registra funciones y tipos; el script llama a la superficie pública estable. Este tutorial utiliza primero un catálogo de enlaces para concretar esa frontera y luego describe el orden de integración.

## Paso 1: inspeccionar un catálogo de enlaces

Un catálogo de enlaces describe la API del anfitrión en JSON. Copia [bindings.sample.json](../../../../../VeroScript/Resources/Scripts/examples/bindings.sample.json) desde estos recursos de documentación o desde la distribución independiente de Resources a un directorio de trabajo con permisos de escritura como `bindings.sample.json`. Los archivos del SDK no incluyen ejemplos. Ejecuta los siguientes comandos desde ese directorio:

```powershell
veroscript bindings validate bindings.sample.json
veroscript bindings format bindings.sample.json -o formatted-bindings.json
```

Un catálogo incluye campos de nivel superior como `version`, `functions`, `genericTypeTemplates`, `types`, `typeAliases` y `annotations`. Describe una interfaz; no sustituye el código de registro en C++ ni proporciona por sí solo una implementación en tiempo de ejecución.

Trata el catálogo como la lista de interfaces visible para el compilador: una función requiere al menos `name`, `returnType` y `paramTypes`; los objetos del anfitrión y los contenedores también necesitan los metadatos correspondientes de tipo de anfitrión, elemento o clave/valor. Los parámetros por referencia usan `paramFlags` en paralelo a `paramTypes`, y las anotaciones de parámetros usan `paramAnnotations` en paralelo. Estos campos deben coincidir con la firma de registro en C++.

Por ejemplo, la entrada de función `host_add` del catálogo de ejemplo usa dos parámetros `int` y anota el primer parámetro:

```json
{
	"name": "host_add",
	"returnType": "int",
	"paramTypes": [
		"int",
		"int"
	],
	"paramFlags": [
		0,
		0
	],
	"paramAnnotations": [
		[
			{
				"name": "HOST_PARAM",
				"arguments": [
					{
						"name": "DisplayName",
						"value": "Left"
					}
				]
			}
		],
		[]
	]
}
```

No trates los arrays de metadatos del catálogo como implementaciones en tiempo de ejecución; solo describen la interfaz y la superficie de herramientas. Consulta la [Referencia de enlaces del anfitrión](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/bindings.md) para ver cada campo, nombres de tipos admitidos, plantillas genéricas, alias y límites JSON.

## Paso 2: llamar a capacidades del anfitrión desde un script

Una vez que el anfitrión registra una función, un script puede invocarla como una declaración ordinaria. Por ejemplo, suponiendo que el anfitrión registró `HostLog`:

```VeroScript
int main()
{
	HostLog("script started");
	return 0;
}
```

Para un tipo con miembros estáticos, el script utiliza normalmente el nombre del tipo:

```VeroScript
int main()
{
	int value = HostMath::clamp(120, 0, 100);
	print(value);
	return 0;
}
```

Estos nombres solo muestran la forma de llamada; los nombres reales deben proceder del registro y catálogo del anfitrión.

## Paso 3: integrar en orden

En el anfitrión C++, sigue esta secuencia:

Antes de la ejecución, selecciona una VM compatible mediante `FEngineConfig::VmBackendFactory`/`VmBackendPath` o la API de selección de `Session`. Enlazar solo el SDK de C++ no selecciona un intérprete. Los procesadores de compilación en script también necesitan una VM. Sigue la guía de [VeroScriptBytecodeVm](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/es-ES/index.md) para los destinos SDK y la configuración requeridos.

1. Crea un `VeroScriptEngine` o una `VeroScriptSession` de larga duración.
2. Registra funciones nativas, tipos del anfitrión, miembros y operadores.
3. Añade documentación y metadatos de parámetros para las API que deban exponer las herramientas.
4. Exporta o carga el catálogo de enlaces y ejecuta `bindings validate`.
5. Llama primero a `CheckSource`/`CheckFile` y después a `RunSource`/`RunFile` tras superar la comprobación.
6. Conserva los diagnósticos de los fallos de comprobación y ejecución en lugar de devolver solo un booleano.

Los editores, juegos y herramientas anfitrionas con un ciclo de vida largo de scripts suelen usar `VeroScriptSession` para módulos, enlaces, estado de ejecución y recarga en caliente. La ejecución puntual puede usar los puntos de entrada de código fuente y archivo de `VeroScriptEngine`.

### Ejercicio opcional para un anfitrión que recarga aplicaciones

Comienza con una aplicación cargada y un SDK de `Session` que proporcione `ValidatePreparedReload`. En el hilo propietario inactivo, prepara un reemplazo con `PrepareReloadApplication`. En el callback de validación, usa `VisitGlobal` para comprobar un valor conocido y devuelve `false` una vez para probar el rechazo. Comprueba que la aplicación anterior siga activa y que `GetReloadStatus()` informe `RolledBack` si la restauración tiene éxito. Después prepara un reemplazo válido y acéptalo. Comprueba el estado `Prepared` hasta que llames a `CommitReload`. Consulta [validación de recarga preparada](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md#prepared-reload-validation) para los tiempos de vida del visitante y el manejo de errores.

## Paso 4: mantener estable la interfaz

Trata los enlaces como una API versionada. Añadir una función suele ser una extensión compatible; eliminar miembros, cambiar tipos de parámetros, cambiar valores de enumeraciones o alterar semánticas de propiedad puede romper scripts. Antes de publicar una versión del anfitrión, comprueba:

- Que el catálogo de enlaces pase la validación.
- Que los scripts pasen `--check`.
- Que la tabla de registro coincida con el catálogo.
- Que los tiempos de vida de objetos, `struct` e identificadores estén documentados.

Si un miembro estático registrado del anfitrión tiene un parámetro explícito `HostObject`, también puedes probar el límite anulable con `nullptr`. El callback recibe un identificador de objeto del anfitrión vacío, así que compruébalo antes de desreferenciar la carga útil. Un receptor de instancia nulo sigue siendo no válido.

## Ejercicios

1. Diseña un nombre estable, lista de parámetros y tipo de retorno para una función del anfitrión.
2. Añade documentación breve y descripciones de parámetros al enlace.
3. Modifica una entrada del catálogo y ejecuta tanto la validación del catálogo como la comprobación del script.

Consulta [Integración con el anfitrión](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md) y [Enlaces del anfitrión](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/bindings.md) para ver todos los límites.

Siguiente: [Reflexión en tiempo de ejecución](13-reflection.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/advanced/12-host-bindings.md) · [de-DE](../../de-DE/advanced/12-host-bindings.md) · [es-ES](12-host-bindings.md) · [fr-FR](../../fr-FR/advanced/12-host-bindings.md) · [it-IT](../../it-IT/advanced/12-host-bindings.md) · [ja-JP](../../ja-JP/advanced/12-host-bindings.md) · [ko-KR](../../ko-KR/advanced/12-host-bindings.md) · [pt-BR](../../pt-BR/advanced/12-host-bindings.md) · [ru-RU](../../ru-RU/advanced/12-host-bindings.md) · [zh-CN](../../zh-CN/advanced/12-host-bindings.md) · [zh-TW](../../zh-TW/advanced/12-host-bindings.md)
