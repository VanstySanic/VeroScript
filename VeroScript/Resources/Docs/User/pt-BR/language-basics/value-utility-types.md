# Tipos utilitários de valor

O VeroScript fornece um pequeno grupo de tipos genéricos fornecidos pelo compilador para valores que podem estar ausentes, observações sem posse de objetos de classe, payloads de struct compartilhados e entradas de mapa. Eles estão disponíveis sem necessidade de `import`. As grafias `std::` descritas em [O namespace `std`](standard-namespace.md) são aliases de compatibilidade para os mesmos tipos.

## `optional<T>`

`optional<T>` é um tipo de valor que armazena nenhum valor ou um valor do tipo `T`. Seu estado é explícito; um `optional` construído por padrão está vazio.

### Construção e métodos

| Forma | Significado |
| --- | --- |
| `optional<T>()` | Constrói um optional vazio. |
| `optional<T>(value)` | Constrói um optional preenchido contendo `value`. |
| `has_value() const` | Retorna se há um valor presente. |
| `get() const` | Retorna o valor armazenado. Chamá-lo quando vazio falha por meio de `assert`. |
| `value_or(fallback) const` | Retorna o valor armazenado ou `fallback` quando vazio. |
| `reset()` | Torna o optional vazio. |

```VeroScript
optional<int> score = optional<int>();
print(score.has_value());
print(score.value_or(0));

score = optional<int>(95);
if (score.has_value())
{
	print(score.get());
}

score.reset();
```

Um `optional` copia a semântica de valor de `T`. Para um payload de struct, copiar um optional preenchido copia a struct. Para um payload de classe, copia o handle da classe e, portanto, preserva a identidade compartilhada. `reset()` também libera o handle de classe armazenado, se houver.

`try_cast<T>` retorna `optional<T>` para uma conversão falível. Verifique `has_value()` antes de chamar `get()`; consulte [Conversões de tipo](../language-reference/type-conversions.md).

## `weak<T>`

`weak<T>` é uma observação sem posse de um objeto de classe. `T` deve ser uma classe de script, interface ou tipo de classe de host suportado; tipos primitivos e structs não são alvos válidos. Um valor `weak` não mantém seu alvo vivo.

### Métodos de referência fraca

| Forma | Significado |
| --- | --- |
| `weak<T>()` | Constrói uma referência fraca vazia. |
| `weak<T>(target)` | Observa o handle de classe em `target`. |
| `lock() const` | Retorna um handle forte `T` quando o alvo está vivo, ou um handle nulo caso contrário. |
| `expired() const` | Retorna se o alvo não pode mais ser bloqueado. |
| `reset()` | Limpa esta referência fraca. |

```VeroScript
class Session
{
public:
	int id = 0;
};

Session owner = Session();
weak<Session> observer = weak<Session>(owner);

Session locked = observer.lock();
if (locked != nullptr)
{
	print(locked.id);
}
```

Copiar um valor `weak` cria outra observação fraca do mesmo alvo. Redefinir uma cópia não redefine as demais. Assim que todos os handles fortes da classe desaparecem, `expired()` torna-se verdadeiro e `lock()` retorna um handle nulo. Sempre verifique o resultado antes de acessar membros.

## `shared<T>` / `handle<T>`

`handle<T>` é uma classe genérica fornecida pelo compilador com um parâmetro de tipo e um campo público chamado `value`. Ela é útil quando um valor de struct precisa ser colocado atrás de uma identidade de classe compartilhada. O construtor padrão cria o handle e constrói `value` por padrão para um tipo de valor; para uma classe `T`, o payload segue a semântica de handle de classe e tem como padrão um handle nulo. `handle<T>(value)` copia o payload para um novo objeto compartilhado.

`shared<T>` é a grafia recomendada de `handle<T>`; ambos os nomes denotam exatamente o mesmo tipo, inclusive dentro de contêineres, funções genéricas e `weak<T>`. `std::shared<T>` e `std::handle<T>` usam essa mesma identidade. `shared<T>()` explícito constrói um wrapper não nulo; atribuir `nullptr` limpa um handle. Para um payload de struct, a construção copia o valor para dentro do wrapper, enquanto copiar um handle compartilhado preserva a identidade. `weak<shared<T>>` observa o wrapper; `lock()` retorna um handle forte para esse mesmo objeto ou `nullptr` após a expiração. Verifique o resultado de `lock()` antes de acessar `.value`. A grafia `shared` é um alias de tipo embutido reservado, não uma palavra-chave sintática. Assim como nas regras existentes de genéricos flexíveis, uma declaração do usuário `handle<T>` com aridade correspondente fornece o tipo por trás de ambas as grafias.

Com um argumento de payload, `auto h = shared(value)` infere `T`; uma chamada com zero argumentos exige um tipo de destino explícito ou argumentos de tipo.

A emissão de código-fonte possui limites por backend: a emissão de C++ oferece suporte a wrappers compartilhados e referências fracas. A emissão de C# oferece suporte a wrappers compartilhados, mas a construção de payload de struct ou genérico aberto exige um valor explícito, como `shared<Point>(Point())`, e `weak<T>` atualmente não é suportado. A emissão autônoma de código-fonte Python não oferece suporte a wrappers compartilhados nem a referências fracas; a vinculação de runtime Python oferece suporte a ambos por meio do núcleo. Os exemplos completos de tempo de vida são executados nos backends VM, Mixed e JIT.

