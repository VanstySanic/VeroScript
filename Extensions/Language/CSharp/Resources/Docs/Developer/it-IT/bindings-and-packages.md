# Binding, pacchetti e compatibilità C#

## Modello di binding host

Le definizioni gestite rappresentano funzioni host, tipi host, membri, operatori,
annotazioni, valori enum, documentazione, parametri di tipo e callback di
protocollo. I protocolli dei tipi host possono includere clone, uguaglianza,
hashing e factory di sottoclassi. I template di tipi host generici vengono
istanziati tramite il contratto dei callback Interop e devono mantenere
l'identità del tipo utilizzata dal catalogo.

Il catalogo generato è composto da metadati. I callback di registrazione
collegano oggetti e funzioni gestite attive; un catalogo da solo non invoca
un metodo C#.

## Pacchetti

Le opzioni di compilazione del pacchetto includono il tipo di pacchetto, il nome
del pacchetto, la versione del pacchetto, i metadati host e la policy per le
informazioni di debug. Un pacchetto viene letto da byte, espone metadati e byte
canonici firmati, e viene eliminato esplicitamente. Il caricamento consuma il
modulo compilato solo quando la sessione accetta il pacchetto e la sua forma
di tipo/punto di ingresso.

## Compatibilità API

Il contratto API verificato costituisce il confine di compatibilità per tipi
gestiti pubblici, costruttori, proprietà, valori enum, firme dei callback e
framework di destinazione. Le modifiche al layout nativo devono essere
esaminate insieme a `VeroScriptInterop.h`. Una modifica al wrapper è incompleta
finché i test gestiti, il contratto API pubblico, la verifica del pacchetto e il
consumer dell'ABI nativa non rimangono coerenti.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/bindings-and-packages.md) · [de-DE](../de-DE/bindings-and-packages.md) · [es-ES](../es-ES/bindings-and-packages.md) · [fr-FR](../fr-FR/bindings-and-packages.md) · [it-IT](bindings-and-packages.md) · [ja-JP](../ja-JP/bindings-and-packages.md) · [ko-KR](../ko-KR/bindings-and-packages.md) · [pt-BR](../pt-BR/bindings-and-packages.md) · [ru-RU](../ru-RU/bindings-and-packages.md) · [zh-CN](../zh-CN/bindings-and-packages.md) · [zh-TW](../zh-TW/bindings-and-packages.md)
