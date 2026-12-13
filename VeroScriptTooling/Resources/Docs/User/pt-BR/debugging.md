# Depuração

O depurador do VeroScript usa o Debug Adapter Protocol (DAP) e executa scripts por meio da VM. Sessões de depuração e hot-reload não usam o caminho de execução JIT.

## Modo de entrada/saída padrão

```powershell
veroscript --debug script.vs
```

Este modo transporta mensagens DAP sobre entrada e saída padrão, o que é adequado para um editor ou outro cliente de depuração que inicia e gerencia o processo.

## Iniciar um projeto local com o adaptador autônomo

<a id="standalone-local-launch"></a>

Execute `veroscript-dap` como adaptador de entrada/saída padrão e envie `launch` com um arquivo local em `program`. Com o suporte a pacotes habilitado, o adaptador descobre o projeto a partir do diretório do arquivo e carrega seus pacotes instalados antes de iniciar. Instale as dependências do projeto com `veroscript install` antes de depurar. Se o projeto declarar dependências e não tiver ambiente instalado, o lançamento relata `environment-uninstalled`.

Caminhos relativos de lançamento usam `cwd`, depois `workspace` e, em seguida, o diretório de trabalho do processo do adaptador. O adaptador pode herdar a seleção de VM do ambiente instalado quando `--vm-backend` é omitido ou definido como `auto`. Código-fonte inline segue o caminho normal de lançamento de código-fonte. TCP e `attach` de host usam sua configuração de host existente.

## Modo TCP

```powershell
veroscript --debug --dap-port=4711 script.vs
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 script.vs
```

`--dap-port` inicia um serviço DAP TCP em uma porta de `1` a `65535`. `--dap-bind` seleciona o endereço de vinculação e assume `127.0.0.1` por padrão. Vincule-se a um endereço que não seja loopback apenas quando um cliente externo realmente precisar disso.

Sessões de lançamento e anexação com F6 na IDE também usam DAP; quando uma sessão se desconecta, o cliente pode escolher se encerra o depurado com `terminateDebuggee`.

## Ciclo de vida da sessão e entradas de lançamento

Um cliente deve enviar `initialize` antes de `launch` ou `attach`. O adaptador retorna capacidades incluindo `supportsTerminateRequest`, juntamente com metadados `name`, `version`, `platform` e `jitCapability`. O host de rede emite o evento `initialized` após a resposta de `initialize`.

O adaptador atualmente relata estas capacidades DAP:

| Capacidade | Valor |
| --- | --- |
| `supportsConfigurationDoneRequest` | `true` |
| `supportsStepInRequest` | `true` |
| `supportsStepOutRequest` | `true` |
| `supportsStepBackRequest` | `false` |
| `supportsConditionalBreakpoints` | `true` |
| `supportsEvaluateRequest` | `true` |
| `supportsSetVariable` | `true` |
| `supportsTerminateRequest` | `true` (`clientProgram`) |

Para um host restrito, use o `supportsTerminateRequest` relatado. Ele reflete se o host permite o encerramento do programa depurado.

`jitCapability` identifica o contrato do serviço JIT do núcleo (atualmente `backend-services`), não um backend nativo instalado ou selecionado.

A anexação de domínio usa `attachMode: "domain"` e `domainId` para conectar um tempo de execução persistente preparado pelo host entre chamadas sucessivas de script. Os clientes devem primeiro exigir que `initialize.body.veroscriptSupportsDomainAttach` seja exatamente `true`; caso contrário, rejeite esse modo sem recorrer ao carregamento de um programa. `configurationDone` ativa a conexão sem carregar ou iniciar scripts. Use a resposta de anexação para capacidades específicas do domínio. A desconexão padrão retoma a execução pausada conforme a política do host e deixa o host ativo. Isso não pode assumir uma VM que já esteja executando código JIT. Consulte o [contrato de domínio](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/session-debugging.md).

Quando o endpoint está no modo `clientProgram`, o fluxo abaixo aplica-se a `launch` e `attach` em modo de programa (`attachMode: "program"` ou omitido). Ambos carregam um programa por meio do mesmo carregador de depuração. `attach` é a requisição usada quando uma IDE se conecta a um host de incorporação ou TCP que possui vinculações ativas; ele não se anexa a uma VM que já esteja em execução. Após definir pontos de interrupção, envie `configurationDone` para iniciar a execução.

