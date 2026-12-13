# 02: Comprobar, ejecutar y leer argumentos

En cuanto un script acepta distintas entradas, escribir los datos fijos en el código fuente resulta incómodo. Este tutorial lee argumentos de línea de comandos y utiliza `--check` para validar el programa antes de ejecutarlo.

## Paso 1: aceptar argumentos

Crea `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	print("argc=" + to_string(len(args)));
	for (int i = 0; i < len(args); i = i + 1)
	{
		print(args[i]);
	}
	return 0;
}
```

`main(string[] args)` recibe los argumentos posteriores a la ruta del script. El nombre de archivo del script no se incluye en `args`, por lo que `len(args)` es el número de valores pasados al script.

## Paso 2: pasar argumentos

```powershell
veroscript --check argv_echo.vs
veroscript argv_echo.vs red blue
```

La salida es similar a:

```text
argc=2
red
blue
```

Los argumentos llegan como cadenas. Las conversiones numéricas como `to_int` aceptan valores numéricos o booleanos; no analizan cadenas. Si un argumento debe contener un número, define y valida su formato de texto antes de operar con él. Consulta [Funciones de conversión](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/builtins.md#conversions).

## Paso 3: crear una herramienta de saludo

Guarda el siguiente programa como `greet.vs` en el mismo directorio que `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	string name = "world";
	if (len(args) > 0)
	{
		name = args[0];
	}

	print("hello, " + name);
	return 0;
}
```

Comprueba el programa y luego ejecútalo sin argumento y con un argumento:

```powershell
veroscript --check greet.vs
veroscript greet.vs
veroscript greet.vs VeroScript
```

La primera ejecución usa el valor predeterminado; la segunda usa el primer argumento en su lugar.

## Paso 4: elegir un backend de ejecución

La ejecución normal usa el backend `mixed` por defecto. Puedes seleccionar un backend explícitamente al comparar modos de ejecución:

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm argv_echo.vs one two
veroscript --jit-backend="/path/to/Jit" --backend=jit argv_echo.vs one two
```

Usa el comando de VM con el intérprete incluido en el Runtime. Antes de probar el comando JIT, sustituye `/path/to/Jit` por un backend compatible; un error de carga detiene la ejecución antes de iniciar el script. Si tiene éxito, ambos comandos pasan `one` y `two` a `argv_echo.vs` como antes. Para los valores predeterminados de proyecto, selección automática y desactivación de JIT, consulta la [referencia de backends de la CLI](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md#cli-backend-policy).

La depuración utiliza la ruta de depuración de la VM. Por ahora, recuerda el flujo de trabajo: usa `--check` durante el desarrollo y selecciona un backend solo cuando tengas un motivo para comparar o restringir la ejecución.

## Ejercicios

1. Si no se proporciona ningún argumento, imprime `usage: greet.vs <name>` y devuelve un código distinto de cero.
2. Lee un segundo argumento, comprueba que existe e imprime su longitud con `len`.
3. Compara los diagnósticos de `--lang en-US` y `--lang zh-CN`.

Siguiente: [Valores, condiciones y bucles](../language/03-values-and-control-flow.md).

El ejemplo completo es [`examples/argv_echo.vs`](../../../../../VeroScript/Resources/Scripts/examples/argv_echo.vs). Consulta la [referencia de la CLI](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md) para ver todas las opciones.

Para comparaciones de rendimiento, usa una ejecución normal con entradas y backend fijos, permitiendo calentamiento previo. La depuración, la inicialización retenida y la limpieza acotada usan la VM; las funciones ordinarias elegibles en sesiones persistentes pueden usar el JIT seleccionado. La caché de bytecode reduce el trabajo de compilación al arrancar. El comportamiento y límites de la caché JIT de sesión se describen en la [guía de integración en C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md#threads-and-hot-reload).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/getting-started/02-cli-and-arguments.md) · [de-DE](../../de-DE/getting-started/02-cli-and-arguments.md) · [es-ES](02-cli-and-arguments.md) · [fr-FR](../../fr-FR/getting-started/02-cli-and-arguments.md) · [it-IT](../../it-IT/getting-started/02-cli-and-arguments.md) · [ja-JP](../../ja-JP/getting-started/02-cli-and-arguments.md) · [ko-KR](../../ko-KR/getting-started/02-cli-and-arguments.md) · [pt-BR](../../pt-BR/getting-started/02-cli-and-arguments.md) · [ru-RU](../../ru-RU/getting-started/02-cli-and-arguments.md) · [zh-CN](../../zh-CN/getting-started/02-cli-and-arguments.md) · [zh-TW](../../zh-TW/getting-started/02-cli-and-arguments.md)
