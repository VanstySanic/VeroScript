# 15: Configurare le opzioni di progetto e la localizzazione diagnostica

Usare le opzioni CLI per selezionare percorsi di importazione, definizioni e argomenti dello script. Queste impostazioni della toolchain non modificano la semantica del linguaggio VeroScript.

## Preparare i file della lezione

Usare un Runtime corrispondente con la VM e le risorse di localizzazione fornite. Creare una directory scrivibile per la lezione contenente `main.vs` e le sottodirectory `src`/`shared`. Salvare i tre file seguenti ed eseguire tutti i comandi da quella directory. I percorsi di importazione e le definizioni valgono per singola invocazione e vanno ripetuti in ogni comando che verifica o esegue `main.vs`.

### main.vs

```VeroScript
import "score.vs";

int main(string[] args)
{
#ifdef FEATURE_SCORE
	print("score={}, argc={}", scoreValue(), len(args));
#else
	print("feature disabled");
#endif
	return 0;
}
```

### src/score.vs

```VeroScript
import "settings.vs";

export int scoreValue()
{
	return baseValue() + 2;
}
```

### shared/settings.vs

```VeroScript
export int baseValue()
{
	return 40;
}
```

Con `FEATURE_SCORE=1`, l'esecuzione con gli argomenti `demo 42` stampa `score=42, argc=2` e restituisce zero. Rimuovere la definizione seleziona il ramo `feature disabled`. Una verifica riuscita restituisce zero senza invocare `main`.

## Passaggio 1: configurare le opzioni di compilazione

Passare i percorsi di importazione con `-I` e le definizioni con `-D`; ripetere queste opzioni per più valori. La CLI legge direttamente le proprie opzioni.

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

## Passaggio 2: scegliere un backend di esecuzione

Per questa lezione, usare la VM fornita dal Runtime così non serve alcun pacchetto JIT facoltativo. Il comando seguente passa `demo` e `42` a `main.vs` e preserva il normale output e stato di uscita dello script. Altri criteri e la selezione dell'ambiente moduli sono descritti nel [riferimento backend CLI](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md#cli-backend-policy).

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

## Passaggio 3: verificare prima di eseguire

Verificare il punto di ingresso prima dell'esecuzione:

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

`main(string[] args)` riceve gli argomenti che seguono il percorso dello script; il percorso stesso non è in `args`. Il codice di uscita del processo CLI proviene dal risultato finale di `int main`, `void main` o `exit(n)`.

## Passaggio 4: scegliere una lingua diagnostica

Usare `--lang` per selezionare una lingua per una singola invocazione CLI:

```powershell
veroscript --lang zh-CN --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript --lang en-US --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

È anche possibile impostare `VERO_LANG` per la sessione PowerShell corrente:

L'esempio con variabile d'ambiente ripristina il valore precedente di `VERO_LANG` dopo la verifica.

```powershell
$tutorialPreviousLanguage = $env:VERO_LANG
try
{
	$env:VERO_LANG = "zh-CN"
	veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
	$env:VERO_LANG = $tutorialPreviousLanguage
}
```

I tag di lingua vengono rilevati dalle directory catalogo distribuite. Le traduzioni mancanti ripiegano sull'inglese; un valore `--lang` esplicito non supportato è un errore di argomento.
La diagnostica sulle dichiarazioni del parser, incluse dichiarazioni `static class` e `static struct` non valide, usa gli stessi ID stabili e cataloghi in CLI e LSP. Usare l'ID diagnostico per la logica degli strumenti; trattare il messaggio tradotto come testo di visualizzazione.

## Passaggio 5: fornire una directory di localizzazione di progetto

Copiare l'intero albero `localization/` della distribuzione nel progetto e mantenere completa la baseline `en-US`. Il layout seguente mostra il catalogo language; mantenere anche gli altri file catalogo copiati.

```text
localization/
  en-US/
    language.json
    ...
  zh-CN/
    language.json
    ...
```

Selezionare esplicitamente l'albero del progetto con `VERO_LOCALIZATION_DIR`: i cataloghi accanto all'eseguibile hanno precedenza rispetto al rilevamento automatico nella directory di lavoro. L'esempio ripristina l'impostazione precedente dopo il comando.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang zh-CN --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

`en-US` definisce la baseline completa. Altre directory BCP 47 canoniche qualificate possono contenere solo file e ID messaggio presenti nell'albero inglese. File o chiavi tradotte mancanti ripiegano sull'inglese. I file devono essere oggetti JSON piatti UTF-8 con valori stringa, senza chiavi duplicate e senza contenuto finale aggiuntivo. Per aggiungere una lingua, aggiungere la relativa directory canonica e i file JSON a questo albero selezionato.

## Esercizi

1. Rimuovere `-D FEATURE_SCORE=1` da un'esecuzione e osservare `feature disabled`; ripristinarlo e confermare `score=42, argc=2` con `demo 42`.
2. Passare tre argomenti al punto di ingresso e stamparli da `main(string[] args)`.
3. Con l'albero di progetto selezionato, rimuovere `diag.expected_expression` da `zh-CN/language.json`, eseguire il comando seguente e confermare che “expected expression” compaia in inglese.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang zh-CN -e 'int main() { return +; }'
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

[Riferimento CLI](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md) · [Localizzazione](../../../../../VeroScript/Resources/Docs/User/it-IT/localization.md)

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/toolchain/15-workspace-and-localization.md) · [de-DE](../../de-DE/toolchain/15-workspace-and-localization.md) · [es-ES](../../es-ES/toolchain/15-workspace-and-localization.md) · [fr-FR](../../fr-FR/toolchain/15-workspace-and-localization.md) · [it-IT](15-workspace-and-localization.md) · [ja-JP](../../ja-JP/toolchain/15-workspace-and-localization.md) · [ko-KR](../../ko-KR/toolchain/15-workspace-and-localization.md) · [pt-BR](../../pt-BR/toolchain/15-workspace-and-localization.md) · [ru-RU](../../ru-RU/toolchain/15-workspace-and-localization.md) · [zh-CN](../../zh-CN/toolchain/15-workspace-and-localization.md) · [zh-TW](../../zh-TW/toolchain/15-workspace-and-localization.md)
