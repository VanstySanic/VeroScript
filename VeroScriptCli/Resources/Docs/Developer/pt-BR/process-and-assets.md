# Contrato de processo e ativos da CLI

## Pontos de entrada

`VeroScriptCli` é uma camada fina de processo para `veroscript`, `veroscript-lsp` e
`veroscript-dap`. O `main` comum despacha operações de compilação/verificação/execução e de
pacotes. O código de REPL e observação (`watch`) adiciona orquestração interativa de código-fonte e alterações de arquivos.
Os pontos de entrada LSP e DAP delegam o comportamento da linguagem ao Tooling.

A CLI não deve duplicar a semântica do compilador, da VM, do depurador ou do espaço de trabalho.
Nomes de subcomandos, opções, variáveis de ambiente, códigos de saída, IDs de diagnóstico
e formatos de saída são tokens de compatibilidade e não são localizados.

## Resolução de ativos

A resolução distingue raízes de código-fonte, raízes de SDK, diretórios `bin`, diretórios da biblioteca
padrão e diretórios de localização. Um executável e seus
ativos de tempo de execução devem vir de uma instalação compatível. Fallback por variável de ambiente
e `PATH` é comportamento de descoberta, não permissão para misturar instalações.

## Comportamento do processo

Stdout, stderr, tratamento de linhas de diagnóstico, fluxos de entrada, cancelamento de processo
e propagação de código de saída devem permanecer estáveis para consumidores de IDE, SDK e shell.
O enquadramento LSP/DAP pertence às implementações de transporte do Tooling; a CLI é responsável apenas pela
inicialização e encerramento do processo.

## Fronteira de processo Unicode

O ponto de entrada `wmain` do Windows converte argumentos UTF-16 para UTF-8 uma vez antes de chamar `VeroScript::Cli::Run`. Mantenha as strings proprietárias e o array de ponteiros de argumentos vivos durante toda a chamada. Operações de arquivo usam os auxiliares de caminho UTF-8. `VeroScriptUnicodeCliTests` cobre código-fonte e caminhos de importação não ASCII, argumentos de script e execução de pacotes nos modos VM, mixed e JIT preferencial. A exibição em terminal e a decodificação de pipes permanecem responsabilidade do consumidor.

## Contrato de registro e despacho

O Core expõe `VeroScriptCommandLine.h`; a CLI possui o registro, o analisador de argumentos e o despacho. O `Create` nativo adquire `INativeExtensionHost::GetService("veroscript.cli", "0.1.1", error)`, converte o serviço correspondente para `ICommandLineExtensionService` e registra um descritor `FCommandLineModule` próprio de forma síncrona. O registro se encerra antes do despacho; uma declaração com falha invalida o lote. Um módulo de função combinada deve tolerar a ausência do serviço de CLI em hosts que não são CLI. Cada módulo deve declarar pelo menos um comando ou opção; declarar qualquer opção exige um callback `Configure`.

IDs e nomes são letras/dígitos/sublinhados/hífens ASCII com diferenciação de maiúsculas/minúsculas, com no máximo 64 caracteres e sem hífen inicial/final. Comandos/opções do Core são reservados. O registro aceita no máximo 256 módulos e 256 comandos mais opções por módulo; descrições/uso/rótulos de valor rejeitam caracteres de controle e são limitados a 8192 bytes. Opções exigem valor por padrão e não são repetíveis; um sinalizador presente fornece uma string vazia e uma opção ausente não possui entrada no mapa. Use `--name=value` quando o valor se parecer com outra opção.

Callbacks `Configure` validam/armazenam o estado uma vez em ordem de ID de módulo antes da execução comum ou do despacho de comando; apenas os valores do módulo proprietário são fornecidos. Eles não devem executar scripts. A ajuda ignora a configuração e a execução de comandos, enquanto o carregamento/registro nativo ainda ocorre. Callbacks `Run` recebem argumentos UTF-8 intactos, tag de idioma, fluxos e o ambiente selecionado. Mantenha os tempos de vida de contexto/estado emprestados limitados ao despacho; não retenha referências fortes de volta ao ambiente que possui o registro. Faça join em workers antes que o `Destroy` nativo retorne. O host retém o código, captura exceções de callback e valida códigos de saída em `0..255`. Comandos nativos bloqueantes são responsáveis por seu próprio cancelamento.

[Exemplo de código-fonte NativeModule](../../../Examples/NativeModule/README.md) demonstra compilação com SDK correspondente e integração de pacotes. `VeroScriptCliModulesTests` e `VeroScriptCliRegistryTests` cobrem análise, conflitos de nome, Unicode, tempos de vida, ativação/desativação e limites de argumentos.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/process-and-assets.md) · [de-DE](../de-DE/process-and-assets.md) · [es-ES](../es-ES/process-and-assets.md) · [fr-FR](../fr-FR/process-and-assets.md) · [it-IT](../it-IT/process-and-assets.md) · [ja-JP](../ja-JP/process-and-assets.md) · [ko-KR](../ko-KR/process-and-assets.md) · [pt-BR](process-and-assets.md) · [ru-RU](../ru-RU/process-and-assets.md) · [zh-CN](../zh-CN/process-and-assets.md) · [zh-TW](../zh-TW/process-and-assets.md)
