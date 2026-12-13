# Literais

Um literal é um valor escrito diretamente no código-fonte. O VeroScript oferece suporte a literais inteiros, de ponto flutuante, de caractere, string, raw string, wide string, booleanos e nulos (`null` / `nullptr`).

## Literais inteiros

Um inteiro sem prefixo é decimal. `0x`/`0X` seleciona hexadecimal e `0b`/`0B` seleciona binário:

```VeroScript
int decimal = 42;
int hexadecimal = 0x2A;
int binary = 0b101010;
```

Sufixos podem tornar o intervalo ou o sinal explícitos:

```VeroScript
unsigned int unsigned_value = 100u;
long long_value = 100L;
int64 wide_value = 9223372036854775807i64;
uint64 unsigned_wide_value = 18446744073709551615u64;
```

Os sufixos inteiros suportados incluem formas que não diferenciam maiúsculas de minúsculas de `u`, `l`, `ul`, `lu`, `i64` e `u64`. `l`/`L` seleciona o `long` de 64 bits da linguagem; `i64`/`u64` selecionam diretamente um literal de 64 bits com ou sem sinal. Literais sem sufixo e com `u` usam o caminho de 32 bits. O literal deve ser representável por seu tipo de destino.

Um sublinhado pode separar dois dígitos válidos para a base atual, incluindo dígitos na fração e no expoente de um literal de ponto flutuante: `1_000`, `0xFF_FF`, `0b1010_0101` e `1_2.5_0e1` são válidos. Um sublinhado não pode tocar um prefixo de base, ponto decimal, marcador/sinal de expoente, sufixo ou outro sublinhado. Um zero à esquerda não seleciona octal; `010` é dez em decimal.

## Literais de ponto flutuante

Um número com ponto decimal ou expoente é analisado como um literal de ponto flutuante:

```VeroScript
double pi_approximation = 3.14159;
double scientific = 1.25e2;
double half = .5;
float small = .5f;
double fifty = .5e2;
```

A parte inteira pode ser omitida quando um ponto decimal é imediatamente seguido por um dígito decimal. `.5`, `.5f` e `.5e2` são, portanto, literais de ponto flutuante válidos e significam `0.5` como `double`, `0.5` como `float` e `50.0` como `double`. Um `.` isolado permanece como pontuação de acesso a membros, e sufixos inteiros como `i64` não se aplicam a essa forma.

O expoente usa `e` ou `E` e pode incluir `+` ou `-`. Um sufixo `f` ou `F` identifica um literal `float`; um literal sem sufixo é um `double`.

Literais decimais de ponto flutuante usam `.` independentemente da localidade do host. Um literal `f`/`F` arredonda diretamente para binary32; um literal sem sufixo arredonda para binary64. Estouro e valores fora do intervalo aceito de binary64 são erros de compilação. Um valor representável como `double`, mas pequeno demais para `float`, pode arredondar para zero, por exemplo `1e-100f`; essa regra de literal não implica que APIs de análise de texto em tempo de execução aceitem underflow para zero.

## Literais de caractere

Um literal de caractere tem tipo estático `char`, o tipo inteiro com sinal de 8 bits da linguagem:

```VeroScript
char letter = 'A';
char newline = '\n';
char byte_ff = '\xFF';
```

Um caractere direto deve ser um único byte ASCII. `\xNN` grava exatamente um padrão de 8 bits, de modo que `\x80` até `\xFF` têm valores `char` negativos. Formas vazias, com múltiplos caracteres, não ASCII, com escape Unicode e largas como `L'A'` são rejeitadas.

## Strings e wide strings

Strings comuns usam aspas duplas. Uma wide string adiciona `L` antes das aspas de abertura:

```VeroScript
string text = "VeroScript";
wstring wide_text = L"text";
```

Literais de string oferecem suporte a caracteres de escape, incluindo quebras de linha e aspas:

```VeroScript
string message = "first line\nsecond line";
string quoted = "say \"hello\"";
```

| Escape | `string` | `wstring` | `char` |
| --- | --- | --- | --- |
| `\\`, `\"`, `\'` | barra ou aspa escapada | barra ou aspa escapada | barra ou aspa escapada |
| `\0`, `\a`, `\b`, `\f`, `\n`, `\r`, `\t`, `\v` | um byte | uma unidade de código UTF-16 | um byte |
| `\xNN` | exatamente um byte bruto | `U+00NN` | exatamente um padrão de 8 bits |
| `\uNNNN`, `\UNNNNNNNN` | escalar Unicode codificado como UTF-8 | escalar Unicode codificado como UTF-16 | não suportado |

Escapes desconhecidos ou incompletos são erros de compilação. Escapes Unicode rejeitam valores substitutos (surrogates) e valores acima de `U+10FFFF`. Uma `string` é uma sequência de bytes com comprimento conhecido: o código-fonte e as APIs de texto usam UTF-8, mas `\0` e `\xNN` podem criar NUL embutido ou bytes arbitrários, de modo que uma `string` em tempo de execução não tem garantia de ser UTF-8 válido. Uma `wstring` é uma sequência de unidades de código UTF-16 com comprimento conhecido. A conversão explícita entre UTF-8 e UTF-16 relata entradas inválidas em vez de substituí-las silenciosamente.

Literais de string comum (`"..."`) e wide string (`L"..."`) não podem abranger várias linhas no código-fonte. Raw strings UTF-8 (`r"..."`) preservam barras invertidas e quebras de linha sem processamento de escapes e podem abranger várias linhas no código-fonte (fechando no primeiro `"` seguinte, sem delimitadores personalizados nem forma wide raw); consulte [Sintaxe básica](basic-syntax.md). `string` e `wstring` são tipos diferentes e não podem ser misturados diretamente; use uma conversão explícita quando necessário.

Inicializadores de array, mapa, conjunto e inicializadores com chaves explicitamente tipados podem ter uma vírgula final, por exemplo `{1, 2,}` ou `{'A': 1,}`. Inicializadores vazios continuam sendo `{}`. Uma vírgula inicial, vírgula duplicada ou vírgula final em argumentos de função não é aceita.

## Booleanos e nulo

Os literais booleanos são `true` e `false`:

```VeroScript
bool enabled = true;
bool finished = false;
```

Tanto `null` quanto `nullptr` são palavras-chave reservadas que representam o mesmo handle de objeto nulo ou valor nulo em tempo de execução. Qualquer código-fonte mais antigo que usava `null` como identificador deve renomeá-lo. Eles são comumente usados com objetos de classe e valores anuláveis em tempo de execução:

```VeroScript
class Node
{
public:
	int value;
};

int main()
{
	Node node = nullptr;
	if (node == nullptr)
	{
		print("empty");
	}
}
```

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/literals.md) · [de-DE](../../de-DE/language-basics/literals.md) · [es-ES](../../es-ES/language-basics/literals.md) · [fr-FR](../../fr-FR/language-basics/literals.md) · [it-IT](../../it-IT/language-basics/literals.md) · [ja-JP](../../ja-JP/language-basics/literals.md) · [ko-KR](../../ko-KR/language-basics/literals.md) · [pt-BR](literals.md) · [ru-RU](../../ru-RU/language-basics/literals.md) · [zh-CN](../../zh-CN/language-basics/literals.md) · [zh-TW](../../zh-TW/language-basics/literals.md)
