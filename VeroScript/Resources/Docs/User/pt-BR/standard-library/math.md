# Módulo de matemática

Arquivo do módulo: `math.vs`

Importe-o com:

```VeroScript
import "math.vs";
```

## Funções

| Função | Descrição |
| --- | --- |
| `std::sqrt(double x)` | Retorna a raiz quadrada. |
| `std::sin(double x)` | Retorna o seno. O argumento está em radianos. |
| `std::cos(double x)` | Retorna o cosseno. O argumento está em radianos. |
| `std::tan(double x)` | Retorna a tangente. O argumento está em radianos. |
| `std::floor(double x)` | Arredonda em direção ao infinito negativo. |
| `std::ceil(double x)` | Arredonda em direção ao infinito positivo. |
| `std::round(double x)` | Arredonda para o valor inteiro mais próximo; casos intermediários são arredondados para longe de zero. |
| `std::trunc(double x)` | Remove a parte fracionária arredondando em direção a zero. |
| `std::pow(double base, double exponent)` | Eleva `base` a `exponent`. |
| `std::exp(double x)` | Retorna a exponencial natural de `x`. |
| `std::log(double x)` | Retorna o logaritmo natural de `x`. |
| `std::log2(double x)` | Retorna o logaritmo de base 2 de `x`. |
| `std::asin(double x)` / `std::acos(double x)` | Retorna o arco seno ou arco cosseno em radianos. |
| `std::atan2(double y, double x)` | Retorna o ângulo de `(x, y)` em radianos. |
| `std::isfinite(double x)` / `std::isnan(double x)` | Testa se um valor é finito ou `NaN`. |
| `std::pi()` / `std::e()` | Retorna as constantes matemáticas π ou e. |
| `std::clamp<T>(T x, T lo, T hi)` | Limita um valor de tipo numérico `T` ao intervalo `[lo, hi]`. |
| `std::clamp_int(int x, int lo, int hi)` | Limita um inteiro ao intervalo `[lo, hi]`. |

`std::clamp<T>` suporta tipos numéricos primitivos não booleanos; tipos de argumentos correspondentes podem inferir `T`. Limites invertidos ou `NaN` são rejeitados. Uma entrada `NaN` é preservada. `std::clamp_int` chama a mesma operação para `int`. As regras completas de conversão estão na [referência da fundação](foundation.md).

Valor absoluto, mínimo e máximo são funções integradas globais fornecidas pelo runtime, em vez de exportações de `math.vs`.


- [Fundação da biblioteca padrão](foundation.md)

<a id="floating-results"></a>

Erros de domínio de ponto flutuante ou estouro podem produzir `NaN` ou infinitos; verifique com `std::isnan` / `std::isfinite` quando um resultado finito for obrigatório. A grafia textual e a apresentação de sinal de `NaN` dependem da plataforma de destino; não use esse texto como identidade portável.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/math.md) · [de-DE](../../de-DE/standard-library/math.md) · [es-ES](../../es-ES/standard-library/math.md) · [fr-FR](../../fr-FR/standard-library/math.md) · [it-IT](../../it-IT/standard-library/math.md) · [ja-JP](../../ja-JP/standard-library/math.md) · [ko-KR](../../ko-KR/standard-library/math.md) · [pt-BR](math.md) · [ru-RU](../../ru-RU/standard-library/math.md) · [zh-CN](../../zh-CN/standard-library/math.md) · [zh-TW](../../zh-TW/standard-library/math.md)
