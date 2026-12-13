# Documentação técnica de Python do VeroScript

Este diretório documenta o grupo de linguagem Python para mantenedores e autores
de vinculações. Ele descreve contratos de código-fonte e binários; não é um
tutorial de Python para usuários. A sintaxe Python, a sintaxe VeroScript, os
nomes de API, os nomes de módulos, as opções de comando, as chaves JSON e os
diagnósticos permanecem exatamente como escritos no código-fonte.

## Propriedade dos módulos

O grupo contém cinco módulos:

- `VeroScriptPython` é o adaptador CPython sobre a C Interop ABI estável. Ele
  gerencia sessões, valores tipados, contêineres, pacotes, callbacks, reflexão,
  chamáveis retidos, serialização e classes de host apoiadas em Python.
- `VeroScriptPythonAot` emite código-fonte Python autônomo ou um pacote de
  código-fonte com múltiplos arquivos. A saída gerada não carrega a VM, a
  biblioteca compartilhada Interop nem a extensão CPython.
- `VeroScriptPythonFrontend` analisa estaticamente o subconjunto suportado de
  declarações tipadas do Python 3.11 sem importar nem executar os módulos de
  entrada.
- `VeroScriptPythonBindGen` converte declarações do front-end em metadados do
  Binding Catalog e referências de API por entrada.
- `VeroScriptPythonTranspiler` reduz o subconjunto tipado suportado de Python
  para VeroScript e valida o código-fonte gerado com o compilador real.

## Limite das ferramentas estáticas

Frontend, BindGen e Transpiler são ferramentas estáticas. Elas não devem
importar, executar nem usar efeitos colaterais de tempo de execução de um módulo
de entrada. Recursos dinâmicos não suportados, assinaturas sem tipagem, semântica
de precisão arbitrária que não possa ser preservada, comportamento assíncrono,
reflexão e herança não suportada devem falhar explicitamente em vez de serem
aproximados.

O modo de projeto resolve o grafo completo de módulos fornecidos antes da saída.
O layout relativo de pacotes, os nomes de módulos, as importações, os mapas de
código-fonte, as referências de API e as entradas de manifesto devem permanecer
mutuamente consistentes. As saídas são preparadas e confirmadas com reversão de
melhor esforço; a substituição não deve ocorrer após falha na análise, redução,
resolução de importações ou validação final pelo compilador.

## Limite de tempo de execução e código gerado

O adaptador CPython libera o GIL em torno do trabalho nativo onde a
implementação permite e o readquire para callbacks Python. Restrições da thread
criadora, propriedade de chamáveis retidos, reentrância de callbacks e
sincronização de estado Python compartilhado fazem parte do contrato público. Um
callback de worker não deve chamar uma operação de sessão restrita à thread
criadora.

O runtime AOT autônomo preserva a semântica de inteiros, contêineres, exceções,
módulos e concorrência do VeroScript apenas para o subconjunto executável
documentado. Workers gerados usam threads do sistema operacional, isolam globais
de script e campos estáticos, e preservam a identidade de canais como o mecanismo
explícito e sincronizado de compartilhamento.

## Detalhes de objetos e artefatos Python

Os principais objetos de tempo de execução são `Session`, `Value`, `Package`,
handles de chamáveis retidos, `HostParameter` e objetos de registro de
classes/funções de host. Uma sessão deve ser fechada explicitamente em sua thread
criadora. Contêineres `Value` usam tipos de elementos explícitos para que
contêineres vazios e estreitos não dependam de inferência de tipo do Python; a
iteração e `keys()`/`values()`/`items()` retornam snapshots próprios. Callbacks
de host e callbacks de mutação têm regras separadas de exceção e threading, e o
estado pertencente a callbacks deve fornecer sua própria sincronização.

O pacote AOT contém um manifesto e arquivos de runtime de compatibilidade. A
substituição prepara os arquivos primeiro e só é permitida para um diretório
regular vazio ou que contenha um manifesto AOT Python do VeroScript
estruturalmente válido sem conteúdo estranho; arquivos `__pycache__` reconhecidos
do interpretador são os únicos extras gerados tolerados. Links finais e junções do
Windows são rejeitados; o caminho de saída pode ficar brevemente ausente durante
a confirmação, e falhas tentam restauração. O programa gerado escolhe o
interpretador Python do usuário e não descobre nem empacota um SDK Python.

## Empacotamento e versionamento

A wheel e a distribuição de código-fonte devem conter a extensão nativa, a
biblioteca Interop, os arquivos-fonte Python, as informações de tipo, a
biblioteca padrão e os ativos de localização correspondentes.
`VeroScriptVersion.h` é a fonte autoritativa de versão semântica; os metadados do
pacote e a versão importada em tempo de execução devem concordar.

O modo de projeto do Frontend emite um artefato AST por entrada mais um manifesto
de projeto. O modo de projeto do BindGen emite um Binding Catalog mesclado, uma
referência de API por entrada e `bindgen.manifest.json`. O modo de projeto do
Transpiler preserva o layout relativo de pacotes, resolve importações relativas
ao projeto fornecidas, emite mapas de código-fonte e grava
`transpile.manifest.json` apenas após a validação do grafo completo. Uma
importação com falha, módulo duplicado, declaração ambígua ou verificação final
do compilador deve deixar a saída anterior intacta.

## Páginas detalhadas

- [Runtime e ferramentas estáticas Python](runtime-and-tools.md)
- [Python AOT e empacotamento](aot-and-packaging.md)
- [Contrato de toolchain e pacotes Python](toolchain-and-packaging.md)

## Fonte da verdade

Use os pacotes-fonte Python, o código do adaptador nativo, a AST do front-end, os
testes do gerador e do transpilador, os arquivos CMake, os metadados de pacote e
as ferramentas de validação de distribuição como fonte da verdade. Atualize este
documento sempre que um subconjunto suportado, regra de threading, artefato
gerado, layout de pacote ou mapeamento de ABI mudar.

[Python no Android e iOS](mobile.md)

<!-- docs-navigation -->

---

[Documentação de desenvolvimento](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
