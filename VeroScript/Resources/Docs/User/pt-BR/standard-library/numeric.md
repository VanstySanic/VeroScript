# Agregação numérica

Arquivo do módulo: `numeric.vs`

```VeroScript
import "numeric.vs";

array<int> values = {2, 3, 5};
int with_initial = std::numeric::accumulate(values, 10);
int total = std::numeric::sum(values);
double mean = std::numeric::average(values);
```

`accumulate` aceita um valor inicial explícito e, portanto, também suporta arrays vazios. `sum` e `average` exigem um array não vazio e relatam uma falha de asserção para uma entrada vazia. `average` converte cada elemento para `double`; use essas funções com tipos de elementos numéricos.
`average` usa uma média móvel para evitar estouro decorrente de somas intermediárias de valores finitos; o arredondamento de ponto flutuante ainda se aplica.


- [Fundação da biblioteca padrão](foundation.md)


## Inteiros exatos e números racionais

Importe `bigint.vs` para auxiliares de inteiros, `rational.vs` para ambos os tipos ou `core.vs`. O catálogo nativo do Core fornece os tipos de valor. Os valores são imutáveis e copiados por valor, inclusive em contêineres, campos, argumentos de função e `std::attribute<T>`.

A divisão inteira trunca em direção a zero; o resto tem o sinal do dividendo. O deslocamento à direita é aritmético; operações bit a bit usam complemento de dois infinito. Um racional é sempre reduzido com denominador positivo; seu texto canônico é `numerator/denominator` para frações ou apenas o numerador para inteiros (zero é `0`). Nenhuma conversão implícita a partir de ponto flutuante, `bool`, `enum` ou inteiros comuns é adicionada.

Use construtores exatos de inteiro/string, `parse`, `try_parse` e métodos de conversão explícita. Origens inteiras retêm todos os 64 bits. `from_double_exact` usa o valor binário armazenado, portanto `0.1` não é `1/10`. `to_double`/`to_float` arredondam diretamente para o formato de destino com empates para par; as variantes `_exact` rejeitam perda de precisão. Valores fracionários não podem ser convertidos para inteiros sem arredondamento explícito. Falhas de análise/conversão `try_` preservam a saída; limites de recursos, cancelamento e falhas de alocação continuam sendo propagados.

`std::numeric::gcd`, `lcm`, `divmod` e `pow` fornecem operações exatas. Potências inteiras exigem expoentes não negativos; potências racionais permitem expoentes negativos. Contagens e bases exigem argumentos inteiros verificados antes do estreitamento. `sum`/`accumulate` permanecem exatos; `average` converte para `double` e é aproximado. A formatação usa texto numérico canônico e obedece aos limites numéricos.

`round_with_mode` e `to_decimal_with_mode` aceitam `std::numeric::rounding_mode::{toward_zero, floor, ceil, away_from_zero, half_even, half_away_from_zero}`. `round` e `to_decimal` usam `half_even` por padrão. A saída decimal tem exatamente o número solicitado de dígitos fracionários. Operações de runtime nativo são obrigatórias; a exportação AOT autônoma atualmente rejeita essas operações.

```VeroScript
import "rational.vs";

std::bigint n = std::bigint("18446744073709551616");
auto qr = std::numeric::divmod(n, std::bigint(3));
assert(qr.first * std::bigint(3) + qr.second == n);
std::rational r = std::rational(1, 3) + std::rational(1, 6);
assert(r.to_string() == "1/2");
assert(r.to_decimal(4) == "0.5000");
```

Veja o exemplo executável completo em [numerics.vs](../../../../Scripts/examples/numerics.vs).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/numeric.md) · [de-DE](../../de-DE/standard-library/numeric.md) · [es-ES](../../es-ES/standard-library/numeric.md) · [fr-FR](../../fr-FR/standard-library/numeric.md) · [it-IT](../../it-IT/standard-library/numeric.md) · [ja-JP](../../ja-JP/standard-library/numeric.md) · [ko-KR](../../ko-KR/standard-library/numeric.md) · [pt-BR](numeric.md) · [ru-RU](../../ru-RU/standard-library/numeric.md) · [zh-CN](../../zh-CN/standard-library/numeric.md) · [zh-TW](../../zh-TW/standard-library/numeric.md)
