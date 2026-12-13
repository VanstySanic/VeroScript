# Módulo de strings

Arquivo do módulo: `string.vs`

Importe-o com:

```VeroScript
import "string.vs";
```

## Consultas e fatiamento

| Função | Descrição |
| --- | --- |
| `std::strings::substring(string s, int64 start, int64 count)` | Retorna até `count` bytes UTF-8 começando no deslocamento de bytes `start`. |
| `std::strings::find(string haystack, string needle)` | Retorna o primeiro deslocamento de bytes UTF-8 correspondente como `int64`, ou `-1` quando ausente. |
| `std::strings::char_code(string s, int64 index)` | Retorna o byte em `index` como `int` (`0`–`255`). |
| `std::strings::contains(string s, string sub)` | Testa se uma substring está presente. |
| `std::strings::starts_with(string s, string prefix)` | Testa se uma string começa com um prefixo. |
| `std::strings::ends_with(string s, string suffix)` | Testa se uma string termina com um sufixo. |

Os índices de string são deslocamentos de bytes UTF-8 baseados em zero, e não índices de
pontos de código Unicode. Um índice fora do intervalo produz um erro de tempo de execução. `std::strings::find`, `std::strings::last_find`,
`std::strings::substring` e `std::strings::char_code` usam o mesmo contrato de deslocamento de bytes.

## Divisão, junção e transformação

| Função | Descrição |
| --- | --- |
| `std::strings::split(string s, string separator)` | Divide uma string em um `array<string>`. |
| `std::strings::join(array<string> parts, string separator)` | Une um array de strings usando um separador. |
| `std::strings::trim_left(string s)` | Remove espaços em branco ASCII à esquerda (tabulação, LF, tabulação vertical, avanço de página, CR, espaço). |
| `std::strings::trim_right(string s)` | Remove espaços em branco à direita. |
| `std::strings::trim(string s)` | Remove espaços em branco de ambos os lados. |
| `std::strings::to_lower(string s)` | Converte texto para minúsculas. |
| `std::strings::to_upper(string s)` | Converte texto para maiúsculas. |
| `std::strings::replace(string s, string from, string to)` | Substitui substrings correspondentes; retorna a string original quando `from` é vazio. |
| `std::strings::last_find(string haystack, string needle)` | Retorna o deslocamento de bytes da última ocorrência, ou `-1` quando ausente. Um `needle` vazio retorna `len(haystack)`. |
| `std::strings::repeat(string value, int64 count)` | Repete uma string `count` vezes. Uma contagem negativa é um erro de tempo de execução. |
| `std::strings::remove_prefix(string value, string prefix)` | Remove `prefix` quando presente; caso contrário, retorna a string original. |
| `std::strings::remove_suffix(string value, string suffix)` | Remove `suffix` quando presente; caso contrário, retorna a string original. |

`std::strings::to_lower` e `std::strings::to_upper` alteram apenas letras ASCII e preservam todos os outros bytes UTF-8; elas não realizam dobramento de caixa Unicode.

## Formatação

Este módulo fornece duas funções de formatação: `format` usa campos entre chaves e `formatf` usa conversões no estilo `printf`. As duas gramáticas são independentes e não devem ser misturadas.

As assinaturas públicas são:

```text
string format(string fmt, array<string> args);
string formatf(string fmt, array<string> args);
```

O código de script pode passar `string`, booleanos, valores de ponto flutuante e inteiros com ou sem sinal diretamente; o compilador converte esses escalares para strings e os reúne em `array<string>`. Um `array<string>` existente também pode ser passado diretamente como segundo argumento.

```VeroScript
import "string.vs";

string text = format("value={}, name={}", 42, "VeroScript");
string hex = format("{:8X}", 255);
string legacy = formatf("value=%d", 42);
```

### Campos de `format`

| Forma | Significado |
| --- | --- |
| `{}` | Usa o próximo argumento automático. |
| `{N}` | Usa um índice explícito baseado em zero. |
| `{:spec}` / `{N:spec}` | Usa uma especificação no formato `[alignment][width][.precision][type]`. |
| `{{` / `}}` | Emite chaves literais. |

