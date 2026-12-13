# 11: Depuração e geração AOT

Este tutorial cobre duas tarefas de entrega: usar o depurador para inspecionar um script e escolher um destino AOT para um build autônomo ou nativo.

## Passo 1: prepare um script observável

```VeroScript
int calculate(int value)
{
	int result = value * 2;
	return result + 1;
}

int main()
{
	int input = 20;
	int output = calculate(input);
	print(output);
	return 0;
}
```

Salve como `debug_demo.vs` e verifique normalmente:

```powershell
veroscript --check debug_demo.vs
```

## Passo 2: inicie uma sessão de depuração DAP

O modo de entrada/saída padrão é adequado para um editor ou outro cliente de depuração iniciar e gerenciar:

```powershell
veroscript --debug debug_demo.vs
```

Para um cliente que se conecta por TCP:

```powershell
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 debug_demo.vs
```

Configure pontos de interrupção, execução passo a passo e inspeção de variáveis no cliente. A depuração usa o caminho de depuração da VM, portanto não use o comportamento durante a depuração como medição de desempenho para execução comum.

Defina pontos de interrupção de código-fonte em código ativo. Em um cliente DAP, envie-os com `setBreakpoints`. Um ponto de interrupção definido antes da inicialização fica pendente; depois que o programa carrega, o cliente recebe um evento `breakpoint` com `reason: "changed"` e o mesmo ID de ponto de interrupção. Use sempre o estado verificado e a linha retornados. Uma linha removida por `#if`, fora do código-fonte ou sem localização executável permanece não verificada.

## Passo 3: gere código-fonte AOT

Quando um script não precisa de carregamento dinâmico, escolha o destino de código-fonte gerado que corresponde ao host de implantação. C++17 é o padrão:

```powershell
veroscript aot debug_demo.vs -o generated.cpp
```

`generated.cpp` não é um executável vinculado. O projeto host ainda precisa de um compilador C++17 compatível e do suporte de runtime do VeroScript. Inspecione o arquivo gerado e compile-o no projeto de destino em vez de tentar executá-lo diretamente.

Para um programa Python autônomo, selecione Python explicitamente. O programa gerado requer CPython 3.11–3.15 e não carrega a VM do VeroScript:

```powershell
veroscript aot --target=python debug_demo.vs -o generated.py
python generated.py
```

Para um projeto C# gerado ou implantação NativeAOT, selecione C# e emita um pacote:

```powershell
veroscript aot --target=csharp debug_demo.vs --output-dir generated-csharp --bundle-name Demo
dotnet publish generated-csharp/Demo.csproj -c Release
```

Leia [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/aot.md) e [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/aot.md) para subconjuntos suportados e exclusões deliberadas. A conversão AOT falha com um diagnóstico quando o destino selecionado não pode preservar a semântica de uma construção.

## Escolhendo um modo

- Iteração rápida, hot reload e depuração interativa: VM ou o backend `mixed` padrão.
- Pontos de interrupção e inspeção de variáveis: `--debug`.
- Integração em um build nativo: use C++ AOT e verifique vinculações de host e comportamento de concorrência no projeto de destino.
- Código-fonte Python autônomo: use `--target=python` e teste com a versão Python de destino.
- Código-fonte .NET gerado ou NativeAOT: use `--target=csharp` e compile o pacote gerado.

## Exercícios

1. Defina um ponto de interrupção dentro de `calculate` e inspecione `input` e `result`.
2. Altere a entrada e compare a saída normal e de depuração.
3. Gere código-fonte C++ AOT para um script que usa arrays e confirme que o projeto de destino consegue compilá-lo.
4. Gere saída Python ou C# para o mesmo script e compare os diagnósticos de fronteira suportada de cada destino.

Consulte [Depuração](../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/debugging.md), [C++ AOT](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/aot.md), [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/aot.md) e [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/aot.md). Próximo: [Vinculações de host e integração de scripts](../advanced/12-host-bindings.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/toolchain/11-debugging-and-aot.md) · [de-DE](../../de-DE/toolchain/11-debugging-and-aot.md) · [es-ES](../../es-ES/toolchain/11-debugging-and-aot.md) · [fr-FR](../../fr-FR/toolchain/11-debugging-and-aot.md) · [it-IT](../../it-IT/toolchain/11-debugging-and-aot.md) · [ja-JP](../../ja-JP/toolchain/11-debugging-and-aot.md) · [ko-KR](../../ko-KR/toolchain/11-debugging-and-aot.md) · [pt-BR](11-debugging-and-aot.md) · [ru-RU](../../ru-RU/toolchain/11-debugging-and-aot.md) · [zh-CN](../../zh-CN/toolchain/11-debugging-and-aot.md) · [zh-TW](../../zh-TW/toolchain/11-debugging-and-aot.md)
