# Normas de código VeroScript (provisional)

Ámbito de aplicación: [desarrollo y contribución al proyecto VeroScript](README.md).

La disposición de tipos y la agrupación lógica de VeroScript toman como referencia [CPP.md](CPP.md). Este documento define únicamente las convenciones de VeroScript que pueden establecerse con certeza por ahora; los detalles específicos del lenguaje o del formateador se añadirán más adelante.

## Formato

- `else`, `else if`, `catch`, `finally` y el `while` final de `do…while` van en una nueva línea según las reglas de salto de línea de [GENERAL.md](GENERAL.md); la llave de apertura del bloque también va en una nueva línea alineada con la cláusula.
- Cada nivel lógico utiliza un carácter Tab real, con un ancho de visualización predeterminado de cuatro columnas, conforme a las reglas de sangría de [GENERAL.md](GENERAL.md).
- Espacios de nombres, tipos, métodos, condicionales, bucles y ámbitos locales aumentan un nivel de sangría en cada nivel anidado.
- La llave de apertura va en su propia línea y la llave de cierre se alinea con su declaración o sentencia de control correspondiente.
- Los condicionales y bucles con cuerpo ejecutable usan llaves. La única excepción es una sentencia guarda de una sola línea cuyo cuerpo contiene únicamente un `return` directo; no puede combinarse con cadenas `else`, registro, limpieza ni otras sentencias.
- Todo `switch` debe tener `default`. El cuerpo habitual de cada `case` y `default` va en un ámbito independiente con llaves; solo puede omitirse el bloque cuando la rama contiene únicamente un `return` directo que finaliza el método actual sin ninguna otra sentencia.
- Un `fallthrough;` explícito debe ser la última sentencia directa de la etiqueta y colocarse después del bloque de llaves de esa rama, sin quedar anidado dentro de bloques, condicionales ni bucles. Aquí prevalece la restricción del lenguaje; el resto del cuerpo ejecutable sigue yendo en su ámbito independiente.
- Las declaraciones de tipo `class`, `struct`, `interface` y `enum` terminan con punto y coma.

## Disposición de tipos

Orden dentro de un tipo:

1. Relaciones de tipo y alias;
2. Secciones `public`, `protected` y `private`, en ese orden;
3. Métodos heredados dentro de cada sección;
4. Tipos internos en orden `enum` → `struct` → otros tipos → `class`;
5. Métodos propios del tipo;
6. Variables miembro.

- Organiza los métodos heredados o de interfaz en el orden de herencia de las bases o interfaces; cuando convenga, usa marcadores emparejados `//~ Begin <Name> Interface` / `//~ End <Name> Interface` para delimitar los bloques.
- Cuando un mismo archivo contenga varios tipos de nivel superior sin conflictos de dependencia de tipo completo, ordénalos también como `enum` → `struct` → otros → `class`.
- Esta norma no regula por ahora declaraciones adelantadas en VeroScript: aún no se ha confirmado que la sintaxis nativa del lenguaje las admita. No introduzcas declaraciones adelantadas en VeroScript solo porque existan en la norma de C++; se añadirán por separado si se confirma la sintaxis.

## Nomenclatura y comentarios

- Tipos e interfaces usan `PascalCase`; funciones, campos, parámetros y variables locales usan `lowerCamelCase`.
- Los comentarios siguen [GENERAL.md](GENERAL.md): explican características del lenguaje, restricciones, propiedad o el propósito de un ejemplo, sin repetir el significado obvio del código.
- Los nombres públicos de la biblioteca estándar y de enlaces del anfitrión forman parte de la superficie de compatibilidad; cualquier cambio de nombre requiere evaluación independiente.

## Longitudes e índices

La longitud de colecciones, los índices lineales, el inicio y recuento de porciones (*slices*) y las capacidades usan `int64`. Las claves de `map` y los ID de tareas conservan su tipo declarado; ampliar los recuentos a 64 bits no debe ensanchar de forma colateral tipos de API no relacionadas. Antes de convertir a `size_t` nativo o a un índice de backend más estrecho, comprueba signo y rango. Cuando se necesite `int`, usa conversiones de estrechamiento con comprobación de rango y conserva los límites de asignación y los valores centinela públicos que indican ausencia de resultado. Al modificar estos contratos, actualiza en sincronía las declaraciones de la biblioteca estándar, la documentación y las pruebas de regresión.

## Pendiente de complementar

Más adelante pueden añadirse reglas sobre orden de `import`, uso del espacio de nombres estándar, excepciones, referencias, concurrencia, comportamiento del formateador y reglas de publicación de ejemplos.
