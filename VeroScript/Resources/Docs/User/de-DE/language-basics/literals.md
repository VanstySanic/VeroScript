# Literale

Ein Literal ist ein direkt im Quellcode geschriebener Wert. VeroScript unterstützt Ganzzahl-, Gleitkomma-, Zeichen-, Zeichenketten-, Raw-String-, breite Zeichenketten-, Wahrheitswert- und Null-Literale (`null` / `nullptr`).

## Ganzzahlliterale

Eine Ganzzahl ohne Präfix ist dezimal. `0x`/`0X` wählt hexadezimal und `0b`/`0B` wählt binär:

```VeroScript
int decimal = 42;
int hexadecimal = 0x2A;
int binary = 0b101010;
```

Suffixe können Wertebereich oder Vorzeichenbehaftetheit explizit machen:

```VeroScript
unsigned int unsigned_value = 100u;
long long_value = 100L;
int64 wide_value = 9223372036854775807i64;
uint64 unsigned_wide_value = 18446744073709551615u64;
```

Die unterstützten Ganzzahl-Suffixe umfassen groß-/kleinschreibungsunabhängige Formen von `u`, `l`, `ul`, `lu`, `i64` und `u64`. `l`/`L` wählt das 64-Bit-`long` der Sprache; `i64`/`u64` wählen direkt ein vorzeichenbehaftetes bzw. vorzeichenloses 64-Bit-Literal. Literale ohne Suffix und mit `u` verwenden den 32-Bit-Pfad. Das Literal muss durch seinen Zieltyp darstellbar sein.

Ein Unterstrich darf zwei für die aktuelle Basis gültige Ziffern trennen, einschließlich Ziffern im Nachkommateil und im Exponenten eines Gleitkommaliterals: `1_000`, `0xFF_FF`, `0b1010_0101` und `1_2.5_0e1` sind gültig. Ein Unterstrich darf nicht an ein Basispräfix, einen Dezimalpunkt, ein Exponentenkennzeichen oder -vorzeichen, ein Suffix oder einen weiteren Unterstrich angrenzen. Eine führende Null wählt kein Oktalsystem; `010` ist dezimal zehn.

## Gleitkommaliterale

Eine Zahl mit Dezimalpunkt oder Exponent wird als Gleitkommaliteral eingelesen:

```VeroScript
double pi_approximation = 3.14159;
double scientific = 1.25e2;
double half = .5;
float small = .5f;
double fifty = .5e2;
```

Der ganzzahlige Teil darf weggelassen werden, wenn unmittelbar auf einen Dezimalpunkt eine Dezimalziffer folgt. `.5`, `.5f` und `.5e2` sind daher gültige Gleitkommaliterale und bedeuten `0.5` als `double`, `0.5` als `float` und `50.0` als `double`. Ein alleinstehender `.` bleibt das Satzzeichen für den Member-Zugriff, und Ganzzahl-Suffixe wie `i64` gelten für diese Form nicht.

Der Exponent verwendet `e` oder `E` und kann `+` oder `-` enthalten. Ein `f`- oder `F`-Suffix kennzeichnet ein `float`-Literal; ein Literal ohne Suffix ist ein `double`.

Dezimale Gleitkommaliterale verwenden `.` unabhängig von der Host-Locale. Ein `f`/`F`-Literal rundet direkt auf binary32; ein Literal ohne Suffix rundet auf binary64. Überlauf und Werte außerhalb des akzeptierten binary64-Bereichs sind Kompilierfehler. Ein Wert, der als `double` darstellbar, aber für `float` zu klein ist, kann auf null gerundet werden, zum Beispiel `1e-100f`; diese Literalregel bedeutet nicht, dass Laufzeit-APIs zum Text-Parsing einen Unterlauf auf null akzeptieren.

## Zeichenliterale

Ein Zeichenliteral hat den statischen Typ `char`, den vorzeichenbehafteten 8-Bit-Ganzzahltyp der Sprache:

```VeroScript
char letter = 'A';
char newline = '\n';
char byte_ff = '\xFF';
```

Ein direktes Zeichen muss ein einzelnes ASCII-Byte sein. `\xNN` schreibt genau ein 8-Bit-Muster, sodass `\x80` bis `\xFF` negative `char`-Werte haben. Leere, mehrzeichige, nicht-ASCII-, Unicode-escapete sowie breite Formen wie `L'A'` werden abgelehnt.

## Zeichenketten und breite Zeichenketten

