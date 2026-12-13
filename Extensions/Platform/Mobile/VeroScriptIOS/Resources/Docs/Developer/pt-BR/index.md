# iOS — Documentação do desenvolvedor

O iOS gerencia o adaptador Objective-C/Objective-C++ e a integração estática do XCFramework. Mantenha o despacho de UI e o ciclo de vida da aplicação no adaptador/host; preserve a identidade dispositivo/simulador em cada fatia.

Responsabilidades compartilhadas de compilação embarcada, tempo de vida, saída de pacotes e localização são mantidas em [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/pt-BR/index.md).

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py ios --out-root dist/mobile/ios
```

O empacotamento iOS exige macOS/Xcode, três compilações de fatias e verificações de `LC_BUILD_VERSION`/CPU/iOS mínimo para cada objeto do arquivo compactado. Rejeite arquivos de macOS ou de plataforma mista. Vinculação real de aplicativo Objective-C/Swift, assinatura, segundo plano/retomada, cancelamento e medições de recursos permanecem etapas obrigatórias de lançamento.

[Documentação do usuário](../../User/pt-BR/index.md)

## Recursos móveis e localização

O inventário compartilhado de catálogos móveis, os caminhos de implantação e o procedimento de carregamento explícito são mantidos em [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/pt-BR/index.md#mobile-localization).

A propriedade de buffers de tradução, erros e manutenção de exportações são especificados em [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/pt-BR/abi-and-lifetime.md#localization-abi).

<a id="ios-acceptance-evidence"></a>

Mantenha evidências por identidade exata de código-fonte/artefato, versão do Xcode e do SDK, alvo de implantação, SO em tempo de execução e arquitetura de dispositivo/simulador. Compile `arm64` de dispositivo e `arm64`/`x86_64` de simulador separadamente com `CMAKE_SYSTEM_NAME=iOS` e o sysroot `iphoneos`/`iphonesimulator` correspondente; compilações embarcadas usam Interop estático. Valide os arquivos mesclados e o XCFramework antes de consumi-los em aplicações Objective-C++, Swift, C ABI e AOT estático. Verifique importações, ponte NSError/fábrica, recursos de bundle, reutilização de cache gravável, negação de recursos, cancelamento, análise/recuperação em pilha pequena, tempo de vida ARC e segundo plano/retomada em uma aplicação real. Uma fatia de dispositivo compilada não é execução em dispositivo físico; assinatura e capturas de tela de simulador não qualificam assinatura de dispositivo, Metal nativo nem desempenho. A compilação para o mínimo iOS 15.0 não comprova validação em tempo de execução no iOS 15. Mantenha recibos reais e diferenças de código-fonte em evidências temporárias, não em parágrafos datados nos manuais; recibos de simulador existentes nunca aprovam automaticamente uma compilação posterior.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
