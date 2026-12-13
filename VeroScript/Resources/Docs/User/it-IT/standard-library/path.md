# Modulo percorsi

File del modulo: `path.vs`

Importarlo con:

```VeroScript
import "path.vs";
```

## Funzioni

| Funzione | Descrizione |
| --- | --- |
| `std::filesystem::basename(string path)` | Restituisce il nome successivo all'ultimo separatore di percorso. |
| `std::filesystem::dirname(string path)` | Restituisce la directory precedente all'ultimo separatore; restituisce `"."` se non è presente alcun separatore. |
| `std::filesystem::join_path(string left, string right)` | Unisce due componenti di percorso con un separatore. |
| `std::filesystem::extension(string path)` | Restituisce l'estensione comprensiva del punto, oppure una stringa vuota se assente. |
| `std::filesystem::change_extension(string path, string new_ext)` | Sostituisce o aggiunge un'estensione. |

Il modulo dei percorsi riconosce sia `/` sia `\` come separatori. `std::filesystem::join_path` gestisce un separatore già presente alla fine del componente sinistro e un componente vuoto su entrambi i lati.
`std::filesystem::dirname` preserva il separatore della radice di un'unità Windows: `std::filesystem::dirname("C:\\foo.txt")` restituisce `C:\`.

`std::filesystem::change_extension` accetta una nuova estensione con o senza punto iniziale; `"json"` e `".json"` producono lo stesso risultato. Un punto iniziale nel nome di un file non viene trattato di per sé come estensione.
`std::filesystem::join_path` è puramente lessicale: un lato vuoto restituisce l'altro lato; un lato destro che inizia con `/` o `\\`, oppure con un prefisso di unità ASCII come `C:`, sostituisce il lato sinistro. Altrimenti inserisce `/` a meno che il lato sinistro non termini già con un separatore o non sia esattamente un prefisso di unità (`C:` + `file` diventa `C:file`). Non normalizza `.` o `..` e non ispeziona il file system.


- [Fondamenti della libreria standard](foundation.md)

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/path.md) · [de-DE](../../de-DE/standard-library/path.md) · [es-ES](../../es-ES/standard-library/path.md) · [fr-FR](../../fr-FR/standard-library/path.md) · [it-IT](path.md) · [ja-JP](../../ja-JP/standard-library/path.md) · [ko-KR](../../ko-KR/standard-library/path.md) · [pt-BR](../../pt-BR/standard-library/path.md) · [ru-RU](../../ru-RU/standard-library/path.md) · [zh-CN](../../zh-CN/standard-library/path.md) · [zh-TW](../../zh-TW/standard-library/path.md)
