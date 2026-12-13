# Normas de código TypeScript y JavaScript (provisional)

Ámbito de aplicación: [desarrollo y contribución al proyecto VeroScript](README.md).

TypeScript y JavaScript siguen los principios de agrupación en bloques, comentarios y documentación mínima necesaria de [GENERAL.md](GENERAL.md). Las siguientes reglas de salto de línea para cláusulas son obligatorias; el resto de la disposición de llaves sigue provisionalmente el estilo existente en cada módulo.

## Reglas provisionales actuales

- `else`, `else if`, `catch`, `finally` y el `while` final de `do…while` van en una nueva línea según las reglas de salto de línea de [GENERAL.md](GENERAL.md); la llave de apertura del bloque también va en una nueva línea alineada con la cláusula.
- Cada nivel lógico utiliza un carácter Tab real, con un ancho de visualización predeterminado de cuatro columnas, conforme a las reglas de sangría de [GENERAL.md](GENERAL.md).
- Agrupa tipos, funciones, condicionales, bucles y `switch` en bloques semánticos y evita compresiones innecesarias en una sola línea.
- Todo `switch` debe incluir `default`. La comprobación de exhaustividad de TypeScript puede implementarse dentro de `default`, pero no debe omitirse `default` por contar con comprobación estática; esa rama debe manejar explícitamente valores desconocidos.
- El cuerpo de cada etiqueta `case` y `default` usa un ámbito independiente con llaves; no dependas de *fallthrough* implícito. Cuando se comparta lógica de forma intencionada, indícalo con un comentario adyacente. La única excepción es cuando la única ruta de ejecución de la etiqueta sea un `return` directo que finaliza la función actual, sin mezclar otras sentencias.
- Todas las ramas de control deben usar llaves. La única excepción es una sentencia guarda de una sola línea cuyo cuerpo sea únicamente un `return` o `return <expresión>` directo; no puede combinarse con cadenas `else`, registro, limpieza ni otras sentencias.
- En el ámbito de módulo en TypeScript, ordena los tipos como `enum` → `interface` → `type`/otros alias de tipo → `class`; las interfaces genéricas y clases genéricas pertenecen a sus respectivas categorías. En JavaScript, donde no existen esas declaraciones de tipo, mantén un orden igualmente claro según relaciones de exportación y dependencias.
- El contenido de una clase toma como referencia el orden general de C++: alias/constantes relacionados, implementaciones heredadas o de interfaz, tipos internos, métodos y campos; los campos se colocan al final de su sección semántica de acceso correspondiente.
- Al implementar varias interfaces o bloques de adaptadores, usa comentarios emparejados `//~ Begin <Name> Interface` / `//~ End <Name> Interface` cuando ayude a la claridad.
- Los tipos, interfaces y clases exportados usan `PascalCase`; las funciones, campos, parámetros y variables locales usan `camelCase`; los campos de protocolos externos conservan su nombre contractual.
- La semántica de los datos públicos, errores y liberación de recursos debe expresarse mediante tipos o los comentarios necesarios.

## Pendiente de complementar

Más adelante podrán definirse reglas sobre estilo de llaves, comillas/puntos y comas/comas finales, `readonly`, cancelación asíncrona, ciclo de vida de recursos Wasm y requisitos de comprobación de tipos.
