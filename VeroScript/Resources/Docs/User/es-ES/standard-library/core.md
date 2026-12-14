# Módulo de entrada principal

Archivo de módulo: `core.vs`

`core.vs` es el punto de entrada agregado de la biblioteca estándar. Reexporta estos módulos con `export import`:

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

Importe los módulos en tiempo de ejecución listados anteriormente con:

```VeroScript
import "core.vs";
```

También se pueden importar módulos individuales directamente para hacer explícitas las dependencias y el ámbito de nombres. `core.vs` no introduce una API independiente; expone las declaraciones públicas de los demás módulos de la biblioteca estándar.

Consulte las páginas de módulos correspondientes para conocer las firmas de las operaciones de formateo, archivos, concurrencia y eventos.

- [Internacionalización de aplicaciones — std::i18n](i18n.md): `std::i18n`
- [Rasgos de tipo en tiempo de compilación — std::traits](traits.md): `std::traits`

Importe `compiler.vs` de forma explícita en una extensión de compilación. No se reexporta mediante `core.vs`, e importarlo en código ordinario en tiempo de ejecución no otorga autoridad de compilación.

[Extensiones de compilación](compiler.md)

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/core.md) · [de-DE](../../de-DE/standard-library/core.md) · [es-ES](core.md) · [fr-FR](../../fr-FR/standard-library/core.md) · [it-IT](../../it-IT/standard-library/core.md) · [ja-JP](../../ja-JP/standard-library/core.md) · [ko-KR](../../ko-KR/standard-library/core.md) · [pt-BR](../../pt-BR/standard-library/core.md) · [ru-RU](../../ru-RU/standard-library/core.md) · [zh-CN](../../zh-CN/standard-library/core.md) · [zh-TW](../../zh-TW/standard-library/core.md)
