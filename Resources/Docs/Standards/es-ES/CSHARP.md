# Normas de código C# (provisional)

Ámbito de aplicación: [desarrollo y contribución al proyecto VeroScript](README.md).

C# sigue los principios generales de [GENERAL.md](GENERAL.md) y adopta la filosofía estructural de [CPP.md](CPP.md) («primero relaciones, luego tipos, después métodos y por último datos»); en los aspectos en que la sintaxis de C# no se corresponda directamente, prevalece este documento.

## Formato

- `else`, `else if`, `catch`, `finally` y el `while` final de `do…while` van en una nueva línea según las reglas de salto de línea de [GENERAL.md](GENERAL.md); la llave de apertura del bloque también va en una nueva línea alineada con la cláusula.
- Cada nivel lógico usa un carácter Tab real, con un ancho de visualización predeterminado de cuatro columnas, conforme a las reglas de sangría de [GENERAL.md](GENERAL.md).
- Los tipos, métodos, propiedades, ramas de control y `switch` que usen cuerpo de bloque utilizan la misma disposición Allman de llaves que C++.
- Los miembros, descriptores de acceso de propiedades y asignaciones locales que consistan en una única expresión directa y legible pueden usar cuerpos con expresión `=>`; un cuerpo con expresión no debe ocultar lógica de varios pasos, gestión de recursos, registro ni flujo de control complejo. Cuando haya varios pasos, usa un bloque Allman.
- Todos los `if`, `else`, bucles, `using`, `lock`, `try`, `catch` y `finally` con cuerpo ejecutable usan llaves.
- La única excepción es una sentencia guarda de una sola línea cuyo cuerpo sea únicamente un `return` o `return <expresión>` directo; esta excepción no puede combinarse con cadenas `else`, registro, limpieza ni otras sentencias. `break`, `continue`, `throw` y el resto de ramas usan siempre llaves.
- Toda sentencia `switch` debe tener `default`. Las expresiones `switch` deben cubrir completamente su entrada: cuando el compilador no pueda demostrar que los patrones anteriores son exhaustivos, debe incluirse el brazo comodín `_`; si los patrones anteriores ya son exhaustivos (y añadir `_` sería inalcanzable), no lo añadas por formalismo. El manejo de valores desconocidos debe ser explícito y no depender de fallos ambiguos en tiempo de ejecución.
- El cuerpo de cada etiqueta `case` y `default` usa un ámbito independiente con llaves; no dependas de *fallthrough* implícito. Cuando se comparta lógica de forma intencionada, indícalo con un comentario adyacente. La única excepción es cuando la única ruta de ejecución de la etiqueta sea un `return` o `return <expresión>` directo que finaliza el método actual, sin registro, limpieza, declaraciones locales, condicionales ni otras sentencias.
- Las directivas de preprocesador como `#if` mantienen el mismo nivel lógico que el código que envuelven, sin añadir sangría adicional.

## Disposición de tipos

Se recomienda organizar los tipos en el orden siguiente:

1. Los atributos van siempre inmediatamente junto a su destino; la lista de clase base e interfaces va junto a la declaración del tipo;
2. Los miembros con modificadores de acceso siguen el orden general `public` → `protected internal` → `protected` → `internal` → `private protected` → `private`, manteniendo en lo posible una única sección continua por nivel de accesibilidad;
3. En cada sección, primero van los `override` y las implementaciones de interfaces; las implementaciones explícitas de interfaz no llevan modificador de acceso y se colocan al principio del bloque de implementación correspondiente siguiendo el orden de herencia de interfaces;
4. Después van los tipos anidados en orden `enum` → `struct`/`record struct` → otros tipos → `class`/`record`;
5. A continuación los miembros propios del tipo: constructores, métodos, propiedades y eventos;
6. Por último los campos. Los campos no deben intercalarse entre métodos, propiedades ni tipos anidados.

- Agrupa las implementaciones explícitas de interfaz por interfaz; cuando haya varios miembros o no resulte obvio, usa comentarios emparejados `//~ Begin <Name> Interface` y `//~ End <Name> Interface`.
- No intercales bloques de implementación de interfaces, clase base y miembros propios del tipo.
- Mantén un orden rastreable entre las declaraciones de miembros y su implementación en archivos extensos; los tipos auxiliares locales o métodos estáticos auxiliares privados pueden situarse donde mejor favorezcan la lectura.
- `file` solo se aplica a tipos de nivel superior locales de archivo y no es una sección de acceso de miembro; no participa en la ordenación anterior. Las clases genéricas y estructuras genéricas se clasifican respectivamente en `class` y `struct`, no en «otros tipos».

## Comentarios y nomenclatura

- Comenta tipos, métodos, propiedades y campos solo cuando quien los usa necesite conocer semántica, propiedad, hilos, excepciones o restricciones de protocolo.
- Usa comentarios de documentación XML en API públicas para contratos no evidentes; usa `//` para notas internas breves.
- Mantén la nomenclatura habitual de .NET: `PascalCase` para tipos y miembros, `camelCase` para parámetros y variables locales, y `_camelCase` para campos privados.
- Los campos de ABI nativa, JSON y protocolo conservan su nombre contractual externo; no rompas la compatibilidad por uniformidad de nomenclatura interna.

## Pendiente de complementar

Más adelante pueden añadirse reglas concretas sobre anulabilidad (*nullable*), asincronía/cancelación, liberación de recursos, ViewModels de Avalonia, pruebas y analizadores.
