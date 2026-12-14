# Resolução de sobrecargas

Quando várias funções, métodos ou operadores compartilham um nome em um mesmo escopo, o compilador seleciona um candidato chamável a partir do contexto da chamada.

## Funções candidatas

A resolução de sobrecargas primeiro coleta candidatos por nome e forma de chamada e, em seguida, verifica:

- se a quantidade de argumentos corresponde;
- se os tipos dos argumentos satisfazem as regras de conversão dos parâmetros;
- se as regras de vinculação de referência (`T&`, `const T&` e marcadores explícitos opcionais `&x`) são satisfeitas;
- se os argumentos genéricos de tipo/valor podem ser inferidos e se todas as restrições `where`, atalhos de `concept` e cláusulas finais `requires` são satisfeitas;
- se argumentos padrão podem preencher posições finais omitidas.

O tipo de retorno normalmente não é suficiente para distinguir sobrecargas com o mesmo nome:

```VeroScript
int parse(int value)
{
	return value;
}

string parse(string value)
{
	return value;
}
```

Quando argumentos são fornecidos, o compilador seleciona o melhor candidato correspondente usando seus tipos e as conversões disponíveis. Se nenhum candidato corresponder ou vários candidatos corresponderem igualmente, a compilação relata um diagnóstico.

Conversões implícitas são consideradas durante a correspondência de candidatos, incluindo conversões numéricas compatíveis e construtores de conversão de valor único não `explicit`. Um construtor `explicit` não é candidato para uma atribuição comum ou conversão de argumento; solicite-o com construção direta ou `cast<T>`. O compilador não encadeia múltiplas conversões definidas pelo usuário.

## Parâmetros por referência

Chamadas comuns vinculam parâmetros por referência automaticamente; um argumento explícito `&x` exige um parâmetro por referência e rejeita parâmetros por valor ou temporários:

```VeroScript
void update(int& value)
{
	value = value + 1;
}

void update(const int& value)
{
	print(value);
}

int number = 1;
update(number); // seleciona int& (lvalue gravável prefere T& em vez de const T&)
```

Múltiplas sobrecargas viáveis são comparadas em pares usando dominância de Pareto: um candidato vence se não for pior em nenhum parâmetro e for estritamente melhor em pelo menos um:

- **Parâmetro único do mesmo tipo prefere por valor**: Quando `f(T)` e `f(T&)` (ou `f(const T&)`) possuem correspondências igualmente exatas em um único parâmetro, `f(x)` seleciona `f(T)` por valor (e um temporário da mesma forma prefere `f(T)` em vez de `f(const T&)`); escreva `f(&x)` para selecionar `f(T&)`. Quando apenas `f(T&)` e `f(const T&)` são viáveis, um lvalue mutável prefere `f(T&)` e um lvalue somente leitura prefere `f(const T&)`. Ambos vencem conversões numéricas implícitas (por exemplo, `f(int&)` vence `f(double)` para uma variável `int` `a`; escreva `f(cast<double>(a))` para selecionar `f(double)`).
- **Ambiguidade genuína multiparâmetro**: Quando parâmetros diferentes favorecem candidatos diferentes (por exemplo, `f(int, int&)` vs `f(int&, int)` chamados como `f(a, b)`), nenhum candidato domina em todos os parâmetros e a chamada é rejeitada como genuinamente ambígua; desambigue com `f(a, &b)` ou `f(&a, b)`.
- **`&x` no ponto de chamada não se aplica a operadores**: `&x` explícito é um marcador de argumento de chamada apenas para funções, métodos e construtores, nunca para expressões de operador (`a + b`, `a[i]`).

## Sobrecargas genéricas

Um candidato genérico é viável somente quando seus argumentos de tipo podem ser determinados, suas restrições são satisfeitas e seus parâmetros podem aceitar os argumentos:

```VeroScript
T identity<T>(T value)
{
	return value;
}

int number = identity(42);
string text = identity<string>("text");
```

Forneça argumentos de tipo explícitos ou ajuste os parâmetros quando a inferência for ambígua.

## Sobrecargas de operadores

Sobrecargas de operadores seguem as mesmas regras de correspondência de candidatos por dominância de Pareto (incluindo preferência por valor em operando único vs ambiguidade genuína em múltiplos operandos quando operandos favorecem candidatos diferentes), sem o marcador `&x` no ponto de chamada. Um operador membro inclui o objeto atual implícito, enquanto um operador não membro usa operandos explícitos; seus tipos de parâmetro e retorno devem satisfazer as regras de implementação do operador. Consulte [Operadores](../language-basics/operators.md) para declarações.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-reference/overload-resolution.md) · [de-DE](../../de-DE/language-reference/overload-resolution.md) · [es-ES](../../es-ES/language-reference/overload-resolution.md) · [fr-FR](../../fr-FR/language-reference/overload-resolution.md) · [it-IT](../../it-IT/language-reference/overload-resolution.md) · [ja-JP](../../ja-JP/language-reference/overload-resolution.md) · [ko-KR](../../ko-KR/language-reference/overload-resolution.md) · [pt-BR](overload-resolution.md) · [ru-RU](../../ru-RU/language-reference/overload-resolution.md) · [zh-CN](../../zh-CN/language-reference/overload-resolution.md) · [zh-TW](../../zh-TW/language-reference/overload-resolution.md)
