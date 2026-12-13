# SDK Java

`VeroScriptJava` est l’adaptateur Java de bureau officiel pour l’ABI C stable VeroScript Interop (`0x00000102`, ABI 0.1.2). Il cible JDK 17 ou ultérieur (`--release 17`) et relie les hôtes Java aux sessions, valeurs typées, rappels hôtes, paquets, réflexion et exécution AOT native Core via JNI.

## Prérequis et cibles

- **Java** : JDK 17 ou ultérieur (cible bytecode `--release 17`).
- **Interop natif** : Déployez les bibliothèques `VeroScriptInterop` et le backend d’exécution (`VeroScriptBytecodeVm` et `VeroScriptAsmJit` optionnel) de la même version et architecture. Le pont JNI vérifie la correspondance exacte de l’ABI (`0x00000102`) avant de créer une session.
- **Cibles de bureau prises en charge** : `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.
- **Frontière mobile** : Ce SDK Java de bureau n’est pas une distribution mobile. Sur Android, utilisez le [SDK Android](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/fr-FR/index.md) dédié (AAR / Prefab JNI) ; iOS ne dispose pas de moteur JVM.

## Empaquetage et chargement natif

Ajoutez le JAR commun (`veroscript-java-<version>.jar`) et le JAR natif classifié correspondant à votre plateforme au classpath. Au premier chargement, `NativeLoader` vérifie le contrat de métadonnées commun/natif (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) ainsi que les sommes SHA-256, extrait les bibliothèques natives dans un cache persistant sous `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>`, et déploie automatiquement les ressources `stdlib` et `localization` sans modifier `PATH`.

Pour un déploiement personnalisé ou un build local, surchargez l’extraction automatique par propriétés système JVM :

- `-Dveroscript.native.directory=<dir>` — charge directement `VeroScriptInterop` et `VeroScriptJava` depuis `<dir>`.
- `-Dveroscript.stdlib.directory=<dir>` — surcharge le répertoire de la bibliothèque standard.

`org.veroscript.VeroScriptRuntime` expose les API globales d’identité, de capacités et de localisation :

- **Identité et ABI** : `ABI_VERSION` (`0x00000102`), `abiVersion()`, `version()`, `sdkVersion()`, `platform()`, `standardLibraryDirectory()`.
- **Capacités** : `capabilities()`, `compileCapabilities()`, `supports(long mask)`.
- **Localisation** : `language()`, `language(String tag)`, `availableLanguagesJson()`, `translate(String message)`, `loadCatalogs(Path directory)`, `mergeCatalogs(Path directory, boolean overrideExisting)`.

## Démarrage rapide

```java
import org.veroscript.Bindings;
import org.veroscript.Configuration;
import org.veroscript.NativeType;
import org.veroscript.Session;
import org.veroscript.Value;
import org.veroscript.VeroScriptRuntime;

