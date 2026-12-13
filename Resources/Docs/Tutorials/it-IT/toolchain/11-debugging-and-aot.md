# 11: Debug e generazione AOT

Questo tutorial copre due attività legate alla consegna: usare il debugger per ispezionare uno script e scegliere un target AOT per una build autonoma o nativa.

## Passaggio 1: preparare uno script osservabile

```VeroScript
int calculate(int value)
{
	int result = value * 2;
	return result + 1;
}

int main()
{
	int input = 20;
	int output = calculate(input);
	print(output);
	return 0;
}
```

Salvarlo come `debug_demo.vs`, poi verificarlo normalmente:

```powershell
veroscript --check debug_demo.vs
```

## Passaggio 2: avviare una sessione di debug DAP

La modalità standard input/output è adatta a un editor o a un altro client di debug per avviare e gestire la sessione:

```powershell
veroscript --debug debug_demo.vs
```

Per un client che si connette tramite TCP:

```powershell
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 debug_demo.vs
```

Configurare breakpoint, esecuzione passo passo e ispezione delle variabili nel client. Il debug usa il percorso di debug della VM, quindi non usare il comportamento in fase di debug come misura prestazionale per l'esecuzione ordinaria.

Impostare i breakpoint sorgente su codice attivo. In un client DAP, inviarli con `setBreakpoints`. Un breakpoint impostato prima dell'avvio resta in sospeso; dopo il caricamento del programma, il client riceve un evento `breakpoint` con `reason: "changed"` e lo stesso ID breakpoint. Usare sempre lo stato verificato e la riga restituiti. Una riga rimossa da `#if`, esterna al sorgente o priva di posizione eseguibile rimane non verificata.

## Passaggio 3: generare sorgente AOT

Quando uno script non necessita di caricamento dinamico, scegliere il target di sorgente generato corrispondente all'host di distribuzione. C++17 è l'impostazione predefinita:

```powershell
veroscript aot debug_demo.vs -o generated.cpp
```

`generated.cpp` non è un eseguibile collegato. Il progetto host richiede comunque un compilatore C++17 compatibile e il supporto runtime VeroScript. Ispezionare il file generato e compilarlo nel progetto target invece di provare a eseguirlo direttamente.

Per un programma Python autonomo, selezionare Python esplicitamente. Il programma generato richiede CPython 3.11–3.15 e non carica la VM VeroScript:

```powershell
veroscript aot --target=python debug_demo.vs -o generated.py
python generated.py
```

Per un progetto C# generato o una distribuzione NativeAOT, selezionare C# ed emettere un bundle:

```powershell
veroscript aot --target=csharp debug_demo.vs --output-dir generated-csharp --bundle-name Demo
dotnet publish generated-csharp/Demo.csproj -c Release
```

Leggere [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/aot.md) e [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/aot.md) per i sottoinsiemi supportati e le esclusioni intenzionali. La conversione AOT fallisce con una diagnostica quando il target selezionato non può preservare la semantica di un costrutto.

## Scegliere una modalità

- Iterazione rapida, hot reload e debug interattivo: VM o il backend `mixed` predefinito.
- Breakpoint e ispezione delle variabili: `--debug`.
- Integrazione in una build nativa: usare C++ AOT e verificare binding host e concorrenza nel progetto target.
- Sorgente Python autonomo: usare `--target=python` e testare con la versione Python di destinazione.
- Sorgente .NET generato o NativeAOT: usare `--target=csharp` e compilare il bundle generato.

## Esercizi

1. Impostare un breakpoint dentro `calculate` e ispezionare `input` e `result`.
2. Modificare l'input e confrontare l'output normale e quello in debug.
3. Generare sorgente C++ AOT per uno script che usa array e verificare che il progetto target riesca a compilarlo.
4. Generare output Python o C# per lo stesso script e confrontare la diagnostica sui confini supportati di ciascun target.

Vedere [Debug](../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/debugging.md), [C++ AOT](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/aot.md), [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/aot.md) e [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/aot.md). Successivo: [Binding host e integrazione di script](../advanced/12-host-bindings.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/toolchain/11-debugging-and-aot.md) · [de-DE](../../de-DE/toolchain/11-debugging-and-aot.md) · [es-ES](../../es-ES/toolchain/11-debugging-and-aot.md) · [fr-FR](../../fr-FR/toolchain/11-debugging-and-aot.md) · [it-IT](11-debugging-and-aot.md) · [ja-JP](../../ja-JP/toolchain/11-debugging-and-aot.md) · [ko-KR](../../ko-KR/toolchain/11-debugging-and-aot.md) · [pt-BR](../../pt-BR/toolchain/11-debugging-and-aot.md) · [ru-RU](../../ru-RU/toolchain/11-debugging-and-aot.md) · [zh-CN](../../zh-CN/toolchain/11-debugging-and-aot.md) · [zh-TW](../../zh-TW/toolchain/11-debugging-and-aot.md)
