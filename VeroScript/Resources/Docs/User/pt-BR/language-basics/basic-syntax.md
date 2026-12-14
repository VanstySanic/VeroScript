# Sintaxe básica

Esta página descreve a estrutura básica de um arquivo-fonte VeroScript, incluindo instruções, blocos, identificadores e palavras-chave.

## Arquivos-fonte

Os arquivos-fonte VeroScript usam a extensão `.vs`. Um arquivo-fonte pode conter variáveis globais, funções, structs, classes, interfaces, enums, namespaces e declarações de módulo.

Um script de aplicação normalmente fornece um ponto de entrada `main`; um módulo de biblioteca pode exportar tipos e funções sem definir uma função de entrada. `main` pode retornar `int` ou `void`; recomenda-se `int` quando o código de saída do processo deve ser explícito.

```VeroScript
int global_value = 1;

int add(int left, int right)
{
	return left + right;
}

int main()
{
	print(add(global_value, 2));
	return 0;
}
```

## Estilo de código recomendado

Os trechos de VeroScript na documentação usam um caractere Tab por nível de indentação, chaves de abertura em sua própria linha, uma instrução comum por linha e ponto e vírgula ao final após declarações `class`, `struct`, `interface` e `enum`. A linguagem aceita algumas formas concisas sem o ponto e vírgula final, mas o código documentado deve preferir a forma completa. Os arquivos de exemplo independentes seguem o estilo do formatador descrito no README de exemplos.

## Instruções e ponto e vírgula

Instruções comuns terminam com ponto e vírgula:

```VeroScript
int value = 1;
value = value + 1;
print(value);
```

Declarações de função, declarações de tipo e instruções de fluxo de controle usam chaves para instruções compostas. Espaços em branco e quebras de linha normalmente não alteram o significado de uma instrução.

```VeroScript
if (value > 0)
{
	print("positive");
}
```

## Identificadores

Identificadores nomeiam variáveis, funções, tipos, campos, namespaces e membros de módulo. Um identificador pode conter letras ASCII, dígitos e sublinhados, mas não pode começar com um dígito:

```VeroScript
int item_count = 3;
string display_name = "VeroScript";
```

Identificadores diferenciam maiúsculas e minúsculas. `item_count`, `ItemCount` e `itemCount` são nomes diferentes.

## Palavras-chave

Palavras-chave têm significados definidos pela linguagem e não podem ser usadas como identificadores comuns. O conjunto de palavras-chave inclui:

```text
void bool char short int long float double string wstring
int8 uint8 int16 uint16 int32 uint32 int64 uint64
unsigned auto channel array map multimap set multiset
queue priority_queue stack ordered_map ordered_multimap deque ordered_multiset
fn function
if else while do for switch case default return break continue fallthrough goto
try catch finally throw struct class interface enum
import export using typedef namespace friend
new delete this const constexpr static explicit
public protected private virtual override final
where operator template in
true false null nullptr
```

`null` e `nullptr` são literais reservados com semântica idêntica de handle nulo. `concept`, `requires` e `mutable` são palavras-chave contextuais: elas carregam significado definido pela linguagem em declarações de conceito, restrições de template e declarações de campo, respectivamente, enquanto permanecem utilizáveis como identificadores comuns em outros contextos. A antiga palavra-chave `ref` foi removida na versão 0.7.1 em favor de `T&` e `&x`.

O conjunto de palavras-chave faz parte da gramática da linguagem. Uma nova palavra-chave pode tornar indisponível um identificador que antes era válido, portanto código de biblioteca deve evitar usar palavras-chave como nomes públicos.

`do` agora é reservado para `do ... while`; códigos-fonte mais antigos que usavam `do` como identificador precisam renomeá-lo.

## Grupos de declaração do mesmo tipo e raw strings

Declarações de nível superior, de namespace e locais podem introduzir múltiplas variáveis quando compartilham um único tipo inicial completo e os mesmos qualificadores `const` / `&` válidos naquele local de declaração. Os inicializadores são avaliados e os nomes se tornam visíveis da esquerda para a direita:

```VeroScript
const int first = 1, second = first + 1;
for (int index = 0, end = 3; index < end; index++)
{
	print(index);
}
```

