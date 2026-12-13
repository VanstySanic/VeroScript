# 24: Usare raccolte, navigazione e finestre di dialogo

Aprire l'esempio GUI fornito, selezionare elementi, ordinare una tabella virtuale e restituire il risultato di una finestra di dialogo modale. L'esempio contiene 10.000 elementi di elenco e righe di tabella realizzando solo le righe nella viewport.

## 1. Preparare

Usare un Runtime desktop corrispondente mantenendo la directory `Vm/` inclusa. Nel progetto della lezione, installare e abilitare `vs-gui` e i pacchetti che forniscono i provider selezionati. Questa lezione usa `sdl3` per piattaforma e grafica, `rmlui` per GUI, `stb` per immagini e `font-backend` per font e layout del testo. Mantenere le risorse dei provider con il progetto.

Copiare tutti e tre i file collegati nella stessa directory scrivibile del progetto: [main.vs](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/main.vs), [page.vswml](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswml) e [page.vswcss](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswcss). Mantenere i loro nomi e il layout relativo. Aprire un terminale in quella directory.

## 2. Verificare

I comandi seguenti impostano il timeout del processore di compilazione a 20 secondi; i limiti di istruzioni e gli altri criteri dell'host continuano ad applicarsi. Regolare tali budget in base al progetto e all'host. Una verifica riuscita restituisce zero senza aprire una finestra né eseguire `main`.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-check main.vs
```

## 3. Eseguire e interagire

Visualizzare in anteprima il punto di ingresso script con le stesse opzioni. Invoca `Application.Run()`; chiudere la finestra per uscire. `--frames` è accettato solo per punti di ingresso di anteprima ML; usarlo con questo punto di ingresso `.vs` restituisce un errore d'uso.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-preview main.vs
```

In `ListView` e `TreeView`, selezionare una riga e navigare con le frecce. Cambiare la selezione di `ComboBox` e le pagine di `TabView`. Fare clic sull'intestazione di una tabella per ordinarne il testo; l'ordinamento è ordinale UTF-8, quindi il testo dall'aspetto numerico non viene ordinato numericamente. Aprire il menu File e la relativa finestra di dialogo, quindi scegliere accetta/annulla o premere Esc; il testo di stato mostra il risultato. Mentre la finestra di dialogo è aperta, i controlli in background non ricevono il normale input di puntatore/tastiera.

## 4. Osservare la virtualizzazione

Scorrere le due viste da 10.000 righe. Le righe logiche restano nella sorgente dati mentre i widget vengono riciclati. La selezione appartiene alla chiave, non all'istanza del widget riciclato. L'esempio usa un'altezza riga fissa di 28 unità; il contenuto personalizzato deve adattarvisi. Righe ad altezza variabile e alberi virtualizzati esulano da questa funzionalità.

## 5. Esercizio

Modificare le etichette o le stringhe di stato e ripetere la verifica. Aumentare il numero di righe sorgente mantenendo `count × rowHeight ≤ 16,777,216`; osservare nuovamente lo scorrimento. Per factory di righe personalizzate, reimpostare completamente lo stato riciclato e usare chiavi univoche stabili non vuote. Vedere [Raccolte, navigazione e finestre di dialogo](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/it-IT/Reference/Framework.md) per `SetVirtualSource`, overscan, proprietà e API di selezione.

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/toolchain/24-gui-collections.md) · [de-DE](../../de-DE/toolchain/24-gui-collections.md) · [es-ES](../../es-ES/toolchain/24-gui-collections.md) · [fr-FR](../../fr-FR/toolchain/24-gui-collections.md) · [it-IT](24-gui-collections.md) · [ja-JP](../../ja-JP/toolchain/24-gui-collections.md) · [ko-KR](../../ko-KR/toolchain/24-gui-collections.md) · [pt-BR](../../pt-BR/toolchain/24-gui-collections.md) · [ru-RU](../../ru-RU/toolchain/24-gui-collections.md) · [zh-CN](../../zh-CN/toolchain/24-gui-collections.md) · [zh-TW](../../zh-TW/toolchain/24-gui-collections.md)
