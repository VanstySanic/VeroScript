# Contrato de toolchain e pacotes Python

## Contrato estrito de ferramentas estáticas

O front-end relata `PYF0003` quando uma classe repete uma declaração de campo, valor de enum, propriedade ou método; apenas o único setter de propriedade correspondente é permitido. O Transpiler aceita `None` apenas como retorno de chamável, exige que todo construtor declare `-> None`, exige que um receptor de instância seja um `self` posicional obrigatório e aceita apenas `@staticmethod` como decorador de método.

Antes da vinculação em tempo de execução, o BindGen também valida o Binding Catalog completo e os chamáveis Python reais. Ele rejeita construtores duplicados ou nomes de membros visíveis duplicados, assinaturas incompatíveis de campo/getter/setter, e construtores, funções, métodos e acessadores de propriedade cuja forma posicional obrigatória não corresponda exatamente ao catálogo. Essas falhas não registram vinculações parcialmente nem substituem artefatos gerados.

## Extensão nativa

`VeroScriptPython` é uma extensão CPython, não uma distribuição Python
incorporada. O CMake exige um interpretador CPython e `Development.Module` para
Python 3.11 a 3.15. A implementação selecionada deve ser CPython; outra
implementação Python é rejeitada em vez de produzir silenciosamente uma extensão
incompatível.

A extensão vincula `VeroScriptInterop`, usa o sufixo de ABI CPython da plataforma
e coloca a biblioteca Interop ao lado do pacote importável. O build também
implanta as árvores correspondentes `localization/` e `stdlib/` ao lado do pacote
para que testes e importações locais não exijam alterações globais em PATH ou
caminhos de biblioteca.

## Ferramentas e componentes

Os pacotes Frontend, BindGen, Transpiler e Python AOT são instalados como
componentes de ferramentas Python. Seus alvos CMake usam o interpretador
selecionado para testes e instalam caminhos relativos de site-packages para que
um prefixo preparado permaneça realocável. A wheel de runtime carrega a extensão
nativa, a biblioteca Interop, o código-fonte Python, as informações de tipo, a
biblioteca padrão e os ativos de Catalog.

## Verificação de lançamento

A validação de distribuição verifica a importabilidade, o posicionamento da
biblioteca nativa, a concordância de versão, o conteúdo do pacote, o
comportamento da wheel e da distribuição de código-fonte, e a matriz suportada de
interpretadores/plataformas. Um pacote que funciona apenas a partir da árvore de
código-fonte do repositório não é um artefato de lançamento válido.

## Publicação da matriz de wheels

A publicação comercial completa do Python deriva sua matriz de interpretadores de `Extensions/Language/Python/pyproject.toml`: `requires-python` e a seleção do `cibuildwheel` devem concordar, cobrindo atualmente CPython 3.11–3.15. Prepare todos os cinco interpretadores nativos para o SO e a arquitetura de destino; a descoberta usa comandos versionados e o inicializador `py` do Windows. A publicação completa no Windows aceita `-PythonExecutables`; o Unix aceita argumentos `--python-executable` repetidos. `VEROSCRIPT_PYTHON_EXECUTABLES` é uma lista alternativa, separada por `;` no Windows ou `:` no Unix. Versões ausentes, builds de depuração, interpretadores free-threaded e incompatibilidades de arquitetura falham na pré-verificação; interpretadores não são instalados automaticamente.

Execute o comando a seguir a partir da raiz do repositório para verificar o conjunto de interpretadores Windows x64 sem compilar. Selecione o destino correspondente ao host nativo; o ponto de entrada autônomo aceita argumentos `--python` repetidos para caminhos explícitos.

```text
python Resources/Tools/Packaging/build-veroscript-python-wheels.py --target win-x64 --check-interpreters
```

O pipeline cria uma distribuição de código-fonte e compila cada wheel a partir dela em um diretório separado de código-fonte/build. Cada wheel é instalada em um ambiente novo com o interpretador correspondente e, em seguida, verificada por todas as suítes de pacote instalado selecionadas por `Extensions/Language/Python/Resources/Tools/Packaging/test-wheel.py` e `pip check`. A publicação completa exige o conjunto completo de ABI de wheels, a distribuição de código-fonte, tags e identidades nativas consistentes e licenças empacotadas. `pythonWheelVersions` no manifesto comercial registra a matriz para auditorias sem checkout; publicação parcial de componentes permanece parcial. Selecionar Python ainda compila e valida essa matriz com `-SkipBuild` ou `--skip-build`.

