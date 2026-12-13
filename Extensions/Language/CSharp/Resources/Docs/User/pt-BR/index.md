# SDK C#

`VeroScriptCSharp` é o adaptador .NET compatível com NativeAOT para a ABI C estável
do VeroScript Interop. Ele fornece sessões gerenciadas, valores, callbacks,
vinculações do host, pacotes, reflexão, localização e diagnósticos JIT sem
duplicar o compilador ou a VM.

O pacote gerenciado tem como alvo aplicações que usam .NET 8 ou .NET 9. A biblioteca
nativa `VeroScriptInterop` é uma entrada de implantação confiável separada e deve
corresponder à arquitetura do processo. O código-fonte e os pacotes VeroScript não
dependem de C# ou .NET.

A ABI Interop atual é `0x00000102` (ABI 0.1.2). O adaptador gerenciado exige uma correspondência exata da versão da ABI. Verifique `VeroScriptRuntime.AbiVersion` antes de criar uma sessão e implante o pacote gerenciado e a biblioteca nativa Interop de versões correspondentes.

## Host mínimo

```CSharp
using System;
using VeroScript;

using var session = new VeroScriptSession(new()
{
	Print = Console.WriteLine,
	Diagnostic = Console.Error.WriteLine,
});
session.ApplyConfiguration(new VeroScriptConfiguration
{
	ExecutionBackend = VeroScriptExecutionBackend.Mixed,
});

var loaded = session.LoadSource("""
    int Add(int left, int right)
    {
        return left + right;
    }

    int main()
    {
        print(Add(20, 22));
        return 0;
    }
    """, "main.vs");
if (!loaded.Success)
{
	throw new VeroScriptException(VeroScriptStatus.EngineError, "load failed");
}

var run = session.Run();
if (!run.Success)
{
	throw new VeroScriptException(VeroScriptStatus.EngineError, "execution failed");
}
```

`VeroScriptSessionOptions.Print` recebe linhas de saída do script e `VeroScriptSessionOptions.Diagnostic` recebe linhas de diagnóstico. Ambos são opcionais. Consulte [ciclo de vida de callbacks durante o descarte](session.md#session-disposal).

## Mapa da documentação

- [Sessões e runtime](session.md): implantação, configuração, execução, diagnósticos, política JIT e threading.
- [Valores e propriedade](values.md): valores escalares, contêineres, visualizações emprestadas de callback e callables.
- [Vinculações do host](host-bindings.md): tipos nativos, funções, classes, protocolos, interceptação e callbacks de mutação.
- [Pacotes, reflexão e localização](packages.md): transferência de pacotes, fronteiras de confiança, metadados, serialização e catálogos.
- [C# AOT](aot.md): código-fonte C# gerado, bundles determinísticos, implantação NativeAOT e construções não suportadas.
- [Frontend C#](frontend.md): declarações semânticas baseadas em Roslyn e mapeamento de tipos.
- [C# BindGen](bindgen.md): Binding Catalogs, código-fonte de registro ao vivo, referências de API e pontes AOT.
- [Transpilador C#](transpiler.md): conversão semântica do subconjunto C# suportado para código-fonte VeroScript.

Use a referência da linguagem para a sintaxe do VeroScript. Este módulo documenta a
fronteira gerenciada em C# e as regras de ciclo de vida impostas pela ABI Interop.

- [Android e iOS / MAUI](mobile.md)

## Memória gerenciada

O runtime carregado deve anunciar `VeroScriptCapabilities.Memory`; runtimes compatíveis mais antigos lançam `NotSupportedException` antes de chamadas nativas ou fixação (pinning). Use `context.Memory` em callbacks e `session.Memory` enquanto estiver ocioso. Gerenciadores `Memory<byte>` personalizados devem suportar `Pin` e permitir `Unpin` na thread final de liberação; um registro que falha libera a fixação.

Operações de memória em callbacks e `GetArgumentAddress` devem ser executadas na thread gerenciada do callback; acesso entre threads relata `WrongThread`. Uma concessão (lease) pode ser descartada em outra thread após o término de seu uso.

API do host: `session.Memory` / `SetMemoryLimits`. Consulte a referência de [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md) para propriedade, cotas, expiração de visualizações e concessões.

- [Memória gerenciada a partir do host](memory.md)

## Idioma de diagnóstico das ferramentas de código-fonte

O frontend C# e as ferramentas C# BindGen/Transpiler atualmente emitem sua própria ajuda e diagnósticos em inglês; diagnósticos do Roslyn são capturados com cultura invariante. As CLIs do BindGen e do Transpiler não aceitam `--lang`. `--language-version` seleciona a versão da sintaxe C#, não o idioma de exibição. O idioma de diagnóstico do runtime nativo configurado por meio de `VeroScriptRuntime.CurrentLanguage` é uma configuração separada.

## variant

Consulte [SDK Interop — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#exported-value-lifetime).

```csharp
using var payload = new VeroScriptValue();
payload.Set(42);
using var box = session.CreateVariant("int", payload);
string type = box.VariantTypeName;
using var extracted = box.GetVariantValue();
```

Carregue uma aplicação com `VeroScriptSession.LoadApplication(absolutePath, optionsJson)` e verifique seu resultado antes de chamar `Run()`. Os caminhos nas opções do host devem ser absolutos. Siga o [contrato de carregamento de aplicações](../../../../../../../VeroScriptApplication/Resources/Docs/User/pt-BR/index.md) para configuração de ambiente, assinatura e confiança.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
