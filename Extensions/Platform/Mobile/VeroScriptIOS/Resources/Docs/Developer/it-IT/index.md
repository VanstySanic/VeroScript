# iOS — Documentazione per sviluppatori

iOS possiede l'adattatore Objective-C/Objective-C++ e l'integrazione statica XCFramework. Mantieni il dispatch dell'interfaccia utente e il ciclo di vita dell'applicazione nell'adattatore o nell'host; preserva l'identità dispositivo/simulatore in ogni slice.

Le responsabilità condivise per build embedded, ciclo di vita, output dei pacchetti e localizzazione sono mantenute in [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/it-IT/index.md).

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py ios --out-root dist/mobile/ios
```

L'impacchettamento iOS richiede macOS/Xcode, tre build di slice e controlli `LC_BUILD_VERSION`/CPU/versione minima iOS per ogni oggetto dell'archivio. Rifiuta gli archivi macOS o a piattaforma mista. Il collegamento effettivo di app Objective-C/Swift, la firma, background/ripresa, annullamento e misurazioni delle risorse restano gate di rilascio.

[Documentazione utente](../../User/it-IT/index.md)

## Risorse mobile e localizzazione

L'inventario condiviso dei cataloghi mobile, i percorsi di distribuzione e la procedura di caricamento esplicito sono mantenuti in [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/it-IT/index.md#mobile-localization).

La proprietà dei buffer di traduzione, gli errori e la manutenzione delle esportazioni sono specificati in [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/it-IT/abi-and-lifetime.md#localization-abi).

<a id="ios-acceptance-evidence"></a>

Mantieni evidenze per ciascuna identità esatta di sorgente/artefatto, versione di Xcode e SDK, deployment target, sistema operativo di runtime e architettura dispositivo/simulatore. Compila separatamente arm64 per dispositivo e arm64/x86_64 per simulatore con CMAKE_SYSTEM_NAME=iOS e il sysroot iphoneos/iphonesimulator corrispondente; le build embedded utilizzano Interop statico. Valida gli archivi uniti e l'XCFramework prima di utilizzarli da applicazioni Objective-C++, Swift, C ABI e AOT statico. Verifica import, bridging NSError/factory, risorse del bundle, riutilizzo della cache scrivibile, negazione delle capacità, annullamento, parsing/ripristino con stack ridotto, ciclo di vita ARC e background/ripresa in un'applicazione reale. Una slice compilata per dispositivo non equivale all'esecuzione su dispositivo fisico; la firma su simulatore e gli screenshot non qualificano la firma su dispositivo, Metal nativo o le prestazioni. La compilazione con target minimo iOS 15.0 non attesta la validazione a runtime su iOS 15. Conserva le ricevute effettive e le differenze dei sorgenti nelle evidenze temporanee, non come paragrafi di stato datati nei manuali; le ricevute esistenti su simulatore non approvano mai automaticamente una build successiva.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
