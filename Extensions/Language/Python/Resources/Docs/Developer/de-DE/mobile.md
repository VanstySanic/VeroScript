# Python — Mobile SDK

Materialisieren Sie Header-Unterverzeichnisse: Verzeichnis-Symlinks sowie
Windows-Junction- und Reparse-Verzeichnisse unterhalb von `includeDirectory`
werden abgelehnt. `includeDirectory` selbst darf auf ein Verzeichnis innerhalb
des SDK auflösen. Verlinkte `.h`-Dateien sind zulässig, solange ihre Ziele
innerhalb des SDK bleiben; ihre Inhalte fließen in den SDK-Fingerabdruck ein.

Diese Seite richtet sich an Maintainer, die mobile Python-Pakete mit
`Extensions/Language/Python/Resources/Tools/Mobile` erstellen und
veröffentlichen. Stellen Sie das Ziel-CPython-SDK explizit bereit; ein
Host-Interpreter oder eine Desktop-/macOS-Binärdatei ersetzt keine Ziel-Assets.
Erstellen Sie das Paket in einem neuen Verzeichnis, validieren Sie das
vollständige Inventar und erfassen Sie vor einer stabilen Veröffentlichung
Akzeptanznachweise auf der Zielplattform.

Python: Verwenden Sie ein Host-CPython mit derselben Major-/Minor-Version wie
das Ziel, CMake 3.25+ sowie Android NDK/Ninja oder macOS/vollständiges Xcode.
Ziel sind Release-Builds mit GIL für CPython 3.13/3.14/3.15; ein Paket pro
Minor-Version und identische Vollversion über alle Slices. Debug- und
Free-Threaded-Builds werden abgelehnt. Pfade im SDK-Deskriptor sind relativ zu
dessen Verzeichnis und dürfen es nicht verlassen. Felder: `schemaVersion`,
`platform`, `architecture`, `variant`, `minimumVersion`, `includeDirectory`,
`library`, `sysconfigData`. Der Inspektor liest Ziel-Header und literale
`build_time_vars` per AST und führt den Ziel-Interpreter niemals aus. Validieren
Sie Plattform, Architektur, Mindest-OS, Python-ABI und den
iOS-Framework-Install-Name. Android benötigt arm64-v8a/x86_64 (API 26); iOS
benötigt arm64-Gerät sowie arm64-/x86_64-Simulator (15.0).

Python-Pakete besitzen die Erweiterung sowie Fassade/Ressourcen; die Anwendung
besitzt CPython und dessen Abhängigkeiten. Android erfordert extrahierte
JNI-Pfade; iOS verwendet signierte dynamische Python-Erweiterungs-Frameworks
sowie beibehaltene `.fwork`- und `.origin`-Dateien. Dies ist getrennt vom
statischen C-ABI-XCFramework und von unzulässigem nativem JIT. Jeder Slice
erhält eine frische Build-Nonce und native Identität. `python-mobile.json`
erfasst exakte Dateihashes, Versionen, Plattform/ABI, SDK-Fingerabdruck und den
ausstehenden Gerätestatus.

Führen Sie vor der Veröffentlichung Inventar- und Native-Audits aus.
`device_smoke.py` lehnt Desktop-Ausführungen ab und macht veraltete Nachweise
vor jedem erneuten Versuch ungültig; Nachweise müssen zu Build-ID, exakter
Python-/Produktversion, ABI, Architektur und Geräte-/Simulator-Variante passen.
Jeder Slice benötigt Nachweise; Android arm64 benötigt Läufe sowohl mit 4-KB-
als auch mit 16-KB-Seiten. Der gesteuerte VM-Smoke-Test prüft Importe,
Callbacks, Diagnosen, beibehaltene Werte und Freigabe. Validieren Sie endgültige
signierte Anwendungen, Abhängigkeitsausrichtung, APK-ZIP-Ausrichtung,
iOS-Framework-Runpaths/Ressourcen/Signierung, Abbruch und Anwendungstests
separat. Reine Host-Tests und Quelldeklarationen erfüllen diese Gates nicht.

## Produktionsreferenz

