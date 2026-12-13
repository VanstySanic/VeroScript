# Atributos e chamáveis de método

`attribute.vs` · `callable.vs` · `core.vs`

`std::attribute<T>` armazena um valor fixo ou um getter síncrono. Cópias têm configuração independente; capturas de chamáveis mantêm sua propriedade normal da linguagem. A leitura nunca armazena o resultado em cache.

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

`get()` e `operator()` leem uma vez; a conversão para `T` também lê uma vez. `try_get()` retorna um opcional; `get_or(fallback)` usa um fallback avaliado ansiosamente. Getters vazios e erros de execução são propagados. Apenas o estado não definido, um leitor opcional vazio ou um alvo fraco expirado significam ausência de valor.

`set(value)`, `bind(fn()->T)`, `bind_optional(fn()->optional<T>)` e `reset()` substituem a configuração completa. `is_set()` e `is_bound()` inspecionam a configuração sem avaliar o getter.

`try_get(output)` (parâmetro `T& output`) lê uma vez em uma variável existente e retorna se um valor estava disponível. Um atributo não definido ou leitor opcional vazio deixa `output` inalterado; exceções do getter são propagadas. Use essa sobrecarga para gravar em uma variável existente; `try_get()` que retorna opcional continua disponível.

`has_same_configuration(other)` (parâmetro `const std::attribute<T>& other`) compara a identidade da configuração sem avaliar nenhum dos getters. Cópias inicialmente compartilham essa identidade; substituir qualquer uma das configurações as torna diferentes, mesmo quando os valores comparam iguais. Resultados vinculados podem mudar sem alterar a configuração, portanto essa comparação não justifica ignorar getters dinâmicos.

`std::make_attribute_by_name<T>(target, "read")` vincula um getter forte sem argumentos. `T` é explícito; o tipo do receptor é inferido ou fornecido como o segundo argumento de tipo. O nome diferencia maiúsculas de minúsculas, é resolvido na criação e a invocação mantém as regras comuns de acesso e chamada virtual.

`std::make_weak_attribute<T>(weak_target, getter)` bloqueia o alvo uma vez por leitura. O getter tem assinatura `fn(U)->T`. `std::make_weak_attribute_by_name<T>(weak_target, "read")` vincula um método sem argumentos. Vínculos fracos expirados permanecem configurados. Envolva structs em `shared<S>` ou `handle<S>`.

`std::bind_method<F>(target, "method")` retorna um valor de função tipado comum. Exige um método de instância público com a assinatura exata, preserva o despacho virtual e retém seu receptor forte. Pode ser passado para `attribute.bind`, `delegate.bind` ou `multicast_delegate.add`. Salve o chamável real para remoção posterior. Importe `callable.vs` diretamente quando apenas essa fábrica for necessária.

AOT autônomo: C++ suporta valores fixos, getters e alvos fracos; C# e Python suportam valores fixos, getters nomeados e nomes literais de métodos fortes. Lambdas em código-fonte Python e vínculos fracos em C#/Python mantêm seu limite atual de recursos não suportados. Nomes dinâmicos, vínculos por nome de host e seleções genéricas ambíguas exigem o runtime e são rejeitados na exportação. VM, Mixed e JIT compartilham a implementação principal.

Os exportadores de código-fonte C++ e C# suportam `try_get()` e `try_get(output)`. Python suporta `try_get()`, mas rejeita saída por referência gravável. Todos os três exportadores suportam a comparação somente leitura `has_same_configuration(other)`; esse rebaixamento especial não adiciona suporte geral a referências graváveis em Python.

[`attribute_demo.vs`](../../../../Scripts/examples/attribute_demo.vs) · [`attribute_functions.vs`](../../../../Scripts/examples/attribute_functions.vs) · [`attribute_methods.vs`](../../../../Scripts/examples/attribute_methods.vs) · [`attribute_weak.vs`](../../../../Scripts/examples/attribute_weak.vs)

Mantenha uma única identidade de módulo para cada declaração da biblioteca padrão. Se um pacote de biblioteca já inclui e reexporta `attribute`, use suas declarações exportadas ou uma dependência compartilhada; importar outra cópia em código-fonte de `core.vs` / `attribute.vs` cria exportações duplicadas.

Para vários pacotes de biblioteca, compile primeiro um `shared-stdlib.vslib` a partir de `export import "attribute.vs";`. Cada biblioteca importa esse componente, e a aplicação importa as bibliotecas mais o mesmo componente em vez da cópia em código-fonte.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/attribute.md) · [de-DE](../../de-DE/standard-library/attribute.md) · [es-ES](../../es-ES/standard-library/attribute.md) · [fr-FR](../../fr-FR/standard-library/attribute.md) · [it-IT](../../it-IT/standard-library/attribute.md) · [ja-JP](../../ja-JP/standard-library/attribute.md) · [ko-KR](../../ko-KR/standard-library/attribute.md) · [pt-BR](attribute.md) · [ru-RU](../../ru-RU/standard-library/attribute.md) · [zh-CN](../../zh-CN/standard-library/attribute.md) · [zh-TW](../../zh-TW/standard-library/attribute.md)
