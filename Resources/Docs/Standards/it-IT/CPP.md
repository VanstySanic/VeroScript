# Standard di codice C++

Ambito: [Sviluppo e contribuzione al progetto VeroScript](README.md).

Questo file è lo standard autorevole corrente per C++. Salvo esplicita indicazione come «raccomandato» o «secondo necessità», tutte le regole di questo documento sono regole obbligatorie di formattazione e struttura.

## 1. Indentazione, ambiti e parentesi graffe

- Usare un Tab per ogni livello logico di indentazione; namespace, tipi, metodi, condizioni, cicli, lambda e ambiti locali devono aumentare l'indentazione di un livello.
- La parentesi graffa di apertura deve stare da sola sulla propria riga, allineata alla dichiarazione o all'istruzione di controllo a cui appartiene:

  ```cpp
  void Process(const FRequest& Request)
  {
  	if (Request.bEnabled)
  	{
  		Execute(Request);
  	}
  }
  ```

- Non è obbligatorio lasciare una riga vuota dopo la parentesi graffa di apertura o prima di quella di chiusura; usare le righe vuote solo per separare blocchi logici distinti.
- La parentesi graffa di chiusura è allineata alla corrispondente parentesi di apertura. `else`, `else if`, `catch` e il `while` finale di `do` devono iniziare su una nuova riga, allineati alla parentesi graffa di chiusura corrispondente; anche la parentesi graffa di apertura della clausola sta da sola su una riga:

  ```cpp
  if (bPrimary)
  {
  	HandlePrimary();
  }
  else
  {
  	HandleFallback();
  }
  ```

- Tutti i rami di controllo con un corpo eseguibile devono usare parentesi graffe e uno scope indipendente, inclusi `if`, `else`, `for`, `while`, `do`, range `for` e ogni `switch case`.
- L'unica eccezione in cui è consentito omettere le parentesi graffe è la **clausola di guardia su riga singola il cui corpo contiene solo un `return` diretto**:

  ```cpp
  if (!bInitialized) return;
  ```

  Questa eccezione vale solo per `return;` o `return <espressione>;` e non può essere combinata con catene `else`, pulizia, logging, assegnazioni, condizioni macro o logica annidata. `break`, `continue`, `throw`, `co_return` e qualsiasi ramo con più istruzioni non rientrano nell'eccezione e devono usare un blocco con parentesi graffe.

## 2. Layout complessivo dei tipi

Disporre il contenuto di un tipo nell'ordine seguente. Non scrivere blocchi vuoti per sezioni prive di contenuto.

1. In cima al tipo, secondo necessità, dichiarazioni `friend`, `using`, `typedef` e altre relazioni o alias;
2. Di seguito le macro richieste dal tipo, ad esempio `DECLARE_XXX`;
3. Le sezioni di accesso compaiono nell'ordine fisso `public`, `protected`, `private`;
4. All'interno di ciascuna sezione di accesso, collocare prima i metodi `override` ereditati;
5. Poi i tipi interni;
6. Quindi i metodi propri del tipo;
7. Infine le variabili membro.

Scheletro raccomandato:

```cpp
class FExample : public IBase, protected ISecondary
{
	friend class FExampleFactory;
	using FBase = IBase;

	DECLARE_EXAMPLE_TYPE(FExample)

public:
	//~ Begin IBase Interface
	virtual void Initialize() override;
	virtual void Shutdown() override;
	//~ End IBase Interface

	enum class EState
	{
		Idle,
		Running,
	};

	struct FOptions
	{
		bool bEnabled = false;
	};

	void Start(const FOptions& Options);

protected:
	//~ Begin ISecondary Interface
	virtual bool CanStart() const override;
	//~ End ISecondary Interface

	void NotifyStarted();

private:
	void ResetState();

	EState State = EState::Idle;
	FOptions Options;
};
```

### 2.1 Sezioni di accesso

