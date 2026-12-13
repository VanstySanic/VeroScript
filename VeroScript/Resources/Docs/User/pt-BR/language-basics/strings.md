# Strings

O VeroScript fornece dois tipos de texto: `string` e `wstring`. Ambos representam valores de texto, mas são tipos distintos e não podem ser misturados em atribuição, comparação ou concatenação sem uma conversão explícita. Esta página descreve o comportamento de strings e os auxiliares comuns em `string.vs`; a sintaxe de literais é abordada em [Literais](literals.md).

## Tipos de texto

Literais de string comuns têm tipo `string`, enquanto literais de wide string têm tipo `wstring`:

```VeroScript
string name = "VeroScript";
wstring title = L"Language reference";
```

Tanto `string` quanto `wstring` oferecem suporte a `len`, comparação de igualdade e concatenação com valores do mesmo tipo de texto. Os operandos de uma concatenação devem pertencer ao mesmo tipo de texto:

```VeroScript
string message = "Hello, " + name;
wstring heading = L"Vero" + L"Script";
```

Use `to_wstring` ou `to_string` para uma conversão explícita entre os dois tipos de texto:

```VeroScript
wstring wide_name = to_wstring(name);
string narrow_name = to_string(wide_name);
```

Use `to_string` também ao converter valores numéricos ou booleanos em texto. Isso mantém a conversão explícita em vez de depender de concatenação implícita de tipos mistos:

```VeroScript
string summary = "count=" + to_string(3);
```

## Biblioteca padrão de strings

Os auxiliares de string são fornecidos por `string.vs`. Importe o módulo antes de usá-los:

```VeroScript
import "string.vs";
```

As funções comuns incluem:

| Função | Descrição |
| --- | --- |
| `std::strings::substring(s, start, count)` | Extrai um número especificado de caracteres a partir de `start`. |
| `std::strings::find(s, needle)` | Localiza uma substring e retorna sua posição; retorna um valor negativo quando não encontrada. |
| `std::strings::char_code(s, index)` | Retorna o código de caractere em um índice. |
| `std::strings::contains(s, sub)` | Testa se uma substring está presente. |
| `std::strings::starts_with(s, prefix)` | Testa se uma string começa com um prefixo. |
| `std::strings::ends_with(s, suffix)` | Testa se uma string termina com um sufixo. |
| `std::strings::trim_left(s)` / `std::strings::trim_right(s)` | Remove espaços em branco do lado esquerdo ou direito. |
| `std::strings::trim(s)` | Remove espaços em branco de ambos os lados. |
| `std::strings::split(s, separator)` | Divide uma string em um `array<string>`. |
| `std::strings::join(parts, separator)` | Junta um array de strings usando um separador. |
| `std::strings::to_lower(s)` / `std::strings::to_upper(s)` | Converte texto para minúsculas ou maiúsculas. |
| `std::strings::replace(s, from, to)` | Substitui substrings correspondentes pelo texto especificado. |
| `std::strings::last_find(s, needle)` | Retorna o último deslocamento de byte correspondente, ou `-1` quando ausente. |
| `std::strings::repeat(s, count)` | Repete `s`; uma contagem negativa é um erro de tempo de execução. |
| `std::strings::remove_prefix(s, prefix)` / `std::strings::remove_suffix(s, suffix)` | Remove um prefixo ou sufixo correspondente; caso contrário, retorna `s`. |

Essas funções retornam novos valores e não modificam a string de entrada. Por exemplo:

```VeroScript
import "string.vs";

string raw = "  red,green,blue  ";
array<string> colors = std::strings::split(std::strings::trim(raw), ",");
string normalized = std::strings::join(colors, " | ");
print(normalized);
```

`trim_left`, `trim_right` e `trim` removem bytes de espaço em branco ASCII de `0x09` até `0x0D` e espaço (`0x20`). Índices de string são deslocamentos de byte UTF-8 baseados em zero, e não índices de pontos de código Unicode. `len`, `find` e `last_find` retornam `int64`; nenhuma correspondência retorna `-1`. Deslocamentos/contagens de fatia, índices de `char_code` e contagens de `repeat` usam `int64`. Consulte [Módulo string](../standard-library/string.md) para limites e tipos de retorno.

<a id="formatting"></a>

## Formatação

O VeroScript fornece dois dialetos de formatação independentes. `format` usa campos com chaves; `formatf` e `printf` usam conversões no estilo printf. Não misture os dois dialetos em uma mesma string de formato.

### Formatação com chaves

A assinatura pública em `string.vs` é:

```text
string format(string fmt, array<string> args);
```

O código de script normalmente passa argumentos escalares diretamente. O compilador converte `string`, booleanos, valores de ponto flutuante e inteiros com ou sem sinal para strings e os reúne no array de argumentos:

```VeroScript
import "string.vs";

string message = format("name={}, score={}", "Ada", 97);
print(message);
```

Se um `array<string>` já existir, ele pode ser passado diretamente como segundo argumento:

```VeroScript
import "string.vs";

array<string> args = array<string>();
args.push("Ada");
args.push("97");
string message = format("name={}, score={}", args);
```

As formas de campo são:

| Forma | Significado |
| --- | --- |
| `{}` | Usa o próximo argumento automático, começando no índice `0`. |
| `{N}` | Usa um índice de argumento explícito baseado em zero, como `{0}`. |
| `{:spec}` | Usa o próximo argumento automático com uma especificação de formato. |
| `{N:spec}` | Usa um índice explícito com uma especificação de formato. |
| `{{` / `}}` | Emite um `{` / `}` literal. |

A especificação de formato tem a forma `[alignment][width][.precision][type]`:

