# 14: Usar el espacio de nombres estándar `std`

Este tutorial refactoriza un pequeño script que usa declaraciones de módulos sin cualificar a la forma pública recomendada con `std`. `std::` es un alias a nivel de código fuente para los nombres estándar; no crea un segundo tipo de contenedor ni cambia el comportamiento en tiempo de ejecución.

## Paso 1: preparar un script de puntuaciones

Crea `scores.vs`:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	array<int> scores = {81, 92, 88};
	optional<int> selected = optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	print(format("selected={}, root={}", selected.get(), root));
	return 0;
}
```

Compruébalo y ejecútalo primero:

```powershell
veroscript --check scores.vs
veroscript scores.vs
```

La primera versión ya cualifica la función matemática del módulo. Las funciones de la biblioteca estándar pertenecientes a módulos solo están disponibles a través de su espacio de nombres público `std`; solo la pequeña superficie principal de funciones integradas permanece global.

## Paso 2: migrar a `std::`

Cambia únicamente la cualificación de nombres, no el algoritmo:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	std::array<int> scores = {81, 92, 88};
	std::optional<int> selected = std::optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	std::print(std::format("selected={}, root={}", selected.get(), root));
	std::print(std::strings::contains("scores", "core"));
	return 0;
}
```

Vuelve a ejecutar los mismos comandos de comprobación y ejecución. `std::array<int>` y `array<int>` se refieren al mismo tipo del lenguaje, y `std::print` y `print` se refieren a la misma función en tiempo de ejecución. `std::` se resuelve durante la compilación y no añade despacho en tiempo de ejecución.

Los puntos de entrada de matemáticas, E/S, sistema de archivos, cadenas, rutas, concurrencia, tiempo, hilos, entorno y entrada tipada solo existen con espacio de nombres. No se proporcionan sus formas sin cualificar ni nombres planos de compatibilidad como `std::now`. El código de usuario puede seguir definiendo funciones no relacionadas con el mismo nombre sin cualificar.

## Paso 3: entender los límites de importación

Un alias del espacio de nombres estándar no es una importación de módulo. Las funciones de la biblioteca estándar basadas en código fuente siguen requiriendo importar el módulo que las proporciona:

- `math.vs` proporciona `sqrt`, `sin`, `cos`, `tan`, `floor`, `ceil`, `round`, `trunc`, `pow`, `exp`, `log`, `log2`, `asin`, `acos`, `atan2`, `isfinite`, `isnan`, `pi`, `e`, `clamp` y `clamp_int`.
- `string.vs` proporciona consultas de cadenas mediante `std::strings`, incluidas `last_find`, `repeat`, `remove_prefix` y `remove_suffix`.
- `io.vs` proporciona operaciones de flujo mediante `std::io` y operaciones del sistema de archivos mediante `std::filesystem`.
- `path.vs` añade operaciones de rutas a `std::filesystem`; `concurrent.vs` usa `std::concurrent`.

Las funciones de consola en tiempo de ejecución no requieren importar ningún módulo. Usa `std::console::write` y `std::console::error` para salida sin salto de línea, `std::console::flush()` para vaciar la salida pendiente y `std::console::is_interactive()` para detectar un terminal interactivo.

Por ejemplo, quitar `import "math.vs";` no hace que `std::sqrt` cargue automáticamente el módulo matemático. Importa primero el módulo y usa después el nombre cualificado para que la dependencia siga siendo explícita.

## Paso 4: migrar contenedores y tipos de valor

El espacio de nombres estándar también abarca mapas, conjuntos, colas, canales, tareas y tipos de información de reflexión:

```VeroScript
int main()
{
	std::map<string, int> totals = {"math": 2, "io": 1};

	std::print("math={}, io={}", totals["math"], totals["io"]);
	return 0;
}
```

Usa la forma agrupada `std` de manera coherente. Los módulos de la biblioteca estándar exportan símbolos de implementación reservados y la capa de espacio de nombres asigna los nombres públicos a esos símbolos sin despacho en tiempo de ejecución.

## Paso 5: mantener explícitas la protección de valores y las conversiones

El ejemplo actual también combina enlaces `const` con las conversiones integradas globales. `std::` no precede a todas las funciones integradas: mantén `cast<T>`, `try_cast<T>` y `const_cast<T>` sin cualificar.

```VeroScript
const int published_score = selected.get();
double exact_score = cast<double>(scores[1]);
std::optional<int> narrowed = try_cast<int>(exact_score);

const std::array<int> explicitly_unlocked = {13};
// Use this deliberate const escape only when the underlying storage is known writable.
const_cast<std::array<int>>(explicitly_unlocked).push(published_score);
```

`cast<T>` exige la conversión, mientras que `try_cast<T>` devuelve un `optional<T>` que el llamador puede inspeccionar. `const_cast<T>` no convierte un valor ni realiza una comprobación de tipo en tiempo de ejecución; solo retira el acceso `const` en tiempo de compilación y por tanto requiere un uso deliberado y controlado. Las reglas completas están en [Conversiones de tipos](../../../../../VeroScript/Resources/Docs/User/es-ES/language-reference/type-conversions.md).

## Nombres cualificados desde la raíz

Un `::` inicial comienza la búsqueda en el ámbito global/raíz. Omite el espacio de nombres actual, los alias locales y el respaldo de `using namespace`:

```VeroScript
int GlobalValue = 3;

namespace Feature
{
	int GlobalValue = 9;

	int read_root_value()
	{
		return ::GlobalValue;
	}
}
```

Usa `::Name` cuando quieras referirte intencionadamente a la declaración raíz.

## Ejercicios

1. No sustituyas el ejemplo por `std::unordered_map`; consulta la tabla completa de alias y explica qué contenedor admitido es el adecuado en su lugar.
2. Añade un `std::set<int>` y úsalo para eliminar puntuaciones duplicadas.
3. Importa `string.vs` y llama a `std::strings::contains` o `std::strings::starts_with`.

Consulta la tabla completa del [espacio de nombres estándar `std`](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/standard-namespace.md). El ejemplo ejecutable es [`examples/standard_namespace.vs`](../../../../../VeroScript/Resources/Scripts/examples/standard_namespace.vs).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/advanced/14-standard-namespace.md) · [de-DE](../../de-DE/advanced/14-standard-namespace.md) · [es-ES](14-standard-namespace.md) · [fr-FR](../../fr-FR/advanced/14-standard-namespace.md) · [it-IT](../../it-IT/advanced/14-standard-namespace.md) · [ja-JP](../../ja-JP/advanced/14-standard-namespace.md) · [ko-KR](../../ko-KR/advanced/14-standard-namespace.md) · [pt-BR](../../pt-BR/advanced/14-standard-namespace.md) · [ru-RU](../../ru-RU/advanced/14-standard-namespace.md) · [zh-CN](../../zh-CN/advanced/14-standard-namespace.md) · [zh-TW](../../zh-TW/advanced/14-standard-namespace.md)