public final class QuickStart {
	public static void main(String[] args) {
		try (Session session = new Session(new Session.Options(System.out::println, System.err::println))) {
			session.configure(Configuration.builder()
				.backend(Configuration.Backend.VM)
				.build());
			session.register(new Bindings.Function("javaAnswer", NativeType.INT32,
				(context, output) -> output.setInt32(42)));
			session.loadSource("""
				import "core.vs";
				int main() {
					string text = "Hello from Java";
					print(text);
					return javaAnswer();
				}
				""", "main.vs").orThrow();

			int exitCode = session.run().orThrow().exitCode();
			System.out.println("Exit code: " + exitCode + " on " + VeroScriptRuntime.platform());

			try (Value payload = new Value(); Value variant = new Value()) {
				payload.setInt64(1L << 40);
				session.variant(variant, "int64", payload);
				try (Value result = variant.variantValue()) {
					System.out.println("Variant int64: " + result.getInt64());
				}
			}
		}
	}
}
```

## Cycle de vie de session, threading et paquets

- **Fermeture explicite** : `Session`, `Value`, `ScriptPackage`, `ApplicationServices`, `Callable` et `NativeService` implémentent `AutoCloseable`. Fermez-les toujours explicitement (par exemple avec `try-with-resources`). Fermer une `Session` pendant une opération active lève `VeroScriptException` (`Status.BUSY`).
- **Affinité de thread plateforme** : `Session` impose un thread plateforme via `Checks.platformThread()` et rejette les threads virtuels avec `UnsupportedOperationException`. Chaque `Session` appartient à son thread plateforme créateur ; tout appel ordinaire depuis un autre thread lève `VeroScriptException` (`Status.WRONG_THREAD`).
- **Annulation thread-safe** : `session.requestCancellation()` est la seule méthode pouvant être appelée concurremment depuis un autre thread pendant l’exécution du thread propriétaire.
- **Rechargement à chaud** : Activez le rechargement avec `session.hotReloadEnabled(true)`, déclenchez-le via `session.reload()`, et consultez l’état transactionnel avec `session.reloadStatus()` (`Session.ReloadState` : `NONE`, `REJECTED`, `PENDING`, `ROLLED_BACK`, `APPLIED`, `APPLIED_WITH_ERRORS`, `RESET_REQUIRED`).
- **Paquets et applications** : Utilisez `ScriptPackage` (`.vsapp` / `.vslib`) avec `session.loadPackage`, `session.reloadPackage` et `session.buildPackage`, ou chargez une application avec `session.loadApplication(Path, ApplicationServices)` (les chemins du JSON d’options `ApplicationServices` doivent être absolus).

## Outils source et AOT (`VeroScriptJavaTools`)

L’archive hôte `VeroScriptJavaTools` (`veroscript-java-tools-<version>.jar`, classe principale `org.veroscript.tools.JavaTools`, sans dépendance Java externe) fournit trois sous-commandes indépendantes (`--help` et `--version` sont aussi pris en charge). Appelez une seule sous-commande par ligne ; pour plusieurs entrées `--classpath`, utilisez `;` sous Windows et `:` sous Linux/macOS :

```sh
# 1. frontend : analyser les déclarations Java 17 en modèle JSON
java -jar veroscript-java-tools-0.7.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen : générer bindings.json et <name>.java (--out <dir> obligatoire)
java -jar veroscript-java-tools-0.7.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile : produire le source VeroScript et <out>.map.json
java -jar veroscript-java-tools-0.7.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`** (`--out path`, `--classpath paths`) : Analyse les déclarations Java 17 prises en charge en un modèle sémantique JSON.
- **`bindgen`** (`--out dir` obligatoire, `--classpath paths`, `--package name`, `--name name`) : Génère `bindings.json` et `<name>.java` (par défaut `VeroScriptBindings`) dans `--out`.
- **`transpile`** (`--out path`, `--classpath paths`, `--entry class`, `--host-types qualified,names`) : Convertit le sous-ensemble Java pris en charge en source VeroScript (et écrit `<out>.map.json` lorsque `--out` est défini). Toute valeur `null` non prise en charge dans un contexte cible `String` échoue dès la transpilation avec le diagnostic `VSJT1001` à l'emplacement source Java et supprime la sortie script et source-map (`new String[n]` reste également rejeté ; les chaînes `String` normales et classes nullables restent prises en charge).

### Flux AOT natif Core en 3 étapes

Le flux AOT sépare la génération hôte, la compilation native cible et le chargement dans l'hôte Java. La distribution bureau fournit le JAR commun (`veroscript-java-<version>.jar`), le JAR natif par cible (`veroscript-java-<version>-<target>.jar`) et l'archive hôte `VeroScriptJavaAotGenerate` comme artefacts distincts vérifiés (`REL-06`).

1. **Générer les sources AOT sur l'hôte** (le dossier de sortie ne doit pas exister) :

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   Génère `generated.cpp`, `bootstrap.cpp`, `program.vsbc`, `program.vsapp`, `aot.json`, `VeroScriptAotApplication.java` et `CMakeLists.txt`.

2. **Compiler la bibliothèque native cible avec CMake** contre la chaîne d'outils cible et le SDK VeroScript correspondant (Core + ABI Interop `0x00000102`) :

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   Produit `VeroScriptJavaAotProgram.dll` (Windows), `libVeroScriptJavaAotProgram.so` (Linux) ou `libVeroScriptJavaAotProgram.dylib` (macOS).

3. **Charger la bibliothèque compilée et `program.vsapp` depuis l'hôte Java** :

```java
import java.nio.file.Path;
import org.veroscript.AotProgram;
import org.veroscript.Session;
import org.veroscript.VeroScriptException;

public final class AotHost {
	public static void main(String[] args) {
		try (Session session = new Session()) {
			AotProgram.loadApplication(
				session,
				Path.of("build/aot-build/libVeroScriptJavaAotProgram.so"),
				Path.of("build/aot-src/program.vsapp")
			).orThrow();
			session.run().orThrow();
		} catch (VeroScriptException error) {
			System.err.println("AOT execution failed: " + error.getMessage());
		}
	}
}
```

## Documentation associée

- [SDK Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/fr-FR/index.md)
- [Adaptateurs de langage](../../../../../../../Resources/Docs/User/fr-FR/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · **Français** · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
