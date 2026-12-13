# 02: Verifica, esecuzione e lettura degli argomenti

Non appena uno script accetta input diversi, inserire i dati direttamente nel sorgente diventa scomodo. Questo tutorial legge gli argomenti da riga di comando e usa `--check` per validare il programma prima di eseguirlo.

## Passaggio 1: accettare argomenti

Creare `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	print("argc=" + to_string(len(args)));
	for (int i = 0; i < len(args); i = i + 1)
	{
		print(args[i]);
	}
	return 0;
}
```

`main(string[] args)` riceve gli argomenti che seguono il percorso dello script. Il nome del file dello script non è incluso in `args`, quindi `len(args)` è il numero di valori passati allo script.

## Passaggio 2: passare argomenti

```powershell
veroscript --check argv_echo.vs
veroscript argv_echo.vs red blue
```

L'output è simile a:

```text
argc=2
red
blue
```

Gli argomenti arrivano come stringhe. Le conversioni numeriche come `to_int` accettano valori numerici o booleani; non analizzano stringhe. Se un argomento deve contenere un numero, definirne e validarne il formato testuale prima di calcolare con esso. Vedere [Funzioni di conversione](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/builtins.md#conversions).

## Passaggio 3: creare uno strumento di saluto

Salvare il seguente programma come `greet.vs` nella stessa directory di `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	string name = "world";
	if (len(args) > 0)
	{
		name = args[0];
	}

	print("hello, " + name);
	return 0;
}
```

Verificare il programma, poi eseguirlo senza e con un argomento:

```powershell
veroscript --check greet.vs
veroscript greet.vs
veroscript greet.vs VeroScript
```

La prima esecuzione usa il valore predefinito; la seconda usa invece il primo argomento.

## Passaggio 4: scegliere un backend di esecuzione

L'esecuzione normale usa per impostazione predefinita il backend `mixed`. È possibile selezionare esplicitamente un backend quando si confrontano modalità di esecuzione:

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm argv_echo.vs one two
veroscript --jit-backend="/path/to/Jit" --backend=jit argv_echo.vs one two
```

Usare il comando VM con l'interprete fornito dal Runtime. Prima di provare il comando JIT, sostituire `/path/to/Jit` con un backend compatibile; un errore di caricamento interrompe l'esecuzione prima che lo script parta. In caso di successo, entrambi i comandi passano `one` e `two` ad `argv_echo.vs` come prima. Per valori predefiniti di progetto, selezione automatica e disabilitazione del JIT, vedere il [riferimento backend CLI](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md#cli-backend-policy).

Il debug usa il percorso di debug della VM. Per ora, ricordare il flusso di lavoro: usare `--check` durante lo sviluppo e selezionare un backend solo quando c'è un motivo per confrontare o vincolare l'esecuzione.

## Esercizi

1. Se non viene fornito alcun argomento, stampare `usage: greet.vs <name>` e restituire un codice diverso da zero.
2. Leggere un secondo argomento, verificare che esista e stamparne la lunghezza con `len`.
3. Confrontare la diagnostica prodotta da `--lang en-US` e `--lang zh-CN`.

Successivo: [Valori, condizioni e cicli](../language/03-values-and-control-flow.md).

L'esempio completo è [`examples/argv_echo.vs`](../../../../../VeroScript/Resources/Scripts/examples/argv_echo.vs). Vedere il [riferimento CLI](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md) per le opzioni.

Per confronti prestazionali, usare un'esecuzione normale con input e backend fissi, concedendo un riscaldamento iniziale. Debug, inizializzazione conservata e pulizia limitata usano la VM; le funzioni ordinarie idonee nelle sessioni persistenti possono usare il JIT selezionato. La cache del bytecode riduce il lavoro di compilazione all'avvio. Comportamento e limiti della cache JIT di sessione sono descritti nella [guida all'incorporamento C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md#threads-and-hot-reload).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/getting-started/02-cli-and-arguments.md) · [de-DE](../../de-DE/getting-started/02-cli-and-arguments.md) · [es-ES](../../es-ES/getting-started/02-cli-and-arguments.md) · [fr-FR](../../fr-FR/getting-started/02-cli-and-arguments.md) · [it-IT](02-cli-and-arguments.md) · [ja-JP](../../ja-JP/getting-started/02-cli-and-arguments.md) · [ko-KR](../../ko-KR/getting-started/02-cli-and-arguments.md) · [pt-BR](../../pt-BR/getting-started/02-cli-and-arguments.md) · [ru-RU](../../ru-RU/getting-started/02-cli-and-arguments.md) · [zh-CN](../../zh-CN/getting-started/02-cli-and-arguments.md) · [zh-TW](../../zh-TW/getting-started/02-cli-and-arguments.md)