Gewöhnliche Zeichenketten verwenden doppelte Anführungszeichen. Eine breite Zeichenkette stellt `L` vor das öffnende Anführungszeichen:

```VeroScript
string text = "VeroScript";
wstring wide_text = L"text";
```

Zeichenkettenliterale unterstützen Escape-Sequenzen, darunter Zeilenumbrüche und Anführungszeichen:

```VeroScript
string message = "first line\nsecond line";
string quoted = "say \"hello\"";
```

| Escape-Sequenz | `string` | `wstring` | `char` |
| --- | --- | --- | --- |
| `\\`, `\"`, `\'` | maskierter Backslash oder Anführungszeichen | maskierter Backslash oder Anführungszeichen | maskierter Backslash oder Anführungszeichen |
| `\0`, `\a`, `\b`, `\f`, `\n`, `\r`, `\t`, `\v` | ein Byte | eine UTF-16-Codeeinheit | ein Byte |
| `\xNN` | genau ein rohes Byte | `U+00NN` | genau ein 8-Bit-Muster |
| `\uNNNN`, `\UNNNNNNNN` | Unicode-Skalarwert als UTF-8 kodiert | Unicode-Skalarwert als UTF-16 kodiert | nicht unterstützt |

Unbekannte oder unvollständige Escape-Sequenzen sind Kompilierfehler. Unicode-Escapes lehnen Surrogatwerte und Werte oberhalb von `U+10FFFF` ab. Ein `string` ist eine längenbewusste Bytefolge: Quellcode und Text-APIs verwenden UTF-8, aber `\0` und `\xNN` können eingebettete NUL-Bytes oder beliebige Bytes erzeugen, sodass ein `string` zur Laufzeit nicht garantiert gültiges UTF-8 ist. Ein `wstring` ist eine längenbewusste Folge von UTF-16-Codeeinheiten. Explizite UTF-8/UTF-16-Konvertierungen melden ungültige Eingaben, statt sie stillschweigend zu ersetzen.

Gewöhnliche Zeichenketten- (`"..."`) und breite Zeichenkettenliterale (`L"..."`) dürfen sich nicht über mehrere Quellcodezeilen erstrecken. Rohe UTF-8-Zeichenketten (`r"..."`) bewahren Backslashes und Zeilenumbrüche ohne Escape-Verarbeitung und dürfen mehrere Quellcodezeilen umfassen (sie schließen beim ersten folgenden `"` ohne benutzerdefinierte Begrenzer und ohne breite Rohform); siehe [Grundlegende Syntax](basic-syntax.md). `string` und `wstring` sind unterschiedliche Typen und können nicht direkt gemischt werden; verwenden Sie bei Bedarf eine explizite Konvertierung.

Array-, Map-, Set- und explizit typisierte Initialisierer in geschweiften Klammern dürfen ein nachgestelltes Komma enthalten, zum Beispiel `{1, 2,}` oder `{'A': 1,}`. Leere Initialisierer bleiben `{}`. Ein führendes Komma, ein doppeltes Komma oder ein nachgestelltes Komma in Funktionsargumenten wird nicht akzeptiert.

## Wahrheitswerte und Null

Die Wahrheitswert-Literale sind `true` und `false`:

```VeroScript
bool enabled = true;
bool finished = false;
```

Sowohl `null` als auch `nullptr` sind reservierte Schlüsselwörter, die dasselbe Null-Objekt-Handle bzw. denselben Null-Laufzeitwert darstellen. Älterer Quellcode, der `null` als Bezeichner verwendet hat, muss umbenannt werden. Sie werden häufig mit Klassenobjekten und nullbaren Laufzeitwerten verwendet:

```VeroScript
class Node
{
public:
	int value;
};

int main()
{
	Node node = nullptr;
	if (node == nullptr)
	{
		print("empty");
	}
}
```

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/literals.md) · [de-DE](literals.md) · [es-ES](../../es-ES/language-basics/literals.md) · [fr-FR](../../fr-FR/language-basics/literals.md) · [it-IT](../../it-IT/language-basics/literals.md) · [ja-JP](../../ja-JP/language-basics/literals.md) · [ko-KR](../../ko-KR/language-basics/literals.md) · [pt-BR](../../pt-BR/language-basics/literals.md) · [ru-RU](../../ru-RU/language-basics/literals.md) · [zh-CN](../../zh-CN/language-basics/literals.md) · [zh-TW](../../zh-TW/language-basics/literals.md)
