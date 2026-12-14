# Rasgos de tipo en tiempo de compilación — `std::traits`

Archivo de módulo: `traits.vs`

`std::traits` (y `::std::traits` cualificado desde la raíz) proporciona 21 consultas de tipo y transformaciones de tipo en tiempo de compilación. Importa `traits.vs` directamente o importa `core.vs` para acceder a las mismas declaraciones. La visibilidad sigue las reglas ordinarias de módulos: una importación privada de `traits.vs` por parte de una dependencia no se reexporta a los llamadores, y la cualificación de espacio de nombres por sí sola no sustituye a una importación.

`std::traits` es completamente independiente de `std::i18n`: ambos espacios de nombres pueden importarse y usarse juntos sin afectar al estado ni a la búsqueda del otro.

```VeroScript
import "traits.vs";

template<typename T>
int category(T x)
{
	if constexpr (std::traits::is_integral<T>())
	{
		return 1;
	}
	else
	{
		return 0;
	}
}

int main()
{
	int n = 3;
	using V = std::traits::remove_reference_t<decltype((n))>;
	assert(std::traits::is_same<V, int>());
	assert(category(n) == 1 && category(2.5) == 0);
	return 0;
}
```

## Consultas y transformaciones (21 entradas)

Todas las consultas booleanas son llamadas en tiempo de compilación sin argumentos (`std::traits::query<...>()`) que se evalúan a una constante `bool` sin ejecutar constructores, conversiones ni devoluciones de llamada. Las transformaciones de tipo utilizan el sufijo `*_t<T>`. No existen plantillas de variables `_v`, clases envoltorio `::value` ni especializaciones de usuario.

| Entrada | Semántica |
| --- | --- |
| `is_same<A, B>()` | Compara tipos normalizados tras expandir alias, preservando referencias, calificadores `const` de dos niveles, identidad de enumeración y argumentos genéricos cerrados. |
| `is_reference<T>()` | `true` únicamente cuando `T` en sí es un tipo de referencia. |
| `is_integral<T>()` | `true` para los tipos enteros con signo y sin signo de Core (incluido `char`); excluye `bool`, enumeraciones y estructuras de usuario. |
| `is_floating_point<T>()` | `true` para `float` y `double`. |
| `is_arithmetic<T>()` | Unión de `is_integral<T>()` e `is_floating_point<T>()`. |
| `is_class<T>()` | `true` para clases de script y tipos del host registrados como clases (incluidos identificadores directos de clase); excluye interfaces. |
| `is_struct<T>()` | `true` para estructuras de script y tipos del host registrados como estructuras. |
| `is_enum<T>()` | `true` para enumeraciones de script y del host. |
| `is_interface<T>()` | `true` para interfaces de script y del host. |
| `is_shared<T>()` | `true` para los envoltorios estándar `std::shared<U>` / `std::handle<U>` (`shared` y `handle` son el mismo tipo envoltorio). No coincide con identificadores directos de clase, `weak<U>` ni tipos de usuario con el mismo nombre. No existe el alias `is_handle`. |
| `is_weak<T>()` | `true` para los envoltorios estándar `std::weak<U>`. |
| `is_const<T>()` | Para tipos que no son referencia, coincide con el `const` de ranura; siempre es `false` para tipos de referencia. |
| `is_slot_const<T>()` | `true` cuando la ranura de almacenamiento directa es `const` (mira a través de una capa de referencia; no inspecciona el interior de cargas útiles de envoltorios). |
| `is_object_const<T>()` | `true` cuando un identificador de clase o interfaz apunta a un objeto `const` (mira a través de una capa de referencia; no inspecciona el interior de cargas útiles de envoltorios; `false` para tipos que no son clase ni interfaz). |
| `remove_reference_t<T>` | Elimina una capa de referencia (`T&` → `T`). |
| `remove_const_t<T>` | Elimina el `const` externo de la ranura de almacenamiento en tipos que no son referencia (`const C const` → `const C`). Deja intactas las referencias y el `const` interno de objeto/carga útil. |
| `add_const_t<T>` | Añade el `const` externo de la ranura de almacenamiento en tipos que no son referencia (`C` → `C const`). Deja las referencias intactas. |
| `remove_cvref_t<T>` | Elimina una capa de referencia y luego elimina el `const` externo de la ranura de almacenamiento (`const C const&` → `const C`). |
| `is_convertible<From, To>()` | Comprueba la conversión implícita ordinaria de argumentos de `From` a `To`. `is_convertible<void, void>()` es `true`; `void` en un solo lado es `false`. |
| `is_constructible<T, Args...>()` | Comprueba la inicialización directa entre paréntesis `T(args...)` (`Args...` puede estar vacío para probar `T()`). `void` no es construible. |
| `is_copy_constructible<T>()` | Comprueba la copia por valor desde una ranura origen `const` del mismo tipo (copia de identificador para clases; `false` para `void`). |

