# Flujos aleatorios deterministas

Archivo de módulo: `random.vs`

```VeroScript
import "random.vs";

array<unsigned int> engine = std::random::make_engine(123u);
unsigned int bits = std::random::next_uint(engine);
double unit = std::random::next_double(engine); // [0, 1)
bool coin = std::random::next_bool(engine);
```

Cada motor es un estado independiente explícito. El módulo no tiene ningún generador global de proceso, por lo que las pruebas siguen siendo reproducibles y las sesiones independientes no compiten por estado compartido. `std::random::seed` restablece un motor existente. Una semilla cero se asigna a un estado fijo distinto de cero porque el estado todo ceros del algoritmo xorshift32 no puede avanzar.

Trate el `array<unsigned int>` de un elemento devuelto como un estado opaco y pase el mismo arreglo a las llamadas posteriores. Esta representación preserva el comportamiento de la biblioteca estándar en los backends de VM, AOT de C++, AOT de C# y AOT de Python.
No modifique directamente el elemento del arreglo: `std::random::next_uint` rechaza un estado cero, que `std::random::seed` puede reparar. Este generador no es adecuado para criptografía.

## API

| Función | Comportamiento |
| --- | --- |
| `std::random::make_engine(unsigned int seed)` | Crea un estado aleatorio independiente. Una semilla cero se reemplaza por el estado inicial documentado distinto de cero. |
| `std::random::seed(array<unsigned int> engine, unsigned int seed)` | Restablece el estado proporcionado, creando su elemento si el arreglo está vacío. |
| `std::random::next_uint(array<unsigned int> engine)` | Avanza el estado y devuelve un valor entero sin signo de 32 bits. |
| `std::random::next_bounded_uint(array<unsigned int> engine, unsigned int upper_exclusive)` | Devuelve un valor sin signo insesgado en `[0, upper_exclusive)`; el límite debe ser positivo. |
| `std::random::next_int(array<unsigned int> engine, int minimum, int maximum_exclusive)` | Devuelve un entero insesgado en `[minimum, maximum_exclusive)`; el rango debe ser no vacío. |
| `std::random::next_double(array<unsigned int> engine)` | Devuelve un valor en `[0, 1)`. |
| `std::random::next_double_range(array<unsigned int> engine, double minimum, double maximum_exclusive)` | Devuelve un valor en `[minimum, maximum_exclusive)`; el rango debe ser no vacío. |
| `std::random::next_bool(array<unsigned int> engine)` | Devuelve un valor booleano pseudoaleatorio. |

La operación de enteros acotados utiliza muestreo por rechazo en lugar de un
resto directo, de modo que los límites que no son potencias de dos no introducen sesgo de módulo.
Muestrea a partir de las `2^32-1` salidas distintas de cero que xorshift32 puede producir realmente. `std::random::next_double_range` requiere extremos finitos y estrictamente crecientes y vuelve a muestrear cuando el redondeo de punto flotante alcanza el límite superior exclusivo.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/random.md) · [de-DE](../../de-DE/standard-library/random.md) · [es-ES](random.md) · [fr-FR](../../fr-FR/standard-library/random.md) · [it-IT](../../it-IT/standard-library/random.md) · [ja-JP](../../ja-JP/standard-library/random.md) · [ko-KR](../../ko-KR/standard-library/random.md) · [pt-BR](../../pt-BR/standard-library/random.md) · [ru-RU](../../ru-RU/standard-library/random.md) · [zh-CN](../../zh-CN/standard-library/random.md) · [zh-TW](../../zh-TW/standard-library/random.md)
