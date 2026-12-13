# Módulos

Los módulos organizan declaraciones en torno a los límites de archivos fuente y controlan la visibilidad. Un módulo suele representarse mediante un archivo `.vs`, se importa con `import` y se pone a disposición de otros módulos con `export`.

## Importación de un módulo

Usa `import` para importar un módulo fuente o un paquete de biblioteca:

```VeroScript
import "string.vs";

int main()
{
	print(std::strings::join(std::strings::split("a,b,c", ","), "-"));
}
```

Cuando un módulo se importa más de una vez, su identidad de módulo evita la carga duplicada. Importar un módulo no expone todas sus declaraciones privadas; solo las declaraciones exportadas están disponibles para módulos externos.

## Exportación de declaraciones

Coloca `export` antes de una declaración para ponerla a disposición de los módulos importadores:

```VeroScript
export struct Box<T>
{
	T value;

	Box(T initial)
	{
		value = initial;
	}

	T get() const
	{
		return value;
	}
};

int hidden_value()
{
	return 99;
}
```

`Box` forma parte de la API pública del módulo, mientras que `hidden_value` es privada porque no está exportada. Se pueden exportar funciones, variables, estructuras, clases, interfaces, enumeraciones y declaraciones genéricas.

## Reexportación de un módulo

`export import` importa un módulo y pone las declaraciones exportadas de ese módulo a disposición a través del módulo actual:

```VeroScript
export import "string.vs";
```

Otro módulo puede importar la fachada y usar las declaraciones reexportadas por ella:

```VeroScript
import "string_facade.vs";

string text = std::strings::join(std::strings::split("a,b", ","), "-");
```

Reexportar no convierte las declaraciones privadas en públicas ni copia texto fuente.

## Módulos y espacios de nombres

Los módulos gestionan las dependencias de archivos fuente y la visibilidad. Los espacios de nombres organizan los nombres dentro de un módulo. Un módulo puede declarar varios espacios de nombres e importar declaraciones públicas desde espacios de nombres de otro módulo.

## Importación de un paquete de biblioteca

Los módulos fuente y los paquetes de biblioteca binarios usan la misma sintaxis `import`:

```VeroScript
import "DemoLibrary.vslib";
```

Un paquete de biblioteca solo puede exponer las declaraciones que se exportaron cuando se compiló. Consulta [Paquetes y distribución](../../../../../../VeroScriptCli/Resources/Docs/User/es-ES/packages.md) para la creación, comprobación y distribución de paquetes.

## Macros públicas

Consulta [Preprocesador — Macros públicas](preprocessor.md#exported-macro-contract).

Los tipos anidados, las declaraciones locales, las reglas de acceso y los argumentos genéricos segmentados se describen en [Ámbitos de tipo](scope.md).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/modules.md) · [de-DE](../../de-DE/language-basics/modules.md) · [es-ES](modules.md) · [fr-FR](../../fr-FR/language-basics/modules.md) · [it-IT](../../it-IT/language-basics/modules.md) · [ja-JP](../../ja-JP/language-basics/modules.md) · [ko-KR](../../ko-KR/language-basics/modules.md) · [pt-BR](../../pt-BR/language-basics/modules.md) · [ru-RU](../../ru-RU/language-basics/modules.md) · [zh-CN](../../zh-CN/language-basics/modules.md) · [zh-TW](../../zh-TW/language-basics/modules.md)
