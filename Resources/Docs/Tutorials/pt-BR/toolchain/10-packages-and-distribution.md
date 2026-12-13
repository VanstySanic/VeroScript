# 10: Compilando pacotes e distribuindo um aplicativo

Quando um script se torna um programa entregável, empacote-o como um aplicativo ou uma biblioteca. `.vsapp` destina-se à execução, enquanto `.vslib` destina-se a ser importado por outro script.

## Passo 1: crie um módulo de biblioteca

Crie `package_library.vs`:

```VeroScript
export enum class OperationKind
{
	Add
};

export int calculate(int left, int right)
{
	return left + right;
}
```

Apenas declarações exportadas tornam-se parte da API da biblioteca. Compile e inspecione a biblioteca:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
veroscript package inspect DemoLibrary.vslib
```

## Passo 2: crie o ponto de entrada do aplicativo

Crie `package_app.vs`:

```VeroScript
#ifdef VERO_USE_BINARY_PACKAGE
import "DemoLibrary.vslib";
#else
import "package_library.vs";
#endif

int main()
{
	print(calculate(20, 22));
	return 0;
}
```

Compile e execute o aplicativo:

```powershell
veroscript -D VERO_USE_BINARY_PACKAGE --emit-package DemoApp.vsapp package_app.vs
veroscript package inspect DemoApp.vsapp
veroscript DemoApp.vsapp
```

O comando final imprime `42`. Se você alternar versões do Runtime, recompile `DemoLibrary.vslib` e `DemoApp.vsapp` com o Runtime selecionado antes de executar o aplicativo novamente.

O pacote do aplicativo contém seu ponto de entrada e dependências, portanto o pacote da biblioteca de origem não precisa ficar ao lado dele em tempo de execução. `package_app.vs` importa o módulo de código-fonte por padrão; `-D VERO_USE_BINARY_PACKAGE` alterna para o `DemoLibrary.vslib` gerado, que portanto precisa estar disponível durante a compilação do aplicativo.

## Passo 3: revise a fronteira pública

Uma função não exportada pode ser usada dentro do código-fonte da própria biblioteca, mas scripts consumidores não podem chamá-la. Antes de publicar um pacote, verifique:

1. Apenas os tipos e funções pretendidos estão exportados.
2. Tipos de parâmetros, tipos de retorno e valores de enum são estáveis.
3. A versão do pacote é compatível com o runtime e as vinculações de destino.
4. `package inspect` foi executado nos arquivos gerados.

Os exemplos distribuídos incluem um fluxo completo de pacotes em [`examples/package/README.md`](../../../../../VeroScript/Resources/Scripts/examples/package/README.md), [`package_library.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_library.vs) e [`package_app.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_app.vs).

## Exercícios

1. Adicione uma função exportada `subtract`.
2. Remova `export` e observe o erro de compilação do aplicativo.
3. Defina uma versão de pacote e registre o comando exato de build usado para lançamento.

Consulte [Pacotes e distribuição](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/packages.md). Próximo: [Depuração e geração AOT](11-debugging-and-aot.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/toolchain/10-packages-and-distribution.md) · [de-DE](../../de-DE/toolchain/10-packages-and-distribution.md) · [es-ES](../../es-ES/toolchain/10-packages-and-distribution.md) · [fr-FR](../../fr-FR/toolchain/10-packages-and-distribution.md) · [it-IT](../../it-IT/toolchain/10-packages-and-distribution.md) · [ja-JP](../../ja-JP/toolchain/10-packages-and-distribution.md) · [ko-KR](../../ko-KR/toolchain/10-packages-and-distribution.md) · [pt-BR](10-packages-and-distribution.md) · [ru-RU](../../ru-RU/toolchain/10-packages-and-distribution.md) · [zh-CN](../../zh-CN/toolchain/10-packages-and-distribution.md) · [zh-TW](../../zh-TW/toolchain/10-packages-and-distribution.md)
