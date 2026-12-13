# Algoritmos

Archivo de módulo: `algorithm.vs`

Importe el módulo y utilice su API calificada por espacio de nombres:

```VeroScript
import "algorithm.vs";

array<int> values = {9, 2, 7, 2, 5};
std::algorithm::sort(values);
bool found = std::algorithm::binary_search(values, 7);
```

El módulo proporciona operaciones genéricas en el lugar y no copia elementos del arreglo salvo que una API devuelva explícitamente un nuevo arreglo. Las operaciones de ordenación requieren tipos de elementos que admitan `<`; las operaciones de igualdad requieren `==`. `lower_bound` y `binary_search` requieren un arreglo ya ordenado. `find_index`, `min_index` y `max_index` devuelven `-1` cuando no existe resultado.
La ordenación requiere un orden débil estricto; el NaN de punto flotante no es una entrada válida para operaciones ordenadas. `binary_search` empareja valores equivalentes bajo `<`, por lo que las operaciones ordenadas no requieren `==`.

## API

| Función | Comportamiento |
| --- | --- |
| `std::algorithm::sort<T>(array<T> values)` | Ordena el arreglo en orden ascendente en el lugar. |
| `std::algorithm::reverse<T>(array<T> values)` | Invierte el arreglo en el lugar. |
| `std::algorithm::find_index<T>(array<T> values, T value)` | Devuelve el primer índice coincidente, o `-1`. |
| `std::algorithm::count<T>(array<T> values, T value)` | Cuenta los elementos coincidentes. |
| `std::algorithm::lower_bound<T>(array<T> values, T value)` | Devuelve la primera posición cuyo valor no es menor que `value`; la entrada debe estar ordenada. |
| `std::algorithm::binary_search<T>(array<T> values, T value)` | Comprueba si un arreglo ordenado contiene `value`. |
| `std::algorithm::fill<T>(array<T> values, T value)` | Asigna `value` a cada elemento en el lugar. |
| `std::algorithm::copy<T>(array<T> values)` | Devuelve un nuevo arreglo con los mismos elementos. |
| `std::algorithm::contains<T>(array<T> values, T value)` | Comprueba si algún elemento es igual a `value`. |
| `std::algorithm::equal<T>(array<T> left, array<T> right)` | Comprueba la igualdad de longitud y la igualdad elemento a elemento. |
| `std::algorithm::is_sorted<T>(array<T> values)` | Comprueba el orden ascendente. Los arreglos vacíos están ordenados. |
| `std::algorithm::min_index<T>(array<T> values)` | Devuelve el índice del primer mínimo, o `-1` para un arreglo vacío. |
| `std::algorithm::max_index<T>(array<T> values)` | Devuelve el índice del primer máximo, o `-1` para un arreglo vacío. |
| `std::algorithm::rotate<T>(array<T> values, int64 middle)` | Rota en el lugar de modo que el elemento en `middle` pase a ser el primero; `middle` puede ser `0` o `len(values)`. |
| `std::algorithm::shuffle<T>(array<T> values, array<unsigned int> engine)` | Aplica un barajado Fisher–Yates en el lugar usando el estado aleatorio propiedad del llamador. |

Los arreglos son valores de contenedor compartidos, por lo que las operaciones en el lugar actualizan el arreglo del llamador sin copiar sus elementos.

`find_index`, `count`, `lower_bound`, `min_index` y `max_index` devuelven `int64`. `lower_bound` puede devolver `len(values)`; el centinela de resultado ausente para `find_index`, `min_index` y `max_index` es `-1`. El argumento `middle` de `rotate` también es `int64`.


- [Fundamentos de la biblioteca estándar](foundation.md)

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/algorithm.md) · [de-DE](../../de-DE/standard-library/algorithm.md) · [es-ES](algorithm.md) · [fr-FR](../../fr-FR/standard-library/algorithm.md) · [it-IT](../../it-IT/standard-library/algorithm.md) · [ja-JP](../../ja-JP/standard-library/algorithm.md) · [ko-KR](../../ko-KR/standard-library/algorithm.md) · [pt-BR](../../pt-BR/standard-library/algorithm.md) · [ru-RU](../../ru-RU/standard-library/algorithm.md) · [zh-CN](../../zh-CN/standard-library/algorithm.md) · [zh-TW](../../zh-TW/standard-library/algorithm.md)
