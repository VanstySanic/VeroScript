# Extensões de compilação de script

Extensões de compilação são módulos VeroScript comuns que usam `std::compiler` para registrar documentação de anotações e processadores. O Core as carrega antes do processamento do código-fonte de negócio. A execução em tempo de execução usa o bytecode de negócio gerado.

## Carregamento e registro

Coloque uma importação literal de extensão no início da entrada de negócio, após comentários opcionais, espaços em branco, BOM ou importações anteriores de compilador:

```vs
import compiler "builder.vs";
```

A importação comum fornece código auxiliar; `import compiler` executa o registro e expressa dependências de registro. Ciclos são rejeitados. Módulos de negócio posteriores podem usar apenas extensões já carregadas pela entrada ou pela configuração do host. Extensões não podem depender de sua própria sintaxe não registrada.

Hosts fornecem `FCompileOptions::ScriptCompileExtensions.Roots` (`Path` e `RegistrationEntry` opcional). O carregador, a Session C++ e o Codegen compartilham essa configuração. `bAllowSourceImports=false` desabilita a ativação por código-fonte enquanto mantém as raízes configuradas. Sobreposições de código-fonte, caminhos de importação e raízes da biblioteca padrão usam o carregador existente.

Uma extensão importa `compiler.vs` e exporta sua entrada raiz de registro:

```vs
import "compiler.vs";
export void register_extension(std::compiler::registration reg) {}
```

Uma fábrica de processador não recebe argumentos e retorna `fn(std::compiler::context,std::compiler::output)->void`. Toda tarefa de compilação cria um novo estado de VM, registra uma vez e cria suas fábricas uma vez. Callbacks retêm seu estado de tarefa entre fases. Processadores nativos e de script compartilham ordenação e verificações de conflito. O registro de documentação sozinho não tem comportamento executável.

## Serviços e propriedade

O contexto expõe fase, evento, módulo, declarações, tipos, parâmetros, padrões, modificadores, genéricos, anotações, comentários e intervalos de código-fonte. A saída suporta `add_declaration`, `edit_source`, `replace_declaration`, `complete_body`, `replace_body`, `set_metadata`, `report_diagnostic` e `submit_operation`. A operação completa carrega metadados filhos e mapeamentos de origem. Ela ainda passa pelas verificações do núcleo de permissões, snapshot, conflito e semântica.

Registro, acesso aos serviços de contexto e saída são válidos somente durante suas chamadas. Valores próprios somente leitura podem ser retidos; escopos obsoletos não podem editar lotes posteriores. Intervalos de bytes UTF-8 não podem dividir caracteres. Genéricos são processados uma vez no tempo de declaração e depois substituídos normalmente. Implementações do usuário, sobrescritas virtuais e corpos padrão seguem o pipeline comum.

Inicialização, registro, fábricas e callbacks compartilham um orçamento total de instruções/tempo e controle de cancelamento. VMs de compilação proíbem console, acesso direto a arquivos/ambiente, tarefas, alterações de diretório, endereços nativos e relógios. Hosts fornecem explicitamente vinculações nativas adicionais; não determinismo não declarado desabilita a reutilização de resultados preparados. Isto não é um sandbox completo para código nativo não confiável.

Configuração e `read_dependency` retornam valores próprios somente leitura. Caminhos de recursos são relativos à raiz da extensão ativa. Código-fonte, bytes de pacote, configuração, contratos de serviço e dependências presentes ou ausentes entram na validação de cache.

## Pacotes e integração

`CompileScriptCompileExtensionSource` compila uma extensão sem executar o registro. Compile um pacote Library e copie `CompileExtensionManifest` para as opções do pacote. O carregamento valida a entrada, a versão, a impressão digital de serviço, as vinculações e as dependências antes da inicialização. Pacotes de negócio genéricos abertos reproduzem operações geradas sem executar a extensão produtora.

Hosts C++ usam opções `ScriptCompileExtensions`; C usa `vs_interop_session_set_script_compile_options`; C# usa `SetScriptCompileExtensions` e Python usa `set_script_compile_extensions`. Alterações na configuração da sessão exigem uma sessão ociosa em sua thread criadora. A CLI suporta `--compiler-extension`, `--compiler-config`, `--no-compiler-imports`, `--compiler-instructions`, `--compiler-timeout` e `compiler-package source.vs output.vslib`.

Ferramentas e AOT de código-fonte compartilham o programa preparado do Core; a saída independente não retém a VM do processador. O JIT executa o programa de negócio, enquanto extensões de compilação sempre usam VM. Caches preparados revalidam a configuração de processamento e as dependências, bem como a própria chave de código-fonte/importação do host.

Para bootstrap somente de código-fonte com evidências completas de leitura de código-fonte e importações resolvidas, a correspondência de cache pode ignorar o conteúdo de sobreposições que o bootstrap não leu. A reutilização ainda verifica os códigos-fonte efetivamente lidos e resolve novamente as importações registradas. Se a evidência estiver incompleta ou o bootstrap tiver dependências binárias, todo o conteúdo de sobreposição deve corresponder. Um acerto ainda cobra o trabalho de bootstrap do orçamento atual de avaliação de constantes.

Exemplos: [builder.vs](../../../Examples/ScriptCompileExtensions/builder.vs), [main.vs](../../../Examples/ScriptCompileExtensions/main.vs).

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/script-compile-extensions.md) · [de-DE](../de-DE/script-compile-extensions.md) · [es-ES](../es-ES/script-compile-extensions.md) · [fr-FR](../fr-FR/script-compile-extensions.md) · [it-IT](../it-IT/script-compile-extensions.md) · [ja-JP](../ja-JP/script-compile-extensions.md) · [ko-KR](../ko-KR/script-compile-extensions.md) · [pt-BR](script-compile-extensions.md) · [ru-RU](../ru-RU/script-compile-extensions.md) · [zh-CN](../zh-CN/script-compile-extensions.md) · [zh-TW](../zh-TW/script-compile-extensions.md)
