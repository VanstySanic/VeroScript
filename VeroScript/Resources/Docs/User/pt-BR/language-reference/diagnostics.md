# Diagnósticos e erros

Problemas no VeroScript geralmente se dividem em diagnósticos de compilação e erros em tempo de execução. Diagnósticos de compilação precisam ser corrigidos antes da execução; erros em tempo de execução ocorrem somente quando o caminho relevante é executado.

## Diagnósticos de compilação

A compilação verifica estrutura léxica e sintática, busca de nomes, conversões, sobrecargas, restrições genéricas, implementação de interfaces, visibilidade de módulos e regras de declaração. Use `--check` para compilar sem executar o script:

```powershell
veroscript --check script.vs
```

O modo de verificação não chama `main`, sendo adequado para verificações ao salvar no editor, validação em CI e verificação antes do empacotamento. Os diagnósticos incluem informações de arquivo, linha e coluna, exibem nomes de código-fonte limpos (preservando assinaturas de sobrecarga, escopos, argumentos genéricos e camadas de referência/`const` sem marcadores internos de ligação) e apontam separadores de acesso `.` / `::` inválidos. Uma única causa raiz pode produzir vários diagnósticos relacionados, portanto corrija o primeiro erro primeiro.

## Erros em tempo de execução

Falhas em tempo de execução podem resultar de:

- um índice fora dos limites em array, string ou contêiner;
- um `assert` cuja condição seja `false`;
- uma tentativa de chamar um delegate não vinculado ou realizar outra operação inválida em tempo de execução;
- uma operação falha de arquivo, diretório ou diretório de trabalho;
- uma operação inválida em um canal fechado;
- limites de profundidade de recursão, operações de tipo ou vinculação de host.

Uma falha em tempo de execução encerra a execução atual ou é relatada por meio do resultado de execução e do fluxo de erro do host. Um host embarcado deve inspecionar `FRunResult` e preservar o texto de erro e as localizações de diagnóstico quando necessário.

A execução VM, mista e JIT usa os mesmos diagnósticos de linguagem. Quando um kernel JIT
relata uma falha aritmética ou de conversão, o runtime a mapeia de volta
para a melhor localização de código-fonte disponível e mantém qualquer diagnóstico auxiliar
mais específico. Hosts devem consumir o diagnóstico estruturado e a localização em vez
de corresponder ao texto de exibição localizado.

## Exceções de script

`throw` lança um valor de script que pode se propagar por chamadas e ser tratado por
`try`/`catch`. Um manipulador tipado ou `catch (...)` pode tratar exceções de script, mas
não pode interceptar falhas do mecanismo/runtime, incluindo um `assert` que falhou. Um
bloco `finally` ainda é executado enquanto qualquer tipo de falha se propaga. Consulte
[Fluxo de controle](../language-basics/control-flow.md#exceptions) para a sintaxe
completa e as regras de correspondência.

## Idioma e saída

A ferramenta de linha de comando pode selecionar o idioma de diagnóstico:

```powershell
veroscript --lang en --check script.vs
```

`VERO_LANG` também pode selecionar o idioma padrão. A saída padrão do script e a saída de erro de diagnóstico são fluxos separados e devem permanecer separados em uma integração de host.

## Ordem de investigação

As páginas de referência devem estabelecer primeiro declarações, escopos, tipos e visibilidade de módulos. Para uma falha real, use `--check` para eliminar problemas de compilação, reproduza falhas em tempo de execução com entrada mínima e depois inspecione permissões do host, caminhos de importação e caminhos de busca da biblioteca padrão.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-reference/diagnostics.md) · [de-DE](../../de-DE/language-reference/diagnostics.md) · [es-ES](../../es-ES/language-reference/diagnostics.md) · [fr-FR](../../fr-FR/language-reference/diagnostics.md) · [it-IT](../../it-IT/language-reference/diagnostics.md) · [ja-JP](../../ja-JP/language-reference/diagnostics.md) · [ko-KR](../../ko-KR/language-reference/diagnostics.md) · [pt-BR](diagnostics.md) · [ru-RU](../../ru-RU/language-reference/diagnostics.md) · [zh-CN](../../zh-CN/language-reference/diagnostics.md) · [zh-TW](../../zh-TW/language-reference/diagnostics.md)
