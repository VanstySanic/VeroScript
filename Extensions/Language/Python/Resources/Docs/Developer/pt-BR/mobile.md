# Python — SDK Móvel

Materialize os subdiretórios de cabeçalhos: links simbólicos de diretório e diretórios de junção/reparse do Windows abaixo de `includeDirectory` são rejeitados. O próprio `includeDirectory` pode apontar para um diretório dentro do SDK. Arquivos `.h` vinculados são permitidos quando seus destinos permanecem dentro do SDK; seu conteúdo é incluído na impressão digital do SDK.

Esta página destina-se a mantenedores que compilam e publicam pacotes móveis Python com `Extensions/Language/Python/Resources/Tools/Mobile`. Forneça o SDK CPython de destino explicitamente; um interpretador do host ou binário desktop/macOS não substitui os ativos de destino. Compile em um novo diretório, valide o inventário completo e colete evidências de aceitação na plataforma de destino antes da publicação estável.

Python: use um CPython de host com a mesma versão maior/menor do destino, CMake 3.25+, Android NDK/Ninja ou macOS/Xcode completo. Mire em builds release/GIL do CPython 3.13/3.14/3.15; um pacote por versão menor, com versão completa idêntica em todas as fatias. Rejeite builds de depuração ou free-threaded. Os caminhos do descritor do SDK são relativos ao seu diretório e não podem escapar dele. Campos: `schemaVersion`, `platform`, `architecture`, `variant`, `minimumVersion`, `includeDirectory`, `library`, `sysconfigData`. O inspetor lê cabeçalhos de destino e `build_time_vars` literais por meio de AST; ele nunca executa o interpretador de destino. Valide plataforma, arquitetura, SO mínimo, ABI Python e nome de instalação do framework iOS. O Android precisa de arm64-v8a/x86_64 (API 26); o iOS precisa de dispositivo arm64 e simulador arm64/x86_64 (15.0).

Os pacotes Python possuem a extensão mais a fachada e os recursos; o aplicativo possui o CPython e suas dependências. O Android exige caminhos JNI extraídos; o iOS usa frameworks dinâmicos assinados da extensão Python e `.fwork`/`.origin` preservados. Isso é separado do XCFramework estático de C ABI e do JIT nativo proibido. Cada fatia tem um novo nonce de build e identidade nativa. `python-mobile.json` registra hashes exatos de arquivos, versões, plataforma/ABI, impressão digital do SDK e status de dispositivo pendente.

Execute auditorias de inventário e nativas antes da publicação. `device_smoke.py` rejeita execução em desktop e invalida provas obsoletas antes de cada nova tentativa; as evidências devem corresponder ao ID do build, às versões exatas de Python/produto, à ABI, à arquitetura e à variante de dispositivo/simulador. Cada fatia precisa de evidências; Android arm64 precisa de execuções em páginas de 4 KB e 16 KB. O teste de fumaça da VM governada verifica importações, callbacks, diagnósticos, valores retidos e descarte. Valide separadamente os aplicativos finais assinados, o alinhamento de dependências, o alinhamento ZIP do APK, os runpaths/recursos/assinatura do framework iOS, o cancelamento e os testes do aplicativo. Testes somente no host e declarações de código-fonte não concluem esses portões.

## Referência de produção

