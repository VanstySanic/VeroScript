# Protocolo de registro

Valide o manifesto `veroscript-package.json` na raiz do ZIP em relação ao formato de pacote `0.2.1`. A API do registro usa sua própria versão de protocolo `0.1.1`.

O protocolo do cliente é `0.1.1`. Use uma base de API configurada, HTTPS, JSON UTF-8 e `sourceId` correspondente. Isto descreve a interface que um registro deve implementar; não é um servidor hospedado.

A base oficial da API da CLI é `https://veroscript.org/api`, com `sourceId` lógico `veroscript.official`. Acrescente as rotas abaixo a essa base. Fontes de projeto/arquivo de trava e opções explícitas de API ou espelho mantêm suas regras de seleção existentes; hosts de incorporação configuram sua própria fonte.

| Método | Rota | Contrato |
| --- | --- | --- |
| GET | `/search?q=...` | `sourceId + search JSON` |
| GET | `/packages/{name}` | `veroscript-registry-package` |
| GET | `/packages/{name}/versions/{version}` | `veroscript-registry-version` |
| GET | `/artifacts/{id}/download` | `ZIP` |
| POST | `/uploads` | `veroscript-upload` |
| PUT | `{upload.url}` | `ZIP` |
| POST | `/packages/{name}/versions` | `mode=append + sourceId/name/version/dependencies/conflicts/artifacts/idempotencyKey` |

Objetos de versão usam `veroscript-registry-version` com `dependencies`/`conflicts` comuns e `artifacts` contendo `id`, `size`, `sha256`, `manifestSha256`, `target` e `requires`; `blocked` é opcional. Objetos de pacote usam `veroscript-registry-package` com `formatVersion`/`sourceId`/`name`/`versions` e estado opcional de versão `withdrawn`/`blocked`. Respostas de upload usam `veroscript-upload` e `uploadId`/`method=PUT`/`url`, com `headers`/`expiresAt` opcionais. IDs de artefatos são letras/dígitos ASCII não vazios mais `.`, `_`, `-`, excluindo `.` e `..`. Artefatos de registro são arquivos ZIP e não possuem campo `kind`.

Uma versão é ou um artefato portável ou artefatos de alvo mutuamente exclusivos, nunca uma sobreposição ambígua portável/nativa. Cada artefato concorda em nome canônico, versão, dependências e conflitos. `sha256` calcula o hash exato dos bytes do ZIP; `manifestSha256` calcula o hash dos bytes originais de `veroscript-package.json` na raiz, incluindo espaços em branco. `.vspkg` e `.zip` usam esse mesmo protocolo.

## Acrescentar plataformas a uma versão existente

Use o mesmo comando `publish` para a publicação inicial e para adições posteriores de plataformas. Forneça apenas os novos arquivos `.vspkg`/`.zip`; artefatos existentes idênticos são aceitos sem novo upload. Nome do pacote, versão, dependências comuns e conflitos devem corresponder. Artefatos existentes mantêm seus IDs, bytes, SHA-256, resumo de manifesto, tamanho, alvo e requisitos. Um alvo portável sobrepõe todos os alvos. Restrições de igualdade em sistema operacional, arquitetura, ambiente, `coreBuild` ou uma chave ABI compartilhada podem provar disjunção; diferentes versões mínimas ou capacidades exigidas por si sós não podem.

As seguintes alterações são necessárias no backend de registro:

