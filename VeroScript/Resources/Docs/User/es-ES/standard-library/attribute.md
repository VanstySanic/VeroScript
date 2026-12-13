# Atributos y métodos invocables

`attribute.vs` · `callable.vs` · `core.vs`

`std::attribute<T>` almacena un valor fijo o un captador síncrono. Las copias tienen configuración independiente; las capturas de invocables conservan su propiedad normal del lenguaje. La lectura nunca almacena un resultado en caché.

```VeroScript
import "attribute.vs";

int read_count()
{
	return 42;
}
void main()
{
	std::attribute<int> count = 10;
	count.bind(read_count);
	int snapshot = count;
	assert(snapshot == 42 && count() == 42);
	count.reset();
	assert(!count.try_get().has_value());
}
```

`get()` y `operator()` leen una vez; la conversión a `T` también lee una vez. `try_get()` devuelve un opcional; `get_or(fallback)` usa un respaldo evaluado de forma anticipada. Los captadores vacíos y los errores de ejecución se propagan. Solo el estado no establecido, un lector opcional vacío o un destino débil expirado significan ausencia de valor.

`set(value)`, `bind(fn()->T)`, `bind_optional(fn()->optional<T>)` y `reset()` reemplazan la configuración completa. `is_set()` e `is_bound()` inspeccionan la configuración sin evaluar el captador.

`try_get(output)` (parámetro `T& output`) lee una vez en una variable existente y devuelve si había un valor disponible. Un atributo no establecido o un lector opcional vacío deja `output` sin cambios; las excepciones del captador se propagan. Utilice esta sobrecarga para escribir en una variable existente; `try_get()` que devuelve un opcional sigue estando disponible.

`has_same_configuration(other)` (parámetro `const std::attribute<T>& other`) compara la identidad de configuración sin evaluar ninguno de los dos captadores. Las copias comparten inicialmente esa identidad; reemplazar cualquiera de las configuraciones las hace diferentes incluso cuando los valores sean iguales. Los resultados enlazados pueden cambiar sin cambiar la configuración, por lo que esta comparación no justifica omitir captadores dinámicos.

`std::make_attribute_by_name<T>(target, "read")` enlaza un captador fuerte sin argumentos. `T` es explícito; el tipo receptor se infiere o se proporciona como segundo argumento de tipo. El nombre distingue mayúsculas de minúsculas, se resuelve en la creación y la invocación conserva las reglas ordinarias de acceso y llamada virtual.

`std::make_weak_attribute<T>(weak_target, getter)` bloquea el destino una vez por lectura. El captador tiene la firma `fn(U)->T`. `std::make_weak_attribute_by_name<T>(weak_target, "read")` enlaza un método sin argumentos. Los enlaces débiles expirados permanecen configurados. Envuelva las estructuras en `shared<S>` o `handle<S>`.

`std::bind_method<F>(target, "method")` devuelve un valor de función tipado ordinario. Requiere un método de instancia público con la firma exacta, preserva el despacho virtual y retiene su receptor fuerte. Puede pasarse a `attribute.bind`, `delegate.bind` o `multicast_delegate.add`. Guarde el invocable real para eliminarlo más adelante. Importe `callable.vs` directamente cuando solo necesite esta fábrica.

AOT independiente: C++ admite valores fijos, captadores y destinos débiles; C# y Python admiten valores fijos, captadores con nombre y nombres literales de métodos fuertes. Las lambdas fuente de Python y los enlaces débiles de C#/Python conservan su límite existente de no compatibilidad. Los nombres dinámicos, los enlaces por nombre del anfitrión y las selecciones genéricas ambiguas requieren el tiempo de ejecución y se rechazan al exportar. VM, Mixed y JIT comparten la implementación principal.

Los exportadores de código fuente de C++ y C# admiten `try_get()` y `try_get(output)`. Python admite `try_get()` pero rechaza salidas por referencia modificables. Los tres exportadores admiten la comparación de solo lectura `has_same_configuration(other)`; esta reducción especial no añade soporte general de referencias modificables a Python.

[`attribute_demo.vs`](../../../../Scripts/examples/attribute_demo.vs) · [`attribute_functions.vs`](../../../../Scripts/examples/attribute_functions.vs) · [`attribute_methods.vs`](../../../../Scripts/examples/attribute_methods.vs) · [`attribute_weak.vs`](../../../../Scripts/examples/attribute_weak.vs)

Mantenga una única identidad de módulo para cada declaración de la biblioteca estándar. Si un paquete de biblioteca ya incluye y reexporta atributos, utilice sus declaraciones exportadas o una dependencia compartida; importar otra copia fuente de `core.vs` / `attribute.vs` crea exportaciones duplicadas.

Para varios paquetes de biblioteca, compile primero un `shared-stdlib.vslib` a partir de `export import "attribute.vs";`. Cada biblioteca importa ese componente y la aplicación importa las bibliotecas más el mismo componente en lugar de la copia fuente.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/attribute.md) · [de-DE](../../de-DE/standard-library/attribute.md) · [es-ES](attribute.md) · [fr-FR](../../fr-FR/standard-library/attribute.md) · [it-IT](../../it-IT/standard-library/attribute.md) · [ja-JP](../../ja-JP/standard-library/attribute.md) · [ko-KR](../../ko-KR/standard-library/attribute.md) · [pt-BR](../../pt-BR/standard-library/attribute.md) · [ru-RU](../../ru-RU/standard-library/attribute.md) · [zh-CN](../../zh-CN/standard-library/attribute.md) · [zh-TW](../../zh-TW/standard-library/attribute.md)
