# Valores, callbacks e pacotes do Interop

## Valores e contêineres

A ABI expõe valores escalares de largura fixa, strings, enums, objetos de host, arrays, mapas, mapas ordenados, conjuntos, filas, pilhas, deques e canais. Callbacks de enumeração de contêineres recebem valores emprestados. Um tipo de elemento ou tipo de chave/valor deve corresponder ao contrato de tipos do VeroScript. A validação de tipo de valor de elemento retorna `TYPE_MISMATCH`; falhas de execução podem retornar `ENGINE_ERROR`. Nenhuma conversão implícita é executada. Contagens de multiconjunto somam comprimentos de arrays de ocorrências sem copiar elementos nem alocar um snapshot de travessia.

Slots de objeto aceitam objetos derivados de script atribuíveis à classe base ou interface declarada, usando os metadados do módulo do valor de origem. Por exemplo, um `Child` que implementa `IRead` e deriva de `Base` pode ser inserido em `array<Base>` ou `queue<IRead>`. Declarações de contêiner permanecem invariantes; isso não converte `array<Child>` em `array<Base>` nem adiciona conversões numéricas.

Declarações de chaves de mapa/conjunto são validadas mesmo para contêineres vazios, incluindo variantes multimap/multiset. Tipos internos não suportados (`bool`, `float`, `double`, inteiros sem sinal de 8 bits e inteiros de 16 bits, contêineres, invocáveis e referências) retornam `INVALID_ARGUMENT` sem substituir o valor anterior. Chaves primitivas são `char`, `int`, `unsigned int`, `int64`, `uint64`, `string` e `wstring`, incluindo aliases de grafia. Identidades nomeadas de enum/host, incluindo tipos de host instanciados, são resolvidas pela sessão consumidora.

Chaves de classe de script são comparadas por identidade de objeto. O tipo de chave declarado pode ser a classe base de script do objeto. Uma chave de interface fornecida com um valor retorna `TYPE_MISMATCH` e preserva o destino. Um contêiner vazio criado em C com chaves de objeto de script adquire propriedade de sessão no primeiro uso em uma sessão que resolva o tipo de chave para uma classe de script. Um worker não pode exportar tal contêiner como um valor C gerenciado. Para contêineres com chaves de struct de script, o C Interop oferece suporte a `count` e enumeração, enquanto a busca por chave (`vs_interop_value_map_get`, `vs_interop_value_set_contains`) e a criação no lado C (`vs_interop_value_create_map*`, `vs_interop_value_create_set*`) retornam explicitamente `VS_INTEROP_STATUS_UNSUPPORTED`.

A capacidade de um canal é configurada antes do primeiro uso. Operações de envio, recebimento, tentativa (try), temporizadas, contagem, capacidade, estado fechado e fechamento possuem comportamentos de status separados. Fechar um canal acorda operações bloqueadas; o texto de erro é retornado em um buffer UTF-8 gerenciado quando a API fornecer um.

## Contextos de callback

Funções nativas, fábricas de tipos genéricos de host, interceptadores de chamada de instância, callbacks de mutação e serializadores/desserializadores externos reportam falhas por meio de seus definidores de contexto e valores de resultado de callback. Exceções em callbacks devem ser convertidas antes de retornar através de C. Dados de usuário, payloads de objetos de host e raízes gerenciadas devem permanecer vivos para toda entrada possível de callback.

Descritores inválidos de `ApplyConfig` são rejeitados antes da aplicação. Uma falha de alocação/interna durante a aplicação no Core pode deixar configurações parcialmente aplicadas; tente novamente uma configuração completa antes de confiar nelas. O handle de cancelamento em C acompanha o controle efetivamente instalado na sessão tanto em caso de sucesso quanto de falha. Regressões de falha de alocação no Linux cobrem ativação/desativação de controle, consistência de cancelamento e recuperação por retentativa.

A serialização externa também pode enumerar referências por meio do contrato de visitante da ABI. O tipo de referência, a ordem do visitante e o tempo de vida do valor emprestado são dados voltados à máquina; um visitante não deve reter um valor emprestado nem modificar a sessão proprietária de forma reentrante. Visitantes de entradas de mapa e elementos de conjunto seguem a mesma regra de visualização emprestada e devem propagar falhas de callback sem converter uma travessia parcial em sucesso.

Destruição reentrante ou limpeza da sessão não é um recurso geral de callback. Se a implementação rejeitá-la, a ABI deve retornar um erro do mecanismo e preservar a sessão proprietária em vez de limpá-la parcialmente.

## Pacotes e reflexão

As APIs de pacote leem e destroem handles de pacote, expõem tipo/nome/versão, metadados, bytes canônicos assinados e operações de carregamento/recarregamento/compilação. A reflexão exporta metadados JSON para tipos carregados, campos, métodos, globais, enums e interfaces. Nomes de campos JSON e nomes de tipos fazem parte do contrato de máquina e não são localizados.