O caminho de compilação e implantação móvel é implementado em
[`Resources/Tools/Mobile/`](https://github.com/VanstySanic/VeroScript/tree/main/Extensions/Language/Python/Resources/Tools/Mobile). Este fluxo de trabalho exige compilação cruzada e aceitação no destino para os artefatos exatos publicados. Uma auditoria bem-sucedida de inventário/formato nativo do SDK não estabelece prontidão do aplicativo ou do dispositivo; registre separadamente as evidências reais de compilação e execução de cada plataforma.

## Contrato de build suportado

| Destino | CPython | Fatias | SO mínimo | Carga útil nativa |
|---|---|---|---|---|
| Android | 3.13, 3.14 ou 3.15, build release com GIL | arm64-v8a, x86_64 | API 26 | libveroscript_python.so, libc++_shared.so |
| iOS | 3.13, 3.14 ou 3.15, build release com GIL | dispositivo arm64, simulador arm64 e x86_64 | iOS 15.0 | VeroScriptPython.xcframework |

Produza um pacote separado para cada versão menor do CPython. Todas as fatias de
um pacote devem usar a mesma versão completa do CPython. Builds de depuração e
free-threaded do Python são rejeitados. Esta é uma carga útil de incorporação de
aplicativo, separada da matriz de wheels desktop CPython 3.11–3.15; `pip install`
de uma wheel desktop não implanta esta carga útil.

Core, suporte a sessão C++ e Interop são vinculados estaticamente à extensão. As
execuções VM e Mixed estão disponíveis sem um módulo JIT nativo. O pacote móvel
instala a fachada de runtime `veroscript`, informações de tipagem, biblioteca
padrão e localização. As ferramentas de linha de comando Frontend, BindGen,
Transpiler e AOT permanecem ferramentas de host e não são instaladas no runtime
móvel.

## 1. Obter os pré-requisitos de build

- Um **CPython de host** normal com a mesma versão maior/menor do destino. Esse
  interpretador executa a inspeção do SDK e os scripts de build. Ele não é
  copiado para o aplicativo. O interpretador de destino nunca é executado durante
  a configuração.
- CMake 3.25 ou mais recente e o toolchain da plataforma.
- Android: NDK e Ninja, além de um SDK CPython para **cada** ABI Android. Use um
  NDK cujo `libc++_shared.so` suporte páginas de 16 KB (o NDK r28 ou mais recente
  fornece isso por padrão). A libpython do SDK e a extensão resultante também
  devem passar nas verificações de LOAD/RELRO de 16 KB. As instruções de build do
  código-fonte do CPython usam Linux/macOS; um SDK de destino já compilado pode
  ser consumido no Windows.
- iOS: macOS, Xcode completo, SDKs de iOS/simulador instalados e um SDK de
  compilação cruzada do CPython para cada fatia. Um framework universal de
  simulador deve ser dividido em binários thin arm64 e x86_64 para as entradas do
  descritor, por exemplo com `xcrun lipo -thin`. Preserve seu nome de instalação
  `@rpath/Python.framework/Python`.

Compile ou obtenha o CPython usando as instruções oficiais:

- [Instruções de build do CPython para Android](https://github.com/python/cpython/blob/3.14/Android/README.md)
- [Instruções de build do CPython para iOS](https://github.com/python/cpython/blob/3.14/Apple/iOS/README.md)
- [Incorporando Python no Android](https://docs.python.org/3.14/using/android.html)
- [Incorporando Python no iOS](https://docs.python.org/3.14/using/ios.html)
- [Suporte a páginas de 16 KB no Android](https://developer.android.com/guide/practices/page-sizes)

Não há download automático de SDK nem aceitação automática de licença. O
proprietário do aplicativo fornece e redistribui o CPython, sua biblioteca
padrão, bibliotecas nativas dependentes e suas licenças. O pacote VeroScript
inclui sua licença MIT, avisos de terceiros e o aviso do NDK para o runtime C++
redistribuído.

## 2. Descrever cada SDK de destino

Coloque um descritor ao lado da raiz do SDK. Os caminhos são **relativos ao
diretório desse descritor**, devem existir e devem permanecer dentro desse
diretório. Aponte para os cabeçalhos de destino e `_sysconfigdata_*.py` de
destino; o `sysconfig` de uma instalação desktop não pode fornecer esses valores.

Exemplo para Android arm64 (`android-arm64/sdk.json`):

```json
{
	"schemaVersion": 1,
	"platform": "android",
	"architecture": "arm64-v8a",
	"variant": "device",
	"minimumVersion": "26",
	"includeDirectory": "include/python3.14",
	"library": "lib/libpython3.14.so",
	"sysconfigData": "lib/python3.14/_sysconfigdata__android_aarch64-linux-android.py"
}
```

O descritor x86_64 altera `architecture`, os locais de biblioteca/cabeçalhos e o
caminho de sysconfigdata para o SDK x86_64 correspondente. O nome exato do
arquivo sysconfigdata varia conforme o SDK; não renomeie o arquivo de uma ABI
para descrever outra ABI.

Exemplo para dispositivo iOS arm64 (`ios-device/sdk.json`):

```json
{
	"schemaVersion": 1,
	"platform": "ios",
	"architecture": "arm64",
	"variant": "device",
	"minimumVersion": "15.0",
	"includeDirectory": "Python.framework/Headers",
	"library": "Python.framework/Python",
	"sysconfigData": "stdlib/_sysconfigdata__ios_arm64-apple-ios.py"
}
```

Os descritores de simulador definem `variant` como `simulator`, usam `arm64` ou
`x86_64` e selecionam os arquivos desse SDK de simulador. Use o caminho real de
sysconfigdata do SDK; o framework sozinho pode não conter os arquivos necessários
da biblioteca padrão do Python.

O inspetor lê cabeçalhos e um dicionário literal `build_time_vars` por meio de
análise AST. Ele não importa scripts de destino. Ele verifica a ABI release/GIL,
a versão do CPython, a arquitetura nativa, a API/alinhamento do Android ou a
plataforma e o SO mínimo do iOS, e o nome de instalação do framework Python do
iOS. Ele deriva impressões digitais do SDK e do código-fonte para a identidade de
build nativo.

```text
python Extensions/Language/Python/Resources/Tools/Mobile/mobile_sdk.py --sdk <sdk.json> --check-host
```

## 3. Compilar o pacote completo da plataforma

Execute a partir da raiz do repositório, com o CPython de host selecionado. A
saída deve ser um novo diretório. O driver compila cada fatia em diretórios
temporários, audita a saída e depois move o resultado completo para o destino.
Ele não sobrescreve um pacote existente nem gera wheels móveis.

Android:

```text
python Extensions/Language/Python/Resources/Tools/Mobile/package_mobile.py android --sdk <android-arm64/sdk.json> --sdk <android-x86_64/sdk.json> --ndk <ndk-directory> --out-root <new-output-directory>
```

iOS (no macOS):

```text
python Extensions/Language/Python/Resources/Tools/Mobile/package_mobile.py ios --sdk <ios-device/sdk.json> --sdk <ios-simulator-arm64/sdk.json> --sdk <ios-simulator-x86_64/sdk.json> --out-root <new-output-directory>
```

`--host-python <executable>` seleciona o interpretador de host; `--cmake <executable>`
seleciona o CMake. Adicione `--plan` para inspecionar os SDKs e imprimir comandos
de configuração/build/instalação sem compilar. Planos do Android também exigem
`--ndk`. Nenhum modo pode validar um descritor de SDK inexistente.

Cada registro em `python-mobile.json` identifica sua plataforma, variante, ABI,
versões do Python/produto, SO mínimo, impressão digital do SDK e identidade de
build nativo. Seu inventário de arquivos cobre todos os arquivos publicados. A
validação em dispositivo é registrada como `pending`; evidências correspondentes
são fornecidas separadamente na aceitação de lançamento. A versão do produto vem
de `VeroScriptVersion.h`. Cada novo diretório de build usa um novo nonce de build
para que evidências de um build anterior do toolchain não possam aprovar um
artefato recém-produzido apenas porque seus códigos-fonte/SDK não mudaram.

## 4. Implantar no aplicativo incorporador

### Android

Para cada ABI, copie `jniLibs/<abi>/` da fatia para `src/main/jniLibs/<abi>/` do
aplicativo Android. Implante também `libpython3.X.so` do SDK de destino e suas
dependências nativas seguindo as instruções de integração do fornecedor do SDK.
Resolva qualquer duplicação de `libc++_shared.so` usando um único runtime
compatível em todas as bibliotecas nativas do aplicativo; não oculte uma
duplicata incompatível com `pickFirst`.

Copie `python/veroscript/` de uma fatia correspondente para os recursos Python do
aplicativo. Extraia-o para um diretório privado do aplicativo se esses recursos
forem inicialmente ativos do APK. Adicione o diretório `python` que o contém ao
caminho de busca de módulos do interpretador incorporado. Preserve `stdlib/`,
`localization/` e `py.typed` ao lado da fachada, mesmo que nem todos sejam usados
por um script específico.

O carregador da extensão requer um caminho real para uma biblioteca nativa
extraída. Defina a opção de empacotamento JNI do Android Gradle Plugin no módulo
do aplicativo:

```kotlin
android {
    defaultConfig { minSdk = 26 }
    packaging { jniLibs { useLegacyPackaging = true } }
}
```

Isso controla a extração nativa; não configura o SDK de incorporação do CPython.
Confirme que `ApplicationInfo.nativeLibraryDir` contém as bibliotecas no
aplicativo instalado. Antes do primeiro `import veroscript`, passe esse diretório
absoluto para o interpretador incorporado e configure:

```python
import os
import sys

os.environ["VEROSCRIPT_ANDROID_NATIVE_LIB_DIR"] = native_library_dir
sys.path.insert(0, application_python_directory)
import veroscript
```

`native_library_dir` vem de `context.applicationInfo.nativeLibraryDir`, não de um
caminho da máquina de build. `application_python_directory` é o diretório
implantado que contém `veroscript/`. O carregador privado carrega
`libveroscript_python.so` com o nome de módulo `veroscript._veroscript`,
preservando o contrato do inicializador Python. Execute a aceitação usando o APK
instalado para que esse caminho de biblioteca nativa e a resolução de
dependências sejam exercitados.

### iOS

Adicione tanto o **Python.xcframework** externo quanto o
**VeroScriptPython.xcframework** gerado ao destino do aplicativo com **Embed &
Sign**. O Xcode seleciona o framework de dispositivo ou o framework universal de
simulador arm64/x86_64. Configure os caminhos de busca de runpath de framework do
aplicativo para incluir `@executable_path/Frameworks`. A extensão gerada não é
assinada; a fase normal de assinatura/incorporação do aplicativo assina o
framework selecionado.

Copie `python/veroscript/` da fatia correspondente para `python/veroscript/` do
pacote do aplicativo. Os caminhos finais obrigatórios são:

```text
Application.app/
  Frameworks/Python.framework/Python
  Frameworks/veroscript._veroscript.framework/veroscript._veroscript
  Frameworks/veroscript._veroscript.framework/veroscript._veroscript.origin
  python/veroscript/__init__.py
  python/veroscript/_veroscript.fwork
  python/veroscript/stdlib/...
  python/veroscript/localization/...
```

Configure a incorporação do CPython e sua biblioteca padrão usando as instruções
oficiais do iOS. Adicione `<app-bundle>/python` ao caminho de busca de módulos do
interpretador e desabilite gravações de bytecode no pacote somente leitura. O
`AppleFrameworkLoader` do CPython do SDK lê `_veroscript.fwork` e carrega o
framework do diretório `Frameworks` do aplicativo. O marcador genérico e
`.origin` são compartilhados por ambas as arquiteturas de simulador. Não mova
esses recursos para `app_packages` sem atualizar o caminho de origem. Não copie
binários `.so` para o diretório de recursos nem reprocesse esses marcadores já
preparados como extensões nativas.

## 5. Aceitação futura e lançamento

O driver de pacote executa uma auditoria de inventário/nativa, sem reivindicar
aceitação em dispositivo. Ele verifica a ABI ELF, o inicializador/dependência do
CPython, a API do Android e o alinhamento de 16 KB; a plataforma/SO mínimo do
framework iOS, o inicializador/dependências, os marcadores e o Info.plist; e os
membros do XCFramework em relação às fatias originais. Ele também compara toda a
fachada Python, a biblioteca padrão e cada catálogo de idioma com o lançamento de
código-fonte correspondente. Os diretórios de pacote devem corresponder à matriz
de fatias declarada e às bibliotecas do XCFramework. Cargas úteis nativas
adicionais, incluindo binários ocultos dentro de recursos de framework, são
rejeitadas mesmo que seus hashes tenham sido adicionados ao inventário. Execute o
auditor a partir desse checkout de código-fonte, ou da raiz `_native` de sua
distribuição de código-fonte desempacotada; um inventário de pacote por si só não
pode estabelecer que todos os recursos necessários foram incluídos.

```text
python Extensions/Language/Python/Resources/Tools/Mobile/verify_mobile.py <package-directory>
```

Copie `device_smoke.py` para o harness de testes do aplicativo. Chame-o dentro do
interpretador móvel incorporado real, com um caminho de relatório gravável pelo
aplicativo:

```python
from device_smoke import run
run(writable_report_path)
```

Ele verifica execução VM e Mixed, inicialização, chamadas, callbacks de saída,
diagnósticos de exceção e um chamável retido. As sessões permitem explicitamente
apenas saída de console capturada, com 100.000 instruções, tempo limite de 5
segundos, limite de profundidade de chamada de 256 quadros e cancelamento
cooperativo habilitado. Ambas as políticas solicitadas executam, portanto, pela
VM governada. Execute o harness em uma thread de worker do aplicativo; callbacks
de host continuam responsáveis por sua própria política de acesso. As
verificações permanecem ativas sob otimização do Python. Uma execução em desktop
é rejeitada. Cada nova tentativa invalida primeiro o relatório anterior, de modo
que falhas não possam deixar um sucesso obsoleto. Exporte os relatórios JSON e
exija evidências para cada fatia; o Android arm64 exige adicionalmente execuções
bem-sucedidas em **ambos os ambientes de página de 4 KB e 16 KB**:

```text
python Extensions/Language/Python/Resources/Tools/Mobile/verify_mobile.py <package-directory> --require-device-tests --evidence <report-1.json> --evidence <report-2.json> --evidence <report-3.json>
```

Cada prova deve corresponder à identidade de build nativo, à versão exata do
Python de destino, à versão do produto, à plataforma, à arquitetura, à variante e
à Interop ABI. Um novo build de pacote exige novas evidências. Execute também os
testes próprios do CPython e do aplicativo: esta verificação de fumaça cobre o
caminho de vinculação e não os substitui. O relatório deriva a ABI do processo e
a variante de dispositivo/simulador de `veroscript.HOST_PLATFORM`, e usa
`veroscript.__version__` para a versão semântica do produto. Nomes de máquina do
kernel podem identificar um modelo de iPhone ou uma CPU de host sob tradução;
`RUNTIME_VERSION` também inclui informações de bytecode.

Antes da publicação no Android, inspecione **todas** as bibliotecas nativas do
aplicativo, incluindo dependências do SDK CPython, quanto à compatibilidade de 16
KB. Verifique o APK final com `zipalign -v -c -P 16 4 <application.apk>` do SDK
Build-Tools e teste o aplicativo assinado produzido a partir do caminho de
distribuição AAB. Antes da publicação no iOS, verifique os frameworks
incorporados do arquivo assinado, o layout de recursos, os caminhos de busca de
runtime e o comportamento de inicialização/importação no dispositivo e em ambas
as ABIs de simulador. A conformidade com políticas de loja de aplicativos
pertence ao aplicativo incorporador.

## Cobertura de regressão no host

`Extensions/Language/Python/VeroScriptPython/tests/test_mobile.py` valida a
inspeção do SDK, a configuração CMake de host/destino, as auditorias de
recursos/nativas e a correspondência de evidências de dispositivo. Ele também
exercita ambos os produtores de pacote com saídas de ferramentas simuladas,
incluindo o framework universal de simulador iOS, limpeza de diretórios
temporários após falha de build e preservação de um diretório de saída criado
durante o build. Esses testes executam sem SDKs móveis e não estabelecem
compilação cruzada nem aceitação em aplicativo/dispositivo.

[Python](index.md)


## Documentos de publicação

Os pacotes móveis contêm arquivos funcionais, recursos de runtime e avisos legais. Eles omitem README, manuais e exemplos; obtenha a documentação de usuário integrada na distribuição Resources separada. Os caminhos de recursos nativos e os requisitos de aceitação em dispositivo permanecem inalterados.

<a id="android-build-contract"></a>

Builds do Android habilitam explicitamente `VEROSCRIPT_BUILD_APPLICATION=ON`; preserve `licenses/application/miniz/LICENSE`, `licenses/application/json/LICENSE.MIT` e `licenses/application/sha256/LICENSE` em `python/veroscript/`. A validação do toolchain compara o `ANDROID_ABI` / `ANDROID_PLATFORM_LEVEL` resolvido do NDK quando fornecido, recorrendo aos campos Android/system do CMake; o legado `CMAKE_SYSTEM_VERSION=1` do NDK não é a API de destino. A auditoria de 16 KB verifica o alinhamento LOAD e que a proteção RELRO arredondada por página não se sobrepõe a dados graváveis fora de RELRO; ela não exige que todo final de RELRO esteja alinhado a 16 KB. A STL compartilhada do NDK suportada pode ter um sufixo RELRO não alinhado.

<a id="compiler-nesting-acceptance"></a>

## Pilha nativa do compilador

O host incorporador deve compilar em um worker nativo com pelo menos 8 MiB de pilha. Threads Android JNI e Apple dispatch podem ter pilhas menores e estourar antes que o analisador retorne seu diagnóstico de aninhamento limitado. Crie, use e destrua cada Session nesse mesmo worker; nunca mova uma Session existente ou seus callbacks implicitamente. Configure as pilhas de workers Python antes de iniciar threads Python do aplicativo, ou forneça a pilha no host nativo. Execute `device_smoke.run` nesse worker. Seus quatro grupos agora incluem profundidade 200, um diagnóstico de limite de profundidade em 512 e reutilização subsequente da sessão. Novas evidências devem incluir `compilerNestingChecked=true`; evidências mais antigas sem esse portão são rejeitadas.

`compilerNestingChecked` é metadado de evidência, não uma API pública de Session. `verify_mobile.py::verify_package` exige que seja booleano true junto com schemaVersion 1 e identidades correspondentes de build/runtime/ABI/fatia/artefato; `run` o emite apenas após `exercise_runtime` ter sucesso. A compilação direta Python Session/C ABI não usa o adaptador de pilha de `Mobile::FRunner`. Forneça um `report_file` absoluto em um diretório gravável pertencente ao aplicativo ao exemplo abaixo; invoque esse supervisor bloqueante fora da thread de UI. Regressões com verificadores simulados validam lógica, não um binário de destino.

```python
import threading
from concurrent.futures import ThreadPoolExecutor
import device_smoke

def validate_on_worker(report_file):
	threading.stack_size(8 * 1024 * 1024)
	with ThreadPoolExecutor(max_workers=1) as worker:
		return worker.submit(device_smoke.run, report_file).result()
```

<!-- docs-navigation -->

---

[Documentação de desenvolvimento](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
