# 01: Generar artefactos de enlace de C#

Genera un catálogo de enlaces, una referencia de API, código fuente de registro en vivo y un puente AOT a partir de las mismas declaraciones administradas. El frontend semántico analiza el código fuente en tiempo de compilación; no crea una sesión de script.

Usa herramientas coincidentes `veroscript-csharp-bindgen` y `veroscript` en `PATH`, un directorio de trabajo con permisos de escritura y un proyecto anfitrión .NET compatible con el SDK seleccionado. Ejecuta cada comando desde ese directorio. La generación produce entradas de compilación; compilar el anfitrión y registrar los callbacks son pasos independientes.

La ejecución AOT siguiente usa el proyecto `net8.0` generado. Instala un SDK de .NET capaz de compilar ese destino y un runtime .NET coincidente para ejecutarlo.

## Paso 1: preparar las entradas

Guarda la declaración del anfitrión como `HostApi.cs`:

```csharp
public sealed class HostApi
{
	public static int Add(int left, int right)
	{
		return left + right;
	}
}
```

Guarda el llamador como `app.vs`:

```VeroScript
int main()
{
	print(HostApi::Add(20, 22));
	return 0;
}
```

## Paso 2: generar el registro en vivo

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--registration generated/Bindings.g.cs `
	--api-reference generated/Bindings.vs.txt
veroscript bindings validate generated/bindings.json
```

Se esperan `bindings.json`, `Bindings.g.cs` y `Bindings.vs.txt`. Compila el código fuente de registro junto con el SDK administrado de C# y el archivo original `HostApi.cs`, e invoca su entrada de registro generada antes de cargar el script. El catálogo describe la interfaz; no proporciona callbacks en tiempo de ejecución. Un anfitrión configurado que ejecute este llamador imprime `42` y devuelve cero.

En el anfitrión VM configurado, invoca esta entrada generada antes de cargar `app.vs`; `session` es la `VeroScriptSession` existente del anfitrión:

```csharp
VeroScript.GeneratedBindings.VeroScriptCSharpBindings.Register(session);
```

## Paso 3: generar un puente AOT

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--aot-bridge generated/Bindings.Aot.g.cs
veroscript aot --target=csharp app.vs `
	--binding-catalog generated/bindings.json `
	--output-dir generated/app --bundle-name App
```

Compila `HostApi.cs`, `Bindings.Aot.g.cs` y todas las unidades de aplicación generadas en el mismo proyecto .NET. El puente realiza llamadas administradas directas sin `VeroScriptInterop`. Conserva las dependencias de tiempo de ejecución del proyecto generado; la generación de código fuente por sí sola no produce un ejecutable.

El archivo generado `generated/app/App.csproj` establece `EnableDefaultCompileItems=false` y enumera explícitamente sus unidades generadas. Añade el siguiente `ItemGroup` dentro del elemento `Project` de ese proyecto, conservando los elementos existentes. Las rutas son relativas a `App.csproj`:

```xml
<ItemGroup>
	<Compile Include="../../HostApi.cs" />
	<Compile Include="../Bindings.Aot.g.cs" />
</ItemGroup>
```

Ejecuta la aplicación administrada desde el directorio de la lección. La salida esperada es `42`, con código de salida cero:

```powershell
dotnet run --project generated/app/App.csproj --configuration Release
```

Usa `Bindings.Aot.g.cs` en este proyecto AOT. `Bindings.g.cs` pertenece al anfitrión VM del paso 2. Regenerar el paquete reemplaza `App.csproj`; vuelve a aplicar estas entradas adicionales tras regenerar.

## Paso 4: generar un proyecto

Crea `Models/State.cs` con la siguiente declaración; conserva `HostApi.cs` del paso 1:

```csharp
public enum HostState
{
	Ready,
	Done
}
```

```powershell
veroscript-csharp-bindgen HostApi.cs Models/State.cs `
	--catalog generated/bindings.json `
	--registration generated/Bindings.g.cs `
	--aot-bridge generated/Bindings.Aot.g.cs `
	--api-reference-dir generated/api `
	--manifest generated/bindings.manifest.json
```

Pasa ambos archivos juntos y conserva catálogo, registro, puente, referencias y manifiesto de la misma ejecución. Las declaraciones parciales o relacionadas se fusionan antes de generar la salida. Los archivos con el mismo nombre base reciben sufijos estables de hash de ruta.

Si recompilas la aplicación AOT tras este paso de generación de proyecto, repite primero el comando AOT del paso 3 con el nuevo catálogo combinado. Vuelve a añadir sus entradas de proyecto, incluido `<Compile Include="../../Models/State.cs" />`, antes de compilar. Mantén juntos catálogo, puente, declaraciones del anfitrión y aplicación generada del mismo conjunto de entradas.

## Paso 5: comprobar la frontera

Compara los nombres y firmas de funciones del catálogo con el código fuente del anfitrión e inspecciona la referencia de API generada. Las declaraciones públicas se consideran por defecto. Para seleccionar tipos marcados, define/usa `[VeroScriptBinding]` y pasa `--require-attribute`; `[VeroScriptIgnore]` excluye una declaración. Las firmas no admitidas con anulables (*nullable*), punteros o específicas de adaptador fallan con diagnósticos. Usa un envoltorio explícito en lugar de editar metadatos generados para ocultar una incompatibilidad.

## Ejercicios

1. Añade una propiedad admitida de solo lectura e inspecciona su contrato generado.
2. Define un atributo de enlace, marca un tipo y compara la salida con `--require-attribute`.
3. Explica qué anfitrión consume el registro en vivo y cuál consume el puente AOT.
4. Añade una firma anulable no admitida, lee el diagnóstico y restaura la API admitida.

[Referencia de BindGen](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/bindgen.md) · [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/aot.md) · [Conversión de código fuente C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/transpiler.md) · [Valores y propiedad en tiempo de ejecución](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/index.md)

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/csharp/01-csharp-source-tools.md) · [de-DE](../../de-DE/csharp/01-csharp-source-tools.md) · [es-ES](01-csharp-source-tools.md) · [fr-FR](../../fr-FR/csharp/01-csharp-source-tools.md) · [it-IT](../../it-IT/csharp/01-csharp-source-tools.md) · [ja-JP](../../ja-JP/csharp/01-csharp-source-tools.md) · [ko-KR](../../ko-KR/csharp/01-csharp-source-tools.md) · [pt-BR](../../pt-BR/csharp/01-csharp-source-tools.md) · [ru-RU](../../ru-RU/csharp/01-csharp-source-tools.md) · [zh-CN](../../zh-CN/csharp/01-csharp-source-tools.md) · [zh-TW](../../zh-TW/csharp/01-csharp-source-tools.md)