Os argumentos suportados de `launch` e `attach` são:

| Campo | Significado |
| --- | --- |
| `program` | Caminho do script. O comando de depuração da CLI pode fornecê-lo como padrão. |
| `source` | Texto de código-fonte inline. Quando não vazio, tem precedência sobre `program`. |
| `fileLabel` | Rótulo de exibição e identidade de código-fonte para `source` inline. |
| `workspace` | Diretório base para caminhos relativos de lançamento. |
| `cwd` | Diretório de trabalho para o script e resolução de caminhos relativos. `workingDirectory` é um alias aceito. Se omitido, `workspace` é usado quando disponível. O diretório deve existir. |
| `args` | Array de strings passado para `main(string[] args)`. O caminho do script não é incluído. |
| `input` | Entrada padrão inicial do script. É independente do fluxo do protocolo DAP. |
| `env` | Substituições de ambiente para a execução de depuração. Um objeto é canônico; `environment` é um alias, e um array de entradas `{ "name", "value" }` também é aceito. |
| `stdlibSearchPaths` | Raízes ordenadas de busca da biblioteca padrão. `stdlibPath` é aceito como alias de raiz única. |
| `importPaths`, `implicitImportPaths` | Caminhos comuns e implícitos de busca de módulos. |
| `defines`, `predefinedMacros` | Definições de pré-processador e macros predefinidas no estilo do host. |
| `sourceOverlays` | Arquivos de código-fonte em memória usados ao resolver módulos importados. |
| `bindingCatalogPaths` | Arquivos ordenados de catálogos de vinculação usados como metadados/vinculações stub. O `LiveBindings` de um host de incorporação tem precedência quando fornecido. |
| `allowCircularImports`, `allowProjectWideAccess` | Políticas de importação e de visibilidade em todo o projeto. |
| `stopOnEntry` | Pausa no ponto de entrada antes de a execução normal continuar. |
| `backend`, `maxCallDepth` | Preferência de backend e limite de profundidade de chamada. A execução de depuração ainda usa o caminho da VM. |

Caminhos relativos de `program`, importação, biblioteca padrão, importação implícita, sobreposição e catálogo de vinculação são resolvidos a partir de `cwd` quando definido; caso contrário, a partir de `workspace`. Quando um `workspace` é fornecido sem `cwd`, o espaço de trabalho também se torna o diretório de trabalho da execução. Substituições de ambiente têm escopo limitado à execução de depuração e são restauradas depois. Uma anexação com vinculações ativas não pode combinar substituições de ambiente nem substituição de diretório de trabalho.

A CLI aceita argumentos finais de script e os encaminha como padrões para a requisição DAP:

```powershell
veroscript --debug hello.vs red blue
veroscript --debug --dap-port=4711 hello.vs red blue
```

Um array `args` explícito no DAP substitui esses padrões. Um lançamento é rejeitado quando contém mais de 4096 argumentos de script, mais de 2048 entradas em qualquer um dos três arrays de caminhos de módulo ou mais de 1024 entradas de ambiente. Nomes de variáveis de ambiente devem ser não vazios, não podem conter `=` e não podem conter NUL; valores não podem conter NUL.

## Execução assíncrona e controles

Para hosts de rede stdio e TCP, `configurationDone` é confirmado antes de a VM terminar e a VM executa em um worker de execução. O leitor de protocolo permanece disponível para requisições de controle e de estado pausado. Um evento `stopped` relata um dentre `entry`, `breakpoint`, `step` ou `pause`; `pause` é gerado quando uma pausa cooperativa interrompe uma VM em execução.

`continue`, `next`, `stepIn` e `stepOut` são válidos apenas após `stopped` e retomam essa execução. `stackTrace`, `scopes`, `variables`, `evaluate` e `setVariable` também são válidos apenas enquanto pausado. Defina pontos de interrupção antes de `configurationDone` ou enquanto pausado; alterá-los durante a execução é rejeitado. `pause` é válido apenas enquanto a VM está em execução e solicita uma parada cooperativa. `terminate` solicita cancelamento cooperativo. Um cliente deve aguardar os eventos resultantes `exited` e `terminated` em vez de presumir que a requisição em si encerra a execução.

