# Python no Android e iOS

Use um SDK de incorporação móvel correspondente à versão menor do CPython de destino. O Android suporta builds release do CPython 3.13/3.14/3.15 com GIL, arm64-v8a/x86_64 e API 26+. O iOS suporta a mesma matriz de versões unificada 3.13/3.14/3.15, iOS 15+, dispositivos arm64 e simuladores arm64/x86_64 (`MOBILE-04`). Wheels desktop não podem substituir este SDK. O CPython e suas dependências são fornecidos pelo aplicativo incorporador. Validação de compilação cruzada/empacotamento, execuções em simulador/emulador e execuções em dispositivos físicos são rastreadas separadamente (`MOBILE-02`/`MOBILE-04`); essas integrações permanecem experimentais e exigem verificação em seu simulador/emulador de destino e dispositivos físicos antes da implantação.

No Android, implante `jniLibs/<abi>/` da fatia correspondente e as bibliotecas CPython de destino. Use um único `libc++_shared.so` compatível entre as dependências nativas. Preserve `python/veroscript/`, incluindo `stdlib/`, `localization/` e `py.typed`, em um diretório extraído pertencente ao aplicativo. Antes da primeira importação, defina `VEROSCRIPT_ANDROID_NATIVE_LIB_DIR` para o `ApplicationInfo.nativeLibraryDir` absoluto do aplicativo instalado e adicione o diretório que contém `veroscript/` a `sys.path`. O aplicativo deve extrair suas bibliotecas JNI (`useLegacyPackaging = true`); um nome de ativo do APK não é um caminho de biblioteca nativa.

No iOS, incorpore e assine o `Python.xcframework` e o `VeroScriptPython.xcframework` correspondentes. Preserve `python/veroscript/` no pacote, `_veroscript.fwork` e o marcador `.origin` do framework. Adicione `<app-bundle>/python` a `sys.path` e desabilite gravações de bytecode no pacote somente leitura. O carregador de framework Apple do interpretador de destino resolve a extensão preparada; não substitua por um `.so` desktop nem mova os recursos sem ajustar a origem.

Importar a fachada carrega seus catálogos empacotados; chame `set_language(tag)` depois. A seleção de idioma aplica-se a todo o processo. Mantenha a biblioteca padrão empacotada ao lado da fachada e coloque caches de bytecode opcionais em um diretório real gravável pertencente ao aplicativo. Crie, configure, execute e feche cada Session em uma única thread de worker. Retorne os resultados para a UI após a execução; callbacks de host devem impor suas próprias permissões e cancelamento. SDKs móveis não empacotam JIT nativo; solicite VM para execução governada previsível.

```python
import threading
from concurrent.futures import ThreadPoolExecutor
from veroscript import Backend, ScriptCapabilities, Session, set_language

threading.stack_size(8 * 1024 * 1024)

def run_script():
	set_language("zh-CN")
	output = []
	with Session(backend=Backend.VM, print_callback=output.append,
		max_instructions=100_000, timeout_milliseconds=5_000,
		max_call_depth=256, enable_execution_control=True,
		capability_policy_enabled=True,
		allowed_script_capabilities=ScriptCapabilities.CONSOLE_OUTPUT) as session:
		session.set_memory_limits(16 * 1024 * 1024, 32 * 1024 * 1024)
		loaded = session.load_source('import "core.vs"; void main() { print(42); }')
		if not loaded.success:
			raise RuntimeError(loaded.diagnostics)
		result = session.run()
		if not result.success:
			raise RuntimeError(result.diagnostics)
	return output

with ThreadPoolExecutor(max_workers=1) as worker:
	output = worker.submit(run_script).result()
```

[Sessão](session.md) · [Localização](packages.md)

<a id="mobile-compiler-thread"></a>

Para este perfil de incorporação móvel, forneça pelo menos 8 MiB de pilha nativa do compilador. Configure `threading.stack_size` antes de criar workers Python do aplicativo; isso afeta novas threads Python, não uma thread nativa/JNI/dispatch existente. Se o host fornecer o worker diretamente, configure sua pilha nativa lá. Crie, use e feche cada Session no mesmo worker; sessões existentes não são migradas automaticamente. O exemplo aguarda seu resultado e deve executar fora da thread de UI. Sua saída é `["42"]`. O tamanho da pilha nativa é independente das cotas de buffer de bytes e de execução da VM.

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