O sdist Python é armazenado uma vez em `Release/Extensions/Language/Python/any/<version>/packages/`; wheels são selecionadas por suas tags reais de plataforma/ABI e só podem compartilhar um manifesto quando essas tags o justificarem. Índices de destino referenciam os manifestos de sdist e wheel juntos. Audite os membros reais do sdist em busca de caches `.cxx`, `.gradle` e `.externalNativeBuild` mesmo quando o checkout estiver limpo; eles são explicitamente excluídos em `pyproject.toml` e rejeitados pela verificação da distribuição de código-fonte. Mantenha os códigos-fonte, cabeçalhos, scripts de build, metadados e avisos legais necessários para compilar após extração isolada.

Módulos nativos de SDK/instalador retêm a única ABI CPython do build principal. Wheels Linux mantêm suas tags nativas reais; a matriz não estabelece compatibilidade `manylinux` ou `musllinux`.

## Manutenção de localização

Cada ferramenta Python possui seus catálogos `Resources/Localization/<culture>/`; apenas mensagens compartilhadas pertencem à área Python. A implantação os combina sem IDs `python_tools.*` duplicados. Os arquivos devem ser objetos JSON UTF-8 com IDs únicos e valores de string não vazios. Uma cultura corrompida é ignorada e a próxima cultura correspondente é tentada.

Catálogos em inglês definem os IDs de mensagem aceitos e o contrato de argumentos posicionais. Traduções podem reordenar `{0}`, `{1}` e outros argumentos numerados, mas devem preservar seu conjunto de índices; campos nomeados e acesso por atributo/índice não são suportados. Escape chaves literais como `{{` e `}}`. Modelos ausentes ou inválidos recorrem ao catálogo em inglês efetivo e depois ao inglês embutido caso a formatação falhe. Mantenha os testes de regressão de localização do Frontend e as verificações de implantação localizada passando antes da publicação.

JSON malformado, IDs de mensagem duplicados, valores não string ou em branco e UTF-8 inválido rejeitam a cultura afetada. IDs somente de tradução são ignorados.

<a id="python-package"></a>

O grupo Python possui o projeto PEP 517 em `Extensions/Language/Python/pyproject.toml`. A partir da raiz do repositório, os comandos abaixo compilam e auditam um candidato local de wheel/distribuição de código-fonte. A instalação a partir do checkout usa `python -m pip install ./Extensions/Language/Python`. As entradas nativas da distribuição de código-fonte são autocontidas; o build ainda precisa dos arquivos de desenvolvimento do CPython selecionado e do toolchain nativo. `VEROSCRIPT_PYTHON_INSTALL_DIR` é um destino de instalação relativo para que a preparação do CMake permaneça realocável. Execute `cibuildwheel` a partir da raiz do repositório ao produzir a matriz configurada de wheels; seus builds e o validador não fazem upload de lançamento. Os metadados de versão derivam de `VeroScriptVersion.h` e devem concordar com o runtime carregado.

```sh
python -m pip install build
python -m build Extensions/Language/Python --outdir .tmp/python-dist
python Extensions/Language/Python/VeroScriptPython/Resources/Tools/Packaging/validate_distribution.py .tmp/python-dist --expected-version 0.8.1
```

## Auditorias de metadados de distribuição

Os limites `Requires-Python` da wheel e da distribuição de código-fonte devem corresponder a toda a matriz declarada, atualmente `>=3.11,<3.16`. Cada artefato fornecido é verificado mesmo durante publicação parcial. Sufixos de extensão do Windows devem corresponder a `win32`, `win_amd64` ou `win_arm64` e à ABI CPython selecionada. A tag de versão mínima de uma wheel macOS deve cobrir o SO mínimo exigido tanto por sua extensão quanto pela biblioteca Interop empacotada. A montagem cruzada preserva o compilador, toolchain, plataforma de gerador e configurações de implantação configurados e verifica os cabeçalhos CPython de destino antes de compilar a extensão.

Wheels desktop e de compilação cruzada também incorporam `veroscript/interop-identity.json` (ou `.dist-info/veroscript-interop.json`, `REL-05`) registrando `schemaVersion`, `abiVersion`, `nativeVersion`, `target` e `interopSha256`. A verificação de lançamento confirma que a ABI exportada, a versão nativa, o destino e o resumo SHA-256 do binário Interop empacotado correspondem exatamente a esses metadados.

<!-- docs-navigation -->

---

[Documentação de desenvolvimento](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/toolchain-and-packaging.md) · [de-DE](../de-DE/toolchain-and-packaging.md) · [es-ES](../es-ES/toolchain-and-packaging.md) · [fr-FR](../fr-FR/toolchain-and-packaging.md) · [it-IT](../it-IT/toolchain-and-packaging.md) · [ja-JP](../ja-JP/toolchain-and-packaging.md) · [ko-KR](../ko-KR/toolchain-and-packaging.md) · [pt-BR](toolchain-and-packaging.md) · [ru-RU](../ru-RU/toolchain-and-packaging.md) · [zh-CN](../zh-CN/toolchain-and-packaging.md) · [zh-TW](../zh-TW/toolchain-and-packaging.md)
