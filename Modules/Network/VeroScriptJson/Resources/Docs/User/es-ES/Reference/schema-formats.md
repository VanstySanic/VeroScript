# Formatos y dialectos de Schema

En Draft 2020-12, format es solo de anotación por defecto. Establece FSchemaOptions::bAssertFormats o schema_options.set_assert_formats(true) para validar mediante aserción todos los recursos compilados; un formato desconocido hace fallar entonces la compilación. Las aserciones se aplican únicamente a cadenas. Una discrepancia es invalidez ordinaria; la cancelación, asignación o límites significan validación incompleta. No se realiza acceso a DNS, red, entrega ni recursos, y las cadenas no se modifican.

Están implementados los 19 formatos: date-time/date/time comprueban sintaxis RFC 3339, desplazamientos y segundos fraccionarios no vacíos, incluida la posición de segundo intercalar ajustada por desplazamiento sin consultar boletines; duration comprueba semanas, orden y componentes intermedios del apéndice A de RFC 3339. email/idn-email comprueban comillas SMTP, escapes, longitud y literales IP, con partes locales UTF-8 para la forma internacional. hostname/idn-hostname comprueban etiquetas, longitud, A-label/Punycode/NFC/contexto IDNA/bidi; el mapeo internacional es UTS #46 no transicional. Los nombres de host omiten el punto raíz final. ipv4/ipv6 usan sintaxis estricta; IPv4 rechaza ceros a la izquierda. uri/uri-reference usan RFC 3986; iri/iri-reference usan rangos Unicode RFC 3987 y restringen posiciones de uso privado. uuid acepta hexadecimal con guiones sin distinguir mayúsculas/minúsculas, sin envoltorio URN; uri-template usa RFC 6570; json-pointer/relative-json-pointer son formas de cadena, no decodificación de fragmentos; regex usa Unicode ECMAScript.

IDNA utiliza datos de Unicode 17 / python-idna 3.12 compilados en C++; no se necesita entorno de ejecución de Python. La entrada de mapeo está acotada a 4096 bytes, cada etiqueta mapeada a 256 puntos de código y el área temporal de normalización a 64 KiB; superar los límites de trabajo informa Limit. Los límites DNS de A-label siguen siendo 63 bytes por etiqueta y 253 en total. La cancelación permanece activa.

Un meta-Schema personalizado puede declarar el vocabulario format-assertion y seleccionarse mediante $schema. Un vocabulario opcional conocido conserva su semántica completa; los vocabularios obligatorios desconocidos fallan y las palabras clave opcionales desconocidas permanecen como anotaciones. Solo se aplica el $vocabulary del meta-Schema seleccionado directamente: $ref no lo hereda, y el propio $vocabulary de un Schema de negocio no selecciona un dialecto. Los recursos embebidos heredan salvo que su propio $schema lo cambie; los documentos recuperados por separado sin $schema usan el Draft 2020-12 predeterminado de este módulo. Los meta-Schemas autorreferenciales o cíclicos siguen sometidos a validación y presupuestos. bAssertFormats es una anulación explícita. Se incluye el recurso integrado meta/format-assertion. Los formatos desconocidos siguen permitidos en el modo de anotación predeterminado.

```VeroScript
VS::Json::schema_options options = VS::Json::schema_options();
options.set_assert_formats(true);
VS::Json::schema schema = VS::Json::compile_schema_with_options(
	VS::Json::parse("{\"format\":\"email\"}"), options, VS::Json::object());
bool valid = schema.is_valid(VS::Json::from_string("x@example.test"));
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/schema-formats.md) · [de-DE](../../de-DE/Reference/schema-formats.md) · [es-ES](schema-formats.md) · [fr-FR](../../fr-FR/Reference/schema-formats.md) · [it-IT](../../it-IT/Reference/schema-formats.md) · [ja-JP](../../ja-JP/Reference/schema-formats.md) · [ko-KR](../../ko-KR/Reference/schema-formats.md) · [pt-BR](../../pt-BR/Reference/schema-formats.md) · [ru-RU](../../ru-RU/Reference/schema-formats.md) · [zh-CN](../../zh-CN/Reference/schema-formats.md) · [zh-TW](../../zh-TW/Reference/schema-formats.md)
