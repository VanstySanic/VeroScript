# Funções integradas

Veja [Fundação da biblioteca padrão](foundation.md#foundation-imports).

A fronteira entre funções integradas e os [módulos da biblioteca padrão](index.md) é intencional: use funções integradas para as menores primitivas de tempo de execução e prefira os módulos correspondentes para funcionalidades de alto nível de strings, arquivos, caminhos, concorrência e eventos.

## Saída

| Função | Descrição |
| --- | --- |
| `print(value)` | Grava um valor na saída padrão. Com uma string de formato e argumentos adicionais, usa formatação com chaves; `{{` e `}}` emitem chaves literais. |
| `printf(format, ...)` | Grava saída formatada com conversões no estilo `printf`; sua sintaxe de formato é diferente de `print`. |
| `eprint(value)` | Grava um valor no fluxo de erro. |

```VeroScript
int main()
{
	int score = 97;
	print("score={}", score);
	printf("score=%03d", score);
	eprint("diagnostic");
	return 0;
}
```

Use as funções `format` ou `formatf` da biblioteca padrão quando o resultado formatado precisar ser armazenado em uma variável. Veja [Comportamento de strings na linguagem](../language-basics/strings.md#formatting) e o [módulo de strings](string.md) para campos, conversões, largura, precisão e limites de erro.

## Fluxos de console

As funções `std::console` são fornecidas pelo runtime e não exigem
importação. Elas existem apenas no namespace para que sua semântica de fluxo e terminal
interativo permaneça explícita:

| Função | Descrição |
| --- | --- |
| `std::console::write(value)` | Grava um valor na saída padrão sem adicionar nova linha. |
| `std::console::error(value)` | Grava um valor no fluxo de erro sem adicionar nova linha. |
| `std::console::flush()` | Descarrega a saída padrão pendente. |
| `std::console::clear()` | Limpa a saída interativa quando o host suporta; retorna se a operação foi executada. |
| `std::console::is_interactive()` | Retorna se tanto a entrada padrão quanto a saída padrão são interativas. |

Use `std::console::flush()` quando um fragmento de progresso precisar ficar visível antes
da próxima nova linha ou antes que o script ceda o controle a uma ferramenta do host. Adaptadores de depuração
encaminham a saída padrão e a saída de erro descarregadas como eventos de saída separados.

### Controles de terminal

| API | |
| --- | --- |
| `supports_color()`, `supports_cursor()`, `supports_clear()`, `is_output_terminal()` | Sondas de capacidade: cor, cursor, limpeza de tela/linha e terminal de saída. |
| `set_color(string foreground, string background)`, `reset_style()` | Define primeiro plano/fundo; restaura o estilo. |
| `clear_line(string mode)` | Limpa `all`, `before` ou `after` o cursor, incluindo sua célula atual; o cursor permanece no lugar. |
| `move_cursor(int column, int row)`, `set_cursor_visible(bool visible)` | Move para `(column, row)` baseado em zero; mostra/oculta o cursor. |
| `width()`, `height()` | Colunas/linhas visíveis; `0` quando desconhecido. |

Os controles retornam `bool`: `false` significa não suportado ou falha. Saída redirecionada nunca recebe sequências de escape de terminal automáticas. A entrada não precisa ser interativa para controles de saída. `clear()` limpa a tela visível e move para sua origem; não apaga o histórico de rolagem. Coordenadas devem ser inteiros em `0..32766`; posições fora de uma janela visível conhecida retornam `false`. Tipos inválidos, nomes de cores e modos de linha são erros, mesmo em um fluxo simples. Todas as mutações exigem permissão de saída de console; consultas são somente leitura.

As cores são `black`, `red`, `green`, `yellow`, `blue`, `magenta`, `cyan`, `white`, suas variantes `bright_` e `default`. Forneça tanto o primeiro plano quanto o fundo. Na fronteira externa de execução, o estilo alterado e a visibilidade do cursor são restaurados mesmo após erros, cancelamento ou esgotamento de instruções. A restauração é feita por melhor esforço quando a própria saída falha. Hosts POSIX/personalizados restauram o estilo padrão e um cursor visível. A VM no Windows e todos os três alvos AOT restauram o estado nativo original.

Coletores de log/UI incorporados não expõem controles de terminal por padrão. Hosts C++ podem sobrescrever `QueryConsole`/`ExecuteConsole`; as opções de sessão da ABI C e as opções de C#/Python oferecem callbacks de consulta/controle correspondentes. Callbacks opcionais de texto exato recebem o texto de `write()` imediatamente sem nova linha adicionada. Mantenha os callbacks vivos até o descarte da sessão; callbacks de workers podem ser executados concorrentemente. Coletores de captura em dispositivos móveis e navegadores permanecem simples por padrão. Veja `console_demo.vs` nos exemplos.

```VeroScript
if (std::console::supports_color())
{
	std::console::set_color("bright_green", "default");
}
std::console::write("Ready\n");
std::console::flush();
std::console::reset_style();
```

<a id="conversions"></a>

## Conversões

| Função | Descrição |
| --- | --- |
| `to_int(value)` | Converte para `int`. Valores de ponto flutuante são truncados em direção a zero; valores fora do intervalo e não finitos são erros. |
| `to_double(value)` | Converte para `double`. |
| `to_float(value)` | Converte para `float`; o resultado é armazenado como binary32. |
| `to_unsigned(value)` | Converte para `unsigned int`, rejeitando valores negativos, fora do intervalo e inválidos. Valores de ponto flutuante são truncados em direção a zero. |
| `to_int64(value)` | Converte para `int64` com verificação de intervalo. |
| `to_uint64(value)` | Converte para `uint64` com verificação de intervalo. |
| `to_string(value)` | Converte um valor para string. |
| `to_wstring(value)` | Converte explicitamente um valor `string` ou `wstring` para string larga (`wstring`). |

```VeroScript
int main()
{
	int count = to_int(12.75);
	double ratio = to_double(3);
	unsigned int flags = to_unsigned(true);
	string text = to_string(count);
	wstring wide = to_wstring(text);
	print("count={}, ratio={}, flags={}", count, ratio, flags);
	print(wide);
	return 0;
}
```

As funções de conversão não analisam texto arbitrário como números. Use `std::io::read_int` ou `std::io::read_double` para entrada numérica; para texto de arquivo ou protocolo, defina as regras de análise explicitamente no script.

## Auxiliares numéricos e de coleção

| Função | Descrição |
| --- | --- |
| `abs(value)` | Retorna o valor absoluto de um valor numérico. |
| `min(a, b)` | Retorna o menor de dois valores numéricos. |
| `max(a, b)` | Retorna o maior de dois valores numéricos. |
| `len(value)` | Retorna a contagem de elementos de uma string, array ou contêiner padrão. Para um multiset, retorna o número total de ocorrências. |
| `range(int64 count)` | Aceita uma contagem `int64` e retorna um `array<int>` contendo `0` até `count - 1`. Uma contagem negativa produz um array vazio; uma contagem maior que `1000000` é um erro de tempo de execução. |

```VeroScript
int main()
{
	array<int> values = range(4);
	print("size={}", len(values));
	print("low={}, high={}, distance={}", min(-2, 5), max(-2, 5), abs(-9));
	return 0;
}
```

`len(value)` retorna um `int64` não negativo (`0` até `9223372036854775807`). Valores nulos, tipos não suportados e comprimentos não representáveis relatam um erro de tempo de execução. Consultas existentes de `size`, `capacity` e contagem de elementos de contêineres também retornam `int64`. Use `int64` para comprimentos e índices lineares. Atribuir um resultado a `int` realiza a conversão numérica verificada comum e falha se o valor não couber; um tipo mais largo não remove limites de alocação nativa ou de contêineres do backend.

## Ambiente, tempo e fluxo de controle

| Função | Descrição |
| --- | --- |
| `std::environment::getenv(name)` | Lê uma variável de ambiente do processo host; uma variável ausente retorna uma string vazia. O nome não deve ser vazio. |
| `std::environment::setenv(name, value)` | `setenv(name, "")` armazena um valor vazio existente. Use `unsetenv` para excluir; excluir uma variável ausente tem êxito. `try_getenv` distingue ausente de vazio. Nomes devem ser não vazios, sem `=` ou NUL; valores não devem conter NUL. Nomes de ambiente no Windows mantêm a semântica sem diferenciação de maiúsculas/minúsculas da plataforma; nomes POSIX permanecem sensíveis a maiúsculas/minúsculas. |
| `std::chrono::now()` | Retorna o número de segundos, como `double`, desde a época Unix de acordo com o relógio do sistema. |
| `std::chrono::steady_now()` | Retorna um valor de relógio monotônico em segundos. Use diferenças entre leituras para medições de tempo decorrido; não é um carimbo de data/hora do relógio de parede. |
| `std::this_thread::sleep(milliseconds)` | Suspende a thread atual do script pelo número especificado de milissegundos. O argumento deve ser não negativo. |
| `assert(condition[, message])` | Exige uma condição `bool` e uma mensagem `string` opcional. Uma condição `false` relata um erro de tempo de execução; uma condição `true` não produz saída. |
| `exit(code)` | Solicita o encerramento do script com o código de saída inteiro especificado. |

```VeroScript
int main()
{
	std::environment::setenv("VERO_MODE", "docs");
	print(std::environment::getenv("VERO_MODE"));

	double started = std::chrono::steady_now();
	std::this_thread::sleep(1);
	assert(std::chrono::steady_now() >= started);
	exit(0);
	return 0;
}
```

`assert` aceita um ou dois argumentos. O primeiro argumento deve ser `bool`; quando
presente, o segundo argumento deve ser `string`. Em caso de falha, uma mensagem não vazia
é incluída no diagnóstico. Uma mensagem vazia usa o diagnóstico de asserção padrão.
A falha é um erro de tempo de execução, não uma exceção de script, portanto não é
capturada por `catch (...)` ou outro manipulador tipado.

Variáveis de ambiente pertencem ao processo host. Se uma alteração afeta lógica posterior do host depende da plataforma do host e do modo de incorporação.

## Entrada padrão

| Função | Descrição |
| --- | --- |
| `std::io::read_token()` | Lê o próximo token delimitado por espaços em branco da entrada padrão. |
| `std::io::read_string()` | Lê o próximo token de string. |
| `std::io::read_int()` | Lê e analisa o próximo token inteiro. |
| `std::io::read_double()` | Lê e analisa o próximo token de ponto flutuante. |
| `std::io::read_bool()` | Lê e analisa `true` ou `false`. |

Fim da entrada ou um token inválido produz um diagnóstico. Essas funções destinam-se à entrada simples de linha de comando; protocolos de entrada mais complexos pertencem ao host ou às APIs da biblioteca padrão orientadas a arquivos.

## Nomes exclusivos de implementação

Nomes que começam com `__` (por exemplo, `__read_file` e `__format`) são reservados para o compilador, runtime e implementação da biblioteca padrão. Módulos de script comuns não podem chamá-los; use as funções públicas listadas na [referência da biblioteca padrão](index.md).

- [Fundação da biblioteca padrão](foundation.md)

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/builtins.md) · [de-DE](../../de-DE/standard-library/builtins.md) · [es-ES](../../es-ES/standard-library/builtins.md) · [fr-FR](../../fr-FR/standard-library/builtins.md) · [it-IT](../../it-IT/standard-library/builtins.md) · [ja-JP](../../ja-JP/standard-library/builtins.md) · [ko-KR](../../ko-KR/standard-library/builtins.md) · [pt-BR](builtins.md) · [ru-RU](../../ru-RU/standard-library/builtins.md) · [zh-CN](../../zh-CN/standard-library/builtins.md) · [zh-TW](../../zh-TW/standard-library/builtins.md)
