# 01: Il tuo primo script

Questo tutorial ha un solo obiettivo: creare uno script, eseguirlo e vedere una riga di output.

## Cosa imparerai

- Cosa contiene un programma VeroScript minimale.
- Come eseguire uno script.
- Come verificare uno script senza eseguirlo.
- Cosa fanno `main` e `print`.

## Passaggio 1: creare un file

Creare `hello.vs` nella directory di lavoro:

```VeroScript
int main()
{
	print("Hello, World!");
	return 0;
}
```

Ci sono due elementi importanti: `main` è il punto di ingresso dello script e `int` restituisce lo stato di uscita del processo. `print` scrive una stringa sullo standard output. `void main` resta supportato, ma i programmi completi usano generalmente `int main` e restituiscono esplicitamente `0` per il successo.

## Passaggio 2: verificare, poi eseguire

Eseguire questi comandi dalla directory che contiene `hello.vs`:

```powershell
veroscript --check hello.vs
veroscript hello.vs
```

L'output dovrebbe essere simile a:

```text
Hello, World!
```

`--check` compila il file e segnala eventuali problemi senza eseguire `main`. Usarlo per primo durante lo sviluppo, poi eseguire lo script quando la verifica ha successo.

## Passaggio 3: rendere utile l'output

Modificare lo script in:

```VeroScript
int main()
{
	string name = "Ada";
	print("Hello, " + name + "!");
	return 0;
}
```

Ora dovrebbe comparire:

```text
Hello, Ada!
```

`string name` dichiara una variabile stringa. L'operatore `+` concatena le due stringhe.

## Se qualcosa va storto

- Se `veroscript` non viene trovato, verificare che la CLI sia installata e presente su `PATH`.
- Se `hello.vs` non viene trovato, verificare la directory corrente del terminale o passare un percorso assoluto.
- Eseguire `veroscript --lang en-US --check hello.vs` per richiedere diagnostica in inglese.

## Esercizi

1. Sostituire il nome con il proprio.
2. Aggiungere `string language = "VeroScript";` e stampare una frase usando entrambe le variabili.
3. Rimuovere un punto e virgola, eseguire `--check`, leggere la diagnostica e correggere il file.

Successivo: [Verifica, esecuzione e lettura degli argomenti](02-cli-and-arguments.md).

L'esempio minimale completo è [`examples/hello.vs`](../../../../../VeroScript/Resources/Scripts/examples/hello.vs). Per la sintassi, vedere [Sintassi di base](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/basic-syntax.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/getting-started/01-first-script.md) · [de-DE](../../de-DE/getting-started/01-first-script.md) · [es-ES](../../es-ES/getting-started/01-first-script.md) · [fr-FR](../../fr-FR/getting-started/01-first-script.md) · [it-IT](01-first-script.md) · [ja-JP](../../ja-JP/getting-started/01-first-script.md) · [ko-KR](../../ko-KR/getting-started/01-first-script.md) · [pt-BR](../../pt-BR/getting-started/01-first-script.md) · [ru-RU](../../ru-RU/getting-started/01-first-script.md) · [zh-CN](../../zh-CN/getting-started/01-first-script.md) · [zh-TW](../../zh-TW/getting-started/01-first-script.md)