`vs_interop_session_build_package_file` reporta uma falha de compilação por meio de um diagnóstico estruturado com `message_id` `diag.failed_to_build_package`. Seu primeiro argumento de diagnóstico é o motivo subjacente da compilação; consumidores devem usar `vs_interop_session_format_diagnostic` para a localidade selecionada em vez de tratar `message` como substituto do contrato de diagnóstico.

## Canais

Valores de canal são criados com `vs_interop_value_create_channel` ou `vs_interop_value_create_bounded_channel`. Uma capacidade limitada igual a zero significa um canal ilimitado. `vs_interop_value_channel_send` bloqueia até o valor ser aceito, enquanto `vs_interop_value_channel_try_send` é não bloqueante e `vs_interop_value_channel_send_for` aplica um timeout. A família de recebimento possui as operações bloqueante, não bloqueante e temporizada correspondentes. Contagem, capacidade, estado fechado e fechamento são chamadas separadas da ABI. Fechar um canal acorda operações que estejam aguardando nele; hosts devem tratar o resultado fechado como terminal e não devem reutilizar um valor emprestado após o término do escopo de seu callback.

## Contexto de tipo genérico de host

As funções `vs_interop_generic_type_context_*` expõem a contagem de argumentos de template e os argumentos para uma fábrica de tipos genéricos de host. A fábrica fornece o tipo resultante, membros, declarações de protocolo e um erro por meio do mesmo contexto emprestado. Acessores e definidores do contexto são válidos apenas durante o callback da fábrica. O callback deve concluir o registro antes de retornar; o contexto não é um objeto construtor retido.

## Chamadas e interceptação

`vs_interop_intercept_context_*` expõe o receptor, o destino resolvido, os argumentos, `proceed` e o canal de erro do callback. `proceed` é a continuação do interceptador para a chamada já resolvida. Um host que deseje um despacho de entrada posterior pode usar a API de chamada da sessão que ignora o interceptador de entrada; chamadas aninhadas a partir do corpo do método continuam interceptáveis.

`vs_interop_call_context_*` expõe argumentos emprestados, argumentos mutáveis, `host_this`, a geração do programa e o canal de erro. Auxiliares de invocação de função e invocável preservam as regras de reentrância e tempo de vida da sessão. Invocáveis retidos usam `vs_interop_session_retain_callable`, `vs_interop_callable_destroy`, `vs_interop_callable_is_valid` e `vs_interop_callable_invoke`; escolhas de thread proprietária exclusiva e captura fraca de `this` são políticas de tempo de vida, não um mecanismo de sincronização entre threads.

## Contextos de serialização externa

Contextos de serializador expõem o tipo registrado, a versão de mutação e campos emprestados. Serializadores copiam os bytes de saída com `vs_interop_external_serialize_context_set_bytes`; uma falha preserva o payload anteriormente aceito. Desserializadores leem o payload de bytes e a versão codificada e, em seguida, adicionam atribuições nomeadas de campos a uma transação temporária. Ambos reportam falhas por meio de seus definidores de erro e resultados de callback. A enumeração de referências é uma travessia de callback separada e não estende o tempo de vida de seus valores emprestados. Os adaptadores gerenciados e C++ devem copiar bytes ou strings que precisem sobreviver ao callback.

## Políticas de nomes de anotações

O vocabulário de anotações registrado com `vs_interop_session_register_annotation` usa nomes exatos por padrão. Defina `name_flags` como `VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE` para ignorar maiúsculas/minúsculas em letras ASCII nessa definição de anotação. Nomes de argumentos e chaves de metadados permanecem exatos; a grafia original é preservada pela reflexão. Registros sobrepostos exatos/insensíveis a maiúsculas são rejeitados sem alterar o catálogo. Defina `struct_size` como `sizeof(vs_interop_annotation_desc)`; descritores incompletos e flags desconhecidas são rejeitados. Recompile o host contra o cabeçalho e o runtime Interop atuais correspondentes.

## variant

