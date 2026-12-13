# Contrato de runtime de i18n de aplicações

O núcleo é proprietário dos valores, raízes de contexto atômicas, snapshots imutáveis de provedor e diagnósticos normais de chamadas nativas. A i18n de aplicações nunca altera o locale de diagnósticos. ICU, formatos de arquivos de recursos e atualização de GUI são responsabilidades externas.

## API pública

- [`VeroScriptI18n.h`](../../../../Public/VeroScriptI18n.h): `FI18nArgument`, `FI18nArguments`, `FI18nConfiguration`, `FI18nText`, `FI18nContext`, `FI18nSnapshot`, `FI18nVersion`.
- `CreateContext(config, services, out, error)`; `CaptureSnapshot()`; `TryLookup`, `TryResolve`, `TryFormat`; `ToScriptValue` / `FromScriptValue` validam a identidade do wrapper do núcleo.
- `FI18nServices::Publish` publica atomicamente ambas as visualizações imutáveis. `PublishResources` / `PublishFormatter` preservam a outra visualização mais recente. `Acquire` retorna um snapshot próprio. Use uma visualização nova quando o conteúdo de recurso/configuração mudar. Republicar a mesma visualização com proprietário omitido preserva seu pin de módulo existente; ponteiros compartilhados proprietários com alias nulo são pins válidos.
- `ConfigureAndSetServices` troca atomicamente a configuração e a referência de serviço. Ele não modifica transacionalmente um serviço compartilhado por outros contextos. Métodos `Set*` mesclam em relação aos outros campos mais recentes.
- Resolvedor: um idioma normalizado exato por chamada, `Found` / `NotFound` / `Failed`. Templates encontrados vazios são válidos. Somente o núcleo executa a cadeia explícita de fallback.
- Formatador: imutável, chamável concorrentemente, `SupportsFormat` e `Format`; a solicitação carrega os argumentos tipados originais, idioma solicitado, idioma correspondido, locale efetivo de formatação e opções tipadas. Reserve `literal` / `vero.named` para o núcleo.
- `FI18nWork`: verificação emprestada da operação atual e limite de saída (zero é ilimitado). Verifique o cancelamento durante trabalho longo do provedor e imponha o orçamento de saída antes de alocar a saída. O núcleo verifica antes/depois dos callbacks, mas não pode interromper à força uma chamada nativa bloqueante.
- Valores e snapshots são proprietários de seus dados. Sem contexto de callback retido, VM, visualizações de solicitação emprestadas ou `FI18nWork`. A mutação de um valor nativo comum é sincronizada externamente; métodos de contexto/serviço são seguros para threads. Valores personalizados e provedores devem ser imutáveis e seguros para leituras concorrentes.
- Proprietários de provedor/módulo personalizado sobrevivem aos callbacks e destrutores virtuais; passe um proprietário explícito para código carregado dinamicamente. Não forme ciclos fortes contexto/serviço → provedor → contexto/serviço. Use referências fracas.
- Recursão de `Try*` no mesmo contexto é rejeitada por thread. Leituras e atualizações de configuração continuam possíveis a partir de um provedor; a operação ativa fixa seu snapshot inicial e valor de texto mesmo que um callback substitua ou redefina as variáveis de valor do chamador. Entradas `string_view` emprestadas devem permanecer válidas até o retorno; a saída de erro não deve deter propriedade das strings de entrada. Não reentre em uma VM em execução.
- A igualdade de versão inclui identidade do contexto, revisão da configuração, revisão dos recursos e revisão do formatador. O esgotamento de revisão falha; não há wrap nem significado persistente/interprocesso.
- Falha estruturada: `FI18nError::Status`, `Diagnostic` próprio, domínio/chave/idioma/nome. `NotFound` do resolvedor não deve ter erro; falhas exigem um status diferente de `Ok` e diagnóstico. Callbacks bem-sucedidos não devem retornar erro.
- `FNativeCallContext::DiagnosticOutput` é saída emprestada para `FScriptError` próprio; pontes VM e JIT preservam ID/args e aplicam o local da chamada atual. `I18nServices` é acesso emprestado ao serviço da chamada atual. Contextos criados por script capturam a seleção de serviço proprietária, não a VM.
- Configure `VeroScriptVm::SetI18nServices`, ou em Engine/Session C++ `FEngineConfig::I18nServices` / `I18nLimits`. Workers herdam a seleção e o orçamento e usam seus próprios controles de execução. Contextos existentes mantêm sua referência de serviço após uma mudança de configuração do host.

## Compilação e execução

O analisador sintático e o compilador consomem o `StandardLibrary::GetBindingCatalog` comum; entradas canônicas de memória precedem i18n. O opcode relativo ao núcleo existente mantém seu nome interno `CallMemory` e agora indexa esse catálogo comum. Nenhum novo opcode ou alternativa de `FValue` é introduzido. `Memory::UsesRuntimeMemory` exclui entradas de i18n. O carregamento de bytecode/pacotes verifica o mesmo catálogo; payloads ativos de contexto/provedor/personalizados são valores de runtime e não são serializados em uma biblioteca.

O AsmJit recusa chamadas relativas ao núcleo não suportadas antes da entrada, permitindo o fallback estabelecido da VM sem repetir um callback. Valores padrão usam protocolos comuns de clonagem/igualdade do host; igualdade geral de valores não exige hash de chave. Igualdade de chave de Map/Set ainda exige um protocolo de hash válido.

Métodos nomeados comuns de host suportam sobrecargas por tipo de parâmetro. APIs de script retêm `text::message_key(domain,key)` / `text::message(domain,key,args)` e `format` / `format_with`; a formatação tipada não chama implicitamente a implementação posicional somente de string `std::format`.

## Validação

`VeroScriptI18nTests` cobre precisão escalar, dados próprios/COW, provedores, versões, publicação concorrente, reentrada, cancelamento/limites de saída, genéricos/contêineres/Attribute em script, herança de workers, viagens de ida e volta de bytecode/biblioteca, VM/Mixed/JIT e pontes de diagnóstico. A parte JIT é executada quando um backend compatível é fornecido. `VeroScriptI18nExample` vincula o Core e um Bytecode VM SDK correspondente.

[Exemplo do SDK I18n](../../../Examples/I18n/README.md) · [API de usuário](../../User/pt-BR/standard-library/i18n.md).

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [en-US](../en-US/i18n-runtime.md) · [de-DE](../de-DE/i18n-runtime.md) · [es-ES](../es-ES/i18n-runtime.md) · [fr-FR](../fr-FR/i18n-runtime.md) · [it-IT](../it-IT/i18n-runtime.md) · [ja-JP](../ja-JP/i18n-runtime.md) · [ko-KR](../ko-KR/i18n-runtime.md) · [pt-BR](i18n-runtime.md) · [ru-RU](../ru-RU/i18n-runtime.md) · [zh-CN](../zh-CN/i18n-runtime.md) · [zh-TW](../zh-TW/i18n-runtime.md)