A requisição `threads` expõe uma thread lógica de VM, com id `1` e nome `main`. Essa é a visão de execução do depurador; as threads de protocolo e de worker de execução usadas por um host de rede não são expostas como threads de script.

`disconnect` assume `terminateDebuggee` como `true` por padrão para `launch` e `false` para `attach`. Em um host TCP multissessão, `terminateDebuggee=false` encerra a sessão atual do cliente mantendo o ouvinte disponível; `true` encerra o ouvinte do host. A requisição `terminate` sempre cancela a execução de depuração e solicita que o host pare.

## Host TCP e incorporação

O host TCP da CLI atende uma sessão de cliente por padrão. Hosts SDK podem usar `VeroScriptDapTcp::Run` com `FDapTcpRunOptions`: `MaxSessions=0` atende clientes até o encerramento do host, `Port=0` seleciona uma porta efêmera e a relata via `OnListening`, e `BindAddress` normalmente deve permanecer `127.0.0.1`. Um host de incorporação pode definir `FDapStdioRunOptions::LiveBindings` para que uma sessão `attach` execute funções de host registradas em vez de stubs de catálogo. O catálogo ativo deve sobreviver à execução DAP. Defina `bAnnounceListen=false` quando o host de incorporação fornecer seu próprio aviso de prontidão; o anúncio padrão de ouvinte escreve no fluxo de erro do host. `VeroScriptDapStdio::Run` retorna `0` para uma sessão limpa, `1` para uma falha de protocolo ou E/S e `2` quando o cliente solicita o encerramento do host. Para `VeroScriptDapTcp::Run`, um encerramento do host solicitado pelo cliente é um retorno limpo (`0`); falhas de escuta, aceitação e outras falhas de sessão não limpas retornam diferente de zero.

## Suporte a pontos de interrupção

O adaptador suporta pontos de interrupção por linha de código-fonte por meio de `setBreakpoints`. Pontos de interrupção de exceção e de função não são suportados. Uma requisição `setExceptionBreakpoints` vazia tem sucesso apenas como operação de limpeza para o handshake padrão de lançamento do cliente; filtros de exceção não vazios e todas as requisições `setFunctionBreakpoints` retornam uma resposta DAP com falha. Os clientes não devem exibir essas classes de pontos de interrupção como ativas.

`setBreakpoints` usa linhas físicas de código-fonte baseadas em 1. Antes que `launch` ou `attach` tenha carregado o depurado, um ponto de interrupção retornado é `verified: false` e pendente. Assim que o código é carregado, o adaptador o vincula e emite um evento padrão `breakpoint` com `reason: "changed"` e o mesmo ID de ponto de interrupção DAP. Após o carregamento, um ponto de interrupção é verificado somente quando seu caminho resolve para um único código-fonte compilado, sua linha solicitada permanece ativa após o pré-processamento e uma localização executável pode ser encontrada. Ele nunca recorre à correspondência de arquivo por nome base. Vinculações com falha permanecem não verificadas e carregam uma `message` localizada.

Para uma linha física não executável dentro de uma função, o adaptador pode relatar a próxima linha física executável nessa função como a linha vinculada; os clientes devem usar a `line` retornada. Um ponto de interrupção em inicializador de módulo exige uma linha física exata. Linhas removidas pelo pré-processamento, linhas fora do intervalo e códigos-fonte ausentes ou ambíguos não são vinculados.

Outros comandos DAP não suportados retornam uma resposta com falha e uma mensagem de erro localizada. Defina uma `locale` BCP 47 nos argumentos de `initialize` do DAP para selecionar o idioma de exibição. Os clientes devem ramificar com base nos campos de sucesso/erro do DAP, não no texto traduzido da mensagem.

## Saída durante uma execução de depuração

`std::console::write` e `std::console::error` escrevem sem adicionar uma quebra de linha. `std::console::flush()` torna a saída padrão pendente visível imediatamente. O adaptador DAP encaminha saída padrão descarregada e saída de erro como eventos `output` separados enquanto o programa ainda está em execução; o resultado final da execução também mantém os dois fluxos separados. Isso permite que um editor exiba saída de progresso sem esperar por `exited`.

## Restrições de execução

