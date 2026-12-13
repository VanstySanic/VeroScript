# Python — SDK mobile

Materializza le sottodirectory degli header: i collegamenti simbolici a directory e le directory junction/reparse di Windows sotto `includeDirectory` vengono rifiutati. `includeDirectory` stessa può risolversi in una directory interna all'SDK. I file `.h` collegati sono consentiti quando le loro destinazioni rimangono all'interno dell'SDK; il loro contenuto è incluso nell'impronta digitale dell'SDK.

Questa pagina è rivolta ai manutentori che compilano e pubblicano i pacchetti mobile Python con `Extensions/Language/Python/Resources/Tools/Mobile`. Fornisci esplicitamente l'SDK CPython di destinazione; un interprete host o un binario desktop/macOS non sostituisce gli asset di destinazione. Compila in una nuova directory, valida l'inventario completo e raccogli prove di accettazione sulla piattaforma di destinazione prima di una pubblicazione stabile.

Python: usa un CPython host corrispondente alla versione maggiore/minore di destinazione, CMake 3.25+, Android NDK/Ninja oppure macOS/Xcode completo. Destinazione CPython 3.13/3.14/3.15 release con GIL; un pacchetto per versione minore, versione completa identica in tutte le slice. Rifiuta build di debug o free-threaded. I percorsi del descrittore SDK sono relativi alla sua directory e non possono uscirne. Campi: `schemaVersion`, `platform`, `architecture`, `variant`, `minimumVersion`, `includeDirectory`, `library`, `sysconfigData`. L'ispettore legge gli header di destinazione e il letterale `build_time_vars` tramite AST; non esegue mai l'interprete di destinazione. Valida piattaforma, architettura, sistema operativo minimo, ABI Python e install name del framework iOS. Android richiede arm64-v8a/x86_64 (API 26); iOS richiede dispositivo arm64 e simulatore arm64/x86_64 (15.0).

I pacchetti Python possiedono l'estensione più facade/risorse; l'applicazione possiede CPython e le sue dipendenze. Android richiede percorsi JNI estratti; iOS usa framework dinamici firmati di estensione Python e file `.fwork`/`.origin` preservati. Ciò è distinto dall'XCFramework statico dell'ABI C e dal JIT nativo vietato. Ogni slice ha un nuovo build nonce e una nuova identità nativa. `python-mobile.json` registra hash esatti dei file, versioni, piattaforma/ABI, impronta digitale dell'SDK e stato dispositivo in sospeso.

Esegui gli audit di inventario/formato nativo prima della pubblicazione. `device_smoke.py` rifiuta l'esecuzione desktop e invalida le prove obsolete prima di ogni nuovo tentativo; le prove devono corrispondere a ID build, versioni esatte di Python/prodotto, ABI, architettura e variante dispositivo/simulatore. Ogni slice richiede prove; Android arm64 richiede esecuzioni su pagine sia da 4 KB sia da 16 KB. Lo smoke test sulla VM governata verifica importazioni, callback, diagnostica, valori trattenuti ed eliminazione. Valida separatamente le applicazioni finali firmate, l'allineamento delle dipendenze, l'allineamento ZIP dell'APK, runpath/risorse/firma dei framework iOS, annullamento e test applicativi. I soli test sull'host e le dichiarazioni sorgente non completano questi gate.

## Riferimento di produzione

