# Android — Documentação do desenvolvedor

O Android gerencia o adaptador Java/JNI e AAR/Prefab. Mantenha o despacho de UI e o ciclo de vida da aplicação no adaptador/host. O JNI usa arrays de bytes UTF-8 padrão e carregamento explícito de catálogo/seleção de idioma; exceções traduzidas não devem usar UTF-8 modificado do JNI. O smoke test JNI em desktop usa uma JVM real e um AssetManager de teste e não comprova aceitação em dispositivo Android.

Responsabilidades compartilhadas de compilação embarcada, tempo de vida, saída de pacotes e localização são mantidas em [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/pt-BR/index.md).

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --out-root dist/mobile/android
```

Compilações Android exigem JDK 17, Gradle 8.11.1, AGP 8.9.2, SDK 35, NDK 28.2.13676358 e CMake 3.31.6. Verifique ambos os arquivos JNI/Interop/libc++ de ABI, identidade Android/API e alinhamento ELF LOAD de 16 KB. Verificações em dispositivo/emulador, R8 e alinhamento ZIP do APK final continuam obrigatórias.

[Documentação do usuário](../../User/pt-BR/index.md)

## Recursos móveis e localização

O inventário compartilhado de catálogos móveis, os caminhos de implantação e o procedimento de carregamento explícito são mantidos em [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/pt-BR/index.md#mobile-localization).

A propriedade de buffers de tradução, erros e manutenção de exportações são especificados em [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/pt-BR/abi-and-lifetime.md#localization-abi).

[Validação de alvo AAR Android](device-validation.md)

O AAR base do Android compila explicitamente o suporte a Application (`VEROSCRIPT_BUILD_APPLICATION=ON`), inclusive em compilações somente embarcadas. Retenha `assets/veroscript/licenses/MINIZ-LICENSE.txt`, `JSON-LICENSE.txt` e `SHA256-LICENSE.txt` junto com LICENSE e os avisos do NDK. O verificador móvel exige esses arquivos; habilitar contêineres de aplicação não habilita o cliente de instalação de pacotes nem as ferramentas desktop.

<a id="jni-host-fixture"></a>

Para a fixture JNI desktop opcional, configure `VEROSCRIPT_TEST_ANDROID_JNI_HOST=ON`, `BUILD_TESTING=ON` e um JDK real via JAVA_HOME. Compile VeroScriptAndroidHostSmoke e execute a entrada CTest VeroScriptAndroidJniHostSmoke. Ela usa o adaptador JNI real e um AssetManager de teste para verificar UTF-8/NUL, importações, exceções, cancelamento e liberação sob `-Xcheck:jni`; ela não comprova resultado de ABI/API Android, APK ou dispositivo. A aceitação no alvo é mantida no [guia de dispositivo](device-validation.md).

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
