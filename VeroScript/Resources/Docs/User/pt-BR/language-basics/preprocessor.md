# Pré-processador

O pré-processador é executado antes da análise léxica e semântica. Ele oferece suporte a compilação condicional, macros semelhantes a objetos, macros semelhantes a funções, conversão em string (stringification), concatenação de tokens e inclusão de módulos.

## Macros semelhantes a objetos

Uma macro semelhante a objeto substitui um nome por uma sequência predefinida de tokens:

```VeroScript
#define VERSION 2
#define MAX_COUNT 64

int version = VERSION;
int capacity = MAX_COUNT;
```

A expansão de macros ocorre antes que o compilador execute a verificação de tipos. Uma macro não possui tipo estático próprio no VeroScript; a expressão expandida ainda deve satisfazer as regras normais de sintaxe e de tipos.

## Macros semelhantes a funções

Uma macro semelhante a função aceita argumentos. Coloque parênteses nos argumentos em expressões compostas para que a expansão não altere sua precedência:

```VeroScript
#define MAX(a, b) ((a) > (b) ? (a) : (b))

int value = MAX(3, 8);
```

Use macros para substituições simples de tokens. Prefira uma função ou função genérica quando verificação de tipos, sobrecargas ou comportamento de depuração forem importantes.

## Conversão em string e concatenação de tokens

Dentro de uma macro semelhante a função, `#` converte um argumento em texto e `##` concatena tokens adjacentes em um único token:

```VeroScript
#define STR(x) #x
#define CAT(a, b) a##b

int VALUE = 9;
string name = STR(hello);
int result = CAT(VAL, UE);
```

A conversão em string e a concatenação de tokens ocorrem durante a expansão de macros. O resultado concatenado ainda deve ser um token VeroScript válido.

## Macros variádicas

Uma macro semelhante a função pode usar `...` para aceitar argumentos adicionais e expandi-los por meio de `__VA_ARGS__`:

```VeroScript
#define LOG(fmt, ...) print(fmt, ##__VA_ARGS__)

LOG("ready");
LOG("value={}", 42);
```

A implementação atual oferece suporte a `##__VA_ARGS__` para remover a vírgula extra quando nenhum argumento variádico é fornecido. Ela também oferece suporte a `__VA_OPT__(tokens)`: os tokens dentro dos parênteses são emitidos quando os argumentos variádicos não são vazios e omitidos caso contrário:

```VeroScript
#define LOG(fmt, ...) print(fmt __VA_OPT__(,) __VA_ARGS__)

LOG("ready");
LOG("value={}", 42);
```

`__VA_OPT__` é válido apenas na lista de substituição de uma macro variádica e deve ser seguido por um par balanceado de parênteses.

## Macros embutidas dinâmicas

O compilador também fornece duas macros geradas a partir do contexto do módulo-fonte atual:

| Macro | Expansão |
| --- | --- |
| `__FILE__` | O caminho lógico normalizado do módulo atual; `<memory>` para código-fonte sem caminho. |
| `__LINE__` | A linha física do código-fonte que contém a invocação da macro, começando em `1`. |

Elas são calculadas no contexto de pré-processamento de cada módulo, em vez de serem macros globais comuns:

```VeroScript
#define REPORT(name) print("{}:{} {}", __FILE__, __LINE__, name)

int main()
{
	REPORT("ready");
	return 0;
}
```

`__FILE__`, `__LINE__`, `__VA_ARGS__` e `__VA_OPT__` são nomes reservados. Um script, uma definição inicial de linha de comando, uma macro predefinida do host ou um parâmetro de macro de função não podem redefini-los.

## Compilação condicional

Use `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else` e `#endif` para selecionar qual código-fonte participa da compilação posterior:

```VeroScript
#define VERSION 2

#if VERSION >= 2
int feature_level = 2;
#else
int feature_level = 1;
#endif
```

O conjunto completo de diretivas de código-fonte é `#include`, `#define`, `#export define`, `#undef`, `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else`, `#endif` e `#error`. Nas condições, tanto `defined(NAME)` quanto `defined NAME` testam se uma macro existe. As macros são expandidas primeiro; qualquer identificador que permaneça indefinido é avaliado como zero.

Expressões `#if` usam constantes inteiras de 64 bits (decimal, octal no estilo C com zero à esquerda ou hexadecimal), parênteses, `+ - ! ~` unários, aritméticos `* / % + -`, deslocamentos, comparações, igualdade, bit a bit `& ^ |`, curto-circuito `&& ||` e `?:`. Elas não usam as regras de literais de script para prefixos binários ou separadores de dígitos. Divisão por zero e estouro em um ramo avaliado são erros; ramos ignorados por curto-circuito não são avaliados.

