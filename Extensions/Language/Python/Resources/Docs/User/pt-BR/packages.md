# Pacotes, reflexão e localização Python

## Pacotes

Consulte [SDK Interop — Pacotes e recarga a quente](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md#package-container-format).

`Package.from_file(path)` analisa um pacote do disco, e `package_kind`
identifica se é um pacote de aplicativo ou de biblioteca. A propriedade
`canonical_signed_bytes` retorna a sequência exata de bytes canônicos à qual
uma assinatura de publicador deve ser aplicada. Uma sessão pode carregar,
recarregar ou compilar pacotes por meio de `load_package`, `reload_package` e
`build_package_file`.

Um `Package` analisado é um snapshot imutável. Crie um novo objeto para ler
bytes diferentes; chamar `__init__` novamente gera `veroscript.Error`.

`Session.build_package_file` retorna os bytes do pacote e um `RunResult`:

```Python
from veroscript import Package, PackageKind, Session

with Session() as builder:
	data, result = builder.build_package_file(
		"main.vs",
		kind=PackageKind.APPLICATION,
		package_name="example",
		package_version=1,
		metadata={"build": b"release"},
	)
	if not result.success:
		raise RuntimeError(result.diagnostics)

package = Package(data)
with Session() as runner:
	loaded = runner.load_package(package)
	if loaded.success:
		runner.run()
```

`PackageKind.APPLICATION` cria um pacote de aplicativo executável;
`PackageKind.LIBRARY` cria um pacote de biblioteca. Um pacote analisado possui
seu handle nativo e pode sobreviver à sessão que criou seus bytes. A análise de
pacote valida a estrutura do contêiner, não a autenticidade do publicador.
Verifique a assinatura do publicador sobre os bytes canônicos assinados do
pacote antes de carregar dados não confiáveis.

## Reflexão e metadados de vinculação

`session.reflection()` retorna o JSON de reflexão em tempo de execução
decodificado em mapeamentos Python. `session.bindings()` retorna metadados para
vinculações de host registradas. Esses objetos descrevem declarações e metadados
de ferramentas; eles não são a implementação em tempo de execução dos tipos
correspondentes.

Sobreposições de código-fonte são úteis com reflexão e fluxos de trabalho de
editor:

```Python
with Session(source_overlays={
	"virtual/helper.vs": "export int Answer() { return 42; }",
}) as session:
	session.load_source(
		'import "helper.vs"; int main() { print(Answer()); return 0; }',
		"virtual/main.vs",
	)
	metadata = session.reflection()
```

## Referências de objetos

`enumerate_object_references(instance)` aceita um `Value` de objeto de script e deve ser chamado na thread criadora da sessão enquanto a sessão estiver ociosa. Ele retorna uma tupla de registros `ExternalReference`. Cada `kind` é `ExternalReferenceKind.SCRIPT_OBJECT` ou `ExternalReferenceKind.HOST_OBJECT`; cada `value` possui um wrapper `Value` clonado. Isso copia a referência preservando a identidade do objeto, não o grafo de objetos. A tupla e seus valores podem ser retidos após a enumeração e não são views emprestadas de callback. As regras normais de valor, sessão, descarte e thread ainda se aplicam.

## Localização de diagnósticos

```Python
from veroscript import available_languages, get_language, set_language

print(available_languages())
set_language("zh-CN")
print(get_language())
```

A seleção de idioma aplica-se a todo o processo. Os diagnósticos de runtime usam
o catálogo selecionado e recorrem ao texto autoritativo em inglês quando um
catálogo ou tradução está ausente. Use `merge_catalog_directory(directory,
override_existing=False)` para adicionar catálogos de aplicativo sem substituir
a árvore de catálogos do runtime.

## Compatibilidade e desempenho

`ABI_VERSION`, `RUNTIME_VERSION` e `CAPABILITIES` identificam o runtime nativo
carregado. Verifique as capacidades antes de depender de recursos opcionais como
pacotes, reflexão, valores de contêineres, diagnósticos JIT, recarga a quente ou
governança de execução. A governança de execução abrange limites cooperativos de
instruções/tempo, cancelamento e a política de capacidades da biblioteca padrão.

As estatísticas JIT expõem contadores de compilação, despacho, fallback,
orçamento e caminho rápido. O contador `direct_native_calls` registra chamadas
JIT com escopo de geração que alcançaram outra entrada nativa sem passar pela
ponte de valores da VM. Esses valores são evidência diagnóstica para uma sessão
específica, não uma promessa de ganho de velocidade fixo. Para medições, use uma
execução normal, uma carga de trabalho representativa, backend e entradas fixos
e um aquecimento controlado.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