O alinhamento é `<`, `>` ou `^`, com alinhamento à direita como padrão. Largura e precisão são limitadas a valores de `0` a `1024` e usam preenchimento com espaço. Os únicos códigos de tipo são `x` e `X` para hexadecimal em minúsculas e maiúsculas. A precisão analisa um valor numérico finito e emite dígitos de ponto fixo. Não misture índices automáticos e explícitos; argumentos ausentes, chaves não correspondidas e especificações inválidas produzem erros de tempo de execução.

<a id="integer-formatting"></a>

`format` `x`/`X` agora lida com inteiros decimais completos de 64 bits: valores positivos até `UINT64_MAX`, valores negativos até `INT64_MIN`, com complemento de dois de 64 bits para negativos. Assim, `-1` torna-se 16 caracteres `f`. As conversões inteiras de `printf` também usam análise direta de 64 bits. Largura e precisão continuam limitadas a 1024.

### Conversões de `formatf`

O formato da conversão é `%[flags][width][.precision][length]conversion`. Os sinalizadores suportados são `-`, `+`, espaço, `#` e `0`; largura e precisão são limitadas a valores de `0` a `1024`, e `*` dinâmico não é suportado. Os modificadores de comprimento `h`, `hh`, `l`, `ll`, `j`, `z` e `t` são aceitos para compatibilidade de código-fonte, mas não alteram a largura de valor nem a ABI do VeroScript.

As conversões suportadas são:

| Conversão | Significado |
| --- | --- |
| `%d`, `%i` | Inteiro com sinal. |
| `%u`, `%o`, `%x`, `%X` | Inteiro não negativo decimal, octal ou hexadecimal em minúsculas/maiúsculas. |
| `%f`, `%F`, `%e`, `%E`, `%g`, `%G` | Ponto flutuante; a precisão padrão é `6`. |
| `%c` | Um inteiro de `0` a `255` ou uma string de um byte; precisão é inválida. |
| `%s` | String; a precisão limita os bytes emitidos. |
| `%%` | `%` literal sem consumir um argumento. |

`printf` usa a mesma gramática de conversão de `formatf` e grava diretamente na saída padrão. A forma com múltiplos argumentos de `print` usa a gramática de chaves de `format`. Argumentos extras não consumidos por uma conversão são ignorados. Para as regras completas e limites de erro, veja [Comportamento de strings na linguagem](../language-basics/strings.md#formatting).
`std::strings::trim_left`, `std::strings::trim_right` e `std::strings::trim` removem os bytes ASCII `0x09` a `0x0D` e espaço (`0x20`) nas extremidades correspondentes; bytes internos e não ASCII são preservados.

`len(s)`, `std::strings::find` e `std::strings::last_find` retornam `int64`; uma correspondência ausente é `-1`. `std::strings::substring` usa um deslocamento de bytes e contagem `int64`: `start` pode ser igual a `len(s)`, `count` deve ser não negativo e uma contagem além dos bytes restantes é truncada para o sufixo disponível. `std::strings::char_code` recebe um índice de byte `int64` e retorna o valor do byte como `int` (`0`–`255`). `std::strings::repeat` recebe uma contagem `int64` e rejeita comprimentos além do intervalo `int64`; limites de alocação continuam se aplicando.

- [Fundação da biblioteca padrão](foundation.md)

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/string.md) · [de-DE](../../de-DE/standard-library/string.md) · [es-ES](../../es-ES/standard-library/string.md) · [fr-FR](../../fr-FR/standard-library/string.md) · [it-IT](../../it-IT/standard-library/string.md) · [ja-JP](../../ja-JP/standard-library/string.md) · [ko-KR](../../ko-KR/standard-library/string.md) · [pt-BR](string.md) · [ru-RU](../../ru-RU/standard-library/string.md) · [zh-CN](../../zh-CN/standard-library/string.md) · [zh-TW](../../zh-TW/standard-library/string.md)
