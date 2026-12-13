# Normas de código C++

Ámbito de aplicación: [desarrollo y contribución al proyecto VeroScript](README.md).

Este archivo es la norma autoritativa actual para C++. Salvo que se indique explícitamente «recomendado» o «según necesidad», todas las reglas de este documento son reglas obligatorias de formato y estructura.

## 1. Sangría, ámbitos y llaves

- Cada nivel lógico utiliza un carácter Tab de sangría; espacios de nombres, tipos, métodos, condicionales, bucles, lambdas y ámbitos locales deben incrementar la sangría un nivel.
- La llave de apertura debe ocupar su propia línea y alinearse con la declaración o sentencia de control correspondiente:

  ```cpp
  void Process(const FRequest& Request)
  {
  	if (Request.bEnabled)
  	{
  		Execute(Request);
  	}
  }
  ```

- No es obligatorio dejar una línea en blanco tras la llave de apertura ni antes de la llave de cierre; las líneas en blanco solo separan bloques lógicos distintos.
- La llave de cierre se alinea con su llave de apertura correspondiente. `else`, `else if`, `catch` y el `while` final de `do` deben ir en una nueva línea alineada con la llave de cierre correspondiente; la llave de apertura de la cláusula también ocupa su propia línea:

  ```cpp
  if (bPrimary)
  {
  	HandlePrimary();
  }
  else
  {
  	HandleFallback();
  }
  ```

- Todas las ramas de control con cuerpo ejecutable deben usar llaves y un ámbito independiente, incluidos `if`, `else`, `for`, `while`, `do`, `for` por rango y cada `case` de `switch`.
- La única rama ejecutable que puede omitir llaves es una **sentencia guarda de una sola línea cuyo cuerpo contiene únicamente un `return` directo**:

  ```cpp
  if (!bInitialized) return;
  ```

  Esta excepción solo se aplica a `return;` o `return <expresión>;`, y no puede combinarse con cadenas `else`, limpieza, registro, asignaciones, condiciones de macro ni lógica anidada. `break`, `continue`, `throw`, `co_return` y cualquier rama con varias sentencias no son excepciones y deben usar un ámbito con llaves.

## 2. Disposición general de tipos

El contenido de un tipo se organiza en el orden siguiente. No escribas secciones vacías si no contienen elementos.

1. Al principio del tipo, según necesidad, declaraciones `friend`, `using`, `typedef` u otras relaciones y alias;
2. A continuación, las macros requeridas por el tipo, como `DECLARE_XXX`;
3. Las secciones de acceso en orden fijo: `public`, `protected`, `private`;
4. Dentro de cada sección de acceso, primero los métodos `override` heredados;
5. Después los tipos internos;
6. Luego los métodos propios del tipo;
7. Por último, las variables miembro.

Esqueleto recomendado:

```cpp
class FExample : public IBase, protected ISecondary
{
	friend class FExampleFactory;
	using FBase = IBase;

	DECLARE_EXAMPLE_TYPE(FExample)

public:
	//~ Begin IBase Interface
	virtual void Initialize() override;
	virtual void Shutdown() override;
	//~ End IBase Interface

	enum class EState
	{
		Idle,
		Running,
	};

	struct FOptions
	{
		bool bEnabled = false;
	};

	void Start(const FOptions& Options);

protected:
	//~ Begin ISecondary Interface
	virtual bool CanStart() const override;
	//~ End ISecondary Interface

	void NotifyStarted();

private:
	void ResetState();

	EState State = EState::Idle;
	FOptions Options;
};
```

### 2.1 Secciones de acceso

- `public`, `protected` y `private` deben aparecer en ese orden.
- Dentro de un tipo, cada nivel de acceso debe aparecer preferentemente en una única sección continua. Solo se permite repetir un especificador de acceso cuando el lenguaje, la expansión de macros o un límite semántico claro lo hagan estrictamente necesario, sin romper nunca el orden general.
- Las variables miembro van al final de la sección correspondiente a su nivel de acceso; no intercales datos entre métodos o tipos internos.

