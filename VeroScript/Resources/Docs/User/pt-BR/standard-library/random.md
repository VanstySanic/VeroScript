# Fluxos aleatórios determinísticos

Arquivo do módulo: `random.vs`

```VeroScript
import "random.vs";

array<unsigned int> engine = std::random::make_engine(123u);
unsigned int bits = std::random::next_uint(engine);
double unit = std::random::next_double(engine); // [0, 1)
bool coin = std::random::next_bool(engine);
```

Cada motor é um estado independente explícito. O módulo não possui gerador global por processo, portanto os testes permanecem reproduzíveis e sessões separadas não disputam estado compartilhado. `std::random::seed` reinicia um motor existente. Uma semente zero é mapeada para um estado fixo diferente de zero porque o estado todo zero do algoritmo xorshift32 não pode avançar.

Trate o `array<unsigned int>` de um elemento retornado como estado opaco e passe o mesmo array para chamadas subsequentes. Essa representação preserva o comportamento da biblioteca padrão nos backends VM, C++ AOT, C# AOT e Python AOT.
Não modifique o elemento do array diretamente: `std::random::next_uint` rejeita um estado zero, que `std::random::seed` pode reparar. Este gerador não é adequado para criptografia.

## API

| Função | Comportamento |
| --- | --- |
| `std::random::make_engine(unsigned int seed)` | Cria um estado aleatório independente. Uma semente zero é substituída pelo estado inicial diferente de zero documentado. |
| `std::random::seed(array<unsigned int> engine, unsigned int seed)` | Reinicia o estado fornecido, criando seu elemento se o array estiver vazio. |
| `std::random::next_uint(array<unsigned int> engine)` | Avança o estado e retorna um valor sem sinal de 32 bits. |
| `std::random::next_bounded_uint(array<unsigned int> engine, unsigned int upper_exclusive)` | Retorna um valor sem sinal não enviesado em `[0, upper_exclusive)`; o limite deve ser positivo. |
| `std::random::next_int(array<unsigned int> engine, int minimum, int maximum_exclusive)` | Retorna um inteiro não enviesado em `[minimum, maximum_exclusive)`; o intervalo deve ser não vazio. |
| `std::random::next_double(array<unsigned int> engine)` | Retorna um valor em `[0, 1)`. |
| `std::random::next_double_range(array<unsigned int> engine, double minimum, double maximum_exclusive)` | Retorna um valor em `[minimum, maximum_exclusive)`; o intervalo deve ser não vazio. |
| `std::random::next_bool(array<unsigned int> engine)` | Retorna um booleano pseudoaleatório. |

A operação de inteiro limitado usa amostragem por rejeição em vez de resto
direto, de modo que limites que não são potências de dois não introduzam viés de módulo.
Ela amostra a partir das `2^32-1` saídas diferentes de zero que o xorshift32 pode realmente produzir. `std::random::next_double_range` exige extremos finitos e estritamente crescentes e reamostra quando o arredondamento de ponto flutuante atinge o limite superior exclusivo.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/random.md) · [de-DE](../../de-DE/standard-library/random.md) · [es-ES](../../es-ES/standard-library/random.md) · [fr-FR](../../fr-FR/standard-library/random.md) · [it-IT](../../it-IT/standard-library/random.md) · [ja-JP](../../ja-JP/standard-library/random.md) · [ko-KR](../../ko-KR/standard-library/random.md) · [pt-BR](random.md) · [ru-RU](../../ru-RU/standard-library/random.md) · [zh-CN](../../zh-CN/standard-library/random.md) · [zh-TW](../../zh-TW/standard-library/random.md)
