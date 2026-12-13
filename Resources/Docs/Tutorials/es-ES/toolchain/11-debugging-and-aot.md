# 11: Depuración y generación AOT

Este tutorial abarca dos tareas previas a la entrega: usar el depurador para inspeccionar un script y elegir un destino AOT para una compilación independiente o nativa.

## Paso 1: preparar un script observable

```VeroScript
int calculate(int value)
{
	int result = value * 2;
	return result + 1;
}

int main()
{
	int input = 20;
	int output = calculate(input);
	print(output);
	return 0;
}
```

Guárdalo como `debug_demo.vs` y compruébalo normalmente:

```powershell
veroscript --check debug_demo.vs
```

## Paso 2: iniciar una sesión de depuración DAP

El modo de entrada/salida estándar es adecuado para que un editor u otro cliente de depuración lo lance y gestione:

```powershell
veroscript --debug debug_demo.vs
```

Para un cliente que se conecte por TCP:

```powershell
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 debug_demo.vs
```

Configura puntos de interrupción, ejecución paso a paso e inspección de variables en el cliente. La depuración usa la ruta de depuración de la VM, por lo que no debes usar el comportamiento en depuración como medición de rendimiento para la ejecución ordinaria.

Coloca puntos de interrupción de origen sobre código activo. En un cliente DAP, envíalos con `setBreakpoints`. Un punto de interrupción colocado antes del lanzamiento queda pendiente; una vez cargado el programa, el cliente recibe un evento `breakpoint` con `reason: "changed"` y el mismo ID de punto de interrupción. Usa siempre el estado verificado y la línea devueltos. Una línea eliminada por `#if`, fuera del archivo fuente o sin una ubicación ejecutable permanece sin verificar.

## Paso 3: generar código fuente AOT

Cuando un script no necesite carga dinámica, elige el destino de código fuente generado que coincida con el anfitrión de despliegue. C++17 es el predeterminado:

```powershell
veroscript aot debug_demo.vs -o generated.cpp
```

`generated.cpp` no es un ejecutable enlazado. El proyecto anfitrión sigue necesitando un compilador C++17 compatible y el soporte de tiempo de ejecución de VeroScript. Inspecciona el archivo generado y compílalo en el proyecto destino en lugar de intentar ejecutarlo directamente.

Para un programa Python independiente, selecciona Python explícitamente. El programa generado requiere CPython 3.11–3.15 y no carga la VM de VeroScript:

```powershell
veroscript aot --target=python debug_demo.vs -o generated.py
python generated.py
```

Para un proyecto C# generado o despliegue NativeAOT, selecciona C# y emite un paquete:

```powershell
veroscript aot --target=csharp debug_demo.vs --output-dir generated-csharp --bundle-name Demo
dotnet publish generated-csharp/Demo.csproj -c Release
```

Lee [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/aot.md) y [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/aot.md) para conocer los subconjuntos admitidos y exclusiones deliberadas. La conversión AOT falla con un diagnóstico cuando el destino seleccionado no puede preservar la semántica de una construcción.

## Elegir un modo

- Iteración rápida, recarga en caliente y depuración interactiva: VM o el backend `mixed` predeterminado.
- Puntos de interrupción e inspección de variables: `--debug`.
- Integración en una compilación nativa: usa C++ AOT y verifica los enlaces del anfitrión y el comportamiento de concurrencia en el proyecto destino.
- Código fuente Python independiente: usa `--target=python` y pruébalo con la versión de Python de destino.
- Código fuente .NET generado o NativeAOT: usa `--target=csharp` y compila el paquete generado.

## Ejercicios

1. Coloca un punto de interrupción dentro de `calculate` e inspecciona `input` y `result`.
2. Cambia la entrada y compara la salida normal y en depuración.
3. Genera código fuente C++ AOT para un script que use arrays y confirma que el proyecto destino puede compilarlo.
4. Genera salida en Python o C# para el mismo script y compara los diagnósticos de límites admitidos de cada destino.

Consulta [Depuración](../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/debugging.md), [C++ AOT](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/aot.md), [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/aot.md) y [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/aot.md). Siguiente: [Enlaces del anfitrión e integración de scripts](../advanced/12-host-bindings.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/toolchain/11-debugging-and-aot.md) · [de-DE](../../de-DE/toolchain/11-debugging-and-aot.md) · [es-ES](11-debugging-and-aot.md) · [fr-FR](../../fr-FR/toolchain/11-debugging-and-aot.md) · [it-IT](../../it-IT/toolchain/11-debugging-and-aot.md) · [ja-JP](../../ja-JP/toolchain/11-debugging-and-aot.md) · [ko-KR](../../ko-KR/toolchain/11-debugging-and-aot.md) · [pt-BR](../../pt-BR/toolchain/11-debugging-and-aot.md) · [ru-RU](../../ru-RU/toolchain/11-debugging-and-aot.md) · [zh-CN](../../zh-CN/toolchain/11-debugging-and-aot.md) · [zh-TW](../../zh-TW/toolchain/11-debugging-and-aot.md)
