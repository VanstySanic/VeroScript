# constexpr

`constexpr` exige um valor escalar em tempo de compilação. Ele implica `const` e oferece suporte a variáveis locais, de módulo e de namespace, além de campos explicitamente `static constexpr`.

Funções livres, funções de namespace e métodos estáticos podem ser `constexpr`, incluindo templates suportados. Os parâmetros e o valor de retorno não `void` devem ser `bool`, inteiros de largura fixa, `char` ou enums. As funções suportam variáveis locais escalares inicializadas, atribuição, ramificações, laços, `switch` e recursão limitada. Uma chamada comum com argumentos em tempo de execução continua sendo uma chamada comum.

Todas as ramificações de instruções `if` comuns são verificadas; `if constexpr` verifica apenas a ramificação selecionada. A execução em tempo de compilação não pode chamar callbacks nativos, acessar estado global mutável, construir objetos ou usar referências, valores de ponto flutuante, strings, contêineres, exceções ou tarefas assíncronas. Parâmetros comuns de função não podem inicializar uma variável local explicitamente `constexpr`.

Inicializadores constantes, argumentos/padrões de template de valor, comprimentos fixos de array, rótulos `case` inteiros/enum e valores de enum usam o mesmo avaliador exato. Estouro (*overflow*), conversões inválidas, divisão por zero e orçamentos esgotados são erros; eles não fazem fallback para inicialização em tempo de execução. A avaliação em curto-circuito ignora aritmética em ramificações não selecionadas.

Declarações `constexpr` exportadas usam importações normais. Compile arquivos `.vslib` sem código-fonte por meio dos serviços centrais de compilação/empacotamento para que o contexto de definição original e as dependências auxiliares privadas sejam mantidos. Carregar uma biblioteca desse tipo não reexecuta processadores de compilação.

Hosts configuram `FCompileOptions::ConstantEvaluationLimits`; usuários diretos do compilador podem usar `SetConstantEvaluationLimits`. Os padrões são 1.000.000 unidades de trabalho, 64 chamadas, profundidade 256 de expressão/nativa, 16 MiB de armazenamento temporário e 8 MiB de cache. Limites positivos são obrigatórios; tamanho de cache zero desabilita o cache. O cancelamento de análise e os prazos permanecem ativos. Os limites da VM em tempo de execução são separados.

`is_constexpr()` em descritores de reflexão de campo, método, função e global consulta o qualificador compilado. Visualizações de declaração de `std::compiler` expõem `is_constexpr`. Consultas não executam funções constantes. O Core AOT usa o mesmo bytecode; exportadores independentes rebaixam constantes aceitas para literais tipados e mantêm suas restrições existentes de template.

```VeroScript
constexpr int square(int value)
{
	return value * value;
}
constexpr int capacity = square(8);

int main()
{
	constexpr int count = capacity + 1;
	int input = 3;
	print(count);         // 65
	print(square(input)); // 9
	return 0;
}
```

[constexpr.vs](../../../../Scripts/examples/constexpr.vs)

Exportadores independentes mantêm seus limites de recursos existentes. C++ recebe extensões fechadas de array resolvidas; arrays fixos rejeitados por C# ou Python e constantes genéricas dependentes de instância usam o Core AOT. Padrões de função mantêm as restrições existentes de literal/valor de template.

## Ramificações if constexpr

A condição deve ser uma constante `bool`, inteira, `char` ou de enum sem escopo; enums com escopo exigem uma conversão explícita. Chamadas `constexpr` e valores de template são suportados; parâmetros comuns de tempo de execução não são condições constantes. Cada instância de template seleciona de forma independente. Ambas as ramificações devem passar pela análise sintática, mas apenas a ramificação selecionada passa por verificação de tipos, instanciação adicional, análise de caminho de retorno e análise de captura de lambda. Ela mantém seu próprio escopo de bloco. Funções comuns usam a mesma regra; `if` comum ainda verifica ambas as ramificações.

```VeroScript
template<int N>
int sum()
{
	if constexpr (N == 0)
		return 0;
	else
		return N + sum<N - 1>();
}
```

Funções `constexpr` também suportam essa instrução, mas parâmetros comuns não podem se tornar sua condição mesmo durante uma chamada constante. VM, JIT e Core AOT consomem o mesmo resultado selecionado. Exportações de código-fonte genéricas dependentes de instância mantêm o requisito existente do Core AOT.

Membros simples de enums locais sem escopo também são condições constantes, seguindo o sombreamento léxico comum. Um inicializador `const` avaliado sob demanda mantém seu ambiente de declaração, sem ser afetado por declarações posteriores. Lambdas podem usar constantes de enum envolventes sem capturar armazenamento em tempo de execução; enums locais em templates são avaliados por instância concreta.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-reference/constexpr.md) · [de-DE](../../de-DE/language-reference/constexpr.md) · [es-ES](../../es-ES/language-reference/constexpr.md) · [fr-FR](../../fr-FR/language-reference/constexpr.md) · [it-IT](../../it-IT/language-reference/constexpr.md) · [ja-JP](../../ja-JP/language-reference/constexpr.md) · [ko-KR](../../ko-KR/language-reference/constexpr.md) · [pt-BR](constexpr.md) · [ru-RU](../../ru-RU/language-reference/constexpr.md) · [zh-CN](../../zh-CN/language-reference/constexpr.md) · [zh-TW](../../zh-TW/language-reference/constexpr.md)