### 2.2 Métodos heredados

- En cada sección de acceso, los métodos `override` preceden a los métodos nuevos definidos por el propio tipo.
- Con varias clases base, agrupa de izquierda a derecha según la lista de herencia del tipo; dentro de cada base, sigue el orden de declaración de su interfaz.
- Cuando haya más de un método heredado, cuando la clase base no sea evidente o cuando su proximidad con métodos propios pueda causar confusión, utiliza marcadores emparejados:

  ```cpp
  //~ Begin ISerializable Interface
  virtual bool Serialize(FArchive& Archive) override;
  virtual bool Deserialize(FArchive& Archive) override;
  //~ End ISerializable Interface
  ```

- `Begin` y `End` deben ir emparejados con el mismo nombre exacto, usando el nombre de la clase base directa o interfaz. Si solo hay un método `override` obvio, omite el marcador según necesidad; no lo añadas mecánicamente a cada función.

### 2.3 Tipos internos

Dentro de una misma sección de acceso, los tipos internos se ordenan con la siguiente prioridad fija:

1. `enum`, `enum class`;
2. `struct`;
3. Otras declaraciones de tipo, como `union`, alias locales y tipos de objeto función;
4. `class`.

- Separa cada bloque de tipos internos con una línea en blanco; dentro de la misma categoría, ordénalos por dependencias y nombre para facilitar la lectura.
- Los `using` y `typedef` normales que pertenecen a la parte superior del tipo no deben desplazarse sin motivo a la sección de tipos internos. Solo los alias que dependan de tipos internos anteriores se colocan en «otras declaraciones de tipo».
- Si las dependencias de definición completa entran en conflicto con este orden, intenta primero resolverlas mediante declaraciones adelantadas; si es imprescindible alterar el orden, explica justo al lado el motivo de la dependencia de tipo completo.

## 3. Encabezados, declaraciones adelantadas y archivos de implementación

### 3.1 Encabezados y archivos de implementación bajo demanda

- Todo archivo `.h` propio de C++ comienza de forma fija con: las dos líneas de declaración SPDX de derechos de autor y licencia, una línea en blanco y `#pragma once`. Tras `#pragma once`, deja una línea en blanco antes de los `#include` u otras declaraciones.

  ```cpp
  // SPDX-FileCopyrightText: <copyright-holder>
  // SPDX-License-Identifier: MIT

  #pragma once

  #include <cstdint>
  ```

- `.inl` es un fragmento de implementación incluido, no equivale a un `.h`. También debe comenzar con las dos líneas de declaración SPDX seguidas de una línea en blanco, pero de forma predeterminada **no** lleva `#pragma once` ni requiere un `.cpp` emparejado; solo si se confirma que el archivo actúa como encabezado que solo puede incluirse una vez por unidad de traducción se usa `#pragma once` como en un `.h`.
- Un `.h` no exige un `.cpp` homónimo. Crea un `.cpp` organizado por responsabilidad solo cuando la implementación o la compilación requieran realmente una unidad de traducción independiente; no crees archivos de implementación vacíos para igualar el número de archivos o la simetría de directorios.
- Los encabezados que solo contienen declaraciones, definiciones de tipos, constantes, plantillas o definiciones `inline` pueden existir por sí solos. Las definiciones que deban ser visibles en el encabezado deben permanecer en él y no moverse al dividir archivos.
- Cuando se necesite un `.cpp`, colócalo en la ubicación de implementación del mismo módulo e incluye explícitamente el encabezado que implementa. Si no hay separación `Public/` y `Private/`, suele ir en el mismo directorio; si existe esa separación, colócalo en un subdirectorio semántico razonable dentro de `Private/`, sin necesidad de espejar exactamente la ruta relativa de `Public/`.
- Un `.cpp` que solo cumple una responsabilidad de implementación puede no tener un `.h` homónimo.
- Al limpiar `.cpp` vacíos existentes, comprueba su función real de compilación, registro, instanciación explícita o soporte de plataforma, y actualiza en sincronía las referencias de compilación.
- Los archivos de terceros y los autogenerados conservan su organización original.

