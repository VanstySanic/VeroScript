# Formatos e dialetos de Schema

No Draft 2020-12, format é apenas anotação por padrão. Defina FSchemaOptions::bAssertFormats ou schema_options.set_assert_formats(true) para exigir asserção em todos os recursos compilados; um formato desconhecido então falha na compilação. Asserções aplicam-se apenas a strings. Uma incompatibilidade é invalidade comum; cancelamento, alocação ou limites significam validação incompleta. Nenhum acesso a DNS, rede, entrega ou recurso ocorre e as strings não são modificadas.

Todos os 19 formatos estão implementados: date-time/date/time verificam sintaxe RFC 3339, deslocamentos e segundos fracionários não vazios, incluindo posição de segundo bissexto ajustada por deslocamento sem consultar boletins; duration verifica semanas, ordem e componentes intermediários do apêndice A da RFC 3339. email/idn-email verificam aspas, escapes, comprimento e literais IP de SMTP, com partes locais UTF-8 para a forma internacional. hostname/idn-hostname verificam rótulos, comprimento, A-label/Punycode/NFC/contexto IDNA/bidi; o mapeamento internacional segue UTS #46 não transicional. Hostnames omitem o ponto final da raiz. ipv4/ipv6 usam sintaxe estrita, e IPv4 rejeita zeros à esquerda. uri/uri-reference usam RFC 3986; iri/iri-reference usam intervalos Unicode da RFC 3987 e restringem posições de uso privado. uuid aceita hexadecimal com hífens sem diferenciação de maiúsculas/minúsculas, sem invólucro URN; uri-template usa RFC 6570; json-pointer/relative-json-pointer são formas de string, não decodificação de fragmento; regex usa ECMAScript Unicode.

IDNA usa dados Unicode 17 / python-idna 3.12 compilados em C++; nenhum runtime Python é necessário. A entrada de mapeamento é limitada a 4096 bytes, cada rótulo mapeado a 256 pontos de código e a área temporária de normalização a 64 KiB; exceder limites de trabalho relata Limit. Limites de A-label DNS permanecem em 63 bytes por rótulo e 253 no total. O cancelamento permanece ativo.

Um meta-Schema personalizado pode declarar o vocabulário format-assertion e ser selecionado via $schema. Um vocabulário opcional conhecido mantém semântica completa; vocabulários obrigatórios desconhecidos falham e palavras-chave opcionais desconhecidas permanecem como anotações. Somente o $vocabulary do meta-Schema selecionado diretamente se aplica: $ref não o herda, e o próprio $vocabulary de um Schema de negócio não seleciona um dialeto. Recursos incorporados herdam, a menos que seu próprio $schema o altere; documentos recuperados separadamente sem $schema usam o padrão Draft 2020-12 deste módulo. Meta-Schemas autorreferenciais ou cíclicos ainda passam por validação e orçamentos. bAssertFormats é uma substituição explícita. O recurso embutido meta/format-assertion está incluído. Formatos desconhecidos continuam permitidos no modo padrão de anotação.

```VeroScript
VS::Json::schema_options options = VS::Json::schema_options();
options.set_assert_formats(true);
VS::Json::schema schema = VS::Json::compile_schema_with_options(
	VS::Json::parse("{\"format\":\"email\"}"), options, VS::Json::object());
bool valid = schema.is_valid(VS::Json::from_string("x@example.test"));
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/schema-formats.md) · [de-DE](../../de-DE/Reference/schema-formats.md) · [es-ES](../../es-ES/Reference/schema-formats.md) · [fr-FR](../../fr-FR/Reference/schema-formats.md) · [it-IT](../../it-IT/Reference/schema-formats.md) · [ja-JP](../../ja-JP/Reference/schema-formats.md) · [ko-KR](../../ko-KR/Reference/schema-formats.md) · [pt-BR](schema-formats.md) · [ru-RU](../../ru-RU/Reference/schema-formats.md) · [zh-CN](../../zh-CN/Reference/schema-formats.md) · [zh-TW](../../zh-TW/Reference/schema-formats.md)