Cada item mantém seu próprio inicializador e as verificações normais de declaração. Grupos de declaração `auto` do mesmo tipo (por exemplo, `auto a = 1, b = a + 1;` ou `auto x(1), y{2}, z = x + y;`) são suportados quando cada item deduz o mesmo tipo canônico; grupos `auto` heterogêneos (como `auto a = 1, b = 2.0;`), inicializadores ausentes, qualificadores de referência mistos e mistura de structured bindings em um grupo são rejeitados. Um sufixo de array por nome ao final não é uma forma de declarar formatos mistos; coloque a extensão compartilhada do array no prefixo do tipo.

Raw strings UTF-8 usam a forma fixa `r"..."`. Elas preservam barras invertidas e quebras de linha sem processamento de escapes:

```VeroScript
string path = r"C:\tools\new";
string text = r"first line
second line";
```

O primeiro `"` seguinte fecha o literal, portanto o texto bruto não pode conter um caractere de aspas. Não há wide raw strings, delimitadores personalizados nem interpolação de strings.

## Formas sintáticas equivalentes preservadas

O VeroScript preserva intencionalmente um pequeno conjunto de grafias equivalentes no código-fonte que mapeiam para semântica e tipos de tempo de execução idênticos:

| Formas equivalentes | Observações |
| --- | --- |
| `typedef` e `using` | Ambos declaram aliases de tipo comuns, genéricos e exportados sem criar um segundo tipo em tempo de execução. |
| `function` e `fn` | Grafias equivalentes de tipo de função; intercambiáveis entre valores, closures, delegates e sobrecargas. |
| `handle<T>` e `shared<T>` | Grafias equivalentes da caixa compartilhada padrão quando vinculadas ao tipo wrapper padrão. |
| `null` e `nullptr` | Literais equivalentes de handle nulo. |
| `int main()` e `void main()` | Ambos são pontos de entrada válidos; `int main()` retorna `0` implicitamente se a execução chegar ao final sem um `return` explícito. |
| `template<T>` e `<T>` pós-nome | Cabeçalhos de parâmetros de template equivalentes para funções, métodos, classes, structs, interfaces e conceitos. |
| `where` | Preservado para limites de conformidade de interface (`where T : IReader`), junto com restrições finais `requires (...)` e `concept`. |

## Limites sintáticos deliberados

O VeroScript rejeita uma instrução vazia isolada `;`; use `{}` para um corpo intencionalmente vazio. Ele não oferece suporte a expressões vírgula genéricas, argumentos nomeados como `f(value: 1)`, operadores de layout do C++ como `sizeof` e `alignof`, structured bindings aninhados multinível, `-> auto`, pacotes de parâmetros `auto...`, `array<auto>`, nem parâmetros `auto` abreviados em métodos virtuais, `main` ou construtores. Use tipos explícitos, structured bindings de nível único e APIs da linguagem e dos contêineres nessas posições.

## Limites de segurança do analisador sintático

O analisador sintático aceita até 256 níveis aninhados de expressão, níveis de expressão unária e níveis de expressão `#if` do pré-processador. O aninhamento de instruções é limitado a 32 níveis, e uma cadeia de expressões é limitada a 256 elos. Quando um limite é excedido, a compilação falha com um diagnóstico como `expression nested too deeply`, `statement nested too deeply`, `#if expression nested too deeply` ou `expression chain is too long`. Esses limites protegem o compilador contra entradas patológicas; simplifique ou divida expressões geradas profundamente e blocos de fluxo de controle quando necessário.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/basic-syntax.md) · [de-DE](../../de-DE/language-basics/basic-syntax.md) · [es-ES](../../es-ES/language-basics/basic-syntax.md) · [fr-FR](../../fr-FR/language-basics/basic-syntax.md) · [it-IT](../../it-IT/language-basics/basic-syntax.md) · [ja-JP](../../ja-JP/language-basics/basic-syntax.md) · [ko-KR](../../ko-KR/language-basics/basic-syntax.md) · [pt-BR](basic-syntax.md) · [ru-RU](../../ru-RU/language-basics/basic-syntax.md) · [zh-CN](../../zh-CN/language-basics/basic-syntax.md) · [zh-TW](../../zh-TW/language-basics/basic-syntax.md)