### 3.2 Orden de declaración y definición

- Los métodos declarados en `.h` que se implementen en `.cpp` deben definirse en `.cpp` en el mismo orden en que aparecen declarados en `.h`.
- La agrupación también debe mantenerse coherente: el orden relativo de las interfaces heredadas y de los métodos públicos, protegidos y privados propios no debe alterarse en `.cpp`.
- Las funciones auxiliares en espacios de nombres anónimos, constantes locales de archivo y tipos exclusivos de implementación en `.cpp` pueden situarse antes de las definiciones de métodos; no alteran el orden relativo de las definiciones correspondientes al encabezado.
- Al añadir una declaración nueva, verifica al mismo tiempo la posición de su definición en `.cpp` en lugar de añadir todas las implementaciones al final del archivo.

### 3.3 Declaraciones adelantadas y múltiples tipos por encabezado

- Todas las declaraciones adelantadas siguen esta prioridad: `enum` → `struct` → otras declaraciones → `class`.
- Una declaración adelantada de `enum` debe usar una forma válida de *opaque-enum* en C++: `enum class EName;` o `enum EName : std::uint8_t;` con tipo subyacente explícito. No declares un `enum EName;` sin ámbito y sin tipo subyacente.
- Un mismo encabezado puede definir varios tipos de nivel superior; cuando no existan restricciones de dependencia de tipo completo, también se ordenan como: `enum` → `struct` → otras declaraciones → `class`.
- «Otras declaraciones de tipo» incluye `union`, alias `using`/`typedef` y alias de tipos de función. Las plantillas de clase se ordenan como `class` y las plantillas de estructura como `struct`; no agrupes mecánicamente todas las declaraciones `template` en «otras».
- Si una dependencia de tipo completo exige otro orden, intenta primero usar declaraciones adelantadas; si no se puede evitar, prevalece la dependencia y se añade una breve nota junto a ella.

### 3.4 Valores predeterminados de miembros y campos de bits booleanos

- Cuando una variable miembro necesite valor inicial y su estado predeterminado pueda expresarse de forma directa y clara en la declaración, proporciónalo en la declaración.
- Los valores que dependan de parámetros del constructor, del estado en tiempo de ejecución o del resultado de inicialización de otros miembros deben establecerse en la lista de inicialización del constructor; no escribas valores predeterminados fijos engañosos solo por cumplir esta regla.
- Para miembros booleanos que solo representan interruptores de estado, se benefician de almacenamiento compacto y no necesitan tomar su dirección, referencias, operaciones atómicas ni un diseño binario externo estable, usa preferentemente un campo de bits de 1 bit, por ejemplo: `uint8 bEnabled : 1;` (o `std::uint8_t bEnabled : 1;`). El ancho se escribe `: 1`; `uint8` es el tipo de almacenamiento, no el ancho en bits.
- El estándar mínimo actual del proyecto es C++17. En C++17 los campos de bits no admiten inicialización predeterminada en clase; si un campo de bits necesita un valor inicial distinto de cero o explícito, inicialízalo en la lista de inicialización del constructor. No escribas `uint8 bEnabled : 1 = true;` hasta migrar a un estándar del lenguaje que lo admita.

## 4. `switch` y ramas de ejecución

- Todo `switch` debe incluir `default`.
- `case` y `default` se alinean con el nivel de contenido del `switch`; las llaves del cuerpo de la etiqueta se indentan un nivel adicional y las sentencias internas otro nivel más:

```cpp
switch (Kind)
{
case EKind::First:
	{
		HandleFirst();
		break;
	}
case EKind::Second:
	{
		HandleSecond();
		break;
	}
default:
	{
		HandleUnknown();
		break;
	}
}
```