- `public`, `protected` e `private` devono comparire in questo ordine.
- All'interno di un tipo, ciascun livello di accesso dovrebbe preferibilmente comparire in una sola sezione contigua. Ripetere uno specificatore di accesso solo se strettamente necessario per vincoli del linguaggio, espansioni di macro o confini semantici netti; anche in tal caso l'ordine generale non deve essere violato.
- Collocare le variabili membro alla fine della sezione corrispondente al loro livello di accesso effettivo; non intercalare dati tra metodi o tipi interni.

### 2.2 Metodi ereditati

- In ogni sezione di accesso, i metodi `override` precedono i nuovi metodi definiti dal tipo.
- Con più classi base, raggruppare da sinistra a destra nell'ordine della lista di ereditarietà del tipo; all'interno della stessa base seguire l'ordine di dichiarazione della sua interfaccia.
- Quando un gruppo di metodi ereditati contiene più di un metodo, la base di appartenenza non è immediata o l'adiacenza ai metodi del tipo può creare confusione, usare i marcatori accoppiati:

  ```cpp
  //~ Begin ISerializable Interface
  virtual bool Serialize(FArchive& Archive) override;
  virtual bool Deserialize(FArchive& Archive) override;
  //~ End ISerializable Interface
  ```

- `Begin` ed `End` devono essere accoppiati con nome esattamente identico, usando il nome diretto della classe base o dell'interfaccia. Con un solo metodo `override` ovvio, omettere il marcatore secondo necessità; non aggiungerlo meccanicamente a ogni singola funzione.

### 2.3 Tipi interni

I tipi interni all'interno della stessa sezione di accesso seguono questo ordine di priorità fisso:

1. `enum`, `enum class`;
2. `struct`;
3. Altre dichiarazioni di tipo, come `union`, alias locali, tipi oggetto funzione;
4. `class`.

- Separare i blocchi di tipi interni con una riga vuota; ordinare i tipi della stessa categoria per dipendenza e nome in modo leggibile.
- Non spostare senza motivo normali `using`/`typedef` che appartengono alla cima del tipo nella sezione dei tipi interni. Collocare un alias nella posizione «altre dichiarazioni di tipo» solo se dipende da tipi interni precedenti.
- Se una dipendenza da definizione completa entra in conflitto con questo ordine, preferire una dichiarazione anticipata per risolvere la dipendenza; se è davvero inevitabile derogare all'ordine, spiegare subito accanto il motivo della dipendenza dal tipo completo.

## 3. Header, dichiarazioni anticipate e file di implementazione

### 3.1 File header e file di implementazione secondo necessità

- L'intestazione di ogni file `.h` C++ proprietario è fissa: due righe SPDX di copyright e licenza, seguite da una riga vuota, quindi `#pragma once`. Dopo `#pragma once` lasciare una riga vuota prima degli `#include` o di altre dichiarazioni.

  ```cpp
  // SPDX-FileCopyrightText: <copyright-holder>
  // SPDX-License-Identifier: MIT

  #pragma once

  #include <cstdint>
  ```

- `.inl` è un frammento di implementazione incluso e non equivale a `.h`. Deve iniziare allo stesso modo con le due righe SPDX seguite da una riga vuota, ma per impostazione predefinita **non** include `#pragma once` e non richiede un `.cpp` associato; usare `#pragma once` come per `.h` solo se è confermato che il file è contenuto in stile header da includere una sola volta per unità di traduzione.
- Un `.h` non richiede obbligatoriamente un `.cpp` omonimo. Organizzare i `.cpp` per responsabilità solo quando implementazione o build richiedono realmente un'unità di compilazione separata; non creare file di implementazione vuoti per simmetria di numero di file o directory.
- Gli header contenenti solo dichiarazioni, definizioni di tipi, costanti, template o definizioni `inline` possono esistere autonomamente. Le definizioni che devono restare visibili nell'header vi rimangono senza essere spostate per frazionamento dei file.
- Quando un `.cpp` è necessario, collocarlo nella posizione di implementazione dello stesso modulo e includere esplicitamente l'header implementato. Senza separazione `Public/`/`Private/` si trova di solito nella stessa directory; con tale separazione, in una sottodirectory semantica appropriata sotto `Private/`, senza dover rispecchiare esattamente il percorso relativo di `Public/`.
- Un `.cpp` con sola responsabilità implementativa può non avere un `.h` omonimo.
- Prima di rimuovere `.cpp` vuoti esistenti, verificarne l'effettivo ruolo di build, registrazione, istanziazione esplicita e piattaforma, aggiornando in sincrono i riferimenti di build.
- I file di terze parti e quelli generati automaticamente conservano la propria organizzazione.