O depurador usa o caminho completo de depuração da VM para pontos de interrupção, passo a passo e inspeção de variáveis. Solicitar `--backend=mixed` ou `--backend=jit` não alterna a execução de depuração atual para JIT; execuções comuns podem restaurar o backend solicitado após o término da depuração.

Consulte [Integração com host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md) para integração mais granular de depurador e vinculações de host.

## Inspeção de memória

Enquanto pausado, expanda um objeto ou região de memória para inspecionar metadados somente leitura como `[object_id]` e `[byte_length]`, com endereços exibidos apenas quando permitido. IDs identificam objetos ativos; endereços são observações transitórias. Metadados do inspetor não podem ser atribuídos. `variablesReference` do DAP é um manipulador de protocolo, e requisições arbitrárias `readMemory` / `writeMemory` continuam não suportadas.

## Snapshots de código-fonte em quadros de depuração

Quando um quadro de pilha fornece um `sourceReference` positivo, o cliente deve solicitar seu texto com `source` do DAP. O texto retornado é o snapshot compilado para código inline, gerado ou em memória, incluindo uma sobreposição de código-fonte cujo arquivo em disco é mais antigo ou ausente. Exiba-o como somente leitura; alterar um arquivo em disco com nome semelhante não atualiza o programa em execução. O texto de código-fonte capturado permanece legível após a retomada, enquanto manipuladores de quadro de pilha e de variáveis expiram. Recarregar ou limpar o programa invalida referências de código-fonte antigas; obtenha o quadro atual novamente.

## Ciclo de vida do host de depuração nativo

Serialize as operações de ciclo de vida na thread proprietária. Enquanto `Run` está ativo, incluindo seus callbacks, `LoadSource`/`LoadFile` e um `Run` aninhado são rejeitados sem substituir o programa ativo; `Clear` não faz nada. Chame `Clear` após `Run` retornar ou desenrolar. `Run` captura um snapshot dos argumentos de script: alterações em um callback aplicam-se à próxima execução. Substituir/limpar `SetStopHandler` ou o manipulador de eventos DAP afeta notificações posteriores; o chamável ativo e suas capturas permanecem vivos até retornar. Isso não permite acesso concorrente.

<a id="prepared-host-debugging"></a>

## Depuração de host preparado

Use um endpoint de host que já tenha selecionado o programa. Após `initialize`, exija que a capacidade correspondente seja exatamente `true`. Envie `launch` com `launchMode: "prepared"` se `veroscriptSupportsPreparedLaunch` estiver habilitado. Envie `attach` com `attachMode: "program"` se `veroscriptSupportsPreparedProgramAttach` estiver habilitado. Em qualquer uma das requisições, forneça o `ownerId` e o `programId` exatos fornecidos pelo host. O host fornece o programa, os argumentos e as configurações de execução. Omita opções de carregamento e execução do cliente, como `program`, `source`, `cwd` e `args`.

Defina pontos de interrupção e envie `configurationDone` para ativar a depuração. Se as capacidades ou identidades não corresponderem, relate a rejeição e mantenha a seleção de destino do host. Envie `disconnect` com `terminateDebuggee: false` para desconectar e deixar o programa sob controle do host.

## `const` em dois níveis, slots com escopo de PC e identidade exata de função (`TOOL-02`)

A inspeção de variáveis DAP usa a identidade exata de função do núcleo, metadados de slots locais com escopo de PC e descritores `const` em dois níveis. Apenas variáveis locais ativas no contador de programa atual são exibidas em um quadro, destinos de identificadores imutáveis e slots não revinculáveis expõem com precisão atributos de somente leitura (`presentationHint.attributes = ["readOnly"]`), e edições em slots ou destinos somente leitura são rejeitadas de forma consistente pelo depurador.

<!-- docs-navigation -->

---

[Documentação de usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/debugging.md) · [de-DE](../de-DE/debugging.md) · [es-ES](../es-ES/debugging.md) · [fr-FR](../fr-FR/debugging.md) · [it-IT](../it-IT/debugging.md) · [ja-JP](../ja-JP/debugging.md) · [ko-KR](../ko-KR/debugging.md) · [pt-BR](debugging.md) · [ru-RU](../ru-RU/debugging.md) · [zh-CN](../zh-CN/debugging.md) · [zh-TW](../zh-TW/debugging.md)
