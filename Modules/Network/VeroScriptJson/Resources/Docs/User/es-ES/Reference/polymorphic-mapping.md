# Mapeo polimórfico cerrado

Los mapeos nativos y de script usan una tabla explícitamente cerrada y un objeto externo `{"kind":"cat","value":{"lives":9}}`. Ambos nombres de clave son configurables. kind es una cadena y value es el resultado no nulo del convertidor derivado; la raíz externa puede ser nula. El envoltorio evita colisiones de miembros y permite cargas útiles personalizadas de cadena o arreglo. Registra entre 1 y 256 variantes concretas con tipos y etiquetas únicos. Los tipos o etiquetas reales desconocidos y las cargas útiles ausentes o nulas fallan; no existe respaldo hacia una base registrada.

C++: registra cada convertidor derivado y después `TPolymorphicMapping<Base>.Add<Derived>(tag).Register`. Base debe ser polimórfica y puede ser abstracta; la derivación debe ser pública e inequívoca, y los tipos derivados concretos. Decode usa la fábrica normal y verifica su tipo real. El cuarto argumento del constructor de la tabla retiene el Owner del código de la tabla; el segundo argumento de Add retiene el Owner derivado, cubriendo RTTI, conversión y destrucción. Los shared_ptr resultantes conservan estos Owners según las reglas habituales de mapeo. Un registro fallido conserva la tabla anterior; las llamadas usan instantáneas inmutables; los callbacks de despacho se destruyen antes que los Owners.

TryDecode<T> devuelve un shared_ptr<T> propietario de un T recién construido. Decodificar un Animal no nulo directamente es TryDecode<Animal>; un destino shared_ptr<Animal> que admite nulos produce un shared_ptr<shared_ptr<Animal>> externo. Los campos de objeto de tipo shared_ptr<Animal> admiten nulos directamente. Genera Schema para el tipo de destino real.

Script: JsonPolymorphic(base, discriminator, payload, variants) marca una clase de tabla sin plantilla y genera métodos estáticos tipados create/encode/decode/schema. Registra variantes con `cat="Cat"` o `dog=(type="Dog",tag="good-dog")`; las etiquetas expandidas admiten Unicode. Las tablas pueden ser clases de módulo, espacio de nombres, locales o anidadas, siempre que no declaren parámetros de plantilla de tipo o valor ni capturen parámetros de plantilla circundantes. Las bases y variantes pueden ser genéricos cerrados y siguen las comprobaciones de acceso habituales. Resuelve nombres de tipo en el ámbito de la tabla, alias en su módulo de declaración y visibilidad importada/reexportada. Usa custom_converter<Base,Table> si Base no puede modificarse; JsonConverter/JsonFactory en Base hace que converter<Base> normal use la tabla. Las tablas y tipos exportados pueden cruzar módulos y bibliotecas .vslib compiladas con el procesador; las bibliotecas ordinarias no adquieren métodos automáticamente.

El Schema de entrada/salida usa oneOf y el Schema derivado, con $defs para recursión. Solo ignore_unknown en entrada puede permitir claves adicionales en el envoltorio; la salida siempre las rechaza. Los errores conservan los JSON Pointers escapados para discriminador, carga útil y campos derivados. El fallo conserva la salida; los presupuestos, la cancelación y la detección de ciclos comparten el contexto. Los efectos externos de fábricas o convertidores no se revierten. Los grafos compartidos se serializan repitiendo valores; los ciclos informan Cycle.

```json
{"kind":"cat","value":{"lives":9}}
```

```cpp
TObjectMapping<Cat> cat("cat");
cat.Field("lives", &Cat::Lives);
cat.Register(registry, error);
TObjectMapping<Dog> dog("dog");
dog.Field("name", &Dog::Name);
dog.Register(registry, error);
TPolymorphicMapping<Animal> animals("animal");
animals.Add<Cat>("cat").Add<Dog>("dog");
animals.Register(registry, error);
std::shared_ptr<Animal> source = std::make_shared<Cat>();
TryEncode(source, value, error, registry);
std::shared_ptr<Animal> result;
TryDecode(value, result, error, registry);
```

```VeroScript
@JsonConverter(type="AnimalJson")
@JsonFactory(type="AnimalJson")
class Animal
{
public:
	virtual string voice() = 0;
};
class Cat : public Animal
{
public:
	string voice() override
	{
		return "cat";
	}

	int lives = 9;
};
class Dog : public Animal
{
public:
	string voice() override
	{
		return "dog";
	}
};
@JsonPolymorphic(base="Animal", discriminator="kind", payload="value",
	variants=(cat="Cat", dog=(type="Dog",tag="good-dog")))
class AnimalJson
{
};

Animal source=Cat();
VS::Json::value data=VS::Json::converter<Animal>::write(source);
Animal copy=VS::Json::converter<Animal>::read(data);
```

Consulta el ejemplo ejecutable completo en [polymorphic.vs](../../../../Examples/polymorphic.vs).

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/polymorphic-mapping.md) · [de-DE](../../de-DE/Reference/polymorphic-mapping.md) · [es-ES](polymorphic-mapping.md) · [fr-FR](../../fr-FR/Reference/polymorphic-mapping.md) · [it-IT](../../it-IT/Reference/polymorphic-mapping.md) · [ja-JP](../../ja-JP/Reference/polymorphic-mapping.md) · [ko-KR](../../ko-KR/Reference/polymorphic-mapping.md) · [pt-BR](../../pt-BR/Reference/polymorphic-mapping.md) · [ru-RU](../../ru-RU/Reference/polymorphic-mapping.md) · [zh-CN](../../zh-CN/Reference/polymorphic-mapping.md) · [zh-TW](../../zh-TW/Reference/polymorphic-mapping.md)
