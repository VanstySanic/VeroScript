# Preprocesador

El preprocesador se ejecuta antes del análisis léxico y semántico. Admite compilación condicional, macros tipo objeto, macros tipo función, conversión a cadena, concatenación de tokens e inclusión de módulos.

## Macros tipo objeto

Una macro tipo objeto reemplaza un nombre por una secuencia predefinida de tokens:

```VeroScript
#define VERSION 2
#define MAX_COUNT 64

int version = VERSION;
int capacity = MAX_COUNT;
```

La expansión de macros ocurre antes de que el compilador realice la comprobación de tipos. Una macro no tiene un tipo estático propio de VeroScript; la expresión expandida debe seguir cumpliendo las reglas ordinarias de sintaxis y tipos.

## Macros tipo función

Una macro tipo función acepta argumentos. Coloca paréntesis alrededor de los argumentos en expresiones compuestas para que la expansión no altere su precedencia:

```VeroScript
#define MAX(a, b) ((a) > (b) ? (a) : (b))

int value = MAX(3, 8);
```

Usa macros para sustituciones simples de tokens. Prefiere una función o una función genérica cuando la comprobación de tipos, las sobrecargas o el comportamiento de depuración sean importantes.

## Conversión a cadena y concatenación de tokens

Dentro de una macro tipo función, `#` convierte un argumento en texto y `##` une tokens adyacentes en un único token:

```VeroScript
#define STR(x) #x
#define CAT(a, b) a##b

int VALUE = 9;
string name = STR(hello);
int result = CAT(VAL, UE);
```

La conversión a cadena y la concatenación de tokens ocurren durante la expansión de la macro. El resultado unido debe seguir siendo un token válido de VeroScript.

## Macros variádicas

Una macro tipo función puede usar `...` para aceptar argumentos adicionales y expandirlos mediante `__VA_ARGS__`:

```VeroScript
#define LOG(fmt, ...) print(fmt, ##__VA_ARGS__)

LOG("ready");
LOG("value={}", 42);
```

La implementación actual admite `##__VA_ARGS__` para eliminar la coma sobrante cuando no se proporcionan argumentos variádicos. También admite `__VA_OPT__(tokens)`: los tokens dentro de los paréntesis se emiten cuando los argumentos variádicos no están vacíos y se omiten en caso contrario:

```VeroScript
#define LOG(fmt, ...) print(fmt __VA_OPT__(,) __VA_ARGS__)

LOG("ready");
LOG("value={}", 42);
```

`__VA_OPT__` solo es válido en la lista de reemplazo de una macro variádica y debe ir seguido de un par de paréntesis equilibrado.

## Macros integradas dinámicas

El compilador también proporciona dos macros generadas a partir del contexto del módulo fuente actual:

| Macro | Expansión |
| --- | --- |
| `__FILE__` | La ruta lógica normalizada del módulo actual; `<memory>` para texto fuente sin ruta. |
| `__LINE__` | La línea física del código fuente que contiene la invocación de la macro, comenzando en `1`. |

Se calculan en el contexto de preprocesamiento de cada módulo en lugar de ser macros globales ordinarias:

```VeroScript
#define REPORT(name) print("{}:{} {}", __FILE__, __LINE__, name)

int main()
{
	REPORT("ready");
	return 0;
}
```

`__FILE__`, `__LINE__`, `__VA_ARGS__` y `__VA_OPT__` son nombres reservados. Un script, una definición inicial de línea de comandos, una macro predefinida del anfitrión o un parámetro de macro tipo función no pueden redefinirlos.

## Compilación condicional

Usa `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else` y `#endif` para seleccionar qué código fuente participa en la compilación posterior:

```VeroScript
#define VERSION 2

#if VERSION >= 2
int feature_level = 2;
#else
int feature_level = 1;
#endif
```

El conjunto completo de directivas fuente es `#include`, `#define`, `#export define`, `#undef`, `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else`, `#endif` y `#error`. En las condiciones, tanto `defined(NAME)` como `defined NAME` comprueban si existe una macro. Las macros se expanden primero; cualquier identificador que permanezca sin definir se evalúa como cero.

Las expresiones `#if` usan constantes enteras de 64 bits (decimal, octal de estilo C con cero inicial o hexadecimal), paréntesis, operadores unarios `+ - ! ~`, aritméticos `* / % + -`, desplazamientos, comparaciones, igualdad, operadores a nivel de bits `& ^ |`, operadores de cortocircuito `&& ||` y `?:`. No usan las reglas de literales de script para prefijos binarios ni separadores de dígitos. La división por cero y el desbordamiento en una rama evaluada son errores; las ramas cortocircuitadas no se evalúan.

Un `#error message` activo detiene el preprocesamiento y conserva el mensaje recortado en el diagnóstico; una rama condicional inactiva lo ignora. El mensaje no se expande como macro. `#warning`, `#line` y `#pragma` (incluido `#pragma once`) no están admitidos y se notifican por nombre.