Der mobile Build- und Bereitstellungspfad ist in
[`Resources/Tools/Mobile/`](https://github.com/VanstySanic/VeroScript/tree/main/Extensions/Language/Python/Resources/Tools/Mobile)
implementiert. Dieser Workflow erfordert Cross-Building und Ziel-Akzeptanz für
exakt die veröffentlichten Artefakte. Ein erfolgreiches
SDK-Inventar-/Native-Format-Audit belegt noch keine Anwendungs- oder
Gerätebereitschaft; dokumentieren Sie die tatsächlichen Build- und
Ausführungsnachweise jeder Plattform separat.

## Unterstützter Build-Vertrag

| Ziel | CPython | Slices | Mindest-OS | Nativer Payload |
|---|---|---|---|---|
| Android | 3.13, 3.14 oder 3.15, Release-Build mit GIL | arm64-v8a, x86_64 | API 26 | libveroscript_python.so, libc++_shared.so |
| iOS | 3.13, 3.14 oder 3.15, Release-Build mit GIL | arm64-Gerät, arm64- und x86_64-Simulator | iOS 15.0 | VeroScriptPython.xcframework |

Erzeugen Sie für jede CPython-Minor-Version ein eigenes Paket. Alle Slices
innerhalb eines Pakets müssen dieselbe vollständige CPython-Version verwenden.
Debug- und Free-Threaded-Python-Builds werden abgelehnt. Dies ist ein
Einbettungs-Payload für Anwendungen und getrennt von der Desktop-Wheel-Matrix
für CPython 3.11–3.15; `pip install` eines Desktop-Wheels stellt diesen Payload
nicht bereit.

Core, C++-Session-Unterstützung und Interop werden statisch in die Erweiterung
gelinkt. VM- und Mixed-Ausführung stehen ohne natives JIT-Modul zur Verfügung.
Das mobile Paket installiert die `veroscript`-Laufzeitfassade,
Typinformationen, Standardbibliothek und Lokalisierung. Die
Befehlszeilenwerkzeuge Frontend, BindGen, Transpiler und AOT bleiben
Host-Werkzeuge und werden nicht in die mobile Laufzeit installiert.

## 1. Build-Voraussetzungen beschaffen

- Ein reguläres **Host-CPython** derselben Major-/Minor-Version wie das Ziel.
  Dieser Interpreter führt SDK-Inspektion und Build-Skripte aus. Er wird nicht
  in die Anwendung kopiert. Der Ziel-Interpreter wird während der Konfiguration
  niemals ausgeführt.
- CMake 3.25 oder neuer sowie die Plattform-Toolchain.
- Android: NDK und Ninja sowie ein CPython-SDK für **jede** Android-ABI.
  Verwenden Sie ein NDK, dessen `libc++_shared.so` 16-KB-Seiten unterstützt
  (NDK r28 oder neuer bietet dies standardmäßig). Auch die `libpython` des SDK
  und die erzeugte Erweiterung müssen die 16-KB-LOAD-/RELRO-Prüfungen bestehen.
  Die CPython-Quellbauanleitungen nutzen Linux/macOS; ein bereits erstelltes
  Ziel-SDK kann unter Windows verwendet werden.
- iOS: macOS, vollständiges Xcode, installierte iOS-/Simulator-SDKs und ein
  CPython-Cross-Build-SDK für jeden Slice. Ein universelles Simulator-Framework
  muss für die Deskriptor-Eingaben in Thin-Binärdateien für arm64 und x86_64
  aufgeteilt werden, beispielsweise mit `xcrun lipo -thin`. Bewahren Sie dabei
  den Install-Name `@rpath/Python.framework/Python`.

Erstellen oder beschaffen Sie CPython anhand der Upstream-Anleitungen:

- [CPython-Android-Build-Anleitung](https://github.com/python/cpython/blob/3.14/Android/README.md)
- [CPython-iOS-Build-Anleitung](https://github.com/python/cpython/blob/3.14/Apple/iOS/README.md)
- [Python unter Android einbetten](https://docs.python.org/3.14/using/android.html)
- [Python unter iOS einbetten](https://docs.python.org/3.14/using/ios.html)
- [Android-Unterstützung für 16-KB-Seiten](https://developer.android.com/guide/practices/page-sizes)

Es gibt keinen automatischen SDK-Download und keine automatische
Lizenzannahme. Der Anwendungseigentümer stellt CPython, dessen
Standardbibliothek, abhängige native Bibliotheken und deren Lizenzen bereit und
verteilt sie weiter. Das VeroScript-Paket enthält seine MIT-Lizenz,
Drittanbieterhinweise und den NDK-Hinweis für die weiterverteilte C++-Laufzeit.

## 2. Jedes Ziel-SDK beschreiben

Legen Sie einen Deskriptor neben dem SDK-Stammverzeichnis ab. Die Pfade sind
**relativ zum Verzeichnis dieses Deskriptors**, müssen existieren und innerhalb
dieses Verzeichnisses bleiben. Verweisen Sie auf die Ziel-Header und die
Ziel-`_sysconfigdata_*.py`; die `sysconfig` einer Desktop-Installation kann
diese Werte nicht liefern.

Beispiel für Android arm64 (`android-arm64/sdk.json`):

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

Der x86_64-Deskriptor ändert `architecture`, die Bibliotheks-/Header-Pfade und
den `sysconfigData`-Pfad auf das entsprechende x86_64-SDK. Der genaue
Dateiname von `sysconfigData` variiert je nach SDK; benennen Sie niemals die
Datei einer ABI um, um eine andere ABI zu beschreiben.

Beispiel für iOS arm64-Gerät (`ios-device/sdk.json`):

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

Simulator-Deskriptoren setzen `variant` auf `simulator`, verwenden `arm64` oder
`x86_64` und wählen die Dateien dieses Simulator-SDKs. Verwenden Sie den
tatsächlichen `sysconfigData`-Pfad des SDKs; das Framework allein enthält
möglicherweise nicht die erforderlichen Dateien der Python-Standardbibliothek.

Der Inspektor liest Header und ein literales `build_time_vars`-Dictionary durch
AST-Parsing. Er importiert keine Zielskripte. Er prüft Release-/GIL-ABI,
CPython-Version, native Architektur, Android-API/Ausrichtung bzw.
iOS-Plattform und Mindest-OS sowie den Install-Name des iOS-Python-Frameworks.
Daraus leitet er SDK- und Quell-Fingerabdrücke für die native Build-Identität ab.

```text
python Extensions/Language/Python/Resources/Tools/Mobile/mobile_sdk.py --sdk <sdk.json> --check-host
```

## 3. Vollständiges Plattformpaket erstellen

Führen Sie den Befehl im Repository-Stammverzeichnis mit dem gewählten
Host-CPython aus. Die Ausgabe muss ein neues Verzeichnis sein. Der Treiber baut
jeden Slice in temporären Verzeichnissen, auditiert das Ergebnis und verschiebt
erst dann das vollständige Resultat an seinen Zielort. Er überschreibt kein
vorhandenes Paket und erzeugt keine mobilen Wheels.

Android:

```text
python Extensions/Language/Python/Resources/Tools/Mobile/package_mobile.py android --sdk <android-arm64/sdk.json> --sdk <android-x86_64/sdk.json> --ndk <ndk-directory> --out-root <new-output-directory>
```

iOS (unter macOS):

```text
python Extensions/Language/Python/Resources/Tools/Mobile/package_mobile.py ios --sdk <ios-device/sdk.json> --sdk <ios-simulator-arm64/sdk.json> --sdk <ios-simulator-x86_64/sdk.json> --out-root <new-output-directory>
```

`--host-python <executable>` wählt den Host-Interpreter; `--cmake <executable>`
wählt CMake. Fügen Sie `--plan` hinzu, um SDKs zu prüfen und
Konfigurations-/Build-/Installationsbefehle ohne eigentlichen Build auszugeben.
Android-Pläne erfordern ebenfalls `--ndk`. Keiner der Modi kann einen nicht
existierenden SDK-Deskriptor validieren.

Jeder Eintrag in `python-mobile.json` identifiziert Plattform, Variante, ABI,
Python-/Produktversion, Mindest-OS, SDK-Fingerabdruck und native
Build-Identität. Sein Dateiinventar umfasst jede veröffentlichte Datei. Die
Gerätevalidierung wird als `pending` vermerkt; passende Nachweise werden bei
der Release-Abnahme separat eingereicht. Die Produktversion stammt aus
`VeroScriptVersion.h`. Jedes neue Ausgabeverzeichnis verwendet eine neue
Build-Nonce, sodass Nachweise eines früheren Toolchain-Builds ein neu erzeugtes
Artefakt nicht allein deshalb freigeben können, weil Quellen und SDK unverändert
sind.

## 4. In die einbettende Anwendung bereitstellen

### Android

Kopieren Sie für jede ABI das `jniLibs/<abi>/` des jeweiligen Slices in
`src/main/jniLibs/<abi>/` der Android-App. Stellen Sie außerdem `libpython3.X.so`
des Ziel-SDKs und dessen native Abhängigkeiten gemäß den Integrationshinweisen
des SDK-Anbieters bereit. Lösen Sie eventuelle Duplikate von `libc++_shared.so`
durch eine einzige kompatible Laufzeit für alle nativen Bibliotheken der App;
verbergen Sie kein inkompatibles Duplikat mit `pickFirst`.

Kopieren Sie `python/veroscript/` eines passenden Slices in die
Python-Ressourcen der App. Extrahieren Sie es in ein App-privates Verzeichnis,
falls diese Ressourcen zunächst als APK-Assets vorliegen. Fügen Sie das
übergeordnete `python`-Verzeichnis dem Modulsuchpfad des eingebetteten
Interpreters hinzu. Bewahren Sie `stdlib/`, `localization/` und `py.typed`
neben der Fassade auf, selbst wenn ein konkretes Skript nicht alle davon nutzt.

Der Erweiterungslader benötigt einen echten Dateipfad zu einer extrahierten
nativen Bibliothek. Setzen Sie die JNI-Paketierungsoption des Android Gradle
Plugin im App-Modul:

```kotlin
android {
    defaultConfig { minSdk = 26 }
    packaging { jniLibs { useLegacyPackaging = true } }
}
```

Dies steuert die Extraktion nativer Bibliotheken und konfiguriert nicht das
CPython-Einbettungs-SDK. Prüfen Sie, ob `ApplicationInfo.nativeLibraryDir` die
Bibliotheken in der installierten Anwendung enthält. Übergeben Sie dieses
absolute Verzeichnis vor dem ersten `import veroscript` an den eingebetteten
Interpreter und konfigurieren Sie:

```python
import os
import sys

os.environ["VEROSCRIPT_ANDROID_NATIVE_LIB_DIR"] = native_library_dir
sys.path.insert(0, application_python_directory)
import veroscript
```

`native_library_dir` stammt aus `context.applicationInfo.nativeLibraryDir`,
nicht aus einem Pfad der Build-Maschine. `application_python_directory` ist das
bereitgestellte Verzeichnis, das `veroscript/` enthält. Der private Lader lädt
`libveroscript_python.so` unter dem Modulnamen `veroscript._veroscript` und
wahrt dabei den Python-Initialisierungsvertrag. Führen Sie die Abnahme mit der
installierten APK aus, damit dieser native Bibliothekspfad und die
Abhängigkeitsauflösung tatsächlich geprüft werden.

### iOS

Fügen Sie sowohl das externe **Python.xcframework** als auch das generierte
**VeroScriptPython.xcframework** mit **Embed & Sign** zum App-Target hinzu.
Xcode wählt automatisch das Geräte-Framework oder das universelle
arm64-/x86_64-Simulator-Framework aus. Konfigurieren Sie die
Framework-Runpath-Suchpfade der App so, dass `@executable_path/Frameworks`
enthalten ist. Die generierte Erweiterung ist unsigniert; die reguläre
Signierungs- und Einbettungsphase der Anwendung signiert das ausgewählte
Framework.

Kopieren Sie `python/veroscript/` des entsprechenden Slices nach
`python/veroscript/` im App-Bundle. Die erforderlichen endgültigen Pfade sind:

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

Konfigurieren Sie die CPython-Einbettung und deren Standardbibliothek anhand
der Upstream-iOS-Anleitungen. Fügen Sie `<app-bundle>/python` dem Modulsuchpfad
des Interpreters hinzu und deaktivieren Sie Bytecode-Schreibvorgänge in das
schreibgeschützte Bundle. Der CPython-`AppleFrameworkLoader` des SDKs liest
`_veroscript.fwork` und lädt das Framework aus dem `Frameworks`-Verzeichnis der
App. Die generische Markierung und `.origin` werden von beiden
Simulator-Architekturen gemeinsam genutzt. Verschieben Sie diese Ressourcen
nicht nach `app_packages`, ohne den Origin-Pfad anzupassen. Kopieren Sie keine
`.so`-Binärdateien in das Ressourcenverzeichnis und verarbeiten Sie diese
bereits vorbereiteten Markierungen nicht erneut als native Erweiterungen.

## 5. Künftige Abnahme und Release

Der Pakettreiber führt ein Inventar- und Native-Audit aus, ohne damit eine
Geräteabnahme zu beanspruchen. Er prüft ELF-ABI,
CPython-Initialisierer/-Abhängigkeit, Android-API und 16-KB-Ausrichtung;
iOS-Framework-Plattform/Mindest-OS, Initialisierer/Abhängigkeiten, Markierungen
und Info.plist sowie die XCFramework-Mitglieder gegen die ursprünglichen Slices.
Außerdem vergleicht er die gesamte Python-Fassade, die Standardbibliothek und
jeden Sprachkatalog mit dem passenden Quell-Release. Paketverzeichnisse müssen
der deklarierten Slice-Matrix und den XCFramework-Bibliotheken entsprechen.
Zusätzliche native Payloads — einschließlich in Framework-Ressourcen
verborgener Binärdateien — werden selbst dann abgelehnt, wenn ihre Hashes dem
Inventar hinzugefügt wurden. Führen Sie den Prüfer aus diesem Quell-Checkout
oder aus dem `_native`-Stammverzeichnis seiner entpackten Quellverteilung aus;
ein Paketinventar allein kann nicht nachweisen, dass alle erforderlichen
Ressourcen enthalten waren.

```text
python Extensions/Language/Python/Resources/Tools/Mobile/verify_mobile.py <package-directory>
```

Kopieren Sie `device_smoke.py` in den Anwendungstest-Harness. Rufen Sie es im
tatsächlich eingebetteten mobilen Interpreter mit einem für die App beschreibbaren
Berichtspfad auf:

```python
from device_smoke import run
run(writable_report_path)
```

Es prüft VM- und Mixed-Ausführung, Initialisierung, Aufrufe, Ausgabe-Callbacks,
Ausnahmediagnosen und ein beibehaltenes Callable. Sessions erlauben explizit
nur erfasste Konsolenausgaben, mit 100.000 Instruktionen, einem
5-Sekunden-Timeout, einer Aufruftiefenbegrenzung von 256 Frames und aktivierter
kooperativer Abbruchsteuerung. Beide angeforderten Richtlinien laufen daher über
die gesteuerte VM. Führen Sie den Harness auf einem Anwendungs-Worker-Thread
aus; Host-Callbacks bleiben für ihre eigene Zugriffsrichtlinie verantwortlich.
Die Prüfungen bleiben auch unter Python-Optimierung aktiv. Ein Desktop-Lauf wird
abgelehnt. Jeder neue Versuch macht zunächst den vorherigen Bericht ungültig,
sodass Fehlschläge keinen veralteten Erfolg zurücklassen können. Exportieren Sie
die JSON-Berichte und verlangen Sie Nachweise für jeden Slice; Android arm64
erfordert zusätzlich erfolgreiche Läufe sowohl in **4-KB- als auch in
16-KB-Seitenumgebungen**:

```text
python Extensions/Language/Python/Resources/Tools/Mobile/verify_mobile.py <package-directory> --require-device-tests --evidence <report-1.json> --evidence <report-2.json> --evidence <report-3.json>
```

Jeder Nachweis muss mit der nativen Build-Identität, der exakten
Ziel-Python-Version, der Produktversion, Plattform, Architektur, Variante und
Interop-ABI übereinstimmen. Ein neuer Paket-Build erfordert neue Nachweise.
Führen Sie außerdem die eigenen Tests von CPython und der Anwendung aus: dieser
Smoke-Test deckt den Binding-Pfad ab und ersetzt sie nicht. Der Bericht leitet
die Prozess-ABI und die Geräte-/Simulator-Variante aus
`veroscript.HOST_PLATFORM` ab und verwendet `veroscript.__version__` für die
semantische Produktversion. Kernel-Maschinennamen können ein iPhone-Modell oder
eine Host-CPU unter Übersetzung kennzeichnen; `RUNTIME_VERSION` enthält zudem
Bytecode-Informationen.

Prüfen Sie vor einer Android-Veröffentlichung **alle** nativen Bibliotheken der
Anwendung, einschließlich der CPython-SDK-Abhängigkeiten, auf
16-KB-Kompatibilität. Prüfen Sie die fertige APK mit
`zipalign -v -c -P 16 4 <application.apk>` aus den SDK Build-Tools und testen
Sie die signierte App aus dem AAB-Verteilungspfad. Prüfen Sie vor einer
iOS-Veröffentlichung im signierten Archiv die eingebetteten Frameworks, das
Ressourcenlayout, die Laufzeit-Suchpfade sowie das Start- und Importverhalten
auf dem Gerät und auf beiden Simulator-ABIs. Die Einhaltung von
App-Store-Richtlinien liegt in der Verantwortung der einbettenden Anwendung.

## Host-Regressionsabdeckung

`Extensions/Language/Python/VeroScriptPython/tests/test_mobile.py` validiert
SDK-Inspektion, Host-/Ziel-CMake-Konfiguration, Ressourcen-/Native-Audits und
den Abgleich von Gerätenachweisen. Es prüft zudem beide Paketerzeuger mit
simulierten Werkzeugausgaben, einschließlich des universellen
iOS-Simulator-Frameworks, der Bereinigung temporärer Verzeichnisse nach
Build-Fehlern und der Bewahrung eines während des Builds erstellten
Ausgabeverzeichnisses. Diese Tests laufen ohne mobile SDKs und belegen weder
Cross-Kompilierung noch Anwendungs- oder Geräteabnahme.

[Python](index.md)


## Veröffentlichungsdokumente

Mobile Pakete enthalten Funktionsdateien, Laufzeitressourcen und rechtliche
Hinweise. Sie lassen README, Handbücher und Beispiele aus; beziehen Sie die
integrierte Benutzerdokumentation aus der separaten Resources-Distribution.
Native Ressourcenpfade und Anforderungen an die Geräteabnahme bleiben
unverändert.

<a id="android-build-contract"></a>

Android-Builds aktivieren explizit `VEROSCRIPT_BUILD_APPLICATION=ON`; bewahren
Sie `licenses/application/miniz/LICENSE`, `licenses/application/json/LICENSE.MIT`
und `licenses/application/sha256/LICENSE` in `python/veroscript/` auf. Die
Toolchain-Validierung vergleicht das aufgelöste NDK-`ANDROID_ABI` /
`ANDROID_PLATFORM_LEVEL`, sofern angegeben, und fällt andernfalls auf die
Android-/Systemfelder von CMake zurück; das veraltete NDK-`CMAKE_SYSTEM_VERSION=1`
ist nicht die Ziel-API. Das 16-KB-Audit prüft die LOAD-Ausrichtung und stellt
sicher, dass der auf Seiten gerundete RELRO-Schutz keine beschreibbaren Daten
außerhalb von RELRO überlappt; es verlangt nicht, dass jedes RELRO-Ende an
16 KB ausgerichtet ist. Die unterstützte gemeinsame NDK-STL kann ein nicht
ausgerichtetes RELRO-Suffix besitzen.

<a id="compiler-nesting-acceptance"></a>

## Nativer Compiler-Stack

Der einbettende Host muss auf einem nativen Worker mit mindestens 8 MiB Stack
kompilieren. Android-JNI- und Apple-Dispatch-Threads können kleinere Stacks
haben und überlaufen, bevor der Parser seine begrenzte Verschachtelungsdiagnose
zurückgibt. Erstellen, verwenden und zerstören Sie jede Session auf demselben
Worker; verschieben Sie eine bestehende Session oder ihre Callbacks niemals
implizit. Konfigurieren Sie Python-Worker-Stacks vor dem Starten von
Anwendungs-Python-Threads oder stellen Sie den Stack im nativen Host bereit.
Führen Sie `device_smoke.run` auf diesem Worker aus. Seine vier Gruppen umfassen
nun Tiefe 200, eine Tiefenlimit-Diagnose bei 512 sowie anschließende
Session-Wiederverwendung. Neue Nachweise müssen `compilerNestingChecked=true`
enthalten; ältere Nachweise ohne dieses Gate werden abgelehnt.

`compilerNestingChecked` ist Nachweis-Metadatum, keine öffentliche Session-API.
`verify_mobile.py::verify_package` verlangt dafür den booleschen Wert `true`
zusammen mit `schemaVersion` 1 und übereinstimmenden
Build-/Laufzeit-/ABI-/Slice-/Artefakt-Identitäten; `run` gibt es erst aus,
nachdem `exercise_runtime` erfolgreich war. Direkte
Python-Session-/C-ABI-Kompilierung verwendet nicht den Stack-Adapter von
`Mobile::FRunner`. Übergeben Sie dem folgenden Beispiel eine absolute
`report_file` in einem App-eigenen beschreibbaren Verzeichnis; rufen Sie diesen
blockierenden Supervisor außerhalb des UI-Threads auf. Gemockte
Prüfer-Regressionstests validieren die Logik, nicht eine Ziel-Binärdatei.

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

[Entwicklerdokumentation](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/mobile.md) · [de-DE](mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