Il percorso di compilazione e distribuzione mobile è implementato in
[`Resources/Tools/Mobile/`](https://github.com/VanstySanic/VeroScript/tree/main/Extensions/Language/Python/Resources/Tools/Mobile). Questo flusso di lavoro richiede cross-compilazione e accettazione sul target per gli esatti artefatti pubblicati. Un audit riuscito dell'inventario SDK o del formato nativo non dimostra la prontezza dell'applicazione o del dispositivo; registra separatamente le prove reali di compilazione ed esecuzione per ciascuna piattaforma.

## Contratto di compilazione supportato

| Destinazione | CPython | Slice | OS minimo | Payload nativo |
|---|---|---|---|---|
| Android | 3.13, 3.14 o 3.15, build release con GIL | arm64-v8a, x86_64 | API 26 | libveroscript_python.so, libc++_shared.so |
| iOS | 3.13, 3.14 o 3.15, build release con GIL | dispositivo arm64, simulatore arm64 e x86_64 | iOS 15.0 | VeroScriptPython.xcframework |

Produci un pacchetto separato per ciascuna versione minore di CPython. Tutte le
slice all'interno di un pacchetto devono utilizzare la stessa versione completa
di CPython. Le build Python di debug e free-threaded vengono rifiutate. Questo è
un payload di embedding per applicazioni, distinto dalla matrice wheel desktop
CPython 3.11–3.15; `pip install` di un wheel desktop non distribuisce questo
payload.

Core, supporto sessioni C++ e Interop sono collegati staticamente
nell'estensione. L'esecuzione VM e Mixed è disponibile senza un modulo JIT
nativo. Il pacchetto mobile installa la facade runtime `veroscript`, le
informazioni di tipizzazione, la libreria standard e la localizzazione. Gli
strumenti a riga di comando Frontend, BindGen, Transpiler e AOT rimangono
strumenti host e non vengono installati nel runtime mobile.

## 1. Ottenere i prerequisiti di compilazione

- Un normale **CPython host** della stessa versione maggiore/minore del target.
  Questo interprete esegue gli script di ispezione dell'SDK e di compilazione.
  Non viene copiato nell'applicazione. L'interprete target non viene mai eseguito
  durante la configurazione.
- CMake 3.25 o successivo e la toolchain della piattaforma.
- Android: NDK e Ninja, più un SDK CPython per **ciascuna** ABI Android. Usa un
  NDK il cui `libc++_shared.so` supporti pagine da 16 KB (NDK r28 o successivo
  lo fornisce per impostazione predefinita). Anche la libpython dell'SDK e
  l'estensione risultante devono superare i controlli LOAD/RELRO a 16 KB. Le
  istruzioni di compilazione dai sorgenti di CPython utilizzano Linux/macOS; un
  SDK target già compilato può essere consumato su Windows.
- iOS: macOS, Xcode completo, SDK iOS/simulatore installati e un SDK di
  cross-compilazione CPython per ogni slice. Un framework simulatore universale
  deve essere suddiviso in binari thin arm64 e x86_64 per gli input del
  descrittore, ad esempio con `xcrun lipo -thin`. Preserva il suo install name
  `@rpath/Python.framework/Python`.

Compila o ottieni CPython seguendo le istruzioni upstream:

- [Istruzioni di compilazione CPython per Android](https://github.com/python/cpython/blob/3.14/Android/README.md)
- [Istruzioni di compilazione CPython per iOS](https://github.com/python/cpython/blob/3.14/Apple/iOS/README.md)
- [Embedding di Python su Android](https://docs.python.org/3.14/using/android.html)
- [Embedding di Python su iOS](https://docs.python.org/3.14/using/ios.html)
- [Supporto pagine da 16 KB su Android](https://developer.android.com/guide/practices/page-sizes)

Non è previsto alcun download automatico dell'SDK né accettazione automatica di
licenze. Il proprietario dell'applicazione fornisce e ridistribuisce CPython, la
sua libreria standard, le librerie native dipendenti e le relative licenze. Il
pacchetto VeroScript include la propria licenza MIT, gli avvisi di terze parti e
l'avviso NDK per il runtime C++ ridistribuito.

## 2. Descrivere ciascun SDK di destinazione

Posiziona un descrittore accanto alla radice dell'SDK. I percorsi sono
**relativi alla directory di quel descrittore**, devono esistere e devono
rimanere all'interno di tale directory. Punta agli header target e al file
`_sysconfigdata_*.py` target; il `sysconfig` di un'installazione desktop non può
fornire questi valori.

Esempio Android arm64 (`android-arm64/sdk.json`):

```json
{
	"schemaVersion": 1,
	"platform": "android",
	"architecture": "arm64-v8a",
	"variant": "device",
	"minimumVersion": "26",
	"includeDirectory": "include/python3.14",
	"library": "lib/libpython3.14.so",
	"sysconfigData": "lib/python3.14/_sysconfigdata__android_aarch64-linux-android.py"
}
```

Il descrittore x86_64 modifica `architecture`, le posizioni di libreria/header e
il percorso di sysconfigdata puntando al corrispondente SDK x86_64. Il nome
esatto del file sysconfigdata varia a seconda dell'SDK; non rinominare il file
di una ABI per descriverne un'altra.

Esempio dispositivo iOS arm64 (`ios-device/sdk.json`):

```json
{
	"schemaVersion": 1,
	"platform": "ios",
	"architecture": "arm64",
	"variant": "device",
	"minimumVersion": "15.0",
	"includeDirectory": "Python.framework/Headers",
	"library": "Python.framework/Python",
	"sysconfigData": "stdlib/_sysconfigdata__ios_arm64-apple-ios.py"
}
```

I descrittori del simulatore impostano `variant` su `simulator`, usano `arm64` o
`x86_64` e selezionano i file di quell'SDK simulatore. Usa il percorso effettivo
di sysconfigdata dell'SDK; il framework da solo potrebbe non contenere i file
richiesti della libreria standard Python.

L'ispettore legge gli header e un dizionario letterale `build_time_vars` tramite
parsing AST. Non importa gli script target. Controlla ABI release/GIL, versione
CPython, architettura nativa, API/allineamento Android o piattaforma e OS minimo
iOS e l'install name del framework Python iOS. Ricava le impronte digitali
dell'SDK e dei sorgenti per l'identità di build nativa.

```text
python Extensions/Language/Python/Resources/Tools/Mobile/mobile_sdk.py --sdk <sdk.json> --check-host
```

## 3. Compilare il pacchetto completo della piattaforma

Esegui dalla radice del repository, con il CPython host selezionato. L'output
deve essere una nuova directory. Il driver compila ogni slice in directory
temporanee, esegue l'audit dell'output, quindi sposta in posizione il risultato
completo. Non sovrascrive un pacchetto esistente e non genera wheel mobile.

Android:

```text
python Extensions/Language/Python/Resources/Tools/Mobile/package_mobile.py android --sdk <android-arm64/sdk.json> --sdk <android-x86_64/sdk.json> --ndk <ndk-directory> --out-root <new-output-directory>
```

iOS (su macOS):

```text
python Extensions/Language/Python/Resources/Tools/Mobile/package_mobile.py ios --sdk <ios-device/sdk.json> --sdk <ios-simulator-arm64/sdk.json> --sdk <ios-simulator-x86_64/sdk.json> --out-root <new-output-directory>
```

`--host-python <executable>` seleziona l'interprete host; `--cmake <executable>`
seleziona CMake. Aggiungi `--plan` per ispezionare gli SDK e stampare i comandi
di configurazione/compilazione/installazione senza compilare. I piani Android
richiedono anche `--ndk`. Nessuna delle due modalità può validare un
descrittore SDK inesistente.

Ogni record in `python-mobile.json` identifica piattaforma, variante, ABI,
versioni Python/prodotto, OS minimo, impronta digitale dell'SDK e identità di
build nativa. Il suo inventario file copre ogni file pubblicato. La validazione
su dispositivo è registrata come `pending`; le prove corrispondenti vengono
fornite separatamente al momento dell'accettazione del rilascio. La versione del
prodotto proviene da `VeroScriptVersion.h`. Ogni nuova directory di build
utilizza un nuovo build nonce in modo che le prove di una precedente build della
toolchain non possano approvare un artefatto appena prodotto solo perché i
sorgenti o l'SDK sono rimasti invariati.

## 4. Distribuzione nell'applicazione host

### Android

Per ogni ABI, copia `jniLibs/<abi>/` della slice in `src/main/jniLibs/<abi>/`
dell'app Android. Distribuisci inoltre `libpython3.X.so` dell'SDK target e le
relative dipendenze native seguendo le istruzioni di integrazione del fornitore
dell'SDK. Risolvi eventuali duplicazioni di `libc++_shared.so` usando un unico
runtime compatibile per tutte le librerie native dell'app; non nascondere un
duplicato incompatibile con `pickFirst`.

Copia `python/veroscript/` di una slice corrispondente nelle risorse Python
dell'app. Estrailo in una directory privata dell'app se tali risorse sono
inizialmente asset APK. Aggiungi la directory `python` che lo contiene al
percorso di ricerca dei moduli dell'interprete incorporato. Preserva `stdlib/`,
`localization/` e `py.typed` accanto alla facade, anche se non vengono tutti
usati da un particolare script.

Il loader dell'estensione richiede un percorso reale verso una libreria nativa
estratta. Imposta l'opzione di packaging JNI dell'Android Gradle Plugin sul
modulo dell'app:

```kotlin
android {
    defaultConfig { minSdk = 26 }
    packaging { jniLibs { useLegacyPackaging = true } }
}
```

Questo controlla l'estrazione nativa; non configura l'SDK di embedding CPython.
Conferma che `ApplicationInfo.nativeLibraryDir` contenga le librerie
nell'applicazione installata. Prima del primo `import veroscript`, passa quella
directory assoluta all'interprete incorporato e configura:

```python
import os
import sys

os.environ["VEROSCRIPT_ANDROID_NATIVE_LIB_DIR"] = native_library_dir
sys.path.insert(0, application_python_directory)
import veroscript
```

`native_library_dir` proviene da `context.applicationInfo.nativeLibraryDir`, non
da un percorso della macchina di build. `application_python_directory` è la
directory distribuita contenente `veroscript/`. Il loader privato carica
`libveroscript_python.so` con il nome modulo `veroscript._veroscript`,
preservando il contratto dell'inizializzatore Python. Esegui l'accettazione
usando l'APK installato in modo da verificare questo percorso della libreria
nativa e la risoluzione delle dipendenze.

### iOS

Aggiungi sia **Python.xcframework** esterno sia **VeroScriptPython.xcframework**
generato al target dell'app con **Embed & Sign**. Xcode seleziona il framework
per dispositivo o il framework simulatore universale arm64/x86_64. Configura i
percorsi di ricerca runpath dei framework dell'app in modo da includere
`@executable_path/Frameworks`. L'estensione generata non è firmata; la normale
fase di firma/embedding dell'applicazione firma il framework selezionato.

Copia `python/veroscript/` della slice corrispondente in `python/veroscript/`
del bundle dell'app. I percorsi finali richiesti sono:

```text
Application.app/
  Frameworks/Python.framework/Python
  Frameworks/veroscript._veroscript.framework/veroscript._veroscript
  Frameworks/veroscript._veroscript.framework/veroscript._veroscript.origin
  python/veroscript/__init__.py
  python/veroscript/_veroscript.fwork
  python/veroscript/stdlib/...
  python/veroscript/localization/...
```

Configura l'embedding di CPython e la relativa libreria standard seguendo le
istruzioni upstream per iOS. Aggiungi `<app-bundle>/python` al percorso di
ricerca dei moduli dell'interprete e disabilita la scrittura del bytecode nel
bundle di sola lettura. `AppleFrameworkLoader` di CPython nell'SDK legge
`_veroscript.fwork` e carica il framework dalla directory `Frameworks` dell'app.
Il marcatore generico e `.origin` sono condivisi da entrambe le architetture del
simulatore. Non spostare queste risorse in `app_packages` senza aggiornare il
percorso di origine. Non copiare binari `.so` nella directory delle risorse e
non rielaborare questi marcatori già preparati come estensioni native.

## 5. Accettazione e rilascio futuri

Il driver di packaging esegue un audit di inventario/formato nativo, senza
rivendicare l'accettazione su dispositivo. Controlla ABI ELF,
inizializzatore/dipendenza CPython, API Android e allineamento a 16 KB;
piattaforma/OS minimo del framework iOS, inizializzatore/dipendenze, marcatori e
Info.plist; e i membri dell'XCFramework rispetto alle slice originali. Confronta
inoltre l'intera facade Python, la libreria standard e ogni catalogo di lingua
con la release sorgente corrispondente. Le directory dei pacchetti devono
corrispondere alla matrice di slice dichiarata e alle librerie dell'XCFramework.
Payload nativi aggiuntivi, inclusi binari nascosti nelle risorse del framework,
vengono rifiutati anche se i loro hash sono stati aggiunti all'inventario.
Esegui l'auditor da quel checkout sorgente o dalla radice `_native` della sua
distribuzione sorgente estratta; un inventario del pacchetto da solo non può
dimostrare che tutte le risorse richieste siano state incluse.

```text
python Extensions/Language/Python/Resources/Tools/Mobile/verify_mobile.py <package-directory>
```

Copia `device_smoke.py` nell'harness di test dell'applicazione. Chiamalo
all'interno del reale interprete mobile incorporato, con un percorso di report
scrivibile dall'app:

```python
from device_smoke import run
run(writable_report_path)
```

Verifica l'esecuzione VM e Mixed, inizializzazione, chiamate, callback di
output, diagnostica delle eccezioni e un callable trattenuto. Le sessioni
consentono esplicitamente solo l'output console catturato, con 100.000
istruzioni, un timeout di 5 secondi, un limite di profondità di chiamata di 256
frame e annullamento cooperativo abilitato. Entrambe le policy richieste
vengono quindi eseguite tramite la VM governata. Esegui l'harness su un thread
worker dell'applicazione; i callback host rimangono responsabili della propria
policy di accesso. I controlli rimangono attivi anche con l'ottimizzazione
Python abilitata. Un'esecuzione desktop viene rifiutata. Ogni nuovo tentativo
invalida prima il report precedente, in modo che i fallimenti non possano
lasciare un successo obsoleto. Esporta i report JSON e richiedi prove per ogni
slice; Android arm64 richiede inoltre esecuzioni riuscite su **ambienti con
pagine sia da 4 KB sia da 16 KB**:

```text
python Extensions/Language/Python/Resources/Tools/Mobile/verify_mobile.py <package-directory> --require-device-tests --evidence <report-1.json> --evidence <report-2.json> --evidence <report-3.json>
```

Ogni prova deve corrispondere a identità di build nativa, versione Python target
esatta, versione prodotto, piattaforma, architettura, variante e ABI Interop.
Una nuova build del pacchetto richiede nuove prove. Esegui anche i test di
CPython e dell'applicazione stessa: questo smoke check copre il percorso di
binding e non li sostituisce. Il report ricava l'ABI del processo e la variante
dispositivo/simulatore da `veroscript.HOST_PLATFORM` e utilizza
`veroscript.__version__` per la versione semantica del prodotto. I nomi macchina
del kernel possono identificare un modello di iPhone o una CPU host sotto
traduzione; `RUNTIME_VERSION` include anche informazioni sul bytecode.

Prima della pubblicazione Android, ispeziona **tutte** le librerie native
dell'applicazione, incluse le dipendenze dell'SDK CPython, per la compatibilità
a 16 KB. Controlla l'APK finale con `zipalign -v -c -P 16 4 <application.apk>`
degli SDK Build-Tools e testa l'app firmata prodotta dal percorso di
distribuzione AAB. Prima della pubblicazione iOS, verifica i framework
incorporati nell'archivio firmato, il layout delle risorse, i percorsi di
ricerca runtime e il comportamento di avvio/importazione sul dispositivo e su
entrambe le ABI del simulatore. La conformità alle policy degli app store spetta
all'applicazione host.

## Copertura di regressione sull'host

`Extensions/Language/Python/VeroScriptPython/tests/test_mobile.py` convalida
l'ispezione dell'SDK, la configurazione CMake host/target, gli audit di
risorse/formato nativo e la corrispondenza delle prove su dispositivo. Esercita
inoltre entrambi i producer di pacchetti con output simulati degli strumenti,
incluso il framework simulatore iOS universale, la pulizia delle directory
temporanee dopo un errore di build e la preservazione di una directory di output
creata durante la compilazione. Questi test vengono eseguiti senza SDK mobile e
non dimostrano la cross-compilazione né l'accettazione su applicazione o
dispositivo.

[Python](index.md)


## Documenti di pubblicazione

I pacchetti mobile contengono file funzionali, risorse runtime e note legali. Omettono README, manuali ed esempi; ottieni la documentazione utente integrata dalla distribuzione separata di Resources. I percorsi delle risorse native e i requisiti di accettazione sui dispositivi rimangono invariati.

<a id="android-build-contract"></a>

Le build Android abilitano esplicitamente `VEROSCRIPT_BUILD_APPLICATION=ON`; preserva `licenses/application/miniz/LICENSE`, `licenses/application/json/LICENSE.MIT` e `licenses/application/sha256/LICENSE` in `python/veroscript/`. La validazione della toolchain confronta i valori risolti `ANDROID_ABI` / `ANDROID_PLATFORM_LEVEL` dell'NDK quando forniti, ricorrendo altrimenti ai campi Android/di sistema di CMake; il valore legacy `CMAKE_SYSTEM_VERSION=1` dell'NDK non è l'API target. L'audit a 16 KB controlla l'allineamento LOAD e che la protezione RELRO arrotondata alla pagina non si sovrapponga a dati scrivibili esterni a RELRO; non richiede che ogni fine RELRO sia allineata a 16 KB. La STL condivisa dell'NDK supportato può avere un suffisso RELRO non allineato.

<a id="compiler-nesting-acceptance"></a>

## Stack nativo del compilatore

L'host che incorpora VeroScript deve compilare su un worker nativo con almeno 8 MiB di stack. I thread JNI di Android e i thread dispatch di Apple possono avere stack più piccoli e andare in overflow prima che il parser restituisca la propria diagnostica sul limite di annidamento. Crea, utilizza e distruggi ogni Session sullo stesso worker; non spostare mai implicitamente una Session esistente o i suoi callback. Configura gli stack dei worker Python prima di avviare i thread Python applicativi, oppure fornisci lo stack nell'host nativo. Esegui device_smoke.run su quel worker. I suoi quattro gruppi ora includono profondità 200, una diagnostica del limite di profondità a 512 e il successivo riutilizzo della sessione. Le nuove prove devono includere compilerNestingChecked=true; le prove precedenti prive di questo gate vengono rifiutate.

`compilerNestingChecked` è un metadato delle prove, non un'API pubblica di Session. `verify_mobile.py::verify_package` richiede che sia booleano true insieme a schemaVersion 1 e a identità corrispondenti di build/runtime/ABI/slice/artefatto; run lo emette solo dopo il successo di exercise_runtime. La compilazione diretta tramite Python Session/C ABI non utilizza l'adattatore di stack di Mobile::FRunner. Fornisci un report_file assoluto in una directory scrivibile di proprietà dell'app nell'esempio seguente; invoca questo supervisore bloccante fuori dal thread UI. Le regressioni simulate del verificatore validano la logica, non un binario target.

```python
import threading
from concurrent.futures import ThreadPoolExecutor
import device_smoke

def validate_on_worker(report_file):
	threading.stack_size(8 * 1024 * 1024)
	with ThreadPoolExecutor(max_workers=1) as worker:
		return worker.submit(device_smoke.run, report_file).result()
```

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
