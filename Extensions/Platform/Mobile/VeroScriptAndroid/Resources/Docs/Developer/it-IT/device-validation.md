# Validazione del target AAR Android

## Prerequisiti e compilazione

Questa fixture autonoma utilizza l'AAR di base compilato tramite Java/JNI e Prefab C11/C++17; non compila un secondo Core. Il suo APK di rilascio predefinito abilita R8 e usa una chiave di firma di debug solo per la fixture. Usa Python 3.11+ e le versioni fissate di JDK, Gradle, SDK, NDK e CMake indicate nella [guida alla compilazione Android](index.md). Compila prima gli artefatti SDK corrispondenti, utilizzando una nuova directory di output. `--with-asmjit` prepara anche l'AAR JIT opzionale.

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --with-asmjit --out-root dist/mobile/android-acceptance --gradle <Gradle-8.11.1-executable>
```

## Esecuzione su un target esplicito

Avvia un emulatore o collega un dispositivo con debug abilitato, quindi scegli il suo seriale esatto da `adb devices`. Fornisci l'AAR di base corrispondente; l'esempio richiede esplicitamente l'ABI di installazione x86_64.

```text
python Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device/run.py --aar <absolute-base.aar> --sdk <Android-Sdk> --gradle <Gradle-8.11.1-executable> --java-home <JDK-17> --serial <adb-serial> --abi x86_64 --out <report-directory>
```

Aggiungi `--jit-aar <absolute-jit.aar>` per il backend opzionale e i contatori di esecuzione nativa governata. Usa `--abi arm64-v8a` per la slice ARM64. `--page-size 4096` o `--page-size 16384` verifica la dimensione di pagina nativa Bionic `sysconf`; `--debug` seleziona la variante non minificata. Copri API 26 e versioni successive ed entrambe le dimensioni di pagina. Usa una directory di output separata per ciascuna configurazione. Abilita CheckJNI separatamente su un emulatore di test durante la qualifica JNI.

## Risultati e ambito di accettazione

Il runner disinstalla/sostituisce solo l'applicazione di test dichiarata nella [sua configurazione di build](../../../../Resources/Tests/Device/build.gradle.kts) e i relativi dati, lasciando in esecuzione il dispositivo/emulatore selezionato. Conserva l'APK, i log dei comandi, `commands.json` e `device-smoke.json`. Verifica l'allineamento ZIP a 16 KB dell'APK finale, i risultati dei casi restituiti e `INSTRUMENTATION_CODE: -1`; il solo codice di uscita del processo adb non è sufficiente. Ogni tentativo imposta inizialmente `acceptancePassed` su false. Diventa true solo dopo il superamento di tutti i controlli, inclusi l'ABI richiesta e la dimensione di pagina.

I casi coprono importazione di asset/nomi Unicode, output UTF-8/NUL, arrotondamento float32, budget di memoria/esecuzione/output, riutilizzo della cache, rifiuto di capacità, ripristino, selezione esplicita del backend, annullamento, rifiuto di esecuzione concorrente, chiusura, localizzazione e durata del catalogo AOT JNI. Il caso del catalogo non esegue codice applicativo AOT generato. Una libreria ARM64 sotto traduzione nativa dell'emulatore non qualifica hardware ARM64 fisico; conserva l'identità effettiva del dispositivo/emulatore e gli hash degli artefatti insieme al report. Questa fixture non sostituisce l'accettazione di Python, C#, grafica o dell'applicazione finale.

Il test di regressione solo Python per la gestione dei report riportato di seguito simula i comandi nativi. Valida la logica del runner, non un runtime Android. La presenza della fixture, una verifica solo su host o una sola compilazione non costituiscono accettazione sul target.

```text
python -m unittest discover -s Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device -p test_run.py
```

<!-- docs-navigation -->

---

[Android](index.md) · [VeroScript](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/device-validation.md) · [de-DE](../de-DE/device-validation.md) · [es-ES](../es-ES/device-validation.md) · [fr-FR](../fr-FR/device-validation.md) · [it-IT](device-validation.md) · [ja-JP](../ja-JP/device-validation.md) · [ko-KR](../ko-KR/device-validation.md) · [pt-BR](../pt-BR/device-validation.md) · [ru-RU](../ru-RU/device-validation.md) · [zh-CN](../zh-CN/device-validation.md) · [zh-TW](../zh-TW/device-validation.md)
