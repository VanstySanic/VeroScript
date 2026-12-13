# variant — Contêiner de valor dinâmico

`variant` é um tipo do Core; não é necessária nenhuma importação. `std::variant` e `variant` nomeiam o mesmo tipo. Ele armazena um valor com seu tipo de origem canônico ou um estado vazio.

Um destino `variant` conhecido encapsula um valor concreto implicitamente. A leitura exige um `cast<T>` ou `try_cast<T>` explícito; `variant_is<T>` verifica o tipo armazenado exato e não converte. `optional<T>` e `try_cast` também são integrados e não exigem importação da biblioteca padrão. `cast<T>` a partir de um contêiner vazio falha; `try_cast<T>` a partir de um contêiner vazio ou de uma incompatibilidade comum de conversão retorna um opcional vazio. Falhas de clonagem, cancelamento e limites continuam sendo erros.

Uma cópia de `variant` compartilha um contêiner imutável. Encapsular/extrair uma struct de script captura um instantâneo por valor; classes e contêineres mantêm sua semântica de referência normal. O tipo estático declarado é preservado, incluindo um tipo base e nulo tipado. Um nulo tipado está presente e difere de um `variant` vazio. Um `nullptr` bruto exige primeiro uma variável tipada concreta.

Apenas a igualdade entre `variant` e `variant` é definida: o tipo canônico e a igualdade normal da carga útil devem ambos corresponder. Não há aritmética dinâmica, consulta de membros, chamada, desempacotamento implícito, ordenação nem hash. Chaves `variant`, transferência por canal e argumentos/resultados/capturas/globais de workers contendo `variant` são rejeitados; valores locais ao worker são permitidos. `NativeArray` e valores comuns de `array`/`map` podem conter `variant`.

```vero
import "core.vs";
variant empty;
variant answer = 42;
assert(!variant_has_value(empty));
assert(variant_is<int>(answer));
int exact = cast<int>(answer);
optional<double> converted = try_cast<double>(answer);
map<string, variant> properties = map<string, variant>();
properties["width"] = answer;
properties["text"] = "Save";
assert(cast<int>(properties["width"]) == exact);
```

A VM suporta a semântica completa. Mixed/asmjit recuam com segurança para a VM para instruções de `variant` não suportadas. Bytecode portável e pacotes preservam declarações e instruções. O AOT autônomo em C++, C# e Python rejeita dependências de `variant` explicitamente antes de gerar saída. O depurador expõe os filhos somente leitura `$present`, `$type` e `$value`; `type<variant>().kind()` retorna `"variant"`.

## SDK

Veja [SDK de Interop — variant](../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#exported-value-lifetime).

Quando um objeto exportado sobrevive a uma chamada do host e seus métodos ou destrutor precisam de variáveis globais do script, use o modo de sessão persistente existente: em C++ `SetHotReloadEnabled(true)`, em C# `HotReloadEnabled` ou em Python `hot_reload_enabled=True`. A execução temporária comum libera seu estado global ao final da chamada.

```text
C:      vs_interop_value_set_variant_empty / vs_interop_value_set_variant
        vs_interop_variant_has_value / vs_interop_variant_get_type_name / vs_interop_variant_get
C#:     value.SetVariantEmpty(); session.CreateVariant(typeName, payload);
        value.VariantHasValue; value.VariantTypeName; value.GetVariantValue();
Python: Value.empty_variant(); session.variant(type_name, payload_value);
        value.set_variant_empty(); value.assign_variant(other_box);
        value.variant_has_value(); value.variant_type_name(); value.variant_get();
C++:    VeroScriptVariant.h, VeroScriptValueRoot.h
        session.MakeVariant(typeName, payload, output, error);
        session.RetainValue(output, root, error); root.Read(); root.Reset();
```

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/variant.md) · [de-DE](../../de-DE/standard-library/variant.md) · [es-ES](../../es-ES/standard-library/variant.md) · [fr-FR](../../fr-FR/standard-library/variant.md) · [it-IT](../../it-IT/standard-library/variant.md) · [ja-JP](../../ja-JP/standard-library/variant.md) · [ko-KR](../../ko-KR/standard-library/variant.md) · [pt-BR](variant.md) · [ru-RU](../../ru-RU/standard-library/variant.md) · [zh-CN](../../zh-CN/standard-library/variant.md) · [zh-TW](../../zh-TW/standard-library/variant.md)