- Si la única ruta de ejecución de un `case` es un `return` o `return <expresión>` directo que finaliza el método actual, puede aplicarse la excepción de sentencia guarda de una línea de la sección 1; la etiqueta no puede contener registro, limpieza, declaraciones locales, condicionales ni otras sentencias. En todos los demás casos, tanto `case` como `default` deben usar el ámbito independiente con llaves mostrado arriba.
- Aunque `default` no realice ninguna acción funcional por diseño, debe conservar el ámbito con llaves y un `break` explícito. Añade un breve comentario en inglés solo cuando el motivo de no hacer nada no sea obvio por el contexto.
- No dependas de *fallthrough* implícito. Cuando sea necesario continuar al siguiente caso, usa la marca explícita permitida por el proyecto y explica el motivo.
- Salvo la excepción estricta de guarda `return` directo definida en la sección 1, todas las ramas ejecutables usan llaves.

## 5. Macros del preprocesador

- `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else` y `#endif` se indentan al **mismo nivel lógico** que el código que envuelven; las condiciones del preprocesador no añaden un nivel extra de sangría.
- El código envuelto por macros debe conservar su nivel original y legibilidad si se eliminan las macros:

  ```cpp
  void Initialize()
  {
  	#if WITH_DIAGNOSTICS
  	RegisterDiagnostics();
  	#endif

  	StartRuntime();
  }
  ```

- Las macros condicionales deben abarcar en lo posible bloques semánticos completos y no trocear una declaración o expresión individual en fragmentos difíciles de leer.
- Las macros emparejadas mantienen la misma sangría; `#endif` puede llevar un breve comentario con la condición cuando ayude a identificar bloques largos.
- Las declaraciones generadas mediante macros siguen el orden de disposición de tipos definido en este documento.

## 6. Comentarios y regiones

- Los comentarios de una línea usan `//` justo encima de la declaración o bloque descrito; los comentarios cortos al final de la línea solo se usan si no dificultan la lectura.
- Usa comentarios de documentación `/** ... */` para semántica de API multilínea, propiedad, hilos, condiciones de fallo o invariantes complejos.
- No repitas con comentarios lo que el nombre ya expresa claramente, como `// Gets the name` antes de `GetName()`.
- En las variables miembro que requieran explicación, prioriza unidades, propiedad, tiempo de vida, restricciones de hilos, condiciones de invalidación de caché o relación con otros campos.
- `//~ Begin <Name> Interface` y `//~ End <Name> Interface` se usan exclusivamente para bloques de interfaces heredadas; no deben usarse como encabezados de secciones de métodos comunes.
- Otros bloques grandes pueden llevar breves comentarios descriptivos, pero prioriza que la estructura se explique por sí sola mediante la disposición fija de esta norma.

## 7. Otras reglas recomendadas

- Actualmente no se impone un orden ni agrupación fija de `#include` en `.cpp` o `.h`; basta con seguir la legibilidad y restricciones de compilación del archivo actual. Las declaraciones adelantadas siguen la sección 3.3.
- Usa `nullptr` para punteros nulos y conversiones explícitas cuando una conversión pueda perder información.
- Expresa claramente en los comentarios de tipo o método la propiedad de recursos, los objetos que pueden ser nulos y los callbacks entre hilos.
- Las funciones vacías, implementaciones predeterminadas y parámetros ignorados intencionadamente deben expresar su intención de la forma más breve y legible posible; no crees variables locales sin sentido ni ámbitos vacíos por puro formalismo.

## 8. Temas pendientes de definir por el responsable de mantenimiento

Los siguientes temas aún no tienen reglas obligatorias y se incorporarán cuando el responsable de mantenimiento los defina: detalles de nomenclatura, plantillas/conceptos, estrategia de excepciones, estrategia de punteros inteligentes, marco de pruebas, herramienta de formateo y ancho de línea. El orden de `#include` queda expresamente sin regular por ahora.
