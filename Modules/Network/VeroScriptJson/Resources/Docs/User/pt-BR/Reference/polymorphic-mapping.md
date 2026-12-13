# Mapeamento polimórfico fechado

Os mapeamentos nativo e de script usam uma tabela explicitamente fechada e um objeto externo `{"kind":"cat","value":{"lives":9}}`. Ambos os nomes de chave são configuráveis. kind é uma string e value é o resultado não nulo do conversor derivado; a raiz externa pode ser null. O envelope evita colisões de membros e permite payloads personalizados de string/array. Registre de 1 a 256 variantes concretas com tipos e tags únicos. Tipos/tags reais desconhecidos e payloads ausentes/nulos falham; não há fallback para uma base registrada.

C++: registre cada conversor derivado e depois `TPolymorphicMapping<Base>.Add<Derived>(tag).Register`. Base deve ser polimórfica e pode ser abstrata; a derivação deve ser pública e inequívoca, e os tipos derivados devem ser concretos. Decode usa a fábrica normal e verifica seu tipo real. O quarto argumento do construtor da tabela retém o Owner de código da tabela; o segundo argumento de Add retém o Owner derivado, cobrindo RTTI, conversão e destruição. Os shared_ptrs resultantes mantêm esses Owners pelas regras comuns de mapeamento. Falha no registro preserva a tabela antiga; chamadas usam snapshots imutáveis; callbacks de despacho são destruídos antes dos Owners.

TryDecode<T> retorna um shared_ptr<T> proprietário de um T recém-construído. Decodificar diretamente um Animal não nulo é TryDecode<Animal>; um destino anulável shared_ptr<Animal> produz um shared_ptr<shared_ptr<Animal>> externo. Campos de objeto do tipo shared_ptr<Animal> são diretamente anuláveis. Gere o Schema para o tipo de destino real.

Script: JsonPolymorphic(base, discriminator, payload, variants) marca uma classe de tabela não template e gera métodos estáticos tipados create/encode/decode/schema. Registre variantes com `cat="Cat"` ou `dog=(type="Dog",tag="good-dog")`; tags expandidas permitem Unicode. Tabelas podem ser classes de módulo, namespace, locais ou aninhadas, desde que não declarem parâmetros de tipo/valor de template nem capturem parâmetros de template envolventes. Bases e variantes podem ser genéricos fechados e seguem as verificações comuns de acesso. Resolva nomes de tipo no escopo da tabela, aliases no módulo declarante e visibilidade importada/reexportada. Use custom_converter<Base,Table> se Base não puder ser modificada; JsonConverter/JsonFactory em Base faz o converter<Base> comum usar a tabela. Tabelas e tipos exportados podem atravessar módulos e bibliotecas .vslib compiladas pelo processador; bibliotecas comuns não adquirem métodos automaticamente.

O Schema de entrada/saída usa oneOf e o Schema derivado, com $defs para recursão. Somente ignore_unknown na entrada pode permitir chaves extras no envelope; a saída sempre as rejeita. Erros preservam JSON Pointers escapados para discriminador, payload e campos derivados. Falha preserva a saída; orçamentos, cancelamento e detecção de ciclos compartilham o contexto. Efeitos externos de fábrica/conversor não são revertidos. Grafos compartilhados são serializados por valores repetidos; ciclos relatam Cycle.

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

Consulte o exemplo executável completo em [polymorphic.vs](../../../../Examples/polymorphic.vs).

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/polymorphic-mapping.md) · [de-DE](../../de-DE/Reference/polymorphic-mapping.md) · [es-ES](../../es-ES/Reference/polymorphic-mapping.md) · [fr-FR](../../fr-FR/Reference/polymorphic-mapping.md) · [it-IT](../../it-IT/Reference/polymorphic-mapping.md) · [ja-JP](../../ja-JP/Reference/polymorphic-mapping.md) · [ko-KR](../../ko-KR/Reference/polymorphic-mapping.md) · [pt-BR](polymorphic-mapping.md) · [ru-RU](../../ru-RU/Reference/polymorphic-mapping.md) · [zh-CN](../../zh-CN/Reference/polymorphic-mapping.md) · [zh-TW](../../zh-TW/Reference/polymorphic-mapping.md)
