# iOS — Incorporação móvel experimental

O XCFramework estático experimental tem como alvo iOS 15+, `arm64` de dispositivo e `arm64`/`x86_64` de simulador. Importe `VeroScriptIOS` e vincule Foundation/libc++; não o incorpore como framework dinâmico. Preserve a hierarquia `assets/stdlib` no bundle do aplicativo e verifique as URLs de recursos. `VSMConfiguration` copia configurações e `sourceResources`; recrie o motor para atualizações. Use rótulos absolutos de arquivo correspondentes às importações e um cache gravável de propriedade do aplicativo, nunca o bundle somente leitura. Execute em uma fila worker; o ARC deve manter o motor vivo durante execute/cancel. Cada chamada cria um estado novo; cancele e aguarde a conclusão antes de liberá-lo. `outputUTF8`/`diagnosticsUTF8` são `NSData`, preservam NUL e podem terminar no meio de um caractere quando truncados. Este SDK permanece experimental. Verifique a integração da sua aplicação nos simuladores e dispositivos físicos pretendidos antes da implantação.

[Incorporação móvel experimental](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md)

## Localização móvel explícita

[Localização móvel explícita](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md)

## Limites de armazenamento gerenciado de bytes

`VSMConfiguration.maxBufferBytes` limita um buffer gerenciado de bytes; `VSMConfiguration.maxRetainedBytes` limita o armazenamento de respaldo retido. Seus padrões são 16 MiB e 32 MiB respectivamente; zero desativa o limite correspondente. Defina-os antes de criar `VSMEngine`; o motor copia sua configuração.

## Execução nativa controlada e AOT estático

Consulte [Incorporação móvel experimental — Execução nativa controlada e AOT estático](../../../../../VeroScriptMobile/Resources/Docs/User/pt-BR/index.md#mobile-jit-selection).

Consulte [Incorporação móvel experimental — Execução nativa controlada e AOT estático](../../../../../VeroScriptMobile/Resources/Docs/User/pt-BR/index.md#mobile-core-aot).

<a id="ios-native-selection"></a>

No iOS, crie um programa por meio de `VSMAotProgram.programWithFactory:error:` e configure `VSMConfiguration.aotPrograms` / `aotProgramId`; execute o pacote gerado com `executePackage`. Catálogos retêm seus programas; o código de entrada deve permanecer vinculado estaticamente, e IDs nunca contêm endereços de função. `VSMAotProgramFactory` recebe ponteiros de saída não nulos cujos destinos de programa/erro podem ser nulos. A fábrica retorna `vs_interop_status`; o método Objective-C retorna um programa anulável e pode fornecer um NSError por meio do parâmetro de erro opcional. Verifique o programa retornado antes de usá-lo; se for nil, inspecione o NSError quando uma saída de erro tiver sido fornecida.

## Recursos de bundle e execução

<a id="ios-application-resources"></a>

Para uma aplicação compilada, use a CLI desktop correspondente para criar o contêiner público `.vsapp`. Empacote-o com o aplicativo e passe seus bytes como `NSData` para `executePackage:fileLabel:error:` na fila worker. Use um rótulo de arquivo absoluto. Consulte [Pacotes e distribuição](../../../../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/packages.md).

Vincule o `VeroScriptIOS.xcframework` estático com Foundation/libc++; seu módulo também expõe `VeroScriptInterop.h` para consumidores da C ABI. Copie a biblioteca padrão sem achatar seus diretórios. No exemplo, `stdlibURL` é a URL verificada desse diretório implantado e `cacheURL` é um diretório existente, gravável e de propriedade do aplicativo. Chame em uma fila worker do host. O motor copia a configuração, incluindo `sourceResources`; rótulos virtuais absolutos devem corresponder às importações. Recrie o motor quando os recursos mudarem.

```objc
@import VeroScriptIOS;

// Call on a host worker queue after validating both URLs.
static VSMExecutionResult* RunExample(NSURL* stdlibURL, NSURL* cacheURL, NSError** error)
{
	VSMConfiguration* config = [VSMConfiguration new];
	config.stdlibDirectory = stdlibURL.path;
	config.cacheDirectory = cacheURL.path;
	VSMEngine* engine = [[VSMEngine alloc] initWithConfiguration:config error:error];
	if (!engine)
	{
		return nil;
	}
	NSData* source = [@"void main(){print(42);}" dataUsingEncoding:NSUTF8StringEncoding];
	return [engine executeSource:source fileLabel:@"/veroscript/scripts/main.vs" error:error];
}
```

Para esse código-fonte, um resultado bem-sucedido tem `success == YES`, código de saída 0 e bytes `outputUTF8` `0x34 0x32 0x0A`. Um resultado nil é uma falha de API: inspecione o NSError quando solicitado. Um resultado não nil com `success == NO` transporta diagnósticos/informações de erro do script. Mantenha a saída como NSData quando preservar NUL ou um sufixo UTF-8 truncado for importante. Esses exemplos descrevem o comportamento esperado e não substituem a aceitação da aplicação.

## SDKs opcionais de P2P, DataChannel e GUI Móvel

- **P2P e DataChannel (`MOBILE-01`)**: O SDK móvel opcional P2P/DataChannel para iOS distribui um XCFramework estático de 3 fatias (`arm64` dispositivo, `arm64` simulador, `x86_64` simulador) compatível com `VeroScriptIOS` e a Bytecode VM.
- **GUI Móvel / RmlUi / App SDL3 (`MOBILE-03`)**: Aplicativos GUI iOS integram as fatias móveis RmlUi/SDL3 por meio do alvo host `VeroScriptIOSGuiApp`. Validação de compilação cruzada, execução no Simulador iOS e execução em dispositivo físico são acompanhadas separadamente (`MOBILE-02`).

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
