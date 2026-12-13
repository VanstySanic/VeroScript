# Arquivos e saída atômica

MakeFileUploadFactory(files,readOptions) cria uma nova fonte assíncrona por tentativa/redirecionamento sem stat/read síncrono nem reinício de prazo. Length não especificado lê de Offset até o fim do arquivo aberto; Length=0 ainda abre/verifica EOF, de modo que um arquivo ausente não pode ser ignorado. Cancelar encerra a fonte ativa. Autorize novas tentativas/reprodução explicitamente. No script, set_upload_file limpa fontes/enquadramentos de corpo anteriores; add_field_path/add_file_path em multipart preserva campos binários/repetidos.

DownloadFile(context,client,files,request,options) exige o mesmo contexto e GET sem corpo de upload. O download controla Range/If-Range e PrefixPath/PrefixLength. Ele solicita codificação identity, usa fluxos limitados e confirma somente conteúdo verificado. Os limites body/total-body da requisição e MaxBytes do arquivo se aplicam todos. O prazo da requisição cobre fila/rede/cópia de prefixo/confirmação; o prazo independente de File.Operation é ignorado.

O download completo exige status 200 sem Content-Range e comprimento/integridade verificados. A retomada exige PartialPath/Offset, comprimento exato do prefixo e ETag forte ou Last-Modified válido em IMF-fixdate. Um 206 deve corresponder ao validador e ao deslocamento de Content-Range até o fim da representação, com Content-Length opcional consistente. Uma retomada com 200 falha em vez de anexar um corpo completo. Um 416 confirma um prefixo já completo somente quando o comprimento total é igual a Offset e o validador corresponde; drena/descarta seu corpo de erro. Outros status ou incompatibilidades de compressão/intervalo falham, removendo a saída temporária por padrão enquanto preservam o destino e o prefixo.

Operation é o estado terminal; ResponseHead permanece um snapshot imutável. O sucesso contém Response e File, Response.Body vazio e BodyBytes com os bytes da resposta de rede. Progress inclui File/ReceivedBytes/RepresentationBytes opcional/Resumed/AlreadyComplete. File.Bytes inclui o prefixo copiado, e ReceivedBytes inclui apenas a resposta atual (incluindo o corpo 416 descartado). EOF de rede não comprova confirmação; inspecione a conclusão física/confirmação pelos arquivos do Network. No script, download_options oferece set_file_options/set_buffer_bytes/set_resume/clear_resume; as opções de arquivo definem intervalos/limites/tempo/comprimento esperado/prefixo/confirmação. Os acessores são chamadas explícitas e HostDriven ainda exige polling.

## Exemplos

```VeroScript
VS::Network::file_executor files = VS::Network::create_file_executor(context);
VS::Network::file_read_options input = VS::Network::make_file_read_options("payload.bin", absolute_base);
input.set_range(0, -1);
VS::Http::request request = VS::Http::create_request("POST", url);
request.set_upload_file(files, input);

VS::Http::download_options output = VS::Http::make_download_options("received.bin", absolute_base);
VS::Http::download_operation task = client.download_file(files, get_request, output);
VS::Http::operation operation = task.operation();
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/files.md) · [de-DE](../../de-DE/Reference/files.md) · [es-ES](../../es-ES/Reference/files.md) · [fr-FR](../../fr-FR/Reference/files.md) · [it-IT](../../it-IT/Reference/files.md) · [ja-JP](../../ja-JP/Reference/files.md) · [ko-KR](../../ko-KR/Reference/files.md) · [pt-BR](files.md) · [ru-RU](../../ru-RU/Reference/files.md) · [zh-CN](../../zh-CN/Reference/files.md) · [zh-TW](../../zh-TW/Reference/files.md)