### Construção e compartilhamento

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;
};

void bump_x(handle<Point> point)
{
	point.value.x += 1;
}

shared<Point> first = shared<Point>(Point());
handle<Point> second = first;
first.value.x = 10;
bump_x(second);
print(first.value.x);
```

Atribuir `first` a `second` copia o handle de classe, de modo que ambas as variáveis observam e mutam o mesmo `value`. Atribuir `nullptr` limpa o handle. Para uma struct `T`, construir `handle<T>(source)` cria uma nova cópia do payload; alterações posteriores em `source` não alteram esse payload copiado.

`handle<T>` é um wrapper compartilhado, não um substituto geral para uma classe. Converter `h.value` de uma struct para uma interface encaixota uma cópia do valor. Se uma interface precisar expor identidade mutável compartilhada, use uma classe que implemente a interface.

O exemplo completo executável é [examples/handle_struct.vs](../../../../Scripts/examples/handle_struct.vs).

## `pair<T, U>`

`pair<T, U>` é uma struct genérica fornecida pelo compilador com dois campos públicos:

| Campo | Tipo |
| --- | --- |
| `first` | `T` |
| `second` | `U` |

As APIs de mapa usam `pair` para representar uma entrada chave/valor. `m.entries()` retorna um array de instantâneos de valor `pair<K, V>`:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (pair<string, int> entry : scores.entries())
{
	print("{} -> {}", entry.first, entry.second);
}
```

Iterar o próprio mapa pode expor uma visão gravável da entrada. `pair<K, V>&` grava diretamente no mapa, enquanto `pair<K, V>` é uma cópia:

```VeroScript
for (pair<string, int>& entry : scores)
{
	entry.second += 1;
}

for (auto& [key, value] : scores)
{
	value += 1;
}
```

Não trate um `pair` retornado por `entries()` como uma referência para a entrada original do mapa. Para as regras completas de iteração por intervalo, consulte [Referências](references.md) e [Contêineres](containers.md). O exemplo executável de mapeamento é [examples/pair_map.vs](../../../../Scripts/examples/pair_map.vs).

## Nomenclatura e compatibilidade

`optional`, `weak`, `shared` e os tipos de informação de reflexão são nomes de tipos embutidos estritamente reservados; um script não pode redeclará-los. `readonly` também permanece reservado apenas para emitir um diagnóstico de migração após a remoção de `readonly<T>`.

`pair<T, U>` e `handle<T>` são genéricos embutidos flexíveis. O compilador fornece `pair` com dois parâmetros de tipo e `handle` com um parâmetro de tipo apenas quando não há uma declaração do usuário com o mesmo nome e aridade genérica. Um `pair` ou `handle` não genérico, ou uma declaração com outra aridade, pode coexistir com a forma genérica flexível correspondente.

Os aliases do namespace padrão são `std::optional`, `std::weak`, `std::shared`, `std::handle` e `std::pair`. Esses aliases não criam tipos distintos.

## Referências relacionadas

- [Tipos de dados](data-types.md): tipos embutidos, contêineres e wrappers somente leitura.
- [Genéricos](generics.md): tipos genéricos definidos pelo usuário e embutidos flexíveis.
- [Conversões de tipo](../language-reference/type-conversions.md): `cast`, `try_cast`, `const_cast` e resultados de conversão.
- [Contêineres](containers.md): operações de mapa e iteração por intervalo.

Para objetos de script, a destruição inicia o fim do tempo de vida da referência fraca: `lock()` retorna nulo e `expired()` retorna verdadeiro durante ou após a destruição. Escapar `this` de um destrutor não revive o objeto; acessos subsequentes a campos e métodos são rejeitados. Referências fracas a objetos de host mantêm seu contrato de tempo de vida do host.

## Propriedade e regras de `const`

- `shared<T>` e `handle<T>` exigem construção explícita (`shared<T>(value)` / `handle<T>(...)`).
- `get()` retorna uma referência real ao valor da struct encapsulada, e `handle<T>` / `shared<T>` encaminham chamadas de método diretamente à struct encapsulada.
- Um `const` externo em um valor wrapper (`const shared<C>`, `const optional<T>`, `const weak<T>`) trava o próprio slot do wrapper (impedindo revinculação ou `reset()`), enquanto um `const` interno (`shared<const C>`, `weak<const C>`) torna o payload de destino somente leitura por meio desse wrapper.
- `weak<C>` amplia-se para `weak<const C>`, e `reset()` não é permitido em slots `const optional<T>` e `const weak<T>`.
- `readonly<T>` foi removido; use `const` em dois níveis (`const C`, `C const`, `const C const`, `shared<const C>`, `weak<const C>`).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/value-utility-types.md) · [de-DE](../../de-DE/language-basics/value-utility-types.md) · [es-ES](../../es-ES/language-basics/value-utility-types.md) · [fr-FR](../../fr-FR/language-basics/value-utility-types.md) · [it-IT](../../it-IT/language-basics/value-utility-types.md) · [ja-JP](../../ja-JP/language-basics/value-utility-types.md) · [ko-KR](../../ko-KR/language-basics/value-utility-types.md) · [pt-BR](value-utility-types.md) · [ru-RU](../../ru-RU/language-basics/value-utility-types.md) · [zh-CN](../../zh-CN/language-basics/value-utility-types.md) · [zh-TW](../../zh-TW/language-basics/value-utility-types.md)
