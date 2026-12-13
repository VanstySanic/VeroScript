# Algoritmos

Arquivo do módulo: `algorithm.vs`

Importe o módulo e use sua API qualificada por namespace:

```VeroScript
import "algorithm.vs";

array<int> values = {9, 2, 7, 2, 5};
std::algorithm::sort(values);
bool found = std::algorithm::binary_search(values, 7);
```

O módulo fornece operações genéricas no local e não copia elementos do array, a menos que uma API retorne explicitamente um novo array. Operações de ordenação exigem tipos de elementos que suportem `<`; operações de igualdade exigem `==`. `lower_bound` e `binary_search` exigem um array já ordenado. `find_index`, `min_index` e `max_index` retornam `-1` quando não há resultado.
A ordenação exige uma ordem fraca estrita; `NaN` de ponto flutuante não é uma entrada válida para operações ordenadas. `binary_search` corresponde a valores equivalentes sob `<`, portanto operações ordenadas não exigem `==`.

## API

| Função | Comportamento |
| --- | --- |
| `std::algorithm::sort<T>(array<T> values)` | Ordena o array em ordem crescente no local. |
| `std::algorithm::reverse<T>(array<T> values)` | Inverte o array no local. |
| `std::algorithm::find_index<T>(array<T> values, T value)` | Retorna o primeiro índice correspondente ou `-1`. |
| `std::algorithm::count<T>(array<T> values, T value)` | Conta os elementos correspondentes. |
| `std::algorithm::lower_bound<T>(array<T> values, T value)` | Retorna a primeira posição cujo valor não é menor que `value`; a entrada deve estar ordenada. |
| `std::algorithm::binary_search<T>(array<T> values, T value)` | Testa se um array ordenado contém `value`. |
| `std::algorithm::fill<T>(array<T> values, T value)` | Atribui `value` a cada elemento no local. |
| `std::algorithm::copy<T>(array<T> values)` | Retorna um novo array com os mesmos elementos. |
| `std::algorithm::contains<T>(array<T> values, T value)` | Testa se algum elemento é igual a `value`. |
| `std::algorithm::equal<T>(array<T> left, array<T> right)` | Testa comprimento igual e igualdade par a par. |
| `std::algorithm::is_sorted<T>(array<T> values)` | Testa a ordem crescente. Arrays vazios são considerados ordenados. |
| `std::algorithm::min_index<T>(array<T> values)` | Retorna o índice do primeiro mínimo ou `-1` para um array vazio. |
| `std::algorithm::max_index<T>(array<T> values)` | Retorna o índice do primeiro máximo ou `-1` para um array vazio. |
| `std::algorithm::rotate<T>(array<T> values, int64 middle)` | Rotaciona no local de modo que o elemento em `middle` se torne o primeiro; `middle` pode ser `0` ou `len(values)`. |
| `std::algorithm::shuffle<T>(array<T> values, array<unsigned int> engine)` | Aplica um embaralhamento Fisher–Yates no local usando o estado aleatório de propriedade do chamador. |

Arrays são valores de contêiner compartilhados, portanto operações no local atualizam o array do chamador sem copiar seus elementos.

`find_index`, `count`, `lower_bound`, `min_index` e `max_index` retornam `int64`. `lower_bound` pode retornar `len(values)`; a sentinela de resultado ausente para `find_index`, `min_index` e `max_index` é `-1`. O argumento `middle` para `rotate` também é `int64`.


- [Fundação da biblioteca padrão](foundation.md)

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/algorithm.md) · [de-DE](../../de-DE/standard-library/algorithm.md) · [es-ES](../../es-ES/standard-library/algorithm.md) · [fr-FR](../../fr-FR/standard-library/algorithm.md) · [it-IT](../../it-IT/standard-library/algorithm.md) · [ja-JP](../../ja-JP/standard-library/algorithm.md) · [ko-KR](../../ko-KR/standard-library/algorithm.md) · [pt-BR](algorithm.md) · [ru-RU](../../ru-RU/standard-library/algorithm.md) · [zh-CN](../../zh-CN/standard-library/algorithm.md) · [zh-TW](../../zh-TW/standard-library/algorithm.md)
