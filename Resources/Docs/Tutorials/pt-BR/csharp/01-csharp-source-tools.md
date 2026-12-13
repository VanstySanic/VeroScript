# 01: Gerar artefatos de vinculação C#

Gere um catálogo de vinculação, uma referência de API, código-fonte de registro ativo e uma ponte AOT a partir das mesmas declarações gerenciadas. O frontend semântico analisa o código-fonte em tempo de build; ele não cria uma sessão de script.

Use ferramentas `veroscript-csharp-bindgen` e `veroscript` correspondentes no PATH, um diretório de lição gravável e um projeto host .NET compatível com o SDK selecionado. Execute todos os comandos a partir desse diretório. A geração produz entradas de build; compilar o host e registrar callbacks são etapas separadas.

A execução AOT abaixo usa o projeto `net8.0` gerado. Instale um .NET SDK capaz de compilar esse destino e um runtime .NET correspondente para executá-lo.

## Passo 1: prepare as entradas

Salve a declaração do host como `HostApi.cs`:

```csharp
public sealed class HostApi
{
	public static int Add(int left, int right)
	{
		return left + right;
	}
}
```

Salve o chamador como `app.vs`:

```VeroScript
int main()
{
	print(HostApi::Add(20, 22));
	return 0;
}
```

## Passo 2: gere o registro ativo

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--registration generated/Bindings.g.cs `
	--api-reference generated/Bindings.vs.txt
veroscript bindings validate generated/bindings.json
```

Espere `bindings.json`, `Bindings.g.cs` e `Bindings.vs.txt`. Compile o código-fonte de registro com o SDK gerenciado C# e o `HostApi.cs` original, e invoque sua entrada de registro gerada antes de carregar o script. O catálogo descreve a interface; ele não fornece callbacks em tempo de execução. Um host configurado executando este chamador imprime `42` e retorna zero.

No host VM configurado, invoque esta entrada gerada antes de carregar `app.vs`; `session` é a `VeroScriptSession` existente do host:

```csharp
VeroScript.GeneratedBindings.VeroScriptCSharpBindings.Register(session);
```

## Passo 3: gere uma ponte AOT

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--aot-bridge generated/Bindings.Aot.g.cs
veroscript aot --target=csharp app.vs `
	--binding-catalog generated/bindings.json `
	--output-dir generated/app --bundle-name App
```

Compile `HostApi.cs`, `Bindings.Aot.g.cs` e todas as unidades de aplicativo geradas no mesmo projeto .NET. A ponte faz chamadas gerenciadas diretas sem `VeroScriptInterop`. Mantenha as dependências de runtime do projeto gerado; a geração de código-fonte por si só não é um executável.

O arquivo gerado `generated/app/App.csproj` define `EnableDefaultCompileItems=false` e lista suas unidades geradas explicitamente. Adicione o `ItemGroup` abaixo dentro do elemento `Project` daquele projeto, mantendo os itens existentes. Os caminhos são relativos a `App.csproj`:

```xml
<ItemGroup>
	<Compile Include="../../HostApi.cs" />
	<Compile Include="../Bindings.Aot.g.cs" />
</ItemGroup>
```

Execute o aplicativo gerenciado a partir do diretório da lição. A saída esperada é `42`, com código de saída zero:

```powershell
dotnet run --project generated/app/App.csproj --configuration Release
```

Use `Bindings.Aot.g.cs` neste projeto AOT. `Bindings.g.cs` pertence ao host VM do passo 2. Regenerar o pacote substitui `App.csproj`; aplique novamente essas entradas adicionais após a regeneração.

## Passo 4: gere um projeto

Crie `Models/State.cs` com a declaração a seguir; mantenha `HostApi.cs` do passo 1:

```csharp
public enum HostState
{
	Ready,
	Done
}
```

```powershell
veroscript-csharp-bindgen HostApi.cs Models/State.cs `
	--catalog generated/bindings.json `
	--registration generated/Bindings.g.cs `
	--aot-bridge generated/Bindings.Aot.g.cs `
	--api-reference-dir generated/api `
	--manifest generated/bindings.manifest.json
```

Passe ambos os arquivos juntos e mantenha catálogo, registro, ponte, referências e manifesto da mesma execução. Declarações parciais/relacionadas são mescladas antes da saída. Arquivos com o mesmo nome base recebem sufixos estáveis de hash de caminho.

Se você recompilar o aplicativo AOT após esta etapa de geração de projeto, repita primeiro o comando AOT do passo 3 com o novo catálogo mesclado. Adicione suas entradas de projeto novamente, incluindo `<Compile Include="../../Models/State.cs" />`, antes de compilar. Mantenha o catálogo, a ponte, as declarações do host e o aplicativo gerado a partir do mesmo conjunto de entradas.

## Passo 5: verifique a fronteira

Compare os nomes e assinaturas de funções do catálogo com o código-fonte do host e inspecione a referência de API gerada. Declarações públicas são consideradas por padrão. Para selecionar tipos marcados, defina/use `[VeroScriptBinding]` e passe `--require-attribute`; `[VeroScriptIgnore]` exclui uma declaração. Assinaturas anuláveis, ponteiros ou específicas de adaptador não suportadas falham com diagnósticos. Use um wrapper explícito em vez de editar metadados gerados para ocultar uma incompatibilidade.

## Exercícios

1. Adicione uma propriedade somente leitura suportada e inspecione seu contrato gerado.
2. Defina um atributo de vinculação, marque um tipo e compare a saída com `--require-attribute`.
3. Explique qual host consome o registro ativo e qual consome a ponte AOT.
4. Adicione uma assinatura anulável não suportada, leia o diagnóstico e depois restaure a API suportada.

[Referência BindGen](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/bindgen.md) · [AOT C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/aot.md) · [Conversão de código-fonte C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/transpiler.md) · [Valores de runtime e propriedade](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/index.md)

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/csharp/01-csharp-source-tools.md) · [de-DE](../../de-DE/csharp/01-csharp-source-tools.md) · [es-ES](../../es-ES/csharp/01-csharp-source-tools.md) · [fr-FR](../../fr-FR/csharp/01-csharp-source-tools.md) · [it-IT](../../it-IT/csharp/01-csharp-source-tools.md) · [ja-JP](../../ja-JP/csharp/01-csharp-source-tools.md) · [ko-KR](../../ko-KR/csharp/01-csharp-source-tools.md) · [pt-BR](01-csharp-source-tools.md) · [ru-RU](../../ru-RU/csharp/01-csharp-source-tools.md) · [zh-CN](../../zh-CN/csharp/01-csharp-source-tools.md) · [zh-TW](../../zh-TW/csharp/01-csharp-source-tools.md)
