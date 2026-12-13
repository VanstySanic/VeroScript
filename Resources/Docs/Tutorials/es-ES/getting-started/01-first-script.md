# 01: Tu primer script

Este tutorial tiene un único objetivo: crear un script, ejecutarlo y ver una línea de salida.

## Qué aprenderás

- Qué contiene un programa mínimo de VeroScript.
- Cómo ejecutar un script.
- Cómo comprobar un script sin ejecutarlo.
- Qué hacen `main` y `print`.

## Paso 1: crea un archivo

Crea `hello.vs` en tu directorio de trabajo:

```VeroScript
int main()
{
	print("Hello, World!");
	return 0;
}
```

Hay dos elementos importantes: `main` es el punto de entrada del script, e `int` devuelve el código de salida del proceso. `print` escribe una cadena en la salida estándar. `void main` sigue estando admitido, pero los programas completos suelen usar `int main` y devolver explícitamente `0` para indicar éxito.

## Paso 2: comprueba y luego ejecuta

Ejecuta estos comandos desde el directorio que contiene `hello.vs`:

```powershell
veroscript --check hello.vs
veroscript hello.vs
```

La salida debería ser similar a:

```text
Hello, World!
```

`--check` compila el archivo e informa de problemas sin ejecutar `main`. Úsalo primero durante el desarrollo y ejecuta el script cuando la comprobación tenga éxito.

## Paso 3: haz que la salida sea útil

Modifica el script así:

```VeroScript
int main()
{
	string name = "Ada";
	print("Hello, " + name + "!");
	return 0;
}
```

Ahora deberías ver:

```text
Hello, Ada!
```

`string name` declara una variable de cadena. El operador `+` concatena las dos cadenas.

## Si algo sale mal

- Si no se encuentra `veroscript`, confirma que la CLI está instalada y en `PATH`.
- Si no se encuentra `hello.vs`, comprueba el directorio actual del terminal o pasa una ruta absoluta.
- Ejecuta `veroscript --lang es-ES --check hello.vs` para solicitar diagnósticos en español (o `--lang en-US` para inglés).

## Ejercicios

1. Sustituye el nombre por el tuyo propio.
2. Añade `string language = "VeroScript";` e imprime una frase usando ambas variables.
3. Quita un punto y coma, ejecuta `--check`, lee el diagnóstico y corrige el archivo.

Siguiente: [Comprobar, ejecutar y leer argumentos](02-cli-and-arguments.md).

El ejemplo mínimo completo es [`examples/hello.vs`](../../../../../VeroScript/Resources/Scripts/examples/hello.vs). Para la sintaxis, consulta [Sintaxis básica](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/basic-syntax.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/getting-started/01-first-script.md) · [de-DE](../../de-DE/getting-started/01-first-script.md) · [es-ES](01-first-script.md) · [fr-FR](../../fr-FR/getting-started/01-first-script.md) · [it-IT](../../it-IT/getting-started/01-first-script.md) · [ja-JP](../../ja-JP/getting-started/01-first-script.md) · [ko-KR](../../ko-KR/getting-started/01-first-script.md) · [pt-BR](../../pt-BR/getting-started/01-first-script.md) · [ru-RU](../../ru-RU/getting-started/01-first-script.md) · [zh-CN](../../zh-CN/getting-started/01-first-script.md) · [zh-TW](../../zh-TW/getting-started/01-first-script.md)
