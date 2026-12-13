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

En su lugar, un campo no estático sin inicializador de declaración puede inicializarse en la lista de inicializadores del constructor:

```VeroScript
class Settings
{
public:
	const int version;

	Settings(int initial_version)
		: version(initial_version)
	{
	}
};
```

La lista solo puede nombrar campos de instancia directos. Las entradas de base directa en la lista de inicializadores del constructor se ejecutan primero; a continuación, las entradas de campos de esa lista se ejecutan en el orden de declaración de los campos, antes del cuerpo del constructor. Un campo con inicializador de declaración no puede aparecer también en la lista de inicializadores del constructor, y un campo no puede aparecer dos veces en ella. La asignación dentro del cuerpo del constructor sigue siendo una asignación ordinaria y, por lo tanto, no puede modificar un campo `const`. Los inicializadores de declaración y los campos omitidos de la lista siguen rigiéndose por las reglas existentes de construcción predeterminada.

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
