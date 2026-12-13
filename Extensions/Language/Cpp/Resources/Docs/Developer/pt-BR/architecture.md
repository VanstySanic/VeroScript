# Arquitetura do grupo C++

## Direção de dependência

O grupo C++ é uma camada de adaptador e conjunto de ferramentas acima de `VeroScript/`.
`VeroScriptCpp` fornece operações de incorporação e sessão. `VeroScriptCppAot`
depende diretamente do núcleo. `VeroScriptCppFrontend` é proprietário do modelo compartilhado de
declarações C++17; `VeroScriptCppBindGen` e `VeroScriptCppTranspiler` consomem
esse modelo de forma independente. Nenhum dos consumidores tem permissão para alterar a AST do
frontend para tornar sua própria política de rebaixamento conveniente.

O núcleo não inclui cabeçalhos de ferramentas C++. `VeroScriptInterop` é uma ABI C estável
separada e não é uma dependência de implementação do frontend C++, do BindGen ou do Transpiler.
A camada de incorporação C++ pode usar as interfaces públicas de runtime e binding do núcleo.

## Fronteira de depuração nativa

`VeroScriptSessionDebug.h` define a ponte C++ da Session consumida por um host ou por um
domínio ativo de Tooling. A Session é proprietária do registro da ponte e delimita a propriedade
compartilhada do depurador em torno de suas VMs reais de execução. Substituição/reversão de código
e encerramento notificam a ponte; VMs de encerramento deliberadamente não herdam seu depurador.
A fronteira exporta dados emprestados de programa/binding/código-fonte e contexto de execução.
O host copia metadados sincronizados e atende comandos de depuração enfileirados na thread de
execução em um ponto seguro parado. Não há dependência de Cpp para Tooling.
Tooling é proprietário do registro de domínios, do adaptador DAP e do ciclo de vida de transporte;
UE é proprietário da integração de editor/PIE, do tempo de vida de objetos e da política de pausa da thread de jogo.

`VeroScriptCppSessionDebugTests` verifica mutação de argumentos ao vivo, chamadas de objetos,
callbacks retidos, seleção do interpretador, reversão de recarga, limpeza de exceções,
remoção/substituição de ponte e agendamento de comandos na thread de protocolo. Essa fronteira pública
altera o layout C++ da Session: recompile hosts nativos com o SDK.
`VeroScriptCppJitContractTests` usa uma implementação pública independente de fábrica
para verificar a seleção explícita de backend por meio de configuração e entradas de fluxo,
e transições de código aquecido para depuração real na VM e de volta após a desconexão.
Ele não depende de uma implementação concreta de JIT.
O consumidor do SDK instalado exercita a anexação do depurador, mutação de variáveis locais ao vivo
e execução subsequente após a remoção usando cabeçalhos e bibliotecas exportados.
Testes de exemplo TCP usam um processo filho isolado com E/S e encerramento limitados;
eles não desanexam uma thread de servidor que toma emprestado o estado local da Session.

## Layout de código-fonte

Cada módulo nativo expõe cabeçalhos suportados em `Public/` e mantém
implementações e testes em `Private/`. O CMake descobre recursivamente
os arquivos-fonte privados, exclui os arquivos-fonte de testes focados do alvo da biblioteca e
cria executáveis de teste separadamente. Um cabeçalho público deve compilar nos testes de
cabeçalhos públicos sem depender de um caminho de inclusão privado.

## Modelo de saída compartilhado

O frontend relata diagnósticos com código, mensagem, localização de código-fonte e
dados de token/declaração. BindGen e Transpiler preservam esses diagnósticos em
seus objetos de resultado. Operações de projeto coletam todas as entradas antes de produzir
catálogos, referências, mapas de código-fonte ou manifestos. Auxiliares de saída rejeitam caminhos
que se referem ao mesmo arquivo e substituem arquivos somente após a operação completa
ser bem-sucedida.

## Regras de alteração

Alterações em uma struct pública, enum, localização de código-fonte, formato de arquivo gerado, alvo
CMake ou regra de subconjunto suportado exigem atualizações nos testes focados correspondentes
e na página de tópico relevante. Um README pode explicar um comando, mas o
cabeçalho público e os testes são autoritativos quanto ao comportamento.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/architecture.md) · [de-DE](../de-DE/architecture.md) · [es-ES](../es-ES/architecture.md) · [fr-FR](../fr-FR/architecture.md) · [it-IT](../it-IT/architecture.md) · [ja-JP](../ja-JP/architecture.md) · [ko-KR](../ko-KR/architecture.md) · [pt-BR](architecture.md) · [ru-RU](../ru-RU/architecture.md) · [zh-CN](../zh-CN/architecture.md) · [zh-TW](../zh-TW/architecture.md)
