# 12: Binding host e integrazione di script

Un caso d'uso importante di VeroScript è l'incorporamento in un host C++. L'host crea un motore o una sessione e registra funzioni e tipi; lo script invoca la superficie pubblica stabile. Questo tutorial usa prima un catalogo di binding per rendere concreto quel confine, poi descrive l'ordine di integrazione.

## Passaggio 1: ispezionare un catalogo di binding

Un catalogo di binding descrive l'API host in JSON. Copiare [bindings.sample.json](../../../../../VeroScript/Resources/Scripts/examples/bindings.sample.json) da queste risorse di documentazione o dalla distribuzione Resources separata in una directory scrivibile della lezione come `bindings.sample.json`. Gli archivi SDK non includono esempi. Eseguire i seguenti comandi da quella directory:

```powershell
veroscript bindings validate bindings.sample.json
veroscript bindings format bindings.sample.json -o formatted-bindings.json
```

Un catalogo include campi di livello superiore come `version`, `functions`, `genericTypeTemplates`, `types`, `typeAliases` e `annotations`. Descrive un'interfaccia; non sostituisce il codice di registrazione C++ né fornisce di per sé un'implementazione a runtime.

Considerare il catalogo come l'elenco delle interfacce visibile al compilatore: una funzione richiede almeno `name`, `returnType` e `paramTypes`; oggetti host e contenitori richiedono anche i relativi metadati di tipo host, elemento o chiave/valore. I parametri riferimento usano `paramFlags` parallelo a `paramTypes`, e le annotazioni dei parametri usano `paramAnnotations` parallelo. Questi campi devono corrispondere alla firma di registrazione C++.

Ad esempio, la voce di funzione `host_add` del catalogo di esempio usa due parametri `int` e annota il primo parametro:

```json
{
	"name": "host_add",
	"returnType": "int",
	"paramTypes": [
		"int",
		"int"
	],
	"paramFlags": [
		0,
		0
	],
	"paramAnnotations": [
		[
			{
				"name": "HOST_PARAM",
				"arguments": [
					{
						"name": "DisplayName",
						"value": "Left"
					}
				]
			}
		],
		[]
	]
}
```

Non trattare gli array di metadati del catalogo come implementazioni a runtime; descrivono solo l'interfaccia e la superficie per gli strumenti. Vedere il [riferimento ai binding host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/bindings.md) per ogni campo, nomi di tipo supportati, template generici, alias e limiti JSON.

## Passaggio 2: chiamare capacità host da uno script

Dopo che l'host registra una funzione, uno script può chiamarla come una dichiarazione ordinaria. Ad esempio, supponendo che l'host abbia registrato `HostLog`:

```VeroScript
int main()
{
	HostLog("script started");
	return 0;
}
```

Per un tipo con membri statici, lo script usa normalmente il nome del tipo:

```VeroScript
int main()
{
	int value = HostMath::clamp(120, 0, 100);
	print(value);
	return 0;
}
```

Questi nomi dimostrano solo la forma della chiamata; i nomi effettivi devono provenire dalla registrazione host e dal catalogo.

## Passaggio 3: integrare in ordine

Nell'host C++, seguire questa sequenza:

Prima dell'esecuzione, selezionare una VM compatibile tramite `FEngineConfig::VmBackendFactory`/`VmBackendPath` o l'API di selezione di Session. Il solo collegamento dell'SDK C++ non seleziona un interprete. Anche i processori di compilazione script necessitano di una VM. Seguire [VeroScriptBytecodeVm](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/it-IT/index.md) per i target SDK e la configurazione richiesti.

1. Creare un `VeroScriptEngine` o una `VeroScriptSession` di lunga durata.
2. Registrare funzioni native, tipi host, membri e operatori.
3. Aggiungere documentazione e metadati dei parametri per le API che il tooling deve esporre.
4. Esportare o caricare il catalogo di binding ed eseguire `bindings validate`.
5. Chiamare prima `CheckSource`/`CheckFile`, quindi `RunSource`/`RunFile` dopo il successo della verifica.
6. Conservare la diagnostica per gli errori di verifica ed esecuzione invece di restituire solo un booleano.

Editor, giochi e strumenti host con ciclo di vita lungo degli script usano normalmente `VeroScriptSession` per moduli, binding, stato di esecuzione e hot reload. L'esecuzione one-shot può usare i punti di ingresso sorgente e file su `VeroScriptEngine`.

### Esercizio facoltativo per un host che ricarica applicazioni

Partire da un'applicazione caricata e da un SDK Session che fornisca `ValidatePreparedReload`. Sul thread proprietario inattivo, preparare una sostituzione con `PrepareReloadApplication`. Nella callback di validazione, usare `VisitGlobal` per verificare un valore noto e restituire `false` una volta per testare il rifiuto. Attendersi che l'applicazione precedente resti attiva e che `GetReloadStatus()` riporti `RolledBack` se il ripristino riesce. Successivamente, preparare una sostituzione valida e accettarla. Attendersi lo stato `Prepared` finché non si chiama `CommitReload`. Vedere [validazione reload preparato](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md#prepared-reload-validation) per durata dei visitor e gestione degli errori.

## Passaggio 4: mantenere stabile l'interfaccia

Trattare i binding come un'API versionata. Aggiungere una funzione è normalmente un'estensione compatibile; rimuovere membri, cambiare tipi di parametri, cambiare valori enum o cambiare la semantica di proprietà può compromettere gli script. Prima di distribuire una versione dell'host, verificare:

- Il catalogo di binding supera la validazione.
- Gli script superano `--check`.
- La tabella di registrazione corrisponde al catalogo.
- I cicli di vita di oggetti, struct e handle sono documentati.

Se un membro host statico registrato ha un parametro `HostObject` esplicito, è possibile testare anche il confine nullabile con `nullptr`. La callback riceve un handle host-object vuoto, quindi verificarlo prima di dereferenziare il payload. Un ricevitore di istanza nullo resta non valido.

## Esercizi

1. Progettare un nome stabile, una lista di parametri e un tipo di ritorno per una funzione host.
2. Aggiungere una breve documentazione e le descrizioni dei parametri al binding.
3. Modificare una voce del catalogo ed eseguire sia la validazione del catalogo sia la verifica dello script.

Vedere [Integrazione host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md) e [Binding host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/bindings.md) per i confini completi.


Successivo: [Riflessione a runtime](13-reflection.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/advanced/12-host-bindings.md) · [de-DE](../../de-DE/advanced/12-host-bindings.md) · [es-ES](../../es-ES/advanced/12-host-bindings.md) · [fr-FR](../../fr-FR/advanced/12-host-bindings.md) · [it-IT](12-host-bindings.md) · [ja-JP](../../ja-JP/advanced/12-host-bindings.md) · [ko-KR](../../ko-KR/advanced/12-host-bindings.md) · [pt-BR](../../pt-BR/advanced/12-host-bindings.md) · [ru-RU](../../ru-RU/advanced/12-host-bindings.md) · [zh-CN](../../zh-CN/advanced/12-host-bindings.md) · [zh-TW](../../zh-TW/advanced/12-host-bindings.md)
