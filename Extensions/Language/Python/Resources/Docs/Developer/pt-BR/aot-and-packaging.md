# Python AOT e empacotamento

## Emissor autônomo

`VeroScriptPythonAot` emite um módulo Python legível que contém seu pequeno
runtime de compatibilidade e não carrega a VM do VeroScript, a biblioteca Interop
nem a extensão CPython. O wrapper de controle pode localizar uma CLI fornecida
pelo usuário a partir de um caminho executável, raiz do SDK, diretório `bin`,
variáveis de ambiente ou `PATH`.

Chamadas de SDK com `FCodegenOptions` transportam definições de anotações de
`Bindings` para o processamento, incluindo políticas de nome `CaseSensitive`.
Metadados somente de anotação não adicionam dependência de tempo de execução;
funções e tipos de host em tempo de execução não são suportados.

## Contrato do pacote de código-fonte

O modo de pacote grava `__main__.py`, `__init__.py`, `_veroscript_runtime.py`,
`_veroscript_program.py` e `python-aot.manifest.json`. O grafo completo de
importações é verificado como um único programa. Os arquivos são preparados antes
da substituição, que só é permitida para um diretório regular vazio ou que
contenha um manifesto do VeroScript estruturalmente válido sem conteúdo estranho;
arquivos `__pycache__` reconhecidos do interpretador são conteúdo gerado
tolerado.

Links simbólicos finais e junções do Windows são rejeitados. Durante a
confirmação, o diretório antigo é movido de lado, de modo que o caminho de saída
pode ficar brevemente ausente. Uma confirmação com falha tenta restaurá-lo.

## Contrato de distribuição

A wheel e a distribuição de código-fonte carregam a extensão nativa com versão
correspondente, a biblioteca Interop, os arquivos-fonte Python, as informações de
tipo, a biblioteca padrão e os catálogos de localização. `VeroScriptVersion.h`,
os metadados do pacote e a versão do runtime importado devem concordar. A
validação de lançamento verifica a matriz suportada de CPython e plataformas, a
superfície de tipos do pacote instalado e a recompilação da distribuição de
código-fonte.

O runtime autônomo Python mapeia casos de domínio/estouro matemático para
resultados flutuantes do Core em vez de vazar `ValueError`/`OverflowError` do
Python: logaritmos de zero produzem infinito negativo, estouro de potência
preserva o caso de sinal inteiro ímpar, e floor/ceil/trunc preservam o zero com
sinal. O texto de NaN gerado em Python e C# segue a plataforma de destino,
incluindo a grafia do Darwin. Mantenha esses detalhes do emissor em testes de
regressão de backend; as verificações públicas de resultado finito pertencem a
[Math](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/math.md#floating-results).

<!-- docs-navigation -->

---

[Documentação de desenvolvimento](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/aot-and-packaging.md) · [de-DE](../de-DE/aot-and-packaging.md) · [es-ES](../es-ES/aot-and-packaging.md) · [fr-FR](../fr-FR/aot-and-packaging.md) · [it-IT](../it-IT/aot-and-packaging.md) · [ja-JP](../ja-JP/aot-and-packaging.md) · [ko-KR](../ko-KR/aot-and-packaging.md) · [pt-BR](aot-and-packaging.md) · [ru-RU](../ru-RU/aot-and-packaging.md) · [zh-CN](../zh-CN/aot-and-packaging.md) · [zh-TW](../zh-TW/aot-and-packaging.md)
