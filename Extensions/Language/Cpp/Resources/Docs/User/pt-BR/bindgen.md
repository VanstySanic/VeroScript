# BindGen C++

`VeroScriptCppBindGen` converte o subconjunto suportado de declarações C++ em um
Binding Catalog do VeroScript. O catálogo são metadados de compilador e ferramentas. Ele
não é uma implementação de runtime, e os stubs de callback gerados são stubs seguros de
catálogo em vez de thunks de invocação nativa; o adaptador de host ainda registra
as funções C++ reais.

## Entradas e saídas

O gerador fornece `GenerateBindings` para uma AST e
`GenerateBindingsFromSource`, `GenerateBindingsFromFile` e
`GenerateBindingsFromFiles` para entradas de código-fonte. `GenerateBindingProject` mescla
múltiplos arquivos e retorna:

- um `CatalogJson` autoritativo;
- `ApiReferences` opcionais por entrada para documentação humana;
- um `ManifestJson` determinístico;
- diagnósticos e um resultado `Succeeded()`.

`FBindGenOptions::bEmitApiReference` controla a referência de API opcional.
Catálogo, referências e manifesto são efetivados em uma única transação. Nomes base de
entrada em colisão recebem hashes de caminho determinísticos, de modo que a saída não depende
da ordem de varredura.

`FBindGenProjectLayout` nomeia o catálogo mesclado, o diretório de referências de API
e o manifesto do projeto. Mantenha o catálogo mesclado como autoritativo para entrada de
compilador e IDE; referências por entrada são visualizações de documentação e não substituem
o conjunto mesclado de declarações.

O manifesto do projeto usa estes campos estáveis:

```json
{
	"version": 1,
	"kind": "veroscript.cpp-binding-project",
	"catalogRole": "merged",
	"catalog": "bindings.json",
	"inputs": ["Include/Types.hpp"],
	"apiReferences": [
		{
			"input": "Include/Types.hpp",
			"path": "api/Types.vs.txt"
		}
	]
}
```

O catálogo mesclado é emitido uma única vez. Referências de API são visualizações opcionais
legíveis por humanos; suas entradas `input` e `path` descrevem a relação gerada.

## Uso por linha de comando

```powershell
VeroScriptCppBindGen Resources/Examples/BindingInput.hpp Resources/Examples/BindingExtras.hpp `
  --catalog build/BindingInput.bindings.json `
  --api-reference build/BindingInput.vs.txt
```

Para um catálogo em nível de projeto e um arquivo de referência por entrada:

```powershell
VeroScriptCppBindGen Include/Types.hpp Include/Api.hpp `
  --catalog build/bindings.json `
  --api-reference-dir build/api `
  --manifest build/bindings.manifest.json
```

O catálogo mesclado é a entrada autoritativa do compilador. Arquivos de referência de API
são para pessoas e documentação; não os compile como implementação.

As opções da CLI são `--catalog <output.json>` (obrigatório), `--api-reference
<output.vs.txt>` para uma referência, `--api-reference-dir <directory>` para uma
referência por entrada, `--manifest <output.json>` para o manifesto do projeto,
`--version` e `--help`. `--api-reference` e `--api-reference-dir` são
mutuamente exclusivas.

## Declarações preservadas e rejeitadas

O BindGen preserva nomes qualificados, identidade de enum e tipos subjacentes, tipos de
membro, construtores, operadores, métodos const, parâmetros `ref`/`const ref`,
aliases de tipo comuns e templates de alias com parâmetros de tipo. Padrões de alias são
rejeitados porque não são representáveis no esquema do catálogo. Ele aceita
expressões de enum inteiras e portáveis de caractere único usando agrupamento, enumeradores
anteriores, operadores unários, aritméticos, deslocamentos, bit a bit, booleanos, lógicos,
relacionais e de igualdade, com validação de intervalo verificada.

Atributos C++ em tipos, enums, enumeradores, campos, funções e parâmetros
são gravados em anotações estruturadas. Atributos sem escopo e os namespaces reservados
`veroscript::`/`vero::` são aceitos; namespaces de fornecedores não relacionados
devem ser mapeados ou são rejeitados. Atributos sem valor permanecem argumentos de sinalizador e
valores de atributo nomeados preservam o ciclo completo no catálogo.

Ele rejeita ponteiros brutos, referências de retorno, herança de host para host, membros
excluídos (`delete`), campos estáticos mutáveis, sobrecargas de métodos nomeados, funções livres
sobrecarregadas, argumentos padrão, variáveis globais livres, campos de referência,
funções livres de vinculação interna e valores de enum fora do intervalo subjacente
declarado. O catálogo são apenas metadados; o adaptador de host ainda deve
registrar as implementações nativas reais.

Consulte [Bindings de host](bindings.md) para a referência completa de campos do catálogo e
a fronteira de registro em tempo de execução.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/bindgen.md) · [de-DE](../de-DE/bindgen.md) · [es-ES](../es-ES/bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](../it-IT/bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