Consulte [Interop SDK — variant](../../User/pt-BR/index.md#exported-value-lifetime).

`VS_INTEROP_VALUE_VARIANT = 33`; `VS_INTEROP_NATIVE_VARIANT = 29`; `VS_INTEROP_CAP_VARIANT = 0x01000000`.

```c
vs_interop_value_set_variant_empty(box);
vs_interop_value_set_variant(session, box, type_name, payload);
vs_interop_variant_has_value(box, &present);
vs_interop_variant_get_type_name(box, &type_name);
vs_interop_variant_get(box, output);
```

Um destino `variant` conhecido encapsula implicitamente um valor concreto. A leitura exige um `cast<T>` ou `try_cast<T>` explícito; `variant_is<T>` verifica o tipo exato armazenado e não faz conversão. `try_cast` exige `core.vs` para `optional<T>`. Extração de vazio falha; incompatibilidade de conversão comum retorna um `optional` vazio. Falhas de clonagem, cancelamento e limites continuam sendo erros.

## Propriedade de sessão e snapshots de callback

Contêineres mutáveis de módulo exportados para C retêm sua sessão de origem mesmo quando estão vazios no momento. Enquanto a sessão permanecer aberta, aliases C compartilhados e clones mantêm o grafo subjacente vivo; liberar um handle não destrói objetos ainda retidos por outro. A limpeza torna-se elegível no ponto seguro da sessão proprietária após a liberação da última referência retentora. Isso não adiciona restrições de sessão a valores escalares, de host ou enum independentes.

Contêineres mutáveis criados em C que podem conter grafos dependentes de módulo vinculam-se quando passados pela primeira vez a uma sessão, mesmo vazios. Workers podem exportar apenas valores independentes para handles C gerenciados; contêineres vazios com slots `variant` ou de função são excluídos, e armazenamento externo em C com esses slots não pode ser encaminhado para mutação em worker.

Grafos de objetos e contêineres dependentes de módulo mantêm sua sessão de origem quando copiados. Chamadas, campos, globais, hooks e serializadores rejeitam o grafo de uma sessão estrangeira com `ENGINE_ERROR` antes do acesso a metadados ou mutação. Escalares e valores de host independentes mantêm sua semântica normal de transferência. Contextos emprestados de chamada nativa e desserialização mantêm sua sessão original durante trabalho síncrono em outra sessão; seu tempo de vida ainda termina com o callback original.

Até que a inicialização do módulo substituto seja confirmada (commit), resultados de script dependentes de módulo não podem ser retidos em handles de valor C gerenciados. Tentativas de atribuição e clonagem retornam `ENGINE_ERROR`; uma atribuição rejeitada preserva o valor anterior do destino gerenciado. Um slot de retorno de callback emprestado pode devolver o resultado à mesma invocação de script, incluindo `vs_interop_intercept_context_proceed(context, out_return)`. Resultados temporários ainda são retirados nos pontos seguros de sua sessão proprietária.

`vs_interop_value_reset` rejeita argumentos de callback emprestados e slots de retorno com `INVALID_ARGUMENT`. Redefinir um handle gerenciado, ou substituir seu valor por um escalar independente, libera sua identidade de sessão anterior para uso independente.

Visitantes de mapa/conjunto podem redefinir ou destruir o handle de origem proprietário. A enumeração mantém o grafo registrado até que todas as visualizações de snapshot desapareçam; visualizações de entrada emprestadas permanecem válidas apenas durante a chamada do visitante. Clone uma visualização para retê-la. Reentrância de execução e configuração da sessão permanecem restritas.

Aplicar uma configuração completa preserva limites numéricos, de memória e da biblioteca padrão definidos pelos setters dedicados. O registro de memória externa adota seu proprietário somente após a publicação da saída ser bem-sucedida; qualquer falha mantém a propriedade com o chamador. Exceções de execução redefinem saídas de resultado válidas para falha, e falhas de alocação retêm `OUT_OF_MEMORY`.

A limpeza de um valor retirado pode falhar após sua substituição ou redefinição ter sido confirmada. A operação mantém esse valor publicado e reporta o erro de limpeza no canal de erro da sessão anterior; ela não invalida retroativamente a publicação.

Valores de função C e invocáveis retidos usam a semântica de closure do Core: clones compartilham um único ambiente mutável de captura, avaliações separadas de closure criam ambientes independentes e capturas por referência podem sobreviver ao seu quadro de origem. O armazenamento estático local pertence à sua declaração no estado do programa em execução e é compartilhado entre chamadas ou instâncias de closure dentro desse estado. Use `vs_interop_session_set_hot_reload_enabled` quando o estado precisar persistir entre chamadas C; execuções limpas comuns inicializam e limpam seu próprio estado. Seus slots privados não são exportados como globais refletidas comuns. Esses recursos de linguagem usam a VM/JIT selecionada por meio da API C existente.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/values-and-callbacks.md) · [de-DE](../de-DE/values-and-callbacks.md) · [es-ES](../es-ES/values-and-callbacks.md) · [fr-FR](../fr-FR/values-and-callbacks.md) · [it-IT](../it-IT/values-and-callbacks.md) · [ja-JP](../ja-JP/values-and-callbacks.md) · [ko-KR](../ko-KR/values-and-callbacks.md) · [pt-BR](values-and-callbacks.md) · [ru-RU](../ru-RU/values-and-callbacks.md) · [zh-CN](../zh-CN/values-and-callbacks.md) · [zh-TW](../zh-TW/values-and-callbacks.md)