### 3.2 Ordine di dichiarazione e definizione

- I metodi dichiarati in `.h` e implementati in `.cpp` devono essere definiti nel `.cpp` nello stesso ordine di dichiarazione dell'`.h`.
- Anche il raggruppamento deve restare coerente: l'ordine relativo delle implementazioni di interfacce ereditate e dei metodi pubblici/protetti/privati del tipo non deve essere stravolto nel `.cpp`.
- Funzioni helper in namespace anonimo, costanti locali al file e tipi necessari solo all'implementazione nel `.cpp` possono precedere le definizioni dei metodi; ciò non altera l'ordine relativo delle definizioni corrispondenti alle dichiarazioni dell'header.
- Quando si aggiunge una nuova dichiarazione, individuare contestualmente la posizione corrispondente nel `.cpp` anziché accodare tutte le implementazioni in fondo al file.

### 3.3 Dichiarazioni anticipate e più tipi nello stesso header

- Ordinare tutte le dichiarazioni anticipate secondo la priorità: `enum` → `struct` → altre dichiarazioni → `class`.
- Le dichiarazioni anticipate di `enum` devono usare la forma opaca valida in C++: `enum class EName;` oppure `enum EName : std::uint8_t;` con tipo sottostante esplicito. Non dichiarare `enum EName;` non scoped privo di tipo sottostante.
- Uno stesso header può definire più tipi di livello superiore; in assenza di vincoli di dipendenza da tipo completo, seguire lo stesso ordine: `enum` → `struct` → altre dichiarazioni → `class`.
- «Altre dichiarazioni di tipo» include `union`, alias `using`/`typedef` e alias di tipi funzione. I class template seguono `class` e gli struct template seguono `struct`; non raggruppare meccanicamente tutte le dichiarazioni `template` sotto «altre».
- Se la dipendenza da tipo completo impone un ordine diverso, tentare prima una dichiarazione anticipata; se inevitabile, la dipendenza prevale lasciando una breve nota adiacente.

### 3.4 Valori predefiniti delle variabili membro e bitfield booleani

- Quando una variabile membro richiede un valore iniziale e lo stato predefinito può essere espresso chiaramente alla dichiarazione, fornire il valore predefinito nella dichiarazione stessa.
- I valori che dipendono da parametri del costruttore, stato a runtime o inizializzazione di altri membri vanno impostati nella lista di inizializzazione del costruttore; non scrivere valori predefiniti fissi fuorvianti solo per conformità formale.
- Per i membri booleani che rappresentano semplici flag, adatti a memorizzazione compatta e che non richiedono indirizzo, riferimento, operazioni atomiche o layout binario esterno stabile, preferire bitfield a 1 bit, ad esempio `uint8 bEnabled : 1;` (o `std::uint8_t bEnabled : 1;`). La larghezza di bit si scrive `: 1`; `uint8` è il tipo di archiviazione, non la larghezza di bit.
- Lo standard minimo corrente del progetto è C++17. C++17 non supporta inizializzatori predefiniti in classe per i bitfield; se un bitfield necessita di uno stato iniziale diverso da zero o esplicito, inizializzarlo nella lista di inizializzazione del costruttore. Non scrivere `uint8 bEnabled : 1 = true;` finché non si passa a uno standard che supporti tale sintassi.

## 4. `switch` e rami di esecuzione

- Ogni `switch` deve includere `default`.
- `case` e `default` sono allineati al livello del contenuto di `switch`; le parentesi graffe del corpo sotto l'etichetta sono indentate di un livello ulteriore e le istruzioni interne di un altro livello:

```cpp
switch (Kind)
{
case EKind::First:
	{
		HandleFirst();
		break;
	}
case EKind::Second:
	{
		HandleSecond();
		break;
	}
default:
	{
		HandleUnknown();
		break;
	}
}
```

