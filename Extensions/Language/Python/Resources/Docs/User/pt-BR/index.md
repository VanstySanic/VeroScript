# SDK Python

`VeroScriptPython` é o adaptador CPython para a VeroScript Interop ABI. Ele
permite que um aplicativo Python carregue e execute VeroScript, chame funções de
script, exponha callbacks e classes Python tipados, inspecione metadados e
trabalhe com pacotes e valores sem usar tipos privados do runtime C++.

O pacote suporta execução VM, mixed e JIT; diagnósticos estruturados; valores
escalares e de contêineres tipados; funções e classes de host; sobreposições de
código-fonte; recarga a quente; política e estatísticas JIT; reflexão; operações
de pacote; chamáveis retidos; serialização externa; eventos de mutação; e
localização.

## Instalação e limite de tempo de execução

Instale a wheel publicada com:

```text
python -m pip install veroscript
```

A extensão exige que a Interop ABI nativa corresponda exatamente: `0x00000102` (0.1.2). Uma incompatibilidade gera `ImportError` ao importar `veroscript`. Mantenha as bibliotecas nativas da wheel juntas; não substitua sua biblioteca Interop pela de outro lançamento. Após uma importação bem-sucedida, `veroscript.ABI_VERSION` informa a ABI e `veroscript.RUNTIME_VERSION` informa a versão do runtime.

A wheel contém a extensão Python, a biblioteca Interop correspondente, os
catálogos de runtime, as informações de tipo e os arquivos da biblioteca padrão.
O runtime Python é fornecido pelo aplicativo host. A extensão nativa é
específica para a versão menor do CPython, portanto instale uma wheel
correspondente à versão e arquitetura do Python em execução.

O pacote é tipado: `py.typed` e o contrato nativo `_veroscript.pyi` estão
incluídos para verificadores de tipo estáticos. Callbacks Python de host
readquirem o GIL; exceções de callback são relatadas como `CallbackError` em vez
de desenrolar pela C ABI.

As wheels publicadas suportam CPython 3.11–3.15 padrão com o GIL habilitado;
interpretadores de depuração e free-threaded não são suportados. Escolha uma
wheel correspondente ao seu sistema operacional, arquitetura do processo e versão
menor do CPython. Wheels Linux retêm sua compatibilidade nativa de plataforma;
não assuma que uma wheel compilada em outra distribuição Linux funcionará na
sua.

O módulo nativo em um arquivo ou instalador do SDK Python corresponde apenas à
versão menor do CPython usada para esse pacote. Para usar outra versão menor
suportada, instale a wheel correspondente no ambiente desse interpretador.

## Execução mínima

```Python
from veroscript import Backend, Session

source = """
int main(string[] args)
{
	print("arguments={}", len(args));
	return 0;
}
"""

with Session(backend=Backend.MIXED, script_args=("one", "two")) as session:
	result = session.load_source(source, "main.vs")
	if not result.success:
		raise RuntimeError(result.diagnostics)
	result = session.run()
	if not result.success:
		raise RuntimeError(result.diagnostics)
```

## Mapa da documentação

- [Sessões e execução](session.md): configuração, carregamento, chamadas, resultados, backends, política JIT, recarga a quente e threading.
- [Valores e contêineres](values.md): valores escalares, contêineres tipados, canais, propriedade e chamáveis retidos.
- [Vinculações de host](host-bindings.md): funções tipadas, decoradores, classes Python, callbacks e tratamento de mutações.
- [Pacotes, reflexão e localização](packages.md): pacotes, metadados, reflexão, serialização, referências e catálogos de idioma.
- [Python AOT](aot.md): geração Python autônoma, pacotes de código-fonte, semântica suportada e exclusões deliberadas.
- [Front-end Python](frontend.md): análise estática de Python tipado e AST de declarações.
- [Python BindGen](bindgen.md): declarações Python tipadas para Binding Catalog v1 e artefatos de projeto.
- [Transpilador Python](transpiler.md): conversão estrita de código-fonte Python tipado para VeroScript validado.

A referência da linguagem continua sendo a fonte da verdade para a sintaxe e a
semântica do VeroScript. Este módulo documenta o limite com o Python e não
transforma sintaxe Python em sintaxe VeroScript.

[Python no Android e iOS](mobile.md)

## Memória gerenciada

API de host: `session.memory` / `current_memory()` / `set_memory_limits`. Consulte a referência de [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md) para propriedade, cotas, expiração de views e leases.

- [Memória gerenciada a partir do host](memory.md)

## variant

Consulte [SDK Interop — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#exported-value-lifetime).

```python
from veroscript import Session, Value
with Session() as session:
	payload = Value(42, kind="int32")
	box = session.variant("int", payload)
	assert box.variant_has_value()
	assert box.variant_type_name() == "int"
	extracted = box.variant_get()
	assert extracted.value == 42
```

Carregue um aplicativo com `Session.load_application(absolute_path, options=...)` e verifique seu resultado antes de chamar `run()`. Os caminhos nas opções do host devem ser absolutos. Siga o [Contrato de carregamento de aplicativos](../../../../../../../VeroScriptApplication/Resources/Docs/User/pt-BR/index.md) para configuração de ambiente, assinatura e confiança.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
