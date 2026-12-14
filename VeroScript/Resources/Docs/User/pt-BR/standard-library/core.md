# Módulo de entrada principal

Arquivo do módulo: `core.vs`

`core.vs` é o ponto de entrada agregado da biblioteca padrão. Ele reexporta estes módulos com `export import`:

- `i18n.vs`
- `traits.vs`
- `memory.vs`
- `math.vs`
- `algorithm.vs`
- `numeric.vs`
- `bigint.vs`
- `rational.vs`
- `random.vs`
- `io.vs`
- `string.vs`
- `path.vs`
- `concurrent.vs`
- `attribute.vs`
- `callable.vs`
- `delegate.vs`

Importe os módulos de tempo de execução listados acima com:

```VeroScript
import "core.vs";
```

Módulos individuais também podem ser importados diretamente para tornar explícitos as dependências e o escopo de nomes. `core.vs` não introduz uma API separada; ele expõe as declarações públicas dos outros módulos da biblioteca padrão.

Veja as páginas dos módulos correspondentes para as assinaturas das operações de formatação, arquivo, concorrência e eventos.

- [Internacionalização de aplicações — std::i18n](i18n.md): `std::i18n`
- [Traits de tipo em tempo de compilação — std::traits](traits.md): `std::traits`

Importe `compiler.vs` explicitamente em uma extensão de compilação. Ele não é reexportado por `core.vs`, e importá-lo em código comum de tempo de execução não concede autoridade de compilação.

[Extensões de compilação](compiler.md)

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/standard-library/core.md) · [de-DE](../../de-DE/standard-library/core.md) · [es-ES](../../es-ES/standard-library/core.md) · [fr-FR](../../fr-FR/standard-library/core.md) · [it-IT](../../it-IT/standard-library/core.md) · [ja-JP](../../ja-JP/standard-library/core.md) · [ko-KR](../../ko-KR/standard-library/core.md) · [pt-BR](core.md) · [ru-RU](../../ru-RU/standard-library/core.md) · [zh-CN](../../zh-CN/standard-library/core.md) · [zh-TW](../../zh-TW/standard-library/core.md)