- Se l'unico percorso di esecuzione di un `case` è un `return` o `return <espressione>` diretto che termina il metodo corrente, può applicare l'eccezione di guardia su riga singola della sezione 1; quell'etichetta non deve contenere logging, pulizia, dichiarazioni locali, condizioni o altre istruzioni. In tutti gli altri casi, ogni `case` e `default` deve usare lo scope a parentesi graffe indipendente sopra mostrato.
- Anche quando `default` per progetto non esegue alcuna azione operativa, deve conservare lo scope tra graffe e un `break` esplicito. Aggiungere un breve commento in inglese solo quando il motivo del mancato trattamento non è evidente dal contesto.
- Non fare affidamento sul fallthrough implicito. Quando il fallthrough è intenzionale, usare il marcatore esplicito consentito dal progetto e spiegarne il motivo.
- Salvo l'eccezione rigorosa di guardia `return` diretta della sezione 1, tutti i rami di esecuzione usano parentesi graffe.

## 5. Macro del preprocessore

- `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else`, `#endif` sono indentati allo **stesso livello logico** del codice che racchiudono; le condizioni del preprocessore non introducono un livello di indentazione aggiuntivo.
- Il codice racchiuso da macro deve mantenere livello e leggibilità originali anche rimuovendo le macro:

  ```cpp
  void Initialize()
  {
  	#if WITH_DIAGNOSTICS
  	RegisterDiagnostics();
  	#endif

  	StartRuntime();
  }
  ```

- Le macro condizionali devono racchiudere il più possibile blocchi semantici completi, senza frammentare una singola dichiarazione o espressione in pezzi illeggibili.
- Le macro accoppiate mantengono la stessa indentazione; `#endif` può recare un breve commento condizionale secondo necessità per facilitare l'identificazione di blocchi lunghi.
- Le dichiarazioni generate da macro rispettano comunque l'ordine di layout dei tipi di questo documento.

## 6. Commenti e regioni

- Usare `//` per spiegazioni su riga singola, subito sopra la dichiarazione o il blocco descritto; i brevi commenti a fine riga sono ammessi solo se non ostacolano la lettura.
- Usare commenti di documentazione `/** ... */` per semantica API multiriga, proprietà, threading, condizioni di errore o invarianti complessi.
- Non ripetere nei commenti ciò che il nome esprime già con evidenza, ad esempio `// Gets the name` seguito da `GetName()`.
- Per le variabili membro che richiedono spiegazione, documentare prioritariamente unità di misura, proprietà, durata, vincoli di thread, condizioni di invalidazione della cache o relazioni con altri campi.
- `//~ Begin <Name> Interface` / `//~ End <Name> Interface` si usano solo per i blocchi di interfacce ereditate; non abusarne come intestazioni per normali sezioni di metodi.
- Altri blocchi estesi possono usare brevi commenti esplicativi, ma è preferibile lasciare che la struttura si autodescriva tramite il layout fisso di questo standard.

## 7. Altre regole raccomandate

- Attualmente non è prescritto un ordine o raggruppamento fisso degli `#include` nei file `.cpp` o `.h`; attenersi alla leggibilità del file corrente e ai vincoli di build. Il layout delle dichiarazioni anticipate continua a seguire la sezione 3.3.
- Usare `nullptr` per i puntatori nulli e cast espliciti per conversioni di tipo potenzialmente con perdita di informazione.
- Proprietà delle risorse, oggetti potenzialmente nulli e callback cross-thread devono essere espressi chiaramente nei commenti di tipo o metodo.
- Funzioni vuote, implementazioni predefinite e parametri intenzionalmente ignorati vanno espressi nel modo più breve e leggibile; non introdurre variabili locali inutili o scope vuoti per mera formalità.

## 8. Argomenti da completare a cura del manutentore

I seguenti temi non hanno ancora regole vincolanti e verranno integrati in seguito su decisione del manutentore: dettagli di denominazione, template/concept, strategia delle eccezioni, strategia degli smart pointer, framework di test, strumento di formattazione e lunghezza di riga. L'ordine degli `#include` è attualmente lasciato esplicitamente non prescritto.
