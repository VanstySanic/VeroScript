# Traits de tipo em tempo de compilação — `std::traits`

Arquivo do módulo: `traits.vs`

`std::traits` (e a forma qualificada a partir da raiz `::std::traits`) fornece 21 consultas e transformações de tipo em tempo de compilação. Importe `traits.vs` diretamente ou importe `core.vs` para acessar as mesmas declarações. A visibilidade segue as regras comuns de módulo: uma importação privada de `traits.vs` em uma dependência não é reexportada aos chamadores, e a qualificação de namespace por si só não substitui uma importação.

`std::traits` é completamente independente de `std::i18n`: ambos os namespaces podem ser importados e usados juntos sem afetar o estado nem a resolução de nomes um do outro.

```VeroScript
import "traits.vs";

template<typename T>
int category(T x)
{
	if constexpr (std::traits::is_integral<T>())
	{
		return 1;
	}
	else
	{
		return 0;
	}
}

int main()
{
	int n = 3;
	using V = std::traits::remove_reference_t<decltype((n))>;
	assert(std::traits::is_same<V, int>());
	assert(category(n) == 1 && category(2.5) == 0);
	return 0;
}
```

## Consultas e transformações (21 entradas)

Todas as consultas booleanas são chamadas em tempo de compilação sem argumentos (`std::traits::query<...>()`) que avaliam para uma constante `bool` sem executar construtores, conversões ou callbacks. As transformações de tipo usam o sufixo `*_t<T>`. Não existem templates de variável `_v`, classes wrapper `::value` nem especializações de usuário.

| Entrada | Semântica |
| --- | --- |
| `is_same<A, B>()` | Compara tipos normalizados após expandir aliases, preservando referências, qualificadores `const` em dois níveis, identidade de enum e argumentos genéricos fechados. |
| `is_reference<T>()` | `true` somente quando o próprio `T` é um tipo de referência. |
| `is_integral<T>()` | `true` para tipos inteiros com e sem sinal do Core (incluindo `char`); exclui `bool`, enums e structs de usuário. |
| `is_floating_point<T>()` | `true` para `float` e `double`. |
| `is_arithmetic<T>()` | União de `is_integral<T>()` e `is_floating_point<T>()`. |
| `is_class<T>()` | `true` para classes de script e tipos de host registrados como classes (incluindo handles simples de classe); exclui interfaces. |
| `is_struct<T>()` | `true` para structs de script e tipos de host registrados como structs. |
| `is_enum<T>()` | `true` para enums de script e de host. |
| `is_interface<T>()` | `true` para interfaces de script e de host. |
| `is_shared<T>()` | `true` para wrappers padrão `std::shared<U>` / `std::handle<U>` (`shared` e `handle` são o mesmo tipo wrapper). Não corresponde a handles simples de classe, `weak<U>` ou tipos de usuário com o mesmo nome. Não existe alias `is_handle`. |
| `is_weak<T>()` | `true` para wrappers padrão `std::weak<U>`. |
| `is_const<T>()` | Para tipos não referência, verifica `const` no slot; sempre `false` para tipos de referência. |
| `is_slot_const<T>()` | `true` quando o slot de armazenamento direto é `const` (olha através de uma camada de referência; não inspeciona payloads de wrappers). |
| `is_object_const<T>()` | `true` quando um handle de classe ou interface aponta para um objeto `const` (olha através de uma camada de referência; não inspeciona payloads de wrappers; `false` para tipos que não sejam classe nem interface). |
| `remove_reference_t<T>` | Remove uma camada de referência (`T&` → `T`). |
| `remove_const_t<T>` | Remove o `const` externo do slot de armazenamento em tipos não referência (`const C const` → `const C`). Mantém inalterados referências e `const` interno de objeto/payload. |
| `add_const_t<T>` | Adiciona `const` externo do slot de armazenamento em tipos não referência (`C` → `C const`). Mantém referências inalteradas. |
| `remove_cvref_t<T>` | Remove uma camada de referência e em seguida remove o `const` externo do slot de armazenamento (`const C const&` → `const C`). |
| `is_convertible<From, To>()` | Verifica a conversão implícita comum de argumento de `From` para `To`. `is_convertible<void, void>()` é `true`; `void` em apenas um lado é `false`. |
| `is_constructible<T, Args...>()` | Verifica inicialização direta entre parênteses `T(args...)` (`Args...` pode estar vazio para testar `T()`). `void` não é construível. |
| `is_copy_constructible<T>()` | Verifica cópia por valor a partir de um slot fonte `const` do mesmo tipo (cópia de handle para classes; `false` para `void`). |

Consultas numéricas, de categoria de declaração e de wrapper ignoram `const` de nível superior, não removem referências e não desempacotam payloads de wrappers.

## Matriz de qualificação `const`

Para uma classe `C`, handles simples separam o `const` do objeto (à esquerda de `C`) do `const` do slot (à direita de `C`):

| Tipo consultado | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

Para tipos wrapper como `const shared<C>`, o `const` externo torna `const` apenas o slot do wrapper; `shared<const C>` exige consultar diretamente o tipo do payload para observar o `const` interno do objeto. Para tipos de valor comuns (escalares e structs), o prefixo `const T` e o sufixo `T const` são equivalentes.

## Operandos de referência restritos e regras de uso

- **Operandos de referência**: Somente após a resolução de nomes confirmar uma entrada de `std::traits`, sua posição de argumento de tipo pode aceitar tipos de referência como `int&` ou `decltype((x))`. Templates gerais, contêineres (`array<T>`), campos e aliases comuns continuam sujeitos às restrições normais de referência.
- **Traits aninhados**: Um resultado de transformação que preserva referência (como `remove_const_t<const int&>`) pode ser passado diretamente para uma consulta `std::traits` externa (por exemplo, `std::traits::is_reference<std::traits::remove_const_t<const int&>>()` é `true`), mas não pode ser usado onde referências são proibidas (como `array<std::traits::remove_const_t<const int&>>`).
- **Avaliação em tempo de compilação**: Consultas funcionam em `if constexpr`, `concept`, `requires`, constantes `constexpr`, lambdas com template explícito e expressões fold. Consultar `double` ou `int&` inspeciona apenas o tipo e não lê valores em tempo de execução nem relaxa as regras de valores `constexpr`.
- **Verificações de capacidade**: `is_convertible`, `is_constructible` e `is_copy_constructible` avaliam a acessibilidade como um chamador sem privilégios; candidatos excluídos, privados, ambíguos ou que falham em restrições retornam `false` sem executar nenhum construtor nem conversão. Um construtor `explicit` de um único argumento satisfaz `is_constructible` enquanto retorna `false` para `is_convertible`.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md) · [en-US](../../en-US/standard-library/traits.md) · [de-DE](../../de-DE/standard-library/traits.md) · [es-ES](../../es-ES/standard-library/traits.md) · [fr-FR](../../fr-FR/standard-library/traits.md) · [it-IT](../../it-IT/standard-library/traits.md) · [ja-JP](../../ja-JP/standard-library/traits.md) · [ko-KR](../../ko-KR/standard-library/traits.md) · [pt-BR](traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](../../zh-CN/standard-library/traits.md) · [zh-TW](../../zh-TW/standard-library/traits.md)