Um `#error message` ativo interrompe o pré-processamento e preserva a mensagem aparada no diagnóstico; um ramo condicional inativo o ignora. A mensagem não passa por expansão de macros. `#warning`, `#line` e `#pragma` (incluindo `#pragma once`) não são suportados e são relatados pelo nome.

A ferramenta de linha de comando pode fornecer uma macro semelhante a objeto simples com `-D` ou `--define`. Arquivos-fonte ainda podem definir as macros semelhantes a funções e variádicas descritas acima:

```powershell
veroscript -D ENABLE_LOGGING=1 script.vs
```

## Incluindo um módulo

`#include` é um alias para `export import`: ele expõe e reexporta declarações públicas e macros públicas, sem inclusão textual.

```VeroScript
#include "math.vs"

int main()
{
	print(std::clamp_int(15, 0, 10));
}
```

Use `import` e `export import` ao expressar dependências de módulo e reexportações. Não trate `#include` como um mecanismo de inclusão de texto no estilo C++.

## Macros públicas

<a id="exported-macro-contract"></a>

Use `#export define` com a mesma sintaxe semelhante a objeto, semelhante a função e variádica de `#define`. Definições comuns permanecem privadas. Um `import` explícito expõe as macros públicas finais do destino imediatamente após sua string de caminho; `export import` também as reexporta. `#include` é um alias para `export import`, incluindo tanto declarações públicas quanto macros públicas. Essas regras também se aplicam a bibliotecas `.vslib`. Importações implícitas do host também fornecem macros públicas concluídas desde o início do código-fonte consumidor, sem reexportá-las. Provedores e suas dependências explícitas estabelecem suas interfaces primeiro; dependências de macros entre provedores exigem `import` comum. Macros privadas permanecem privadas, e definições conflitantes seguem as regras normais de importação. Por exemplo, `veroscript --implicit-import settings.vs main.vs` torna as macros públicas em `settings.vs` disponíveis sem um `import` em `main.vs`.

```VeroScript
// settings.vs
#define PRIVATE_VALUE 7
#export define VALUE 21
#export define DOUBLE(x) ((x) * 2)
```

```VeroScript
// main.vs
import "settings.vs";
int main()
{
	print(DOUBLE(VALUE));
	return 0;
}
```

Um corpo de substituição é expandido no ambiente de macros do chamador; macros auxiliares privadas não são capturadas. Exporte auxiliares explicitamente quando necessário. `__FILE__` e `__LINE__` descrevem a invocação. Definições diferentes com o mesmo nome entram em conflito, mesmo com corpos idênticos. Use `#undef` antes de substituir uma definição importada. Importações repetidas da mesma definição original são idempotentes; importar novamente após `#undef` a restaura. Redefinir com `#define` comum torna a definição final privada; `#undef` a remove da interface pública.

Ciclos sem definições de macros públicas continuam sendo suportados. Um fechamento de código-fonte cíclico contendo qualquer `#export define`, incluindo uma diretiva inativa, é rejeitado porque sua interface pública não pode ser determinada. Remova o ciclo de importação no código-fonte. Bibliotecas congelam exportações condicionais em tempo de compilação; pacotes de aplicação não carregam uma interface pública de macros.

> **Nota de migração (0.8.1)**: A grafia legada `#define_export` foi removida na 0.8.1 e é rejeitada em tempo de compilação (inclusive dentro de ramos `#if 0` inativos). Substitua todas as ocorrências por `#export define`.

<a id="preprocess-resource-limits"></a>

## Limites de recursos de pré-processamento

Por padrão, o pré-processamento limita a saída expandida de cada arquivo, incluindo texto de substituição intermediário, a 32 MiB. Uma compilação compartilha um orçamento de trabalho de 268.435.456 unidades internas entre seus arquivos. Exceder qualquer um dos limites relata um erro de pré-processamento e rejeita a compilação. Unidades de trabalho não são instruções de VM nem uma garantia de tempo. Integrações nativas incorporadas podem fornecer `FPreprocessContext::Budget` com um `FPreprocessBudget`; zero é um limite zero, não uma configuração ilimitada. Esses limites são separados dos orçamentos de execução de extensões de compilação em script.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/preprocessor.md) · [de-DE](../../de-DE/language-basics/preprocessor.md) · [es-ES](../../es-ES/language-basics/preprocessor.md) · [fr-FR](../../fr-FR/language-basics/preprocessor.md) · [it-IT](../../it-IT/language-basics/preprocessor.md) · [ja-JP](../../ja-JP/language-basics/preprocessor.md) · [ko-KR](../../ko-KR/language-basics/preprocessor.md) · [pt-BR](preprocessor.md) · [ru-RU](../../ru-RU/language-basics/preprocessor.md) · [zh-CN](../../zh-CN/language-basics/preprocessor.md) · [zh-TW](../../zh-TW/language-basics/preprocessor.md)
