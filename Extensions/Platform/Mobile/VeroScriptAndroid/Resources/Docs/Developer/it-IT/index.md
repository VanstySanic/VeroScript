# Android — Documentazione per sviluppatori

Android possiede l'adattatore Java/JNI e AAR/Prefab. Mantieni il dispatch dell'interfaccia utente e il ciclo di vita dell'applicazione nell'adattatore o nell'host. JNI utilizza array di byte UTF-8 standard e caricamento esplicito del catalogo / selezione della lingua; le eccezioni tradotte non devono utilizzare l'UTF-8 modificato di JNI. Il test smoke JNI desktop usa una JVM reale e un AssetManager di test e non attesta l'accettazione su dispositivo Android.

Le responsabilità condivise per build embedded, ciclo di vita, output dei pacchetti e localizzazione sono mantenute in [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/it-IT/index.md).

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --out-root dist/mobile/android
```

Le build Android richiedono JDK 17, Gradle 8.11.1, AGP 8.9.2, SDK 35, NDK 28.2.13676358 e CMake 3.31.6. Verifica i file JNI/Interop/libc++ di entrambe le ABI, l'identità Android/API e l'allineamento ELF LOAD a 16 KB. Le verifiche su dispositivo/emulatore, R8 e l'allineamento ZIP dell'APK finale restano obbligatorie.

[Documentazione utente](../../User/it-IT/index.md)

## Risorse mobile e localizzazione

L'inventario condiviso dei cataloghi mobile, i percorsi di distribuzione e la procedura di caricamento esplicito sono mantenuti in [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/it-IT/index.md#mobile-localization).

La proprietà dei buffer di traduzione, gli errori e la manutenzione delle esportazioni sono specificati in [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/it-IT/abi-and-lifetime.md#localization-abi).

[Validazione del target AAR Android](device-validation.md)

L'AAR Android di base compila esplicitamente il supporto Application (`VEROSCRIPT_BUILD_APPLICATION=ON`), anche nelle build solo embedded. Conserva `assets/veroscript/licenses/MINIZ-LICENSE.txt`, `JSON-LICENSE.txt` e `SHA256-LICENSE.txt` insieme a LICENSE e alle note dell'NDK. Il verificatore mobile li richiede; abilitare i contenitori applicativi non abilita il client di installazione pacchetti né gli strumenti desktop.

<a id="jni-host-fixture"></a>

Per la fixture JNI desktop opzionale, configura `VEROSCRIPT_TEST_ANDROID_JNI_HOST=ON`, `BUILD_TESTING=ON` e un JDK reale tramite JAVA_HOME. Compila VeroScriptAndroidHostSmoke ed esegui la voce CTest VeroScriptAndroidJniHostSmoke. Usa l'adattatore JNI reale e un AssetManager di test per verificare UTF-8/NUL, import, eccezioni, annullamento e rilascio sotto `-Xcheck:jni`; non attesta un risultato ABI/API Android, APK o su dispositivo. L'accettazione sul target è mantenuta nella [guida per dispositivi](device-validation.md).

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