1. Mantenha `POST /packages/{name}/versions`; exija `mode: "append"`. Crie uma versão ausente ou mescle atomicamente as referências de upload fornecidas na versão existente. Esta é uma solicitação aditiva, não uma lista de substituição. O [esquema de solicitação de publicação](../../../Schemas/veroscript-publication.schema.json) define o corpo.
2. Imponha propriedade do pacote, identidade dos bytes/manifesto enviados e dependências/conflitos comuns inalterados. Preserve IDs de artefatos existentes e campos imutáveis; reutilize um artefato existente exato em vez de alocar outro ID. Compare alvos recebidos com todos os artefatos existentes e recebidos, incluindo artefatos bloqueados. Rejeite modificações, exclusões e sobreposições com resposta de conflito; rejeite acréscimos a versões bloqueadas/retiradas. Um conflito rejeita todo o lote.
3. Execute essas verificações e a inserção em uma única transação sob concorrência. Acréscimos disjuntos concorrentes podem ambos ter êxito. A pré-verificação do cliente não pode substituir verificações transacionais no servidor.
4. Persista a chave de idempotência e a solicitação canônica. A mesma chave/solicitação retorna o resultado original; uma solicitação alterada é rejeitada. A alocação de upload segue a mesma regra. Preserve referências de upload concluídas para nova tentativa; nunca exija que o cliente persista URLs assinadas ou cabeçalhos de autorização. A alocação de upload pode renovar URLs assinadas de transporte expiradas mantendo o mesmo `uploadId`; repetir PUT com bytes idênticos deve ser seguro.
5. Retorne a versão publicada completa, incluindo IDs estáveis para artefatos antigos e novos. Uma resposta contendo apenas os artefatos adicionados é insuficiente. O cliente verifica todas as identidades observadas anteriormente e todos os artefatos solicitados, e permite apenas adições concorrentes válidas sem sobreposição.
6. O GET autoritativo de versão retorna 404 apenas para uma versão ausente e retorna a versão completa atual após a confirmação. Pré-verificação e recuperação usam essa origem diretamente com `Cache-Control: no-cache`, ignorando espelhos e caches de metadados de instalação. Se uma resposta de confirmação se perder, um GET completo correspondente confirma o sucesso; caso contrário, as referências de upload e a solicitação/chave exatas de confirmação permanecem disponíveis para nova tentativa.
7. Atualize ETags e metadados de CDN/espelho após um acréscimo preservando identidades e bytes existentes de download de artefatos. Acrescentar um alvo preserva arquivos de trava específicos de alvo existentes no formato de trava atual. Retirada/bloqueio são operações separadas de estado mutável, não permissão para substituir um artefato.

Implemente essa semântica de acréscimo antes de aceitar publicações do cliente atualizado.

Erros contêm `code`/`message`/`requestId` e detalhes estruturados opcionais. GET suporta `ETag`/`If-None-Match` e nova tentativa limitada. POST de upload/confirmação não deve usar novas tentativas cegas no estilo GET. Restrinja credenciais a hosts/caminhos exatos e isole registros de recuperação por fonte lógica, API e conjunto de artefatos. O servidor implementa autorização, expiração, validação, indexação, armazenamento, retirada/bloqueio, sincronização de espelhos e auditoria.

[Esquemas](../../../Schemas) · [Manutenção](index.md)

O transporte HTTP empacotado revalida a `Authorization` fornecida pelo resolvedor em relação a cada URL de solicitação normalizada, incluindo redirecionamentos. Implementações personalizadas de `IHttpTransport` devem honrar `FHttpRequest.Credential` em cada trecho de solicitação: um resultado vazio remove `Authorization`, e restrições de redirecionamento de origem/caminho continuam se aplicando. Autorização explícita de upload fornecida pelo registro permanece separada da resolução de credenciais do registro. Consultas em um caminho exato de credencial permanecem no escopo.

A autorização do resolvedor também é retida quando a decodificação percentual do caminho revela segmentos isolados `.` ou `..`, incluindo separadores codificados. Nomes de arquivos codificados comuns e caminhos UTF-8 permanecem válidos.

O registro oficial deve reservar nomes de pacotes que começam com `vs-` para publicadores oficiais autorizados, incluindo criação de pacote e publicação subsequente. O nome canônico de pacote do AsmJit é `vs-asmjit`; seu ID de backend de serviço é `asmjit`. Imponha a reserva na propriedade do servidor e na autorização de publicação. Clientes mantêm validação genérica de nomes de pacotes; um nome de fonte local/privada com esse prefixo não é prova de origem oficial.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md) · [en-US](../en-US/registry-protocol.md) · [de-DE](../de-DE/registry-protocol.md) · [es-ES](../es-ES/registry-protocol.md) · [fr-FR](../fr-FR/registry-protocol.md) · [it-IT](../it-IT/registry-protocol.md) · [ja-JP](../ja-JP/registry-protocol.md) · [ko-KR](../ko-KR/registry-protocol.md) · [pt-BR](registry-protocol.md) · [ru-RU](../ru-RU/registry-protocol.md) · [zh-CN](../zh-CN/registry-protocol.md) · [zh-TW](../zh-TW/registry-protocol.md)
