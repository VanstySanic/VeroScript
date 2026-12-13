# Android — Incorporação móvel experimental

O AAR experimental tem como alvo `arm64-v8a` e `x86_64`, API 26+, com VM e `c++_shared` do NDK. Adicione o AAR fornecido ao aplicativo e mantenha dependências nativas compatíveis. Ele inclui `assets/veroscript/stdlib`, cabeçalhos Prefab da C ABI e arquivos de licença; coloque os scripts da aplicação em `src/main/assets/scripts`. `scripts/helper.vs` mapeia para `/veroscript/scripts/helper.vs`. Crie/execute/feche em uma thread worker; mantenha a referência do motor para `requestCancel()`. `executeAsset` lê a entrada, ou use `execute(source, absoluteLabel)`. Cada execução tem estado novo; execução concorrente falha. `close()` aguarda e é repetível; não o chame de forma síncrona a partir do próprio callback do motor. Arrays de bytes UTF-8 preservam caracteres NUL/suplementares; verifique `outputTruncated`.

<a id="script-asset-labels"></a>

A biblioteca padrão do SDK detém rótulos virtuais sob `/veroscript/stdlib/`. Escolha uma raiz de recursos de aplicação separada, como `scripts`. Um recurso em `assets/veroscript/scripts/helper.vs` mapeia para `/veroscript/scripts/helper.vs`. Se caminhos de recursos distintos mapearem para o mesmo rótulo, ou um recurso de aplicação tentar usar um rótulo reservado, a construção do motor lança uma `IOException` com as informações do rótulo e caminho de recurso em conflito. Quando a raiz da aplicação se sobrepõe à árvore de recursos do SDK, os recursos do SDK são lidos apenas uma vez.

Importe o tipo [VeroScriptEngine](https://github.com/VanstySanic/VeroScript/blob/main/Extensions/Platform/Mobile/VeroScriptAndroid/src/main/java/com/vanstysanic/veroscript/android/VeroScriptEngine.java) do SDK. O fragmento de método a seguir executa em um worker e assume que um `context` Android está disponível.

```java
try (VeroScriptEngine engine = new VeroScriptEngine(context.getAssets(), "scripts"))
{
	VeroScriptEngine.Result result = engine.executeAsset("scripts/main.vs");
	// Inspect result.success, output, diagnostics and outputTruncated.
}
```

[Incorporação móvel experimental](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md)

## Localização móvel explícita

[Localização móvel explícita](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md)

## Limites de armazenamento gerenciado de bytes

O Android expõe esses orçamentos como os argumentos finais `maxBufferBytes` / `maxRetainedBytes` do construtor completo de `VeroScriptEngine`. O `long` do Java transporta o padrão de bits uint64; use contagens positivas de bytes para orçamentos comuns. Os padrões são 16 MiB / 32 MiB; zero significa ilimitado.

## Execução nativa controlada e AOT estático

Consulte [Incorporação móvel experimental — Execução nativa controlada e AOT estático](../../../../../VeroScriptMobile/Resources/Docs/User/pt-BR/index.md#mobile-jit-selection).

<a id="android-native-selection"></a>

O Android aceita `ExecutionBackend`, `jitBackendPath`, um catálogo `AotPrograms` criado pela aplicação e `aotProgramId`; use `executePackage` para aplicações geradas. A inicialização nativa usa `VeroScriptAndroid.h`. Catálogos retêm seus programas; o código de entrada gerado deve permanecer vinculado estaticamente, e IDs nunca contêm endereços de função.

## SDKs opcionais de P2P, DataChannel e GUI Móvel

- **P2P e DataChannel (`MOBILE-01`)**: O SDK móvel opcional P2P/DataChannel para Android distribui fatias nativas de 2 ABIs (`arm64-v8a` / `x86_64`) alinhadas a 16 KiB compatíveis com o SDK base do Android e a Bytecode VM.
- **GUI Móvel / RmlUi / App SDL3 (`MOBILE-03`)**: Aplicações GUI Android combinam as fatias nativas móveis RmlUi/SDL3 com os fontes do host Java `SDLActivity` do Android (`org.libsdl.app`) em um APK com alinhamento de página de 16 KiB. Validação de compilação cruzada, execução em emulador e execução em dispositivo físico são acompanhadas separadamente (`MOBILE-02`).

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