| Parte | Valores aceitos | Significado |
| --- | --- | --- |
| Alinhamento | `<`, `>`, `^` | Alinhamento à esquerda, à direita ou centralizado; alinhamento à direita é o padrão. |
| Largura | Inteiro decimal de `0` a `1024` | Preenche um resultado curto com espaços; nunca trunca o valor. |
| Precisão | `.decimal-integer`, de `0` a `1024` | Analisa um valor numérico finito e emite saída em ponto fixo com essa quantidade de dígitos. |
| Tipo | `x`, `X` | Converte um inteiro decimal para hexadecimal em minúsculas ou maiúsculas. |

A conversão `x`/`X` em `format` analisa um inteiro decimal de 32 bits com sinal e, em seguida, emite sua representação hexadecimal de 32 bits. Use `%x` ou `%X` com `formatf` quando o intervalo completo de 64 bits sem sinal for necessário.

Por exemplo:

```VeroScript
import "string.vs";

string right = format("{:>6}", "ok");   // "    ok"
string left = format("{:<6}", "ok");    // "ok    "
string center = format("{:^6}", "ok");  // "  ok  "
string fixed = format("{:.2}", "1.5");  // "1.50"
string hex = format("{:X}", "255");     // "FF"
string repeated = format("{0} / {0}", "same");
string braces = format("{{value}}", array<string>()); // "{value}"
```

O índice automático avança apenas quando um campo automático é usado. Para evitar resultados inesperados, use indexação automática ou explícita de forma consistente dentro de uma mesma string de formato. Argumentos ausentes, chaves sem par, especificações inválidas e valores que não podem ser analisados para uma especificação numérica geram erros de tempo de execução. Argumentos extras que não são referenciados por um campo são ignorados.

### Formatação printf

A assinatura pública de `formatf` é:

```text
string formatf(string fmt, array<string> args);
```

O código de script também pode passar argumentos escalares diretamente. `printf` usa a mesma gramática, mas grava diretamente na saída padrão. Uma conversão tem o seguinte formato:

```text
%[flags][width][.precision][length]conversion
```

| Parte | Valores aceitos ou limites |
| --- | --- |
| Flags | `-` alinha à esquerda, `+` exibe sinal positivo, espaço prefixa números positivos com um espaço, `#` ativa prefixos alternativos e `0` ativa preenchimento com zeros. |
| Largura | Inteiro decimal de `0` a `1024`; largura dinâmica `*` não é suportada. |
| Precisão | `.digits`, de `0` a `1024`; precisão dinâmica `.*` não é suportada. |
| Comprimento | `h`, `hh`, `l`, `ll`, `j`, `z` e `t` são aceitos por compatibilidade de código-fonte, mas não alteram a largura de valor nem a ABI do VeroScript. |
| Conversão | `d`, `i`, `u`, `o`, `x`, `X`, `f`, `F`, `e`, `E`, `g`, `G`, `c` e `s`. |

As conversões exigem estas formas de argumento:

| Conversão | Argumento e resultado |
| --- | --- |
| `%d`, `%i` | Inteiro com sinal. |
| `%u` | Inteiro não negativo. |
| `%o` | Inteiro octal. |
| `%x`, `%X` | Inteiro hexadecimal em minúsculas ou maiúsculas. |
| `%f`, `%F` | Ponto flutuante em ponto fixo; a precisão padrão é `6`. |
| `%e`, `%E` | Notação científica; variantes em maiúsculas usam letras maiúsculas. |
| `%g`, `%G` | Representação padrão de ponto flutuante; variantes em maiúsculas usam letras maiúsculas. |
| `%c` | Um inteiro de `0` a `255` ou uma string de um byte; precisão é inválida. |
| `%s` | Uma string; precisão limita o número de bytes emitidos. |
| `%%` | Emite um `%` literal sem consumir um argumento. |

`%c` e `%s` permitem apenas a flag `-` e a largura; para conversões numéricas, a precisão tem precedência sobre o preenchimento com zeros para inteiros. Um `%` ao final, argumentos ausentes, conversões não suportadas ou valores que não podem ser analisados para a conversão solicitada geram erros de tempo de execução. Conversões de ponto flutuante exigem valores numéricos finitos. Argumentos extras que não são consumidos por uma conversão são ignorados.

```VeroScript
import "string.vs";

string text = formatf("d=%+06d x=%#08X f=%.2f s=%-5.3s c=%c", -42, 255, 3.14159, "abcdef", 65);
printf("%s%% done", text);
```

### Relação com funções de saída

```VeroScript
import "string.vs";

print("name={}, score={}", "Ada", 97); // print's multi-argument form uses braces
printf("score=%03d", 7);                // printf always uses printf syntax
string value = format("score={}", 7);   // use format when a string is needed
```

Com um único valor, `print` o escreve diretamente; com uma string de formato e argumentos adicionais, usa formatação com chaves. `format` e `formatf` retornam strings, enquanto `printf` grava na saída padrão. `format`, `formatf` e `printf` não aceitam argumentos por referência nem expressões `void` como argumentos de formatação.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/strings.md) · [de-DE](../../de-DE/language-basics/strings.md) · [es-ES](../../es-ES/language-basics/strings.md) · [fr-FR](../../fr-FR/language-basics/strings.md) · [it-IT](../../it-IT/language-basics/strings.md) · [ja-JP](../../ja-JP/language-basics/strings.md) · [ko-KR](../../ko-KR/language-basics/strings.md) · [pt-BR](strings.md) · [ru-RU](../../ru-RU/language-basics/strings.md) · [zh-CN](../../zh-CN/language-basics/strings.md) · [zh-TW](../../zh-TW/language-basics/strings.md)
