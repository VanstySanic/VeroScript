# 07: Módulos, importaciones y el preprocesador

Cuando un programa abarca más de un archivo, los módulos organizan las dependencias y las API públicas. El preprocesador selecciona código fuente antes de la compilación. Este tutorial comienza con una implementación privada y exporta únicamente la función que otros archivos necesitan.

## Paso 1: crear un módulo

Crea `math_utils.vs`:

```VeroScript
export int square(int value)
{
	return value * value;
}

int hidden_value()
{
	return 99;
}
```

`export` hace que `square` forme parte de las declaraciones públicas del módulo. `hidden_value` es privada del módulo y no forma parte de la API pública de la biblioteca.

Crea `main.vs`:

```VeroScript
import "math_utils.vs";

int main()
{
	print(square(7));
	return 0;
}
```

Ejecuta ambos archivos desde el mismo directorio:

```powershell
veroscript --check main.vs
veroscript main.vs
```

## Paso 2: reexportar un módulo

Crea `facade.vs`:

```VeroScript
export import "math_utils.vs";
```

Ahora el punto de entrada puede importar únicamente la fachada:

```VeroScript
import "facade.vs";

int main()
{
	print(square(8));
	return 0;
}
```

Reexportar sigue exponiendo las declaraciones que exportó el módulo original; no hace pública a `hidden_value`.

## Paso 3: añadir una condición en tiempo de compilación

El preprocesador selecciona código fuente en tiempo de compilación; usa sentencias `if` ordinarias para decisiones en tiempo de ejecución:

```VeroScript
#define MESSAGE "development"

#ifdef RELEASE
#define MESSAGE "release"
#endif

int main()
{
	print(MESSAGE);
	return 0;
}
```

Define `RELEASE` en la línea de comandos:

```powershell
veroscript --check main.vs
veroscript -D RELEASE main.vs
```

Las macros se expanden antes de la compilación. Evita dar a las macros el mismo nombre que funciones, y usa una función real cuando la lógica sea sustancial.

## Paso 4: agrupar declaraciones con un espacio de nombres anónimo

Un espacio de nombres anónimo usa `namespace { ... }`. Agrupa declaraciones sin añadir cualificación adicional. En VeroScript es transparente; no crea un espacio de nombres sintético ni proporciona enlace interno al estilo de C++.

```VeroScript
namespace
{
	int local_helper()
	{
		return 6;
	}
}

int main()
{
	print(local_helper());
	return 0;
}
```

Dentro de un espacio de nombres con nombre, los miembros conservan el espacio de nombres envolvente:

```VeroScript
namespace Diagnostics
{
	namespace
	{
		int code()
		{
			return 200;
		}
	}
}

int main()
{
	print(Diagnostics::code());
	return 0;
}
```

Usa `export` en declaraciones individuales cuando otro módulo deba verlas. Un espacio de nombres anónimo por sí mismo no se exporta ni hace privadas las declaraciones.

## Ejercicios

1. Exporta una función `cube` y llámala desde el módulo principal.
2. Crea una fachada que reexporte tanto el módulo de cadenas como tu módulo matemático.
3. Añade una rama `#if` que imprima información adicional en una compilación de depuración.
4. Coloca una función auxiliar en un espacio de nombres anónimo dentro de un espacio de nombres con nombre y llámala mediante la cualificación envolvente.

Consulta [Módulos](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/modules.md), [Preprocesador](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/preprocessor.md) y [Espacios de nombres](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/namespaces.md). Los ejemplos distribuidos son [`examples/reexport_main.vs`](../../../../../VeroScript/Resources/Scripts/examples/reexport_main.vs) y [`examples/preprocessor.vs`](../../../../../VeroScript/Resources/Scripts/examples/preprocessor.vs).

Siguiente: [Cadenas, archivos y rutas](../standard-library/08-strings-files-and-paths.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/language/07-modules-and-preprocessor.md) · [de-DE](../../de-DE/language/07-modules-and-preprocessor.md) · [es-ES](07-modules-and-preprocessor.md) · [fr-FR](../../fr-FR/language/07-modules-and-preprocessor.md) · [it-IT](../../it-IT/language/07-modules-and-preprocessor.md) · [ja-JP](../../ja-JP/language/07-modules-and-preprocessor.md) · [ko-KR](../../ko-KR/language/07-modules-and-preprocessor.md) · [pt-BR](../../pt-BR/language/07-modules-and-preprocessor.md) · [ru-RU](../../ru-RU/language/07-modules-and-preprocessor.md) · [zh-CN](../../zh-CN/language/07-modules-and-preprocessor.md) · [zh-TW](../../zh-TW/language/07-modules-and-preprocessor.md)
