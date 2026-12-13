# Espacios de nombres

Los espacios de nombres organizan los nombres y evitan colisiones entre distintas áreas de un script. Un espacio de nombres puede contener variables, funciones, estructuras, clases, interfaces, enumeraciones y otras declaraciones.

## Declaración y cualificación de nombres

Declara un espacio de nombres con `namespace` y accede a sus miembros con `::`:

```VeroScript
namespace Util
{
	int Seed = 10;

	int next_seed()
	{
		Seed = Seed + 1;
		return Seed;
	}
}

int current = Util::Seed;
int next = Util::next_seed();
```

Los nombres cualificados hacen explícito el espacio de nombres propietario. Usa `::` para miembros de espacio de nombres, miembros de tipo, miembros de enumeración y miembros estáticos (`.` está reservado para el acceso a valores o instancias):

```VeroScript
enum class State
{
	Ready,
	Running
};

State state = State::Running;
```

## Cualificación global

Un `::` inicial comienza explícitamente la búsqueda de nombres en el ámbito global o raíz:

```VeroScript
int GlobalValue = 3;

namespace Feature
{
	int GlobalValue = 9;

	int read_root_value()
	{
		return ::GlobalValue;
	}
}
```

El cualificador de raíz omite el espacio de nombres actual, los alias locales y la reserva de `using namespace`. Usa `::Name` cuando te refieras intencionadamente a una declaración de raíz en lugar de una declaración encontrada mediante la búsqueda léxica ordinaria. También puede cualificar un tipo o espacio de nombres de nivel raíz, y se acepta en `using namespace ::Name`.

## Espacios de nombres anónimos

`namespace { ... }` declara un espacio de nombres anónimo. En VeroScript, es un grupo de declaraciones transparente: no crea un espacio de nombres sintético ni proporciona enlace de unidad de traducción al estilo de C++. Sus miembros permanecen en el espacio de nombres circundante.

En el ámbito global, los miembros de un espacio de nombres anónimo pueden usarse sin ninguna cualificación adicional:

```VeroScript
namespace
{
	int transparent_helper()
	{
		return 40;
	}
}

int main()
{
	print(transparent_helper() + 2);
	return 0;
}
```

La misma regla se aplica dentro de un espacio de nombres con nombre. Los miembros conservan la cualificación del espacio de nombres envolvente:

```VeroScript
namespace Outer
{
	namespace
	{
		int nested_helper()
		{
			return 9;
		}
	}
}

int main()
{
	print(Outer::nested_helper());
	return 0;
}
```

Un espacio de nombres anónimo no cambia la exportación ni la visibilidad del módulo. Exporta declaraciones individuales cuando otro módulo deba usarlas; utiliza un espacio de nombres anónimo cuando una agrupación transparente mejore la organización del código fuente.

## El espacio de nombres estándar

Los contenedores integrados, los tipos utilitarios de valor y las funciones públicas del entorno de ejecución tienen una escritura recomendada bajo el espacio de nombres reservado `std`:

```VeroScript
import "string.vs";

std::array<int> values = {1, 2, 3};
std::optional<int> selected = std::optional<int>(values[0]);
std::print(std::format("selected: {}", selected.get()));
```

Las escrituras globales existentes como `array`, `optional`, `print` y `format` se mantienen como alias de compatibilidad. `std::` se resuelve en tiempo de compilación y no añade despacho en VM ni en JIT. Las funciones de biblioteca en código fuente como `std::sqrt` siguen requiriendo su importación normal de módulo; la cualificación no omite `import`/`export`. El espacio de nombres global `std` está reservado y los scripts no pueden extenderlo. `std::` y `::std::` explícitos se resuelven directamente a las declaraciones estándar y permanecen aislados de tipos o funciones del usuario con el mismo nombre corto.

Un espacio de nombres organiza los nombres, pero no cambia automáticamente su estado de exportación. Que una declaración sea visible fuera de su módulo sigue estando controlado por las reglas de `export` del módulo.

Consulta [El espacio de nombres `std`](standard-namespace.md) para ver las tablas completas de alias de tipos y funciones.

## Uso de un espacio de nombres

`using namespace` hace disponibles los miembros directos de un espacio de nombres en el ámbito contenedor:

```VeroScript
namespace MathTools
{
	int base = 2;
}

using namespace MathTools;

int value = base + 3;
```

La directiva afecta a su ámbito contenedor y al código que la sigue. No reexporta nombres ni afecta a espacios de nombres hermanos. Mantén la cualificación completa cuando los nombres puedan colisionar:

```VeroScript
int value = MathTools::base + 3;
```

Usa espacios de nombres para establecer límites estables de nombres. Usa un `import` de módulo cuando el objetivo sea traer declaraciones desde otro archivo fuente.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/namespaces.md) · [de-DE](../../de-DE/language-basics/namespaces.md) · [es-ES](namespaces.md) · [fr-FR](../../fr-FR/language-basics/namespaces.md) · [it-IT](../../it-IT/language-basics/namespaces.md) · [ja-JP](../../ja-JP/language-basics/namespaces.md) · [ko-KR](../../ko-KR/language-basics/namespaces.md) · [pt-BR](../../pt-BR/language-basics/namespaces.md) · [ru-RU](../../ru-RU/language-basics/namespaces.md) · [zh-CN](../../zh-CN/language-basics/namespaces.md) · [zh-TW](../../zh-TW/language-basics/namespaces.md)
