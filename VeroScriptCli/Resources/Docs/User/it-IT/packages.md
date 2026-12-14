# Pacchetti e distribuzione

VeroScript utilizza formati di pacchetto separati per applicazioni eseguibili e librerie importate da altri script:

| Formato | Scopo |
| --- | --- |
| `.vsapp` | Pacchetto applicativo eseguibile. |
| `.vslib` | Pacchetto di libreria binaria importato da altri script. |
| `.vsbc` | File di cache del bytecode, non un pacchetto di distribuzione. |
| `.vspkg` / `.zip` | Distribuzione ZIP di installazione con un file radice `veroscript-package.json`; entrambi i suffissi non distinguono tra maiuscole e minuscole. |

## Compilare un pacchetto applicativo

Usare `--emit-package` per selezionare il file di output:

```powershell
veroscript --emit-package DemoApp.vsapp main.vs
```

Un pacchetto applicativo contiene normalmente il modulo di ingresso e le sue dipendenze tra moduli. Eseguirlo con:

```powershell
veroscript DemoApp.vsapp
```

## Compilare un pacchetto di libreria

Un sorgente di libreria dovrebbe esportare esplicitamente la propria API pubblica e normalmente non fornisce un punto di ingresso applicativo:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
```

Gli altri script importano la libreria con la normale sintassi `import`:

```VeroScript
import "DemoLibrary.vslib";
```

Le dichiarazioni prive di `export` rimangono private al modulo e non fanno parte dell'API del pacchetto.

## Opzioni dei pacchetti

| Opzione | Scopo |
| --- | --- |
| `--package-file <file>` | Aggiunge un modulo sorgente al pacchetto; ripetibile. |
| `--package-version <N>` | Imposta la versione del pacchetto. |
| `--strip-package-debug` | Rimuove le informazioni sui file sorgente e sulla tabella delle righe di debug. |
| `package inspect <package>` | Ispeziona un pacchetto `.vsapp` o `.vslib`. |

```powershell
veroscript package inspect DemoLibrary.vslib
```

## Pacchetti sorgente e binari

Importare direttamente i moduli sorgente `.vs` durante lo sviluppo e compilare le librerie in `.vslib` per la distribuzione. Entrambe le forme usano le stesse regole di visibilità dei moduli, ma un pacchetto binario deve rimanere compatibile con il runtime e i binding che lo utilizzano.

## Installazione dei pacchetti di estensione

Il gestore di pacchetti opzionale installa per impostazione predefinita nella directory corrente del progetto. `--path` seleziona un altro progetto; `--root` seleziona il Runtime/Core SDK verificato di questa CLI, e `--root --path` seleziona un'altra radice di componente verificata. I percorsi relativi usano la directory di avvio del comando. I pacchetti del Runtime usano `Packages`; i pacchetti di progetto/SDK usano `.veroscript/packages`. Le modalità run/check/eval/REPL individuano prima un progetto, poi usano solo il componente in esecuzione. Non esiste alcun ambito di installazione utente né unione implicita degli ambienti. AOT utilizza gli stessi selettori entro le proprie capacità supportate.

Le distribuzioni di estensioni usano dati ZIP standard con estensione `.vspkg` o `.zip` (senza distinzione tra maiuscole e minuscole). `pack` usa per impostazione predefinita `<name>-<version>.vspkg`; è supportato l'output esplicito `.zip`. `install` e `publish` convalidano gli stessi contenuti dell'archivio e il file radice `veroscript-package.json`. Rinominare un archivio corrotto o non valido non lo rende installabile. Gli URL di download non richiedono un suffisso d'archivio; gli hash e il riutilizzo della cache offline rimangono basati sui byte effettivi.

```sh
veroscript pack ./library
veroscript pack ./library --output ./library.zip
veroscript pack ./library --output ./library-0.1.1.vspkg
veroscript publish ./library-0.1.1.vspkg
veroscript install ./library.vspkg
veroscript install ./library.zip --path "./My App"
veroscript install ./library.vspkg --root
veroscript install ./library.vspkg --root --path "D:/VeroScript/SDK/Core/0.8.1"
veroscript --path "./My App" "./My App/main.vs"
```

[Installare e gestire i pacchetti di estensione](../../../../../VeroScriptPackageManager/Resources/Docs/User/it-IT/index.md)

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
