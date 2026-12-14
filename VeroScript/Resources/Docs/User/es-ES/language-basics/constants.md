# Constantes

Una constante es una variable o un miembro que no puede modificarse a través de su nombre declarado. VeroScript utiliza `const` para las constantes.

`const` proporciona acceso de solo lectura; no exige inicialización en tiempo de compilación. Usa [constexpr](../language-reference/constexpr.md) cuando un valor escalar compatible deba conocerse durante la compilación.

## Variables constantes

`const` puede usarse en variables locales y de nivel de módulo. Una constante debe inicializarse en su declaración:

```VeroScript
const int max_count = 100;

int main()
{
	const string product_name = "VeroScript";
	print(product_name);
}
```

Después de la inicialización, no se puede asignar a una constante a través de ese nombre:

```VeroScript
const int limit = 10;
// limit = 20; // Compile error.
```

La constante conserva el tipo escrito en su declaración. `const` no convierte el valor ni cambia su ámbito.

## Miembros constantes

Una estructura o una clase puede declarar un campo constante:

```VeroScript
class Settings
{
public:
	const int version = 1;
};
```

Un campo no estático (con o sin inicializador predeterminado de declaración) puede inicializarse o anularse en la lista de inicializadores del constructor:

```VeroScript
struct Settings
{
	const int version = 1;

	Settings()
	{
	}

	Settings(int initial_version)
		: version(initial_version)
	{
	}
};

int main()
{
	Settings a = Settings();
	Settings b = Settings(7);
	assert(a.version == 1 && b.version == 7);
	return 0;
}
```

La lista solo puede nombrar campos de instancia directos. Las entradas de base directa en la lista de inicializadores del constructor se ejecutan primero; a continuación, las entradas de campos de esa lista se ejecutan en el orden de declaración de los campos, antes del cuerpo del constructor. Cuando una lista de inicializadores de constructor inicializa explícitamente un campo que también tiene un valor predeterminado de declaración (mediante `x(expr)`, `x{expr}`, `x()` o `x{}`), se omite el valor predeterminado de declaración (se evalúa 0 veces); los campos omitidos siguen utilizando sus valores predeterminados de declaración. Un campo no puede aparecer dos veces en la misma lista de inicializadores. La asignación dentro del cuerpo del constructor sigue siendo una asignación ordinaria y, por lo tanto, no puede modificar un campo `const`.

## `const` de dos niveles y permisos de envoltorios

Para los tipos de valor (escalares y estructuras), el prefijo `const T` y el sufijo `T const` son equivalentes. Para los identificadores de clase (`class C`) y los envoltorios compartidos (`shared<T>` / `handle<T>`), el `const` externo y el `const` interno controlan permisos distintos:

| Declaración | ¿Puede revincular la ranura/envoltorio? | ¿Puede mutar el objeto/carga útil destino? | Notas |
| --- | --- | --- | --- |
| `C` | Sí | Sí | Ranura de identificador mutable y objeto mutable. |
| `const C` | Sí | No | La ranura de identificador puede revincularse; el objeto destino es de solo lectura. |
| `C const` | No | Sí | La ranura de identificador es fija; el objeto destino sigue siendo mutable. |
| `const C const` | No | No | Tanto la ranura de identificador como el objeto destino son de solo lectura. |
| `const shared<int>` | No | No | La ranura del envoltorio es de solo lectura; la carga útil entera no puede mutarse a través de esta ruta. |
| `const shared<C>` (o `const handle<C>`) | No | Sí | La ranura del envoltorio no puede revincularse a otra carga útil, mientras que el objeto mutable `C` interior sigue siendo escribible. |
| `shared<const C>` (o `handle<const C>`) | Sí | No | La ranura del envoltorio puede revincularse, mientras que el objeto `C` referenciado es de solo lectura. |
| `const shared<const C>` | No | No | Tanto la ranura del envoltorio como el objeto `C` referenciado son de solo lectura. |

Los tipos envoltorio no reenvían implícitamente el acceso a campos; accede a los campos mediante `.value.field` o `.get().field` (los métodos se reenvían según lo documentado).

## Funciones miembro `const`

Una función miembro puede usar `const` después de su lista de parámetros para indicar que no puede modificar el estado mutable del objeto actual:

```VeroScript
class Counter
{
public:
	int value = 0;

	int get() const
	{
		return value;
	}
};
```

Las funciones miembro constantes son adecuadas para consultas. Que una función miembro pueda llamarse depende de la constancia del objeto y del calificador `const` de la función.

### La excepción `mutable`

Un campo de instancia no estático puede marcarse como `mutable` cuando representa un estado de implementación que una consulta `const` tiene permitido actualizar, normalmente una caché:

```VeroScript
struct Label
{
	string source;
	mutable string cached;

	string text() const
	{
		if (cached == "")
		{
			cached = source;
		}
		return cached;
	}
};
```

Esta excepción se aplica únicamente al campo marcado. No hace que un objeto constante sea escribible en general ni hace que el acceso concurrente sea seguro. Un campo mutable no puede ser además `const`, `static` ni un campo de referencia.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/constants.md) · [de-DE](../../de-DE/language-basics/constants.md) · [es-ES](constants.md) · [fr-FR](../../fr-FR/language-basics/constants.md) · [it-IT](../../it-IT/language-basics/constants.md) · [ja-JP](../../ja-JP/language-basics/constants.md) · [ko-KR](../../ko-KR/language-basics/constants.md) · [pt-BR](../../pt-BR/language-basics/constants.md) · [ru-RU](../../ru-RU/language-basics/constants.md) · [zh-CN](../../zh-CN/language-basics/constants.md) · [zh-TW](../../zh-TW/language-basics/constants.md)