La herramienta de línea de comandos puede proporcionar una macro simple tipo objeto con `-D` o `--define`. Los archivos fuente pueden seguir definiendo las macros tipo función y variádicas descritas anteriormente:

```powershell
veroscript -D ENABLE_LOGGING=1 script.vs
```

## Inclusión de un módulo

`#include` es un alias de `export import`: expone y reexporta declaraciones públicas y macros públicas, sin inclusión textual.

```VeroScript
#include "math.vs"

int main()
{
	print(std::clamp_int(15, 0, 10));
}
```

Usa `import` y `export import` para expresar dependencias de módulos y reexportaciones. No trates `#include` como un mecanismo de inclusión textual al estilo de C++.

## Macros públicas

<a id="exported-macro-contract"></a>

Usa `#export define` con la misma sintaxis tipo objeto, tipo función y variádica que `#define`. Las definiciones ordinarias permanecen privadas. Un `import` explícito expone las macros públicas finales del destino inmediatamente después de su cadena de ruta; `export import` también las reexporta. `#include` es un alias de `export import`, incluyendo tanto declaraciones públicas como macros públicas. Estas reglas también se aplican a las bibliotecas `.vslib`. Las importaciones implícitas del anfitrión también proporcionan macros públicas completas desde el inicio del código fuente consumidor, sin reexportarlas. Los proveedores y sus dependencias explícitas establecen primero sus interfaces; las dependencias de macros entre proveedores requieren un `import` ordinario. Las macros privadas siguen siendo privadas y las definiciones en conflicto siguen las reglas ordinarias de importación. Por ejemplo, `veroscript --implicit-import settings.vs main.vs` pone las macros públicas de `settings.vs` a disposición sin necesidad de `import` en `main.vs`.

```VeroScript
// settings.vs
#define PRIVATE_VALUE 7
#export define VALUE 21
#export define DOUBLE(x) ((x) * 2)
```

```VeroScript
// main.vs
import "settings.vs";
int main()
{
	print(DOUBLE(VALUE));
	return 0;
}
```

Un cuerpo de reemplazo se expande en el entorno de macros del llamador; las macros auxiliares privadas no se capturan. Exporta las auxiliares explícitamente cuando sea necesario. `__FILE__` y `__LINE__` describen la invocación. Distintas definiciones con el mismo nombre entran en conflicto, incluso con cuerpos idénticos. Usa `#undef` antes de reemplazar una definición importada. Las importaciones repetidas de la misma definición original son idempotentes; volver a importar tras `#undef` la restaura. Redefinir con un `#define` ordinario hace privada la definición final; `#undef` la elimina de la interfaz pública.

Los ciclos sin definiciones de macros públicas siguen estando admitidos. Un cierre fuente cíclico que contenga cualquier `#export define`, incluso una directiva inactiva, se rechaza porque no se puede determinar su interfaz pública. Elimina el ciclo de importación fuente. Las bibliotecas congelan las exportaciones condicionales en tiempo de compilación; los paquetes de aplicación no llevan interfaz de macros públicas.

> **Nota de migración (0.8.1)**: La escritura heredada `#define_export` se eliminó en 0.8.1 y se rechaza en tiempo de compilación (incluso dentro de ramas inactivas `#if 0`). Reemplaza todas las apariciones por `#export define`.

<a id="preprocess-resource-limits"></a>

## Límites de recursos del preprocesamiento

De forma predeterminada, el preprocesamiento limita la salida expandida de cada archivo, incluido el texto de reemplazo intermedio, a 32 MiB. Una compilación comparte un presupuesto de trabajo de 268,435,456 unidades internas entre sus archivos. Superar cualquiera de los límites informa un error de preprocesamiento y rechaza la compilación. Las unidades de trabajo no son instrucciones de la VM ni una garantía de tiempo. Las integraciones nativas embebidas pueden suministrar `FPreprocessContext::Budget` con un `FPreprocessBudget`; cero es un límite de cero, no una configuración ilimitada. Estos límites son independientes de los presupuestos de ejecución de extensiones de compilación de script.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/preprocessor.md) · [de-DE](../../de-DE/language-basics/preprocessor.md) · [es-ES](preprocessor.md) · [fr-FR](../../fr-FR/language-basics/preprocessor.md) · [it-IT](../../it-IT/language-basics/preprocessor.md) · [ja-JP](../../ja-JP/language-basics/preprocessor.md) · [ko-KR](../../ko-KR/language-basics/preprocessor.md) · [pt-BR](../../pt-BR/language-basics/preprocessor.md) · [ru-RU](../../ru-RU/language-basics/preprocessor.md) · [zh-CN](../../zh-CN/language-basics/preprocessor.md) · [zh-TW](../../zh-TW/language-basics/preprocessor.md)
