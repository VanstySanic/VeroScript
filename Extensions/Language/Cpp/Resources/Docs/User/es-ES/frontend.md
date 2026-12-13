# Frontend de C++

`VeroScriptCppFrontend` analiza un subconjunto deliberadamente acotado de C++17 en un
AST público estable. Es la capa de declaraciones compartida por [BindGen](bindgen.md)
y [Transpiler](transpiler.md). Las construcciones no admitidas producen diagnósticos;
el frontend nunca las aproxima silenciosamente.

## Operaciones públicas

La cabecera pública expone:

- `ParseSource` y `ParseFile` para una unidad de traducción;
- `ParseFiles` y `MergeTranslationUnits` para un conjunto de declaraciones a nivel de proyecto;
- `MapTypeToVeroScript` y `ResolveTypeAliases` para el mapeo explícito de tipos y
  la resolución de alias;
- `EvaluateEnumValues` para la evaluación comprobada y portable de constantes de enumeración, y
  `TryGetEnumValueRange` para el rango representable del tipo subyacente;
- `GetFunctionIdentity`, `FormatDiagnostic` y `JoinTokens` para consumidores
  que necesiten utilidades estables de identidad y presentación.

`FParseOptions` controla si se aceptan includes y `#pragma`, si se rechazan
directivas de preprocesador desconocidas y si se pueden analizar cuerpos de funciones.
`FTypeMapOptions` controla las políticas explícitas para punteros sin procesar a
tipos de host conocidos, referencias rvalue, tipos de host o enumeración conocidos, parámetros de tipo
conocidos y alias utilizados cuando las declaraciones dependen de includes ignorados. Los consumidores
deben configurar estas políticas deliberadamente en lugar de tratar un análisis permisivo
como prueba de que la declaración es automáticamente enlazable o transpilable.

El AST preserva ubicaciones de código fuente, diagnósticos, espacios de nombres, acceso, nombres
cualificados, constructores, campos, funciones, enumeraciones, tipos base, clases de referencia,
cualificación cv de puntero y apuntado, y modificadores semánticos como
`constexpr`, `consteval`, `constinit` y `noexcept`. De este modo, los consumidores pueden
rechazar o preservar un modificador en lugar de perderlo durante el análisis.

## Superficie de C++ aceptada

El proveedor actual acepta espacios de nombres, alias `using Name = Type` y
`typedef Type Name` ordinarios, plantillas de clase/función/alias con parámetros de tipo y
argumentos de tipo por defecto al final, enumeraciones con ámbito y sin ámbito, clases y
estructuras, especificadores de acceso, campos, constructores, métodos, funciones libres,
variables globales, enteros de ancho fijo, cadenas estándar y contenedores estándar con un
equivalente en VeroScript. Los literales de cadena sin procesar ordinarios y `u8` se escanean con
sus delimitadores completos y se normalizan a literales UTF-8 escapados; las cadenas sin procesar anchas
se rechazan. Las listas simples de declaradores del mismo tipo como
`int A = 1, B = 2` se expanden, mientras que las listas mixtas de declaradores con puntero/referencia
siguen sin admitirse. Las declaraciones adelantadas con nombre se combinan con sus
definiciones.

Los constructores, destructores, métodos, operadores y definiciones tradicionales de
miembros de datos estáticos fuera de clase pueden emparejarse con declaraciones en modo
proyecto y suministrarse en un archivo de entrada distinto. Las definiciones cualificadas de funciones
y variables de espacio de nombres permanecen como declaraciones de espacio de nombres. Los atributos de C++17
en registros, enumeraciones, enumeradores, campos, funciones y parámetros
se conservan estructuralmente para las herramientas posteriores; no adquieren automáticamente
semántica de VeroScript.

Los inicializadores de enumeración admiten literales enteros y de carácter único portables,
enumeradores anteriores, paréntesis, operadores unarios, aritmética, desplazamientos,
operaciones a nivel de bits, literales booleanos, negación lógica y operadores relacionales y de igualdad.
La evaluación preserva los anchos y signos de literales enteros de la ABI de destino,
aplica las promociones enteras de C++, envuelve la aritmética sin signo y rechaza el desbordamiento
con signo y los conteos de desplazamiento inválidos. Los resultados deben caber en la representación pública
`int64` y en el tipo subyacente mapeado de la enumeración. Los desplazamientos de valores con signo
negativos y las expresiones de cortocircuito `&&`/`||` siguen sin admitirse.

