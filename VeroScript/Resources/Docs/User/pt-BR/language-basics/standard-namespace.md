# O namespace padrão `std`

O VeroScript fornece um namespace `std` reservado pela linguagem para contêineres embutidos, tipos utilitários de valor, tipos de reflexão e funções públicas de tempo de execução. Código novo deve usar a grafia qualificada `std::`. Utilitários de módulo usam namespaces filhos baseados em responsabilidade; formas planas obsoletas como `std::contains` e `std::read_file` não são aliases.

## Regras de resolução

Use `std::name` ou `::std::name` qualificado pela raiz (`std.name` é um erro de compilação). `std::` e `::std::` explícitos resolvem diretamente para a declaração padrão da linguagem ou da biblioteca padrão e permanecem isolados de tipos ou funções do usuário com o mesmo nome curto: por exemplo, declarar uma `class pair<K, V>` ou `class handle<T>` do usuário não sequestra `std::pair<K, V>`, `std::handle<T>` nem `std::shared<T>`. Quando nenhuma declaração do usuário sombreia o nome curto, `pair<K, V>` não qualificado e `std::pair<K, V>` referem-se ao mesmo tipo padrão. Os aliases não criam uma segunda ABI de contêiner nem adicionam despacho em tempo de execução. Funções de formatação são pontos de entrada públicos fornecidos pelo compilador; outras funções de biblioteca padrão em código-fonte continuam seguindo as regras normais de importação.

```VeroScript
import "math.vs";

int main()
{
	std::array<int> values = {2, 3, 5};
	std::optional<int> selected = std::optional<int>(values[0]);

	std::print("selected={}, root={}", selected.get(), std::sqrt(81.0));
	return 0;
}
```

Tipos centrais da linguagem e funções diretas de tempo de execução mantêm suas grafias canônicas não qualificadas: `array<int>` e `std::array<int>`, ou `print(...)` e `std::print(...)`, referem-se ao mesmo recurso da linguagem. APIs pertencentes a módulos são intencionalmente restritas a namespaces; use nomes como `std::algorithm::sort` e `std::strings::contains` após importar seu módulo. Isso não é uma camada de encaminhamento de compatibilidade para nomes `std` antigos; grafias `std` planas removidas não são resolvidas.

`std` é reservado. Um script não pode adicionar declarações a `std` nem a um de seus namespaces filhos. Aliases de namespace também não alteram a visibilidade do módulo: um alias para uma função de biblioteca padrão em código-fonte ainda exige importar o módulo que a fornece.

## Aliases de tipo

A tabela a seguir lista os aliases de tipo públicos. O lado direito é a identidade existente do tipo da linguagem ou de reflexão.

| Grafia `std::` | Nome canônico |
| --- | --- |
| `string`, `wstring` | `string`, `wstring` |
| `array`, `map`, `multimap` | Contêineres de mesmo nome |
| `ordered_map`, `ordered_multimap` | Mapas ordenados de mesmo nome |
| `set`, `multiset`, `ordered_multiset` | Conjuntos de mesmo nome |
| `queue`, `priority_queue`, `stack`, `deque` | Contêineres de sequência de mesmo nome |
| `channel`, `task`, `concurrent::task_group`, `concurrent::mutex`, `concurrent::counting_semaphore` | Tipos de canal, tarefa concorrente, mutex e semáforo |
| `pair` | `pair` |
| `optional`, `weak` | Tipos optional e weak de mesmo nome |
| `shared`, `handle` | `handle` |
| `delegate`, `multicast_delegate` | `delegate`, `multicast_delegate` |
| `type`, `field_info`, `method_info` | Tipos de informação de reflexão |
| `module_info`, `function_info`, `global_info` | Tipos de informação de módulo, função e global |
| `enum_member_info` | Tipo de informação de membro de enum |
| `Equatable<T>`, `Hashable<K>` | Conceitos padrão para comparabilidade com `==` e elegibilidade como chave de contêiner |

Os aliases alteram apenas a grafia no código-fonte. Argumentos genéricos continuam sendo verificados usando as regras originais de tipo, portanto `std::map<string, int>` permanece um mapa de dois parâmetros.

## Grafias de conversão

Os recursos embutidos de conversão permanecem globais: use `cast<T>`, `try_cast<T>`, `const_cast<T>` e `(T)expression` entre parênteses sem prefixo `std::`. Formas como `std::cast<T>` e `std::try_cast<T>` não são aliases documentados. Consulte [Conversões de tipo](../language-reference/type-conversions.md) para seu comportamento e regras de falha.

```VeroScript
const int published = 41;
double precise = cast<double>(published);
optional<int> narrowed = try_cast<int>(precise);
```

## Aliases de função

### Funções diretas de tempo de execução

Esses nomes referem-se a recursos embutidos ou funções fornecidas diretamente pelo runtime:

| Categoria | Funções |
| --- | --- |
| Saída e formatação | `print`, `eprint`, `printf`, `format`, `formatf`, `assert`, `std::console::{write, error, flush, clear, is_interactive}` |
| Comprimento e conversão | `len`, `to_string`, `to_wstring`, `to_int`, `to_unsigned`, `to_int64`, `to_uint64`, `to_double`, `to_float` |
| Numéricas | `abs`, `min`, `max` |
| Protocolo de chave de contêiner | `std::hash(k)`, `std::key_equal(a, b)` |
| Utilitários de runtime | `range`, `exit` |

