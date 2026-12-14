# Referência de JSON

Capturas por valor em script seguem as regras de vinculação somente leitura do Core. Para chamar um método nativo mutador em um valor de host capturado, use uma lambda `mutable` ou uma captura por referência de uma vinculação gravável. Capturas de inicialização e estáticas locais usam a semântica comum do Core.

`VeroScriptJson.h` fornece uma API de dados C++17 independente vinculada como `VeroScript::Json`; nenhuma VM é necessária. Instale o pacote nativo `vs-json` correspondente antes de compilar scripts que usam `VS::Json`. A conversão de objetos em script exige adicionalmente o processador de compilação do módulo; importar apenas um catálogo de bindings não o instala.

Valores são snapshots compartilhados imutáveis com seis tipos JSON, texto numérico original, comparação decimal exata e conversão verificada. Mutar um wrapper só confirma em caso de sucesso. Leitores podem compartilhar snapshots; sincronize mutações no mesmo wrapper ou builder. `Try*` limpa o erro em caso de sucesso e preserva a saída em caso de falha; construtores/fábricas ainda podem lançar falhas de alocação. O texto de erro pode ficar vazio após falha de alocação: inspecione `FError::Code` e `Id()`, livre de alocação. Exceções de callback de trabalho relatam Callback; exceções de sink relatam Sink, ou Allocation em caso de falha de alocação. Tamanhos/índices são `int64`. Os limites padrão e rígido de profundidade DOM são 256. `as_double` pode arredondar; a conversão exata deve ser solicitada.

Use `FBuilder` para contêineres em lote em vez de cópias repetidas de snapshot. Cópias compartilham o estado do builder; `TryFinish` o encerra e `TryReset` o reutiliza. Pointer (`FPointer`, RFC 6901), Patch (RFC 6902) e Merge Patch (RFC 7396) preservam valores exatos; a remoção da raiz é representada por `FDocument::bHasValue`.

`FReader::Feed` relata os bytes consumidos; retenha e reenvie o sufixo. Leia cada evento EventReady, marque o bloco final e continue até Done. Um `1` não final seguido por `2 ` é o número `12`. `Visit` despacha sincronamente; false pausa após o evento atual sem repeti-lo, e exceções entram em Failed até o reset. Contextos de visitante/trabalho são emprestados apenas durante a chamada. `FWriter::Write` relata `bAccepted`; uma vez aceito, chame Resume em vez de reenviar. `0 + NeedOutput` é contrapressão; `0 + Progress` é erro. Finish pode pausar e é repetível após a conclusão. O streaming preserva a ordem de entrada; use DOM TryWrite para chaves ordenadas.

Opções de script são cópias por valor: `VS::Json::limits`, `parse_options`, `write_options`; atualize uma cópia retornada de limits com `set_limits`. Limits expõe `input_bytes/output_bytes/token_bytes/nodes/depth/number_bytes/exponent/work_units` e seus setters. Contagens são `int64` não negativos; uma profundidade maior não ultrapassa 256. Políticas de duplicatas são 0 Reject, 1 KeepFirst, 2 KeepLast, 3 ReportAll; ReportAll é somente para leitor/SAX, enquanto KeepFirst/KeepLast são exclusivas de DOM e rejeitadas pelo FReader em streaming antes do primeiro evento, e TokenBytes cobre o primeiro dígito dos números (JSON-01). A análise suporta `allow_leading_bom`; a escrita suporta `pretty/sort_keys/indent` (0–16). Use `parse_with_options`, `try_parse_with_options`, `write_with_options`, `make_reader_with_options`, `make_writer_with_options`.

Funções sem lançamento de exceção incluem `try_parse`, `try_write`, `try_write_with_options`, `try_number`, `try_from_string`, `try_from_double`, `try_compile_pointer`, `try_as_int64/uint64/double/double_exact/bool/string`, `try_resolve`, `try_patch`, `try_merge_patch`. Referências de resultado precedem a referência final de erro; variantes com opções seguem as declarações públicas documentadas. Erros comuns de dados retornam false, preservam resultados e publicam `VS::Json::error`; cancelamento ou incapacidade de entregar wrappers ainda falham a chamada nativa. Os acessores de erro são `code/message/message_id/has_source/byte_offset/line/column/instance_pointer/patch_operation`.

`array_builder/object_builder` expõem `push/set/reserve/size/capacity/finish`, `reset_array/reset_object` e as formas try correspondentes. Aliases observam o mesmo estado; finish retorna um DOM independente. Para `try_finish/size/capacity`, o resultado é a primeira referência e o erro é a última. O DOM também possui `try_contains/try_keys`. Estados do leitor em script: 0 NeedInput, 1 EventReady, 2 Done, 3 Failed; `event()` é proprietário dos seus dados. Estados do escritor: 0 Active, 1 NeedOutput, 2 Done, 3 Failed; `write(event)` relata aceitação, `take()` drena no máximo 64 KiB e `resume()` continua. Verifique `error()` após falha e faça reset explicitamente.

Schema usa Draft 2020-12, restrições numéricas exatas, referências dinâmicas e combinações unevaluated. A correspondência de padrões usa ECMAScript Unicode. Metadados de formato e conteúdo são anotações por padrão, sem decodificação implícita. `schema_options` fornece URI de recuperação, limites e contagem de recursos; recuperação vazia usa `urn:veroscript:json-schema:root`. `compile_schema_with_options(schema, options, resources)` recebe um objeto de URI para Schema. O C++ pode emprestar um resolvedor síncrono durante a compilação; schemas compilados possuem os recursos resolvidos. Nenhuma referência é baixada e o cwd não as resolve. O meta-Schema padrão e oito recursos de vocabulário são embutidos.

Compilação e validação verificam cancelamento, trabalho, nós, texto e profundidade. URI tem no máximo 64 KiB, padrão regex 4096 bytes e alocações retidas de uma execução regex 16 MiB; proteções de pilha/passos do host também podem relatar Limit. Relatórios contêm de 1 a 16384 problemas incluindo erros aninhados; truncamento nunca significa sucesso. `schema_report` expõe `valid/truncated/size/issue`, com `details` em JSON. Consulte as páginas de tópicos para opções de relatório/formato.

Chamadas verificadas adicionais são `try_compile_schema`, `try_validate_schema`, `try_compile_schema_with_options(value, options, resources, &schema, &error)`, `try_validate_schema_with_limits(schema, value, max_issues, limits, &report, &error)`, `try_compile_pointer_with_limits`, `pointer.try_resolve[_with_limits]` e `document.try_get`. Raízes ausentes de documento preservam a saída e retornam false. Ponteiros compilados reverificam os limites atuais de token/profundidade/trabalho quando usados.

- [Mapeamento em C++](native-mapping.md)
- [Mapeamento em script](script-mapping.md)
- [Mapeamento polimórfico fechado](polymorphic-mapping.md)
- [Relatórios de anotações de Schema](schema-annotations.md)
- [Formatos e dialetos de Schema](schema-formats.md)
- [Diagnósticos e localização](diagnostics.md)

```VeroScript
VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"type\":\"integer\",\"minimum\":0}"));
bool valid = schema.is_valid(VS::Json::from_number("1.0"));
VS::Json::schema_report report = schema.validate(VS::Json::from_string("bad"));
print(report.issue(0).get("keyword").as_string());
```

```cmake
find_package(VeroScriptJson 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Json)
```

`FSchemaOptions::MaxResources = 256`

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
