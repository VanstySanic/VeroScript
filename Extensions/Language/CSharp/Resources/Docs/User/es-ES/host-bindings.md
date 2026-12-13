# Enlaces del host en C#

Registra las declaraciones del host antes de cargar código fuente que las utilice. La API administrada describe las firmas de forma recursiva con `VeroScriptNativeType`; las anotaciones de callbacks o la reflexión de C# no reemplazan una firma explícita de VeroScript.

## Descripciones de tipos nativos

`VeroScriptNativeType` admite `Void`, todos los tipos enteros y flotantes de ancho fijo, `Bool`, `String`, `HostObject`, `Enum`, contenedores y `Function`. Los tipos de contenedor y de función utilizan `TypeArguments`. Los nombres de función en la frontera nativa usan firmas canónicas como `fn(int)->int`, mientras que el código fuente de VeroScript escribe el mismo tipo como `function(int)->int`.

`VeroScriptNativeParameter` combina un tipo con `None`, `Ref` o `ConstRef`. Usa `Ref` únicamente cuando el callback escriba de vuelta en el almacenamiento del script.

La superficie de registro incluye la API compacta `RegisterFunction` y los métodos orientados a metadatos `RegisterHostFunction`, `RegisterAnnotation`, `RegisterHostType`, `RegisterHostMember`, `RegisterHostProtocol`, `RegisterTypeAlias`, `RegisterGenericHostTypeTemplate` e `InstantiateGenericHostType`. Registra las declaraciones antes de cargar código fuente que haga referencia a ellas.

## Funciones y callbacks

```CSharp
session.RegisterFunction(
	"host_double",
	VeroScriptNativeType.Int32,
	[VeroScriptNativeType.Int32],
	(context, result) =>
	{
		result.Set(context.GetArgument(0).GetInt32() * 2);
	});
```

El callback recibe un `VeroScriptCallContext` y un valor de retorno prestado. Usa `GetArgument` para argumentos de solo lectura y `GetMutableArgument` para una referencia mutable declarada. `InvokeFunction` e `InvokeCallable` pueden llamar a destinos de script desde un callback. `ArgumentCount`, `ProgramGeneration` y `GetHostThis` exponen el contexto del callback; escribe el valor de retorno en la vista suministrada y llama a `context.SetError(...)` para un fallo deliberado. Las excepciones administradas se traducen en fallos de callback.

Cuando un script anidado llama a `exit(code)`, `InvokeFunction` e `InvokeCallable` lanzan `VeroScriptExitException` con el `ExitCode` exacto, incluido el cero. La sesión externa informa de la misma salida en su `VeroScriptRunResult`. `exit` conserva las ranuras de argumentos `ref` de la llamada anidada.

Para metadatos más ricos usa `VeroScriptHostFunctionDefinition`, que incluye documentación, nombres y documentación de parámetros, anotaciones, parámetros de tipo e indicadores de objetos genéricos del host.

## Tipos y miembros del host

`VeroScriptHostTypeDefinition` describe tipos del host de enumeración, estructura y clase. `VeroScriptHostMemberDefinition` registra constructores, métodos, métodos estáticos, propiedades, campos, constantes estáticas, miembros de enumeración y operadores. Los miembros pueden describir métodos `const`, receptores mutables, metadatos de parámetros, anotaciones y documentación de retorno.

Los tipos genéricos del host utilizan `VeroScriptGenericHostTypeContext`. Una fábrica recibe los argumentos de tipo concretos y puede agregar miembros o instalar protocolos de clonación, igualdad, hash y subclase. La sesión retiene los callbacks de protocolo. El contexto de fábrica expone `ArgumentCount`, `GetArgument`, `SetType`, `AddMember`, `SetProtocol` y `SetError`; sus argumentos prestados solo son válidos durante el callback de fábrica.

## Interceptación y mutación

Un interceptor de instancia recibe un método resuelto y sus argumentos. Instálalo con `SetInstanceCallInterceptor`. Puede devolver `Unhandled`, proporcionar un resultado de reemplazo, llamar a `Proceed` o devolver `Failed`. Usa `CallMethodBypassingInterceptor` cuando una operación del host deba omitir el interceptor. `VeroScriptInterceptContext` expone `Receiver`, `ArgumentCount`, `GetTarget`, `GetArgument`, `Proceed` y `SetError`; su receptor y argumentos se prestan para el ámbito del callback.

Los controladores de mutación se instalan con `SetMutationHandler` y observan escrituras de campos y adiciones, eliminaciones, asignaciones y vaciados de contenedores. Las vistas de mutación son valores prestados con ámbito de callback. Una notificación no puede revertir una mutación que ya se ha completado.

## Serialización y referencias

`RegisterExternalSerializer` instala callbacks de persistencia externa. `SerializeObject` y `DeserializeObject` intercambian una carga útil arbitraria de bytes con una versión de codificación, mientras que `ApplyClassDefaults` aplica los valores predeterminados registrados después de crear o cargar un objeto. `EnumerateObjectReferences` visita referencias de script y del host; los valores prestados expiran tras cada callback visitante. `RetainCallable` crea un contenedor invocable propietario para una función de script o clausura. Los callbacks de serialización utilizan `TypeName`, `MutationVersion`, `FieldCount`, `GetField` y `SetBytes` en el lado de serialización, y `EncodedVersion`, `GetBytes`, `AddField` y `SetError` en el lado de deserialización.

Estas utilidades sirven para persistencia y gestión de grafos de objetos. No convierten en confiables los bytes de paquetes ni las bibliotecas del host; valida por separado la identidad esperada del paquete y la procedencia de la biblioteca nativa.

## Política de nombres de anotaciones

`RegisterAnnotation` utiliza `VeroScriptAnnotationDefinition.CaseSensitive = true` de forma predeterminada. Establécelo en `false` para plegar las letras ASCII en el nombre de una anotación. Los nombres de argumentos y las claves de metadatos permanecen exactos, y la reflexión conserva la escritura original del código fuente. Los registros exactos y plegados que se solapen fallan sin modificar el catálogo; `ExportBindingsJson()` preserva `caseSensitive`. El registro también proporciona documentación para compilación, reflexión y herramientas; los procesadores se instalan por separado. Despliega el adaptador con el SDK nativo actual correspondiente, cuyo descriptor de anotación incluye el campo de política de nombres.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/host-bindings.md) · [de-DE](../de-DE/host-bindings.md) · [es-ES](host-bindings.md) · [fr-FR](../fr-FR/host-bindings.md) · [it-IT](../it-IT/host-bindings.md) · [ja-JP](../ja-JP/host-bindings.md) · [ko-KR](../ko-KR/host-bindings.md) · [pt-BR](../pt-BR/host-bindings.md) · [ru-RU](../ru-RU/host-bindings.md) · [zh-CN](../zh-CN/host-bindings.md) · [zh-TW](../zh-TW/host-bindings.md)
