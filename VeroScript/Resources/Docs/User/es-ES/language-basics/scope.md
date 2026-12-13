# Ámbito

El ámbito determina dónde es válido un nombre en el código fuente. Los ámbitos habituales en VeroScript incluyen módulo, espacio de nombres, función, bloque y miembro.

## Ámbito de bloque

Las llaves dentro de una función o sentencia de flujo de control crean un bloque. Una variable local es válida desde su declaración hasta el final de su bloque envolvente:

```VeroScript
int main()
{
	int outer = 1;

	if (outer > 0)
	{
		int inner = 2;
		print(outer);
		print(inner);
	}

	// inner is out of scope here.
	print(outer);
}
```

Un bloque interno puede acceder a nombres ya declarados en un bloque externo. Un bloque externo no puede acceder a variables locales declaradas en un bloque interno.

## Ámbito de función

Los parámetros de función y las variables locales pertenecen al ámbito de la función. Distintas funciones pueden usar el mismo nombre local; cada declaración es independiente:

```VeroScript
void first()
{
	int value = 1;
	print(value);
}

void second()
{
	int value = 2;
	print(value);
}
```

## Ámbito de módulo

Las variables, funciones y tipos declarados en el nivel superior pertenecen al módulo actual. Las declaraciones que no se exportan normalmente solo están disponibles dentro del módulo; las declaraciones exportadas pueden ser utilizadas por otros módulos según las reglas de importación.

## Ámbito de espacio de nombres

Un espacio de nombres sitúa declaraciones en un rango de nombres separado:

```VeroScript
namespace math
{
	int add(int left, int right)
	{
		return left + right;
	}
}

int main()
{
	print(math::add(1, 2));
}
```

Los miembros de un espacio de nombres pueden accederse con `.` o `::`. Un espacio de nombres no sustituye a un módulo: los módulos organizan importaciones de archivos y paquetes, mientras que los espacios de nombres organizan nombres de declaraciones.

### Nombres cualificados desde la raíz

Un `::` inicial comienza la búsqueda en el ámbito global o raíz:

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

`::GlobalValue` no recurre al espacio de nombres actual, a un alias de tipo local ni a una directiva `using namespace`. Usa esta forma cuando la declaración en la raíz sea intencionada. La misma cualificación de raíz puede usarse al nombrar un tipo o espacio de nombres de nivel raíz, y `using namespace ::Name` es válido.

## Ámbito de miembro

Los campos y métodos en una estructura, clase o interfaz pertenecen al ámbito de miembros del tipo. El acceso está restringido por `public`, `protected` y `private`:

```VeroScript
class Counter
{
private:
	int value = 0;

public:
	int get()
	{
		return value;
	}
};
```

Las funciones miembro pueden usar `this` para acceder al objeto actual. Los miembros estáticos no dependen de una instancia concreta de objeto y tienen reglas de acceso distintas.

## Ocultación de nombres

Un ámbito interno puede declarar el mismo nombre que un ámbito externo. La declaración interna oculta entonces la declaración externa. Evita el sombreado innecesario porque dificulta la lectura de la búsqueda de nombres.


## Tipos anidados y locales

Los tipos pueden declarar clases, estructuras, interfaces, enumeraciones y alias de tipo anidados. Usa `Outer::Inner`; cada segmento genérico proporciona sus propios argumentos, por ejemplo `Outer<int>::Inner<string>`. Un tipo anidado público está disponible a través de un tipo externo exportado. Las rutas privadas o protegidas y los alias públicos utilizan comprobaciones de acceso ordinarias.

Los bloques ejecutables pueden declarar tipos locales. Sus nombres son visibles desde la declaración hasta el final del bloque; otro bloque puede ocultarlos. Los tipos locales pueden usar tipos visibles, alias, constantes de enumeración y parámetros genéricos. No capturan variables envolventes ni un `this` externo. Pasa un objeto explícitamente para acceder a sus miembros de instancia. Los miembros estáticos mantienen un almacenamiento por tipo concreto e instancia de ejecución.

```VeroScript
class Outer<T>
{
public:
	struct Inner<U>
	{
		T key;
		U value;
	};
};

void main()
{
	Outer<int>::Inner<string> item = Outer<int>::Inner<string>();
	item.key = 7;
	item.value = "saved";
	struct Result
	{
		int count = 1;
	};
	Result result = Result();
	print("{} {} {}", item.key, item.value, result.count);
}
```

Los métodos anidados no locales pueden definirse usando `T Outer<T>::Inner<U>::read() { ... }`, incluido un archivo fuente importado que proporcione la definición correspondiente. Los tipos locales mantienen los cuerpos de sus métodos dentro de la declaración local o del cuerpo generado por un procesador. No se admiten declaraciones adelantadas independientes, reabrir el cuerpo de un tipo ni definir métodos locales desde otro archivo.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/scope.md) · [de-DE](../../de-DE/language-basics/scope.md) · [es-ES](scope.md) · [fr-FR](../../fr-FR/language-basics/scope.md) · [it-IT](../../it-IT/language-basics/scope.md) · [ja-JP](../../ja-JP/language-basics/scope.md) · [ko-KR](../../ko-KR/language-basics/scope.md) · [pt-BR](../../pt-BR/language-basics/scope.md) · [ru-RU](../../ru-RU/language-basics/scope.md) · [zh-CN](../../zh-CN/language-basics/scope.md) · [zh-TW](../../zh-TW/language-basics/scope.md)
