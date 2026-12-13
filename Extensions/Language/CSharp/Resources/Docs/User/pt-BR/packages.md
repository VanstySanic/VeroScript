# Pacotes, reflexão e localização em C#

## Propriedade e confiança de pacotes

Consulte [SDK Interop — Pacotes e recarregamento a quente](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#package-container-format).

`VeroScriptPackage` analisa um pacote de aplicação ou biblioteca e expõe seu tipo, nome,
versão, metadados e bytes canônicos assinados. `GetMetadata()` retorna registros de
metadados proprietários, `HasCompiledModule` informa se o pacote analisado ainda pode
transferir seu módulo compilado e `GetCanonicalSignedBytes()` retorna os bytes cobertos por
uma assinatura do publicador. A análise valida o formato do contêiner, não a autenticidade do
publicador:

```CSharp
using var package = VeroScriptPackage.Read(packageBytes);
Console.WriteLine(package.Name);
Console.WriteLine(package.GetCanonicalSignedBytes().Length);

var loaded = session.LoadPackage(package);
```

Um `LoadPackage` ou `ReloadPackage` bem-sucedido transfere o módulo compilado para a sessão.
Os metadados do pacote e os bytes canônicos continuam legíveis, mas a mesma instância de
pacote não pode transferir seu módulo compilado uma segunda vez. Analise os bytes originais
novamente quando outra transferência for necessária. Verifique a assinatura do publicador
sobre `GetCanonicalSignedBytes()` antes de carregar um pacote não confiável.

`BuildPackageFile` retorna bytes de pacote e um `VeroScriptRunResult`. As opções de pacote
controlam o tipo (aplicação/biblioteca), o nome, a versão, os metadados e se as informações
de depuração são removidas.

## JSON de reflexão e vinculação

`ExportReflectionJson()` retorna metadados para módulos de script carregados.
`ExportBindingsJson()` retorna metadados de vinculações do host registradas. Esses documentos
JSON destinam-se a ferramentas e inspeção; eles não substituem a API gerenciada tipada de
registro.

Os dados de reflexão podem incluir informações de módulo, tipo, campo, método, função, global,
enum e anotação. Descritores de vinculação usam argumentos de tipo recursivos; não infira os
tipos de chave/valor de um contêiner a partir de um nome de exibição legado.

## Localização

`VeroScriptRuntime.CurrentLanguage` seleciona o idioma de diagnóstico em escopo de processo.
Use `GetAvailableLanguagesJson()` para preencher um seletor de idioma e carregue ou mescle
catálogos por meio de `VeroScriptRuntime.LoadCatalogDirectory` ou
`VeroScriptRuntime.MergeCatalogDirectory`. O primeiro substitui a raiz do catálogo; o segundo
mescla catálogos da aplicação e pode, opcionalmente, sobrescrever entradas existentes.
Diagnósticos de runtime mantêm IDs de mensagem estáveis e argumentos de espaço reservado;
`FormatDiagnostic` usa o catálogo selecionado para produzir o texto de exibição.

```CSharp
using System.Text.Json;

foreach (var language in JsonSerializer.Deserialize<string[]>(
	VeroScriptRuntime.GetAvailableLanguagesJson()) ?? [])
	Console.WriteLine(language);
VeroScriptRuntime.CurrentLanguage = "fr-FR";
```

Alterar o idioma é seguro entre threads no runtime nativo, mas um host deve definir quando
uma alteração de idioma em escopo de processo é permitida para que operações concorrentes de
interface do usuário não misturem idiomas. Verificações de argumentos ou ciclo de vida do SDK
podem lançar exceções em inglês; a seleção de idioma aplica-se aos diagnósticos do runtime.

## Capacidades e compatibilidade

Verifique `VeroScriptRuntime.Capabilities` antes de usar pacotes opcionais, recarregamento a
quente, vinculações, reflexão, interceptação, callbacks de mutação, enumeração de contêineres,
callables retidos, tipos genéricos do host, serialização, governança de execução ou
diagnósticos JIT. A governança de execução cobre limites cooperativos de instruções/tempo,
cancelamento e a política de capacidades da biblioteca padrão.
`VeroScriptRuntime.AbiVersion` deve corresponder exatamente à ABI do adaptador `0x00000102` (0.1.2). Implante o pacote gerenciado, a biblioteca nativa Interop e os catálogos de runtime de versões correspondentes.

Consulte [Valores e propriedade em C# — Valores emprestados e callables](values.md#managed-call-lifetime).

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
