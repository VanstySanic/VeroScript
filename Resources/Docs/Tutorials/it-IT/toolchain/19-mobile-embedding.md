# 19: Eseguire uno script in un'applicazione mobile

Usare un SDK abilitato per mobile corrispondente in un'applicazione Android/iOS. L'applicazione deve già ospitare il CPython target o usare .NET 10 MAUI; i pacchetti desktop non forniscono binari nativi mobile. Queste integrazioni sono sperimentali.

[Python](../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/mobile.md) · [CSharp](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/mobile.md)

1. Seguire la guida del binding selezionato per distribuire le librerie native e installare le risorse della libreria standard e di localizzazione. Completare l'installazione delle risorse prima di creare una Session.

2. Su un singolo thread worker, caricare i cataloghi, selezionare la lingua, creare/configurare una Session VM, caricare `import "core.vs"; void main() { print(42); }`, verificare entrambi i risultati di caricamento ed esecuzione, raccogliere la callback di stampa e chiudere la Session. Restituire il `42` raccolto al thread UI.

3. Riprovare con `void main() { int x = ; }` e una lingua diversa dall'inglese. Mostrare la diagnostica e confermare che l'interfaccia utente resti reattiva. Ripristinare lo script valido, applicare limiti di esecuzione e validare l'applicazione finale firmata su ciascun target supportato.

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/toolchain/19-mobile-embedding.md) · [de-DE](../../de-DE/toolchain/19-mobile-embedding.md) · [es-ES](../../es-ES/toolchain/19-mobile-embedding.md) · [fr-FR](../../fr-FR/toolchain/19-mobile-embedding.md) · [it-IT](19-mobile-embedding.md) · [ja-JP](../../ja-JP/toolchain/19-mobile-embedding.md) · [ko-KR](../../ko-KR/toolchain/19-mobile-embedding.md) · [pt-BR](../../pt-BR/toolchain/19-mobile-embedding.md) · [ru-RU](../../ru-RU/toolchain/19-mobile-embedding.md) · [zh-CN](../../zh-CN/toolchain/19-mobile-embedding.md) · [zh-TW](../../zh-TW/toolchain/19-mobile-embedding.md)
