# Sintassi di base

Questa pagina descrive la struttura di base di un file sorgente VeroScript, inclusi istruzioni, blocchi, identificatori e parole chiave.

## File sorgente

I file sorgente VeroScript utilizzano l'estensione `.vs`. Un file sorgente può contenere variabili globali, funzioni, struct, classi, interfacce, enum, namespace e dichiarazioni di modulo.

Uno script applicativo fornisce normalmente un punto di ingresso `main`; un modulo libreria può esportare tipi e funzioni senza definire una funzione di ingresso. `main` può restituire `int` o `void`; `int` è consigliato quando il codice di uscita del processo deve essere esplicito.

```VeroScript
int global_value = 1;

int add(int left, int right)
{
	return left + right;
}

int main()
{
	print(add(global_value, 2));
	return 0;
}
```

## Stile sorgente consigliato

Gli snippet VeroScript nella documentazione usano un carattere di tabulazione per livello di indentazione, le parentesi graffe di apertura su una riga dedicata, un'istruzione ordinaria per riga e un punto e virgola finale dopo le dichiarazioni di `class`, `struct`, `interface` ed `enum`. Il linguaggio accetta alcune forme concise senza il punto e virgola finale, ma il codice documentato dovrebbe preferire la forma completa. I file di esempio standalone seguono lo stile del formattatore descritto nel README degli esempi.

## Istruzioni e punti e virgola

Le istruzioni ordinarie terminano con un punto e virgola:

```VeroScript
int value = 1;
value = value + 1;
print(value);
```

Le dichiarazioni di funzione, le dichiarazioni di tipo e le istruzioni di controllo del flusso usano le parentesi graffe per le istruzioni composte. Gli spazi bianchi e le interruzioni di riga normalmente non cambiano il significato di un'istruzione.

```VeroScript
if (value > 0)
{
	print("positive");
}
```

## Identificatori

Gli identificatori nominano variabili, funzioni, tipi, campi, namespace e membri di modulo. Un identificatore può contenere lettere ASCII, cifre e underscore, ma non può iniziare con una cifra:

```VeroScript
int item_count = 3;
string display_name = "VeroScript";
```

Gli identificatori distinguono tra maiuscole e minuscole (case-sensitive). `item_count`, `ItemCount` e `itemCount` sono nomi diversi.

## Parole chiave

Le parole chiave hanno significati definiti dal linguaggio e non possono essere usate come identificatori ordinari. L'insieme delle parole chiave include:

```text
void bool char short int long float double string wstring
int8 uint8 int16 uint16 int32 uint32 int64 uint64
unsigned auto channel array map multimap set multiset
queue priority_queue stack ordered_map ordered_multimap deque ordered_multiset
fn function
if else while do for switch case default return break continue fallthrough goto
try catch finally throw struct class interface enum
import export using typedef namespace friend
new delete this const constexpr static explicit
public protected private virtual override final
where operator template in
true false null nullptr
```

`null` e `nullptr` sono letterali riservati con identica semantica di handle nullo. `concept`, `requires` e `mutable` sono parole chiave contestuali: assumono un significato definito dal linguaggio rispettivamente nelle dichiarazioni di concept, nei vincoli di template e nelle dichiarazioni di campo, mentre restano utilizzabili come identificatori ordinari altrove. La precedente parola chiave `ref` è stata rimossa nella versione 0.7.1 a favore di `T&` e `&x`.

L'insieme delle parole chiave fa parte della grammatica del linguaggio. Una nuova parola chiave può rendere inutilizzabile un identificatore altrimenti valido, quindi il codice di libreria dovrebbe evitare di usare parole chiave come nomi pubblici.

`do` è ora riservato per `do ... while`; il codice sorgente precedente che usava `do` come identificatore deve rinominarlo.

## Gruppi di dichiarazioni dello stesso tipo e stringhe raw

Le dichiarazioni a livello superiore, di namespace e locali possono introdurre più variabili quando condividono un unico tipo iniziale completo e gli stessi qualificatori `const` / `&` validi in quella posizione di dichiarazione. Gli inizializzatori vengono valutati e i nomi diventano visibili da sinistra a destra:

```VeroScript
const int first = 1, second = first + 1;
for (int index = 0, end = 3; index < end; index++)
{
	print(index);
}
```

