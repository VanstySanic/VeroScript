# CSharp — SDK móvel

Esta página destina-se aos mantenedores que compilam e publicam o SDK móvel C#. Use o mesmo `VeroScriptCSharp.csproj` e a mesma identidade de pacote `VeroScript.CSharp` para desktop e dispositivos móveis. Os alvos padrão são .NET 8/9; `VeroScriptIncludeMobile=true` adiciona ambos os alvos Android/iOS .NET 10. O Android exige API 26 com arm64-v8a/x86_64; o iOS exige 15.0 com dispositivo arm64 e simulador arm64/x86_64. O empacotamento com suporte móvel exige todos os quatro alvos gerenciados, workloads correspondentes e uma raiz nativa verificada completa.

`prepare-native.py` consome um AAR Android e o SDK estático `VeroScriptIOS.xcframework` desta revisão de código-fonte. Essas entradas contêm Core/C++/Interop. A aplicação C# não exige um SDK CPython nem o produtor móvel Python. Ela não usa o wrapper JNI Java nem um módulo JIT nativo. Prepare os arquivos em um novo diretório, valide-o e, em seguida, empacote.

## Preparação do SDK nativo

```sh
gradle --project-dir Extensions/Platform/Mobile/VeroScriptAndroid --no-daemon assembleRelease
python3 Resources/Tools/Packaging/package-veroscript-mobile.py ios \
  --cmake /path/to/cmake --out-root dist/mobile/ios
python3 Extensions/Language/CSharp/Resources/Tools/Mobile/prepare-native.py prepare \
  --android-aar Extensions/Platform/Mobile/VeroScriptAndroid/build/outputs/aar/VeroScriptAndroid-release.aar \
  --ios-sdk dist/mobile/ios --output dist/csharp-mobile/native
python3 Extensions/Language/CSharp/Resources/Tools/Mobile/prepare-native.py verify \
  dist/csharp-mobile/native
dotnet pack Extensions/Language/CSharp/VeroScriptCSharp/VeroScriptCSharp.csproj \
  -c Release -p:VeroScriptIncludeMobile=true \
  -p:VeroScriptMobileNativeRoot=/absolute/path/to/native \
  -o /absolute/path/to/mobile-nuget
```

Use o nome real do AAR gerado se o Gradle escolher um nome de arquivo diferente. O Android exige sua toolchain SDK/NDK/Gradle configurada; o iOS exige macOS e o Xcode completo. Os alvos gerenciados móveis exigem os workloads Android/iOS do .NET 10. `VeroScriptMobilePython` seleciona o interpretador de preparação caso ele não se chame `python3`. A preparação não baixa SDKs nem assina aplicações.

## Contratos de integração

A preparação verifica os cabeçalhos originais, a biblioteca padrão, os catálogos localizados, os avisos de redistribuição e o inventário SHA-256. Ela verifica a identidade/API do Android e o alinhamento ELF LOAD de 16 KB, mantendo `libVeroScriptInterop.so` e o `libc++_shared.so` correspondente para ambas as ABIs. Também audita objetos de arquivo estático iOS quanto à arquitetura de dispositivo/simulador e à versão mínima do sistema operacional. O SDK iOS exige Foundation/libc++. Diretórios de saída já existentes são rejeitados.

O NuGet importa `buildTransitive/VeroScript.CSharp.targets` automaticamente. Consumidores via `ProjectReference` de código-fonte devem importar esse arquivo de targets e fornecer `VeroScriptMobileNativeRoot`. Preserve as bibliotecas nativas e ativos Android, bem como `__Internal`, `NativeReference`, `ForceLoad` e a retenção gerada de `ReferenceNativeSymbol` no iOS. Após a resolução de referências, verifique o assembly real de vinculação iOS, incluindo referências transitivas; rejeite assemblies de vinculação desktop/Android. A biblioteca padrão e os catálogos são recursos da aplicação; o cache de bytecode usa um diretório gravável pertencente à aplicação.

O NuGet preserva o layout relativo da raiz preparada em `native/`, incluindo `android/<abi>`, `ios`, `assets` e `licenses`; não duplique esses componentes de caminho ao empacotar. Os targets do MSBuild reconhecem uma aplicação por meio de `OutputType=Exe` ou, no Android, por meio de `AndroidApplication=true` após a inferência do SDK. Mantenha ativa a seleção de bibliotecas nativas e ativos MAUI para aplicações Android cujo tipo de saída inferido seja `Library`, excluindo consumidores comuns de biblioteca de classes.

A instalação de recursos verifica rotas e resumos (digests), exige o caminho exato sensível a maiúsculas e minúsculas `stdlib/core.vs`, descarta streams e repara arquivos obsoletos em novas tentativas. A instalação pode deixar arquivos verificados após uma falha; tente novamente antes de executar. As sessões devem ser criadas, configuradas, usadas e descartadas em uma única thread de trabalho após a conclusão da instalação assíncrona de recursos. Selecione VM explicitamente. O pacote não fornece um JIT nativo.

[Integração de aplicações](../../User/pt-BR/mobile.md)

## Verificação de lançamento

Testes C# portáteis verificam perfis de importação dinâmica e estática `IOS` em relação ao manifesto nativo de exportação. Eles exercitam corrupção de recursos, travessia de caminhos, cancelamento, descarte de streams, reparo de arquivos obsoletos e instalação real da biblioteca padrão e de catálogos. Fixtures Python testam a preparação do SDK, a seleção de ativos MSBuild, RIDs/níveis de sistema operacional incompatíveis, matrizes de alvos incompletas e rejeição de assemblies iOS resolvidos. Esses são testes de host.

Antes de um lançamento móvel estável, compile e execute o exemplo MAUI em modo Release em emulador/dispositivo Android e simulador/dispositivo iOS. Inclua sistemas Android com páginas de 16 KB, alinhamento de dependências e ZIP de APK, assinatura/vinculação iOS, AOT/trimming, cancelamento, callbacks, importações de recursos e inicialização a frio. Registre as versões da toolchain, a inspeção do pacote e os resultados reais. O suporte móvel permanece experimental até que esses critérios de validação nas plataformas de destino sejam concluídos.

## Documentos de publicação

Pacotes móveis contêm arquivos funcionais, recursos de runtime e avisos legais. Eles omitem README, manuais e exemplos; obtenha a documentação de usuário integrada na distribuição separada de Resources. Os caminhos de recursos nativos e os requisitos de aceitação em dispositivo permanecem inalterados.

## Feed NuGet compartilhado de desktop e dispositivos móveis

O comando acima prepara o pacote `VeroScript.CSharp` com suporte móvel. Ao publicar a unidade CSharp em uma coleção desktop ou móvel, prepare um único feed canônico contendo todos os seis IDs de pacotes C# registrados e os arquivos `.nupkg` e `.snupkg` correspondentes. Selecione o feed com `VEROSCRIPT_CSHARP_PACKAGE_DIRECTORY`. Para reutilizar esse pacote com `package-veroscript-mobile-release.py`, passe o mesmo arquivo `VeroScript.CSharp` com suporte móvel por meio de `--csharp-package`. Reutilize exatamente esses bytes entre os alvos. As entradas completas do produtor e o exemplo são mantidos no [procedimento de publicação móvel](../../../../../../../Resources/Tools/Packaging/README.md#mobile-sdk-tooling).

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
