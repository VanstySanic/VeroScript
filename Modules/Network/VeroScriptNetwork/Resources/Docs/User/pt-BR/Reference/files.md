# Arquivos e saída atômica

VeroScriptNetworkFiles.h fornece FFileExecutor(context,options), um pool compartilhado limitado por contexto; executores posteriores devem usar opções de pool idênticas. Padrões: 2 workers, 32 tarefas pendentes, blocos de 64 KiB, polling de fallback de 2 ms. Intervalos: 1–8 workers, 1–4096 tarefas, blocos de no máximo o limite de buffer do contexto e 16 MiB. Tarefas excedentes relatam QueueFull; streams bloqueados não ocupam um worker de arquivo.

Caminhos são UTF-8; caminhos relativos exigem um BaseDirectory absoluto explícito, nunca o cwd implícito. Diretórios pai não são criados; somente arquivos regulares são suportados. Leituras fixam o intervalo pelo tamanho na abertura; truncamento posterior é falha Read, não um snapshot de conteúdo concorrente. Drene o Body de Read durante a execução antes de aguardar. Write reivindica um stream não consumido de leitor único e o fecha em caso de sucesso, falha ou cancelamento; fontes reutilizadas ou canceladas relatam State. Read suporta Offset/Length/MaxBytes, e write suporta ExpectedLength/MaxBytes. Contagens nativas são uint64 com verificações de deslocamento nativo com sinal; o script usa int64 não negativo, com -1 apenas para comprimento/total desconhecido.

A saída usa um arquivo temporário irmão exclusivo, descarrega para o disco antes da confirmação por padrão e não sobrescreve a menos que ReplaceExisting esteja ativo. A confirmação troca o conteúdo visível atomicamente, sem promessa de durabilidade de diretório em caso de queda de energia. PrefixPath/PrefixLength copia um prefixo inalterado de comprimento exato em blocos limitados, possivelmente para o mesmo destino apenas com substituição autorizada. ExpectedLength inclui o prefixo. Comprimentos declarados curtos ou excedentes relatam Protocol, e exceder MaxBytes relata Limit. Resultados e cota são preparados antes da confirmação.

Temporários não confirmados são removidos a menos que KeepPartial esteja ativo, caso em que PartialPath os identifica. O cancelamento lógico pode disputar corrida com E/S ou renomeação do sistema e não pode desfazer arquivos já confirmados. Progress inclui Bytes, TotalBytes opcional, Path, PartialPath, CleanupSystemCode, PhysicalComplete e Commit (0 Uncommitted, 1 Committing, 2 Committed, 3 Failed). Aguarde PhysicalComplete e inspecione Commit/error; falha na limpeza preserva o código nativo. Executor.Close interrompe apenas suas tarefas; context.Shutdown aguarda todos os workers de arquivo e pode esperar por chamadas de sistema ininterruptíveis. Workers não executam scripts. Cotas gerenciadas excluem caches do SO e cópias do chamador.

No script, create_file_executor ou create_file_executor_with_limits configura o pool. make_file_read_options/make_file_write_options definem caminho/base, intervalos e limites de bytes/tempo; as opções de escrita adicionam comprimento esperado, prefixo e política de confirmação. Continue drenando e fazendo polling em vez de bloquear trabalho HostDriven.

## Padrões

| API | Valor |
| --- | --- |
| `FFileReadOptions::MaxBytes` | `256 MiB` |
| `FFileWriteOptions::MaxBytes` | `256 MiB` |
| `bReplaceExisting / bKeepPartial / bFlushToDisk` | `false / false / true` |

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/files.md) · [de-DE](../../de-DE/Reference/files.md) · [es-ES](../../es-ES/Reference/files.md) · [fr-FR](../../fr-FR/Reference/files.md) · [it-IT](../../it-IT/Reference/files.md) · [ja-JP](../../ja-JP/Reference/files.md) · [ko-KR](../../ko-KR/Reference/files.md) · [pt-BR](files.md) · [ru-RU](../../ru-RU/Reference/files.md) · [zh-CN](../../zh-CN/Reference/files.md) · [zh-TW](../../zh-TW/Reference/files.md)
