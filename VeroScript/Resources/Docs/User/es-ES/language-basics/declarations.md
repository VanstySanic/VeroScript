# Alias de tipo y declaraciones especiales

VeroScript admite alias de tipo y utiliza `= default` o `= delete` para hacer explícito el estado de constructores, destructores, métodos, operadores y funciones libres.

## Alias de tipo

Usa `using` para dar otro nombre a un tipo existente:

```VeroScript
using Ints = array<int>;
using Scores = map<string, int>;

Ints values = Ints{1, 2, 3};
Scores scores = Scores();
```

`typedef` también se admite para alias de tipo:

```VeroScript
typedef array<string> Names;
Names names = Names();
```

Un alias de tipo no crea un nuevo tipo en tiempo de ejecución. Un alias puede declararse en ámbito de módulo o en un bloque local; un alias local solo es visible en su ámbito.

## Exportación de alias

Usa `export using` o `export typedef` en ámbito de módulo, incluso dentro de un espacio de nombres. `export using` emplea la escritura `Alias = Type`, mientras que `export typedef` emplea la escritura `Type Alias`. Un alias ordinario permanece privado a su módulo; un alias local permanece local. Los importadores pueden usar un alias exportado con su cualificación de espacio de nombres. `export import` reenvía los alias exportados sin exponer los alias privados. `using namespace` afecta a la búsqueda únicamente en su módulo o ámbito contenedor; `export using namespace` se rechaza.

Guarda esto como `aliases.vs`:

```VeroScript
namespace Measures
{
	export using Count = int;
	export typedef string Label;
	using InternalCount = int;
}
```

```VeroScript
import "aliases.vs";

int main()
{
	Measures::Count count = 42;
	Measures::Label label = "total";
	print(count);
	return 0;
}
```

Guarda el consumidor como `main.vs` y ejecuta `veroscript main.vs`; imprime `42`. En su lugar puede importarse una fachada que contenga `export import "aliases.vs";`. Para distribuir una biblioteca binaria, ejecuta `veroscript --emit-package aliases.vslib aliases.vs` y cambia después la importación del consumidor a `"aliases.vslib"`.

## Declaraciones predeterminadas

Un constructor o destructor puede usar `= default` para solicitar una implementación generada por el compilador:

```VeroScript
struct Token
{
	int value = 7;

	Token() = default;
	~Token() = default;
};
```

La construcción predeterminada combina los valores predeterminados de los campos con las reglas predeterminadas normales del tipo. Escribir `= default` hace explícita la intención de generar la implementación y mantiene visible la declaración en la interfaz del tipo.

## Declaraciones eliminadas

Usa `= delete` para conservar una firma mientras prohíbes explícitamente esa forma de llamada:

```VeroScript
struct Token
{
	Token() = default;
	Token(string text) = delete;

	int read() const
	{
		return 7;
	}
	int read(string mode) const = delete;
};
```

Llamar a un constructor, método, operador o función eliminados produce un diagnóstico de compilación. Las declaraciones eliminadas son útiles para rechazar llamadas implícitas no deseadas o sobrecargas incorrectas; no crean una función vacía en tiempo de ejecución.

`= default` y `= delete` forman parte de la declaración y no pueden combinarse con un cuerpo de función. Las funciones virtuales y las ranuras de interfaz deben seguir cumpliendo las reglas de herencia e implementación.

## Alias de tipo genéricos (0.5.1)

A partir de 0.5.1, `typedef` utiliza la escritura de estilo C `typedef Type Alias;` (la forma heredada `typedef Alias = Type;` informa un diagnóstico de migración). Tanto `using` como `typedef` admiten alias de tipo genéricos a nivel de módulo y de espacio de nombres (`template<typename T> using Boxed = shared<T>;` o `template<typename T> typedef array<T> List;`), incluidos argumentos de tipo predeterminados, deducción de argumentos, comprobación de recursión y exportación en `.vslib`.

## Especificadores de tipo de expresión (`decltype`)

`decltype(expr)` puede utilizarse en cualquier lugar donde se espere un nombre de tipo, incluidas declaraciones de variables, tipos de retorno finales y alias de tipo sin referencia. Su operando no se evalúa (no se ejecutan efectos secundarios), y encerrar entre paréntesis una expresión lvalue (`decltype((x))`) produce un tipo de referencia (`T&` o `const T&`). Los alias de tipo ordinarios siguen prohibiendo tipos de referencia sin procesar; usa `std::traits::remove_reference_t<decltype((x))>` cuando sea necesario eliminar una referencia.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/declarations.md) · [de-DE](../../de-DE/language-basics/declarations.md) · [es-ES](declarations.md) · [fr-FR](../../fr-FR/language-basics/declarations.md) · [it-IT](../../it-IT/language-basics/declarations.md) · [ja-JP](../../ja-JP/language-basics/declarations.md) · [ko-KR](../../ko-KR/language-basics/declarations.md) · [pt-BR](../../pt-BR/language-basics/declarations.md) · [ru-RU](../../ru-RU/language-basics/declarations.md) · [zh-CN](../../zh-CN/language-basics/declarations.md) · [zh-TW](../../zh-TW/language-basics/declarations.md)
