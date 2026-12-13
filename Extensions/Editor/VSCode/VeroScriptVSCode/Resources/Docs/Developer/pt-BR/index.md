# Documentação do desenvolvedor — VS Code

Responsabilidades compartilhadas entre editor/nativo e manutenção localizada são mantidas em [Integração comum com editores](../../../../../../../../Resources/Docs/Developer/pt-BR/editors.md).

Mantenha Core, Tooling, VM, JIT e provedores GUI a partir de uma configuração nativa de código-fonte/compilação correspondente, incluindo o modo de linguagem C++; a mesma versão de produto sozinha não comprova compatibilidade de ABI. Casos de integração do SDK cobrem receptores estáticos genéricos, de handle e de tipos aninhados por meio de preenchimento automático e hover. Snapshots opcionais de `GetLastJitDiagnostics` pertencem à API de host C++ e não são expostos pelo protocolo wire atual de LSP/DAP.

Use `vscode.l10n.t` para mensagens de UI em tempo de execução. O [guia compartilhado de localização](../../../../../../../../Resources/Docs/Developer/pt-BR/editors.md#vscode-localization) descreve as fontes de tradução e os arquivos gerados. Preserve IDs de mensagem, índices de argumentos e referências de manifesto.

Use Node.js 22.18.0+ e VS Code desktop 1.106.0+. Execute os comandos abaixo a partir do diretório deste módulo. Testes unitários verificam configuração e recursos de UI; testes de integração precisam de Electron/VS Code desktop e Runtime atual. Fixtures de protocolo de domínio não executam código VM. Revise `package:contents` e as licenças do VSIX; aceitação nativa, hosts remotos e domínios de aplicação reais exigem relatórios próprios.

```sh
npm ci
npm run typecheck
npm run build
npm run test:unit
npm run test:integration
npm run package
npm run package:contents
```

Execute suítes desktop do Extension Host uma de cada vez. Janelas de teste simultâneas do VS Code podem disputar o foco do editor usado pelos casos de aceitação de preenchimento automático, desfazer e Enter.

Testes nativos de argv permitem 180 segundos por chamada de CLI e evitam macros de host não utilizadas, mantendo o encaminhamento de argumentos independente da compilação a frio completa da GUI. A configuração de macros permanece coberta por testes dedicados de configuração/protocolo; a compilação GUI real possui suas próprias etapas de aceitação. Esses orçamentos de teste não alteram os prazos de LSP ou depuração. Normalize caminhos de fixture JIT antes de comparar os argumentos reais do processo.

[Padrões](../../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

## Integração de host e protocolo de domínio

C++, UE e outros hosts devem fornecer um endpoint TCP DAP compatível e vinculações reais. O RunDapTcp do exemplo de incorporação usa VeroScriptDapTcp::Run com Stdio.LiveBindings. O host detém os tempos de vida das vinculações, as threads de execução e o tempo de vida do listener após a desconexão. O plugin depura a VM de script; código nativo usa seu depurador correspondente. Iniciar uma nova sessão de script em um host em execução é suportado; a anexação a domínio precisa de uma ponte preparada pelo host; uma VM JIT já em execução não pode ser assumida. Configure metadados `bindingCatalogPaths` correspondentes para edição e mantenha importações, macros e versões da biblioteca padrão consistentes com o host. Metadados não registram callbacks executáveis do host no Runtime local. O comando deixa opções de compilação para o host; substitua-as explicitamente em `launch.json` quando necessário. Salve você mesmo dependências exclusivas do host fora dos escopos configurados de origem/importação. Endereços de conexão resolvem no extension host, incluindo sessões remotas.

O host deve fornecer `IVeroScriptLiveDebugDomain` e declarar `veroscriptSupportsDomainAttach: true` em initialize. Declarações ausentes/falsas interrompem a anexação sem recorrer ao modo programa; o prazo inicial de conexão/inicialização é de 10 segundos. A saída registra identidade de host/domínio e revisões opacas de origem/vinculação; comparação automática de código-fonte e sincronização LSP não são fornecidas. A edição de variáveis segue `veroscriptCanSetVariable`, e solicitações de pausa/edição sem suporte falham explicitamente. A desconexão envia `terminateDebuggee: false`, e a perda de conexão encerra a sessão sem reconexão automática. O host detém cancelamento, tempos de vida e agendamento de pontos seguros, prepara a ponte antes da execução e serializa chamadas depuradas para o único contexto ativo atual. A integração real com host UE exige validação separada.

Sinalizadores do host também controlam passo a passo, avaliação de expressões e pontos de interrupção condicionais; sinalizadores omitidos significam sem suporte. O plugin atualiza os recursos correspondentes do VS Code quando disponíveis e rejeita explicitamente solicitações sem suporte. Pontos de interrupção comuns continuam disponíveis. Stop/disconnect ainda preserva a propriedade do host sobre o cancelamento, mesmo quando o host relata `veroscriptCanTerminate`. Eventos `terminated` do host ainda permitem o handshake final de `disconnect` do editor com `terminateDebuggee: false`. Operações pendentes falham uma vez, respostas tardias e eventos de encerramento duplicados são ignorados, e um transporte fechado confirma a desconexão final localmente.

[DAP](../../../../../../../../VeroScriptTooling/Resources/Docs/Developer/pt-BR/workspace-and-debug.md)

## Contrato de inspeção de memória

Mantenha os campos DAP `memoryReference` e `veroMemory` como strings decimais opacas, incluindo valores além do intervalo seguro de inteiros do JavaScript. Filhos de inspeção em Variables são somente leitura e usam identificadores com escopo na parada. Encaminhe os recursos do host; não infira suporte a `readMemory`/`writeMemory` a partir de metadados. Testes de integração cobrem edição/execução/verificação/depuração de memória nativa e encaminhamento de metadados de domínio; fixtures de domínio não validam uma VM de host real.

## Agendamento de cliente e DAP bidirecional

Rajadas de eventos do editor compartilham uma única reconciliação do estado mais recente do documento. Eventos que chegam durante a reconciliação e solicitações explícitas de reinicialização permanecem pendentes para a próxima passagem, inclusive após uma passagem com falha. O DAP de domínio adiciona eventos locais e renumera mensagens de saída; respostas a solicitações reversas devem mapear `request_seq` de volta à sequência original do host, incluindo respostas fora de ordem. Fixtures de protocolo verificam esse mapeamento sem realizar inicializações de terminal nem sessões de depuração filhas.

## Integração nativa de fontes de módulo

`ModuleSources` aplica conversores de URI na fronteira do cliente de linguagem e chama o `moduleSourceMethod` anunciado. URIs do editor mantêm sua URI wire original, tempo de vida do servidor e impressão digital de compilação; apenas a URI original é enviada de volta. Visualizações somente leitura nunca se tornam sobreposições de código-fonte nem alvos graváveis de edição. Rejeite snapshots ausentes, aposentados, cancelados ou alterados, incluindo alterações enquanto aguarda uma resposta. Símbolos de módulo e diagnósticos permanecem com seu cliente proprietário. Reinicializações automáticas criam um novo tempo de vida de fonte mesmo quando o objeto cliente e a impressão digital de compilação não mudam.

Defina `VEROSCRIPT_TEST_MODULE_LSP` para o executável absoluto `VeroScriptModuleEnvironmentToolingTests` para a fixture nativa de ambiente fixo. Defina `VEROSCRIPT_TEST_READER_PROJECT` para o caminho absoluto de um projeto Reader preparado para verificar diagnósticos GUI e navegação para definição contra o Runtime candidato selecionado e pacotes instalados. Fixtures não definidas são ignoradas.

O servidor de linguagem do Runtime descobre ambientes de pacotes instalados. O cliente passa apenas sua própria pasta de workspace ou uma lista vazia explícita para um arquivo fora do workspace. Ele anuncia `experimental.veroscriptModuleEnvironment.dynamicModuleSources` e encaminha eventos de arquivos de entrada de pacotes para servidores que aceitam esse recurso. Respostas para fontes dinâmicas são correspondidas pela URI, projeto, geração e impressão digital de compilação. Uma alteração em `veroscript.lsp.environmentPath` reinicializa o cliente afetado para que o diretório selecionado entre em vigor. O `sourceReference` do DAP continua pelo tratamento padrão do VS Code.

A ajuda de assinatura nativa detém correspondência de nomes de anotação, grafia canônica e análise de parâmetros, incluindo rótulos multilinha, genéricos aninhados e literais contendo vírgulas. Encaminhe seus resultados pelo SDK. Testes de integração alteram a política `caseSensitive` do mesmo catálogo de vinculações sem substituir o cliente, e aplicam edições de `source.organizeImports` pelo VS Code verificando intervalos exatos, preservação de CRLF e idempotência.

## Apresentação de variáveis e tipos numéricos exatos

Preserve o `presentationHint` completo de cada variável DAP, especialmente `attributes: ["readOnly"]`, através do SDK e da ponte de domínio. `supportsSetVariable` e `veroscriptCanSetVariable` descrevem operações de sessão; eles não tornam toda variável gravável. Verificações nativas permanecem autoritativas. Casos de regressão cobrem filhos imutáveis de `variant`, payloads aninhados, filhos de watch e variáveis locais comuns editáveis, além do encaminhamento de dicas com ambos os valores da capacidade de edição do domínio.

Tipos numéricos exatos mantêm nomes nativos e valores textuais. Testes TextMate contextuais cobrem `std::bigint`, `std::rational` e `std::numeric::rounding_mode` sem reservar seus nomes folha como palavras-chave. Casos de teste novos ou editados permanecem não verificados até que a verificação de tipos e as etapas reais do Extension Host/VSIX sejam executadas com ferramentas correspondentes; relatórios anteriores não validam fontes nativas mais recentes.

## API de ferramentas para complementos

`Public/api.d.ts` define a API 1 de ferramentas. `getToolchain(scopeUri, sourceFile?)` resolve o mesmo Runtime, sinalizadores do compilador, ambiente, backend/argumentos de execução e escopos de origem que a extensão base. O arquivo de origem opcional expande variáveis de arquivo enquanto a URI de escopo seleciona configurações do workspace. A resolução pode sondar a versão da CLI, portanto invoque-a apenas para execução explícita. `compileArguments` não contém comando, entrada nem backend de execução; clientes anexam seu próprio contrato de comando. Check/compile GUI forçam VM e omitem módulos JIT. Mantenha declarações `Public` no estágio do VSIX; preserve as exportações `ready`/`snapshot` existentes usadas por testes de regressão. Valide esta API em um Extension Host real e VSIX instalado usando o Runtime correspondente; a execução nativa de GUI tem suas próprias etapas de aceitação.

A implementação do interpretador reside no módulo separado BytecodeVm. Preserve o Runtime empacotado completo, incluindo `Vm/`, em fixtures de editor realocadas. A inicialização nativa de LSP/DAP fornece sua fábrica padrão; este editor não adiciona um novo campo wire nem infere uma fábrica de host personalizada. Casos de regressão do SDK cobrem hover/preenchimento/assinaturas/definições de captura de função inferida, intervalos UTF-16 e hover de receptor ativo após uma edição incompleta.

Ao realocar a fixture nativa de módulo, defina também `VEROSCRIPT_TEST_VM_BACKEND` para o caminho absoluto do módulo VM nativo correspondente no diretório `Vm/` do Runtime. Isso substitui o caminho VM de tempo de compilação da fixture; programas normais de LSP/DAP do Runtime mantêm sua fábrica padrão nativa.

Regenere ícones de arquivo com o [gerador compartilhado de ícones](../../../../../../../../Resources/Assets/icons/README.md#regeneration). As compilações copiam o [PNG de produto compartilhado de 256px](../../../../../../../../Resources/Assets/icons/veroscript-icon-256.png) para o ícone de exibição da extensão.

Use o publisher declarado em `package.json`; a dependência GUI deve corresponder à identidade da extensão base. Distribua o README raiz como a página Details da extensão, sem links para arquivos excluídos do repositório. Somente `extension/readme.md` fica isento do filtro de documentação do pacote funcional. A publicação no Marketplace exige acesso a esse publisher registrado e conclusão das etapas de aceitação; alterar o manifesto não registra o publisher.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