Funções de tempo, console, thread e ambiente usam nomes baseados em responsabilidade: `std::chrono::now`, `std::chrono::steady_now`, `std::this_thread::sleep`, `std::environment::getenv` e `std::environment::setenv`. Nenhum alias `std` plano correspondente é mantido:

```VeroScript
int main()
{
	std::print("elapsed={}", std::chrono::now() > 0.0);
	string mode = std::environment::getenv("MODE");
	std::this_thread::sleep(1);
	return 0;
}
```

### Funções de módulo

Os nomes a seguir são grafias no namespace padrão de funções exportadas da biblioteca padrão. Elas continuam seguindo as regras normais de `import`:

| Módulo | Funções |
| --- | --- |
| `io.vs` | `std::io::{read_file, write_file, append_file, read_line, pause, read_token, read_string, read_int, read_double, read_bool}` |
| `io.vs` | `std::filesystem::{delete_file, exists, is_file, is_directory, remove_dir, list_dir, mkdir, cwd, chdir}` |
| `string.vs` | `std::strings::{substring, find, last_find, char_code, contains, starts_with, ends_with, trim_left, trim_right, trim, split, join, to_lower, to_upper, replace, repeat, remove_prefix, remove_suffix}` |
| `path.vs` | `std::filesystem::{basename, dirname, join_path, extension, change_extension}` |
| `concurrent.vs` | `std::concurrent::{channel_send, channel_recv, channel_close, send, recv, close, make_channel, try_send, send_for, try_recv, recv_for, is_closed, pending, capacity, spawn, spawn_task, join_task, cancel_task, cancel_requested, when_all, cancel_all, make_mutex, mutex_lock, mutex_try_lock, mutex_lock_for, mutex_unlock, make_semaphore, semaphore_acquire, semaphore_try_acquire, semaphore_acquire_for, semaphore_release, make_synchronized, synchronized_load, synchronized_store, synchronized_exchange, synchronized_fetch_add}` |
| `math.vs` | Nomes numéricos planos: `std::{sqrt, sin, cos, tan, floor, ceil, round, trunc, pow, exp, log, log2, asin, acos, atan2, isfinite, isnan, pi, e, clamp, clamp_int}` |
| `algorithm.vs` | `std::algorithm::{sort, reverse, find_index, count, lower_bound, binary_search, fill, copy, contains, equal, is_sorted, min_index, max_index, rotate, shuffle}` |
| `numeric.vs` | `std::numeric::{accumulate, sum, average}` |
| `random.vs` | `std::random::{make_engine, seed, next_uint, next_bounded_uint, next_int, next_double, next_double_range, next_bool}` |
| `traits.vs` | Consultas e transformações de tipo em tempo de compilação sob `std::traits::*` (consulte [Traits de tipo em tempo de compilação](../standard-library/traits.md)); independente de `std::i18n` |

Por exemplo, `std::sqrt` está disponível no exemplo anterior porque ele importa `math.vs`. Escrever `std::sqrt` sozinho não carrega um módulo da biblioteca padrão; `std::format` e `std::formatf` são pontos de entrada de formatação fornecidos pelo compilador e não exigem `string.vs` apenas para resolução.

## Chamadas de extensão uniformes

Uma função livre visível pode ser chamada com seu primeiro argumento como receptor:

```VeroScript
int grow(Counter& self, int amount)
{
	/* ... */
}

counter.grow(2); // grow(counter, 2)
```

Membros reais de script, virtuais, de host e embutidos sempre vencem. Somente quando nenhum membro real corresponde é que o compilador tenta a chamada equivalente de função livre. Inferência genérica, resolução de sobrecargas, importações, visibilidade de pacotes, valores padrão, conversões e regras de `T&`/`const T&` são compartilhados com chamadas comuns. Um receptor por referência vincula-se implicitamente; se ambas as formas existirem, uma sobrecarga compatível com receptor por referência é preferida em vez de copiar o receptor. Esse rebaixamento ocorre apenas em tempo de compilação.

`concurrent.vs` usa esse mecanismo para canais:

```VeroScript
import "concurrent.vs";

channel<int> messages = channel<int>();
messages.send(42);
int value = messages.recv();
messages.close();
```

## Limites

- Um script não pode declarar `namespace std` nem registrar um tipo ou função do usuário na árvore de nomes `std`.
- Aliases `std::` não são importações de módulo; os módulos continuam controlados por `import`, `export` e pelas regras de visibilidade de pacotes.
- Não dependa de nomes que comecem com `__`. As grafias `std::` documentadas e as páginas da biblioteca padrão são a interface pública estável.

A tabela completa de aliases é mantida pelo registro da biblioteca padrão do runtime. Consulte [Namespaces](namespaces.md) para regras comuns de namespace e [Referência da biblioteca padrão](../standard-library/index.md) para assinaturas de módulos.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/standard-namespace.md) · [de-DE](../../de-DE/language-basics/standard-namespace.md) · [es-ES](../../es-ES/language-basics/standard-namespace.md) · [fr-FR](../../fr-FR/language-basics/standard-namespace.md) · [it-IT](../../it-IT/language-basics/standard-namespace.md) · [ja-JP](../../ja-JP/language-basics/standard-namespace.md) · [ko-KR](../../ko-KR/language-basics/standard-namespace.md) · [pt-BR](standard-namespace.md) · [ru-RU](../../ru-RU/language-basics/standard-namespace.md) · [zh-CN](../../zh-CN/language-basics/standard-namespace.md) · [zh-TW](../../zh-TW/language-basics/standard-namespace.md)
