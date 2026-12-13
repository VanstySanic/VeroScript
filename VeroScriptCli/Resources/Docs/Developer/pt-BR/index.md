# Documentação técnica da CLI do VeroScript

`VeroScriptCli` é uma camada fina de processo. Ela fornece os pontos de entrada `veroscript`,
`veroscript-lsp` e `veroscript-dap` sem reimplementar o
compilador, a VM, a API de incorporação C++ nem a semântica de serviços de linguagem.

## Responsabilidades do processo

A CLI é responsável por análise de argumentos, despacho de comandos, fluxos em nível de processo, orquestração de REPL e
observação (`watch`), seleção de código-fonte/arquivos, busca de ativos de ambiente e SDK,
política de código de saída e os pontos de entrada de processo LSP/DAP. Os módulos Core, sessão C++, AOT e
Tooling continuam sendo a fonte do comportamento da linguagem.

Opções de comando, nomes de subcomandos, variáveis de ambiente, códigos de saída, IDs de diagnóstico
e formatos de saída são superfícies de compatibilidade. Eles não devem ser traduzidos
nem alterados apenas para melhorar a prosa.

## Ativos de tempo de execução

Processos autônomos devem localizar a biblioteca padrão e os
catálogos de localização compatíveis com a versão. A resolução de ativos deve permanecer realocável e não deve
usar silenciosamente cópias obsoletas de diretórios de compilação. Um ativo ausente ou incompatível é uma
falha de inicialização/configuração, não um fallback de idioma vazio.

## Pontos de entrada de protocolo

Os pontos de entrada LSP e DAP delegam o comportamento de protocolo ao `VeroScriptTooling`. A CLI
deve preservar o enquadramento de fluxos, ordenação de solicitações, cancelamento, separação de stderr/stdout
e comportamento de saída do processo esperados por esses serviços.

## Detalhes de comandos e ativos

O `main` comum despacha operações de compilação/verificação/execução e orientadas a pacotes;
o REPL e o processo de observação adicionam orquestração interativa de código-fonte e alterações de arquivos.
`VeroScriptLspMain` e `VeroScriptDapMain` são pontos de entrada de processo exclusivos de protocolo
e delegam o comportamento da linguagem ao `VeroScriptTooling`. A CLI não deve
criar uma segunda implementação de Sessão, depurador ou estado de espaço de trabalho.

O resolvedor de caminhos da CLI deve preservar a distinção entre uma raiz de código-fonte, uma
raiz de SDK, um diretório `bin`, o diretório da biblioteca padrão e o
diretório de localização. Um executável descoberto e seus ativos devem pertencer a uma
instalação compatível; fallback por variável de ambiente e `PATH` é comportamento de descoberta,
não permissão para misturar versões.

## Páginas detalhadas

- [Contrato de processo e ativos da CLI](process-and-assets.md)

## Fonte de verdade

Use `Private/`, o alvo CMake da CLI, testes de processo, APIs públicas de Tooling e
testes de fumaça de empacotamento/SDK. Atualize este documento junto com alterações em despacho de
comandos, busca de ativos, comportamento de fluxos, variáveis de ambiente, códigos de saída ou
fronteiras de processo LSP/DAP.

## Inicialização de projeto

`Private/VeroScriptCliProject.cpp` implementa `project init` como criação local de arquivos em C++17,
sem carregar ambientes de pacotes nem invocar compilação. Ele usa
criação exclusiva de arquivos para preservar arquivos existentes em chamadas concorrentes e
reserva o comando `project` no registro nativo da CLI. O teste de processo
`VeroScriptProjectInitCliTests` cobre caminhos, execução repetida,
conflitos, criação concorrente e recuperação de falha de gravação. Ele é registrado apenas
para compilações nativas; quando os serviços de compilação estão presentes, ele também compila
e executa a aplicação gerada e o exemplo de projeto documentado. Mantenha os modelos de
projeto/compilação alinhados aos seus esquemas `0.1.1` existentes; a inicialização
não fabrica travas de dependência nem estado de instalação.
A conversão de caminhos UTF-8 suporta tanto C++17 quanto C++20; a regressão CMake de empacotamento
compila o inicializador autônomo em ambos os modos com avisos tratados como erros.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
