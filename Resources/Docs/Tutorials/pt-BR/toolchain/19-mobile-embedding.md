# 19: Executar um script em um aplicativo móvel

Use um SDK habilitado para dispositivos móveis correspondente em um aplicativo Android/iOS. O aplicativo já deve hospedar o CPython de destino ou usar .NET 10 MAUI; pacotes desktop não fornecem binários nativos móveis. Essas integrações são experimentais.

[Python](../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/mobile.md) · [CSharp](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/mobile.md)

1. Siga o guia da vinculação selecionada para implantar bibliotecas nativas e instalar recursos de biblioteca padrão/localização. Conclua a instalação dos recursos antes de criar uma Session.

2. Em uma thread de trabalho, carregue os catálogos, selecione o idioma, crie/configure uma Session VM, carregue `import "core.vs"; void main() { print(42); }`, verifique os resultados de carregamento e execução, colete o callback de impressão e feche a Session. Retorne o `42` coletado para a thread de UI.

3. Tente novamente com `void main() { int x = ; }` e um idioma diferente do inglês. Mostre os diagnósticos e confirme que a UI permanece responsiva. Restaure o script válido, aplique limites de execução e valide o aplicativo final assinado em cada destino suportado.

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/toolchain/19-mobile-embedding.md) · [de-DE](../../de-DE/toolchain/19-mobile-embedding.md) · [es-ES](../../es-ES/toolchain/19-mobile-embedding.md) · [fr-FR](../../fr-FR/toolchain/19-mobile-embedding.md) · [it-IT](../../it-IT/toolchain/19-mobile-embedding.md) · [ja-JP](../../ja-JP/toolchain/19-mobile-embedding.md) · [ko-KR](../../ko-KR/toolchain/19-mobile-embedding.md) · [pt-BR](19-mobile-embedding.md) · [ru-RU](../../ru-RU/toolchain/19-mobile-embedding.md) · [zh-CN](../../zh-CN/toolchain/19-mobile-embedding.md) · [zh-TW](../../zh-TW/toolchain/19-mobile-embedding.md)
