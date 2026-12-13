# 21: Installare un pacchetto di estensione locale

Usare un Runtime desktop con gestione pacchetti abilitata. Lavorare in una cartella vuota per la lezione. Questo esercizio resta offline e non richiede alcun registro.

## 1. Creare i file

Salvare il manifest del pacchetto come `library/veroscript-package.json`, il relativo modulo come `library/scripts/math.vs`, il manifest del progetto come `app/veroscript-project.json` e il punto di ingresso come `app/main.vs`. Mantenere la relazione tra directory mostrata dalla dipendenza `archive`.

### library/veroscript-package.json

```json
{
	"format": "veroscript-package",
	"formatVersion": "0.2.1",
	"name": "demo-math",
	"version": "0.1.1",
	"entries": {
		"modules": {
			"demo/math.vs": "scripts/math.vs"
		}
	}
}
```

### library/scripts/math.vs

```VeroScript
export int answer()
{
	return 42;
}
```

### app/veroscript-project.json

```json
{
	"format": "veroscript-project",
	"formatVersion": "0.1.1",
	"name": "demo-app",
	"version": "0.1.1",
	"dependencies": {
		"demo-math": {
			"version": "0.1.1",
			"archive": "../demo-math-0.1.1.vspkg"
		}
	}
}
```

### app/main.vs

```VeroScript
import "demo/math.vs";
int main()
{
	print(answer());
	return 0;
}
```

## 2. Impacchettare, installare ed eseguire

Eseguire questi comandi dalla cartella della lezione. Lo script finale stampa `42`; `install`/`list`/`verify` stampano prima i propri risultati. Il suffisso dell'archivio identifica una distribuzione di installazione ZIP, non un `.vslib`.

```sh
veroscript pack ./library --output ./demo-math-0.1.1.vspkg
veroscript install --path ./app --offline
veroscript list --path ./app --json
veroscript verify --path ./app
veroscript --backend=vm --path ./app ./app/main.vs
```

## 3. Ispezionare e modificare

`pack` non sovrascrive mai un output esistente. Spostare il vecchio archivio della lezione su un altro nome file prima di impacchettare di nuovo nel percorso originale.

Cambiare `answer()` in `43` e impacchettare di nuovo. Lo snapshot immutabile già installato continua a restituire `42` finché non si esegue nuovamente `install`. `--locked` rileva un archivio modificato anziché accettare silenziosamente nuovi byte. Ripristinare o rigenerare il lock previsto quando si modificano i sorgenti.

## 4. Proseguire

Un'installazione riuscita non importa automaticamente i moduli: `main.vs` importa esplicitamente `demo/math.vs`. Le dipendenze solo di compilazione non appartengono alla distribuzione runtime. Non eliminare i file receipt/lock né modificare il contenuto installato per aggiornare un pacchetto.

[Riferimento](../../../../../VeroScriptPackageManager/Resources/Docs/User/it-IT/index.md)

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/toolchain/21-package-manager.md) · [de-DE](../../de-DE/toolchain/21-package-manager.md) · [es-ES](../../es-ES/toolchain/21-package-manager.md) · [fr-FR](../../fr-FR/toolchain/21-package-manager.md) · [it-IT](21-package-manager.md) · [ja-JP](../../ja-JP/toolchain/21-package-manager.md) · [ko-KR](../../ko-KR/toolchain/21-package-manager.md) · [pt-BR](../../pt-BR/toolchain/21-package-manager.md) · [ru-RU](../../ru-RU/toolchain/21-package-manager.md) · [zh-CN](../../zh-CN/toolchain/21-package-manager.md) · [zh-TW](../../zh-TW/toolchain/21-package-manager.md)