Ogni elemento mantiene il proprio inizializzatore e i normali controlli di dichiarazione. I gruppi di dichiarazioni `auto` dello stesso tipo (ad esempio `auto a = 1, b = a + 1;` o `auto x(1), y{2}, z = x + y;`) sono supportati quando ogni elemento deduce lo stesso tipo canonico; i gruppi `auto` eterogenei (come `auto a = 1, b = 2.0;`), gli inizializzatori mancanti, i qualificatori di riferimento misti e la combinazione di structured binding in un gruppo vengono rifiutati. Un suffisso di array per singolo nome non è un modo per dichiarare forme miste; inserisci invece una dimensione di array condivisa nel prefisso di tipo.

Le stringhe UTF-8 raw usano la forma fissa `r"..."`. Preservano le barre rovesciate e le interruzioni di riga senza elaborazione degli escape:

```VeroScript
string path = r"C:\tools\new";
string text = r"first line
second line";
```

Il primo carattere `"` successivo chiude il letterale, quindi il testo raw non può contenere virgolette doppie. Non esistono stringhe wide raw, delimitatori personalizzati o interpolazione di stringhe.

## Forme sintattiche equivalenti preservate

VeroScript preserva intenzionalmente un piccolo insieme di grafie sorgente equivalenti che corrispondono a identica semantica e identici tipi a runtime:

| Forme equivalenti | Note |
| --- | --- |
| `typedef` e `using` | Entrambe dichiarano alias di tipo ordinari, generici ed esportati senza creare un secondo tipo a runtime. |
| `function` e `fn` | Grafie equivalenti per i tipi funzione; intercambiabili tra valori, closure, delegati e overload. |
| `handle<T>` e `shared<T>` | Grafie equivalenti per il box condiviso standard quando associate al tipo wrapper standard. |
| `null` e `nullptr` | Letterali equivalenti per handle nullo. |
| `int main()` e `void main()` | Entrambe sono punti di ingresso validi; `int main()` restituisce implicitamente `0` se l'esecuzione raggiunge la fine senza un `return` esplicito. |
| `template<T>` e `<T>` dopo il nome | Intestazioni di parametri template equivalenti per funzioni, metodi, classi, struct, interfacce e concept. |
| `where` | Preservato per i vincoli di conformità alle interfacce (`where T : IReader`), accanto ai vincoli `requires (...)` finali e `concept`. |

## Confini sintattici intenzionali

VeroScript rifiuta un'istruzione vuota isolata `;`; usa `{}` per un corpo intenzionalmente vuoto. Non supporta espressioni virgola generiche, argomenti con nome come `f(value: 1)`, operatori di layout C++ come `sizeof` e `alignof`, structured binding annidati multilivello, `-> auto`, parameter pack `auto...`, `array<auto>` o parametri `auto` abbreviati su metodi virtuali, `main` o costruttori. Usa tipi espliciti, structured binding a singolo livello e le API del linguaggio/dei contenitori in tali posizioni.

## Limiti di sicurezza del parser

Il parser accetta fino a 256 livelli di annidamento di espressioni, livelli di espressioni unarie e livelli di espressioni `#if` del preprocessore. L'annidamento delle istruzioni è limitato a 32 livelli e una catena di espressioni è limitata a 256 collegamenti. Quando un limite viene superato, la compilazione fallisce con una diagnostica come `expression nested too deeply`, `statement nested too deeply`, `#if expression nested too deeply` o `expression chain is too long`. Questi limiti proteggono il compilatore da input patologici; semplifica o suddividi espressioni profondamente generate e blocchi di flusso di controllo quando necessario.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/basic-syntax.md) · [de-DE](../../de-DE/language-basics/basic-syntax.md) · [es-ES](../../es-ES/language-basics/basic-syntax.md) · [fr-FR](../../fr-FR/language-basics/basic-syntax.md) · [it-IT](basic-syntax.md) · [ja-JP](../../ja-JP/language-basics/basic-syntax.md) · [ko-KR](../../ko-KR/language-basics/basic-syntax.md) · [pt-BR](../../pt-BR/language-basics/basic-syntax.md) · [ru-RU](../../ru-RU/language-basics/basic-syntax.md) · [zh-CN](../../zh-CN/language-basics/basic-syntax.md) · [zh-TW](../../zh-TW/language-basics/basic-syntax.md)