Las consultas numéricas, de clase de declaración y de envoltorios ignoran el `const` de nivel superior, no eliminan referencias y no desenvuelven las cargas útiles de los envoltorios.

## Matriz de calificación `const`

Para una clase `C`, los identificadores directos separan el `const` del objeto (a la izquierda de `C`) del `const` de la ranura (a la derecha de `C`):

| Tipo consultado | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

Para tipos envoltorio como `const shared<C>`, el `const` externo hace `const` únicamente a la ranura del envoltorio; `shared<const C>` requiere consultar directamente el tipo de la carga útil para observar el `const` interno del objeto. Para los tipos de valor ordinarios (escalares y estructuras), el prefijo `const T` y el sufijo `T const` son equivalentes.

## Operandos de referencia restringidos y reglas de uso

- **Operandos de referencia**: Solo después de que la resolución de nombres confirme una entrada de `std::traits` puede su posición de argumento de tipo aceptar tipos de referencia como `int&` o `decltype((x))`. Las plantillas generales, los contenedores (`array<T>`), los campos y los alias ordinarios siguen sujetos a las restricciones normales de referencias.
- **Rasgos anidados**: Un resultado de transformación que conserva referencias (como `remove_const_t<const int&>`) puede pasarse directamente a una consulta `std::traits` externa (por ejemplo, `std::traits::is_reference<std::traits::remove_const_t<const int&>>()` es `true`), pero no puede usarse donde las referencias están prohibidas (como `array<std::traits::remove_const_t<const int&>>`).
- **Evaluación en tiempo de compilación**: Las consultas funcionan en `if constexpr`, `concept`, `requires`, constantes `constexpr`, lambdas de plantilla explícita y expresiones de plegado. Consultar `double` o `int&` inspecciona únicamente el tipo y no lee valores en tiempo de ejecución ni relaja las reglas de valores `constexpr`.
- **Comprobaciones de capacidad**: `is_convertible`, `is_constructible` e `is_copy_constructible` evalúan la accesibilidad como un llamador sin privilegios; los candidatos eliminados, privados, ambiguos o que fallan restricciones devuelven `false` sin ejecutar ningún constructor ni conversión. Un constructor `explicit` de un solo argumento satisface `is_constructible` mientras devuelve `false` para `is_convertible`.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md) · [en-US](../../en-US/standard-library/traits.md) · [de-DE](../../de-DE/standard-library/traits.md) · [es-ES](traits.md) · [fr-FR](../../fr-FR/standard-library/traits.md) · [it-IT](../../it-IT/standard-library/traits.md) · [ja-JP](../../ja-JP/standard-library/traits.md) · [ko-KR](../../ko-KR/standard-library/traits.md) · [pt-BR](../../pt-BR/standard-library/traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](../../zh-CN/standard-library/traits.md) · [zh-TW](../../zh-TW/standard-library/traits.md)
