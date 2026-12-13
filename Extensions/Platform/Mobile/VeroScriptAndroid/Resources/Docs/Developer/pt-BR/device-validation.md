# Validação de alvo AAR Android

## Pré-requisitos e compilação

Esta fixture autônoma consome o AAR base compilado por meio de Java/JNI e Prefab C11/C++17; ela não compila um segundo Core. Seu APK de lançamento padrão ativa o R8 e usa uma chave de assinatura de depuração apenas para a fixture. Use Python 3.11+ e as versões fixadas de JDK, Gradle, SDK, NDK e CMake no [guia de compilação Android](index.md). Compile primeiro os artefatos correspondentes do SDK usando um novo diretório de saída. `--with-asmjit` também prepara o AAR JIT opcional.

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --with-asmjit --out-root dist/mobile/android-acceptance --gradle <Gradle-8.11.1-executable>
```

## Execução contra um alvo explícito

Inicie um emulador ou conecte um dispositivo com depuração habilitada e escolha seu serial exato em `adb devices`. Forneça o AAR base correspondente; o exemplo solicita explicitamente a ABI de instalação x86_64.

```text
python Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device/run.py --aar <absolute-base.aar> --sdk <Android-Sdk> --gradle <Gradle-8.11.1-executable> --java-home <JDK-17> --serial <adb-serial> --abi x86_64 --out <report-directory>
```

Adicione `--jit-aar <absolute-jit.aar>` para o backend opcional e os contadores de execução nativa controlada. Use `--abi arm64-v8a` para a fatia ARM64. `--page-size 4096` ou `--page-size 16384` verifica o tamanho de página nativo `sysconf` da Bionic; `--debug` seleciona a variante não minificada. Cubra a API 26 e versões posteriores e ambos os tamanhos de página. Use um diretório de saída separado para cada configuração. Habilite CheckJNI separadamente em um emulador de teste ao qualificar JNI.

## Resultados e escopo de aceitação

O executor desinstala/substitui apenas o aplicativo de teste declarado em [sua configuração de build](../../../../Resources/Tests/Device/build.gradle.kts) e seus dados, deixando o dispositivo/emulador selecionado em execução. Ele preserva o APK, os logs de comando, `commands.json` e `device-smoke.json`. Ele verifica o alinhamento ZIP de 16 KB do APK final, os resultados retornados dos casos e `INSTRUMENTATION_CODE: -1`; o código de saída do processo adb sozinho não é suficiente. Cada tentativa define inicialmente `acceptancePassed` como false. Ele só se torna true depois que todas as verificações, incluindo a ABI e o tamanho de página solicitados, forem aprovadas.

Os casos cobrem importações de recursos/nomes Unicode, saída UTF-8/NUL, arredondamento float32, orçamentos de memória/execução/saída, reutilização de cache, rejeição de recursos, recuperação, seleção explícita de backend, cancelamento, rejeição de execução concorrente, fechamento, localização e tempo de vida do catálogo AOT JNI. O caso de catálogo não executa código de negócio AOT gerado. Uma biblioteca ARM64 sob tradução nativa de emulador não qualifica hardware ARM64 físico; retenha a identidade real do dispositivo/emulador e os hashes dos artefatos junto com o relatório. Esta fixture não substitui aceitação de Python, C#, gráficos ou aplicação final.

A regressão somente em Python de tratamento de relatório abaixo simula comandos nativos. Ela valida a lógica do executor, não um runtime Android. A presença da fixture, uma verificação apenas no host ou uma compilação por si só não constitui aceitação no alvo.

```text
python -m unittest discover -s Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device -p test_run.py
```

<!-- docs-navigation -->

---

[Android](index.md) · [VeroScript](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/device-validation.md) · [de-DE](../de-DE/device-validation.md) · [es-ES](../es-ES/device-validation.md) · [fr-FR](../fr-FR/device-validation.md) · [it-IT](../it-IT/device-validation.md) · [ja-JP](../ja-JP/device-validation.md) · [ko-KR](../ko-KR/device-validation.md) · [pt-BR](device-validation.md) · [ru-RU](../ru-RU/device-validation.md) · [zh-CN](../zh-CN/device-validation.md) · [zh-TW](../zh-TW/device-validation.md)
