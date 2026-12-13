# Normas de código Python (provisional)

Ámbito de aplicación: [desarrollo y contribución al proyecto VeroScript](README.md).

Python sigue los principios de estructura, comentarios y documentación mínima necesaria de [GENERAL.md](GENERAL.md). Como Python carece de llaves y modificadores de acceso, el orden de declaración en módulos y clases expresa la jerarquía equivalente.

## Formato

- Cada nivel lógico utiliza un carácter Tab real, con un ancho de visualización predeterminado de cuatro columnas, conforme a las reglas de sangría de [GENERAL.md](GENERAL.md).
- [El analizador léxico de Python expande los caracteres Tab a múltiplos de ocho columnas](https://docs.python.org/3/reference/lexical_analysis.html#indentation), con independencia del ancho de visualización del editor. La sangría jerárquica de bloques usa siempre Tab; durante una migración, conserva los límites originales de bloque sin sustituir mecánicamente por columnas en pantalla.
- El cuerpo de cada `class`, `def`, condicional, bucle, `try` y gestor de contexto debe estar correctamente indentado; no uses sentencias compuestas en una sola línea para comprimir lógica.
- Las ramas ejecutables de `if`, `for`, `while`, `try`, etc. deben usar bloques indentados independientes; Python no aplica la excepción de C++ para sentencias guarda `return` de una línea.
- Al usar `match` para ramificación de tipo `switch`, incluye siempre `case _` como rama predeterminada; esa rama debe gestionar explícitamente las entradas desconocidas o no admitidas.
- Mantén las importaciones condicionales o ramas de versión en la misma región lógica que el código que controlan, sin fragmentar un bloque semántico completo.

## Disposición de módulos y tipos

Orden recomendado para módulos:

1. Docstring del módulo e importaciones `__future__`;
2. Importaciones de la biblioteca estándar, de terceros y de este proyecto;
3. Constantes, alias de tipos y protocolos;
4. `Enum`;
5. `dataclass` u otros tipos de datos;
6. Otros tipos auxiliares;
7. Clases;
8. Funciones de módulo y punto de entrada de línea de comandos.

Orden recomendado para clases:

1. Constantes de clase y tipos de nivel de clase;
2. Métodos requeridos por herencia o protocolos;
3. `Enum`, tipos de datos, otros tipos y clases internas;
4. `__init__`, constructores alternativos, métodos públicos y propiedades;
5. Métodos auxiliares protegidos y privados;
6. Variables de clase; el estado de instancia se inicializa de forma centralizada en `__init__`, sin añadir atributos dispersos entre métodos.

- Agrupa las implementaciones de múltiples clases base o protocolos según el orden de la lista de herencia; cuando convenga, usa comentarios emparejados al estilo `#~ Begin <Name> Interface` / `#~ End <Name> Interface`, o comentarios breves más idiomáticos en Python.
- La nomenclatura sigue las convenciones de Python: `snake_case` para módulos, funciones y variables; `PascalCase` para clases; `UPPER_SNAKE_CASE` para constantes; y prefijo de guion bajo para implementación interna.

## Comentarios

- Usa docstrings para contratos no evidentes en módulos, clases públicas y funciones públicas.
- Usa `#` para explicaciones locales del porqué, sin repetir lo que ya indica el nombre de la variable o función.
- Usa anotaciones de tipo para expresar entradas públicas, salidas y estructuras de datos complejas; el grado de exigencia podrá detallarse más adelante.

## Pendiente de complementar

Más adelante pueden añadirse reglas sobre excepciones, E/S de archivos, rutas, fronteras de seguridad, marco de pruebas, formateadores y comprobación estática de tipos.
