# Modulo di ingresso core

File del modulo: `core.vs`

`core.vs` è il punto di ingresso aggregato della libreria standard. Riesporta questi moduli tramite `export import`:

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

Importare i moduli runtime elencati sopra con:

```VeroScript
import "core.vs";
```

I singoli moduli possono anche essere importati direttamente per rendere esplicite le dipendenze e l'ambito dei nomi. `core.vs` non introduce un'API separata; espone le dichiarazioni pubbliche degli altri moduli della libreria standard.

Consultare le pagine dei rispettivi moduli per le firme delle operazioni di formattazione, file, concorrenza ed eventi.

- [Internazionalizzazione delle applicazioni — std::i18n](i18n.md): `std::i18n`
- [Type traits a tempo di compilazione — std::traits](traits.md): `std::traits`

Importare `compiler.vs` esplicitamente in un'estensione di compilazione. Non viene riesportato da `core.vs`, e importarlo nel normale codice runtime non conferisce privilegi di compilazione.

[Estensioni di compilazione](compiler.md)

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/core.md) · [de-DE](../../de-DE/standard-library/core.md) · [es-ES](../../es-ES/standard-library/core.md) · [fr-FR](../../fr-FR/standard-library/core.md) · [it-IT](core.md) · [ja-JP](../../ja-JP/standard-library/core.md) · [ko-KR](../../ko-KR/standard-library/core.md) · [pt-BR](../../pt-BR/standard-library/core.md) · [ru-RU](../../ru-RU/standard-library/core.md) · [zh-CN](../../zh-CN/standard-library/core.md) · [zh-TW](../../zh-TW/standard-library/core.md)