Las enumeraciones sin ámbito sin tipo subyacente explícito conservan los tipos de los inicializadores
para las referencias a enumeradores anteriores; las enumeraciones con tipo fijo usan su tipo subyacente
con promoción entera. Los hosts MSVC deben usar `/Zc:enumTypes` (VS 2022 17.4 o
posterior) para enumeraciones sin tipo fijo que dependan de esta distinción, o bien asignar a esas enumeraciones
un tipo subyacente explícito. Esta opción está desactivada por defecto, incluso con
`/permissive-`; el SDK no modifica las opciones de compilación del host.

El límite del preprocesador es deliberadamente reducido: se aceptan `#pragma once`, includes,
guardas de cabecera convencionales de archivo completo y bloques o declaraciones `extern "C"`.
El preprocesamiento condicional general y las directivas desconocidas
se rechazan en lugar de analizarse como si todas las ramas estuvieran activas.

## Combinación de proyectos

La recopilación multiarchivo combina declaraciones externas compatibles y declaraciones adelantadas
con nombre. Rechaza definiciones duplicadas, rutas de entrada repetidas
y colisiones de enlazado interno. Los espacios de nombres anónimos se rechazan porque
aplanar entidades privadas de archivo cambiaría su visibilidad.

La combinación no es un enlazador. No elige una definición en función del orden de
entrada, ni renombra entidades internas, ni resuelve semánticas arbitrarias de propiedad y almacenamiento de C++.

## Exclusiones deliberadas

Se rechazan los parámetros de plantilla que no son de tipo, paquetes de parámetros, especializaciones, SFINAE,
conceptos, expresiones dependientes en tiempo de compilación, uniones, arrays de C, espacios de nombres
anónimos y directivas de preprocesador desconocidas. Se conservan las plantillas de clase/función/alias con
parámetros de tipo, incluidos los argumentos de tipo por defecto al final; se rechaza un parámetro sin valor por defecto después de uno con valor por defecto. Las declaraciones `friend` de tipo/función/miembro se conservan como declaraciones a nivel de registro,
pero se rechazan las definiciones `friend` en línea. Una política de punteros sin procesar puede admitir un
único puntero mutable a un tipo de host conocido; los punteros escalares,
los punteros cualificados cv, los punteros a `const` y los punteros multinivel siguen sin
admitirse. Las referencias rvalue no son adecuadas para la traducción automática de código fuente.

`std::shared_ptr<T>` no se borra a `T`; la propiedad compartida requiere un
adaptador explícito. `std::size_t` y `std::ptrdiff_t` se mapean según la
ABI de destino activa. Las funciones con `= default` se limitan a las firmas admitidas de miembros
especiales de C++17, y la cualificación cv del puntero/apuntado sigue formando parte
de la identidad de sobrecarga.

La búsqueda de tipos examina primero el ámbito de declaración y admite nombres cualificados relativos y nombres absolutos `::`. Los tipos de usuario declarados tienen prioridad sobre mapeos de conveniencia como `string` y `vector`; los tipos cualificados sin resolver producen errores.

Los registros, enumeraciones y parámetros de plantilla enlazados tienen prioridad sobre alias exteriores.
Para la resolución manual de alias, utiliza la sobrecarga de tres argumentos de `ResolveTypeAliases`
con `KnownHostTypes`, `KnownEnumTypes` y `KnownTypeParameters` en sus opciones de búsqueda.

Un `FType::DeclarationScope` vacío denota el ámbito global y permanece sin cambios
durante la sustitución de alias. `FBaseType::Type` conserva tipos base estructurados,
incluidos sus ámbitos de búsqueda y argumentos de plantilla. `bQualifyNamedTypes` solicita
nombres absolutos de tipos de usuario para la emisión de código fuente; su valor por defecto mantiene los nombres canónicos del catálogo.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/frontend.md) · [de-DE](../de-DE/frontend.md) · [es-ES](frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](../it-IT/frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](../pt-BR/frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
