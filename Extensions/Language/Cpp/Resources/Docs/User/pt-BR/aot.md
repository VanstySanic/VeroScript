# AOT C++

O backend AOT traduz VeroScript para código-fonte C++17 para uma compilação nativa. Ele
é adequado para implantações que não precisam de carregamento dinâmico de scripts em tempo de execução
e desejam que o compilador do host produza o executável ou a biblioteca final.

## Geração por linha de comando

```powershell
veroscript aot script.vs -o generated.cpp
```

A saída é uma unidade de tradução C++, não um executável vinculado. Ela inclui o
código de suporte de compatibilidade necessário. Compile-a e vincule-a com um conjunto de
ferramentas C++17 compatível e as bibliotecas de sistema necessárias. Bindings de host também exigem
as implementações de host correspondentes.

## API programática

`VeroScriptCppAot` expõe dois níveis de geração:

- `EmitCppFromSource` e `EmitCppFromFile` geram uma única string de código-fonte C++ ou
  gravam um único arquivo de saída. A saída em arquivo é transacional, e os caminhos de
  origem e saída devem ser diferentes.
- `EmitCppFromProgram` emite a partir de um `FProgram` já compilado.
- `EmitCppSourceBundleFromProgram` emite um `FCppAotSourceBundle` contendo
  `Files` e `ManifestJson`.
- `BuildCppSourceBundle` reconstrói um pacote a partir de código-fonte C++ gerado.
- `FCppCodegenBackend` expõe o backend padrão de geração de código chamado
  `cpp` com a extensão `.cpp`.

Nomes de pacote aceitam letras ASCII, dígitos, `_` e `-`. Nomes de dispositivos do Windows (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`) são rejeitados sem distinção entre maiúsculas e minúsculas em todas as plataformas, de modo que todos os arquivos gerados permaneçam portáveis. Nomes como `CON_model` e `COM10` continuam válidos.

APIs de código-fonte aceitam caminhos de importação, definições, nomes de tipos de host conhecidos,
caminhos de importação implícita e as políticas de importação circular e de acesso em todo o projeto.
A API de programa é apropriada quando o host já é proprietário da compilação e deseja reutilizar
o programa validado.

Um ambiente sem catálogo de bindings ainda pode usar bindings de host explícitos por meio de `FCodegenOptions::Bindings`. A preparação e a verificação usam o mesmo catálogo; o projeto de destino deve implementar as declarações de funções livres geradas. O AOT independente continua rejeitando programas que exigem contratos de pacote nativo em tempo de execução.

## Pacotes de código-fonte

Um `FCppAotSourceBundle` é uma distribuição determinística de código-fonte. Seu arquivo
`.cpp` de entrada reconstrói uma única unidade de tradução a partir de fragmentos
`.generated.inl` de runtime e de programa; o manifesto declara o padrão C++ mínimo e
o requisito de biblioteca de threads. Não compile os fragmentos como unidades de tradução
separadas nem trate o pacote como um conjunto de módulos vinculáveis independentemente.

O layout de unidade de tradução única preserva a instanciação de templates, a vinculação
interna e a ordem de inicialização global. Um pacote é útil para sistemas de compilação
que desejam arquivos gerados e metadados como um único artefato atômico.

Variáveis globais de script de nível superior e campos estáticos de classe preservam o isolamento
por worker do VeroScript no C++ gerado. O armazenamento global é emitido atrás de acessadores com
estado `thread_local` local à função. O primeiro acesso em um worker inicializa
as globais na ordem de declaração do script; o ponto de entrada gerado estabelece esse
estado antes de chamar `main`. Um worker que alcança uma global mais tarde recebe seu
próprio estado inicializado, portanto o código do host ainda deve sincronizar explicitamente o estado
compartilhado por meio das fronteiras documentadas de concorrência e binding.

Quando uma lambda em uma função-membro usa o receptor, o C++ gerado preserva
a semântica da linguagem: um receptor de classe é retido como um objeto compartilhado e
continua observando mutações de campos, enquanto um receptor de struct é capturado como um
instantâneo de valor. Lambdas aninhadas carregam o receptor já capturado. Uma
lambda sem captura não pode usar `this`, e uma lambda que captura um receptor de classe
a partir de um destrutor é rejeitada porque o receptor já está entrando em
destruição.

O emissor pode usar armazenamento automático para uma variável local de classe quando a análise provar
que o objeto não pode escapar de seu escopo léxico. Um objeto retornado, uma referência
a um membro do objeto ou uma closure que escapa mantém a propriedade compartilhada.
Essa é uma otimização de armazenamento gerado; ela não altera a identidade da classe,
o comportamento do destrutor nem as regras de tempo de vida da linguagem.

## Escopo suportado e fronteiras

O backend cobre a superfície pública da linguagem, incluindo classes, structs,
interfaces, herança, despacho virtual, funções e tipos genéricos,
restrições de interface, contêineres, sobrecargas, parâmetros padrão e variádicos,
parâmetros por referência, lambdas, enums, operadores, `nullptr`, `switch`,
`foreach`, rótulos, saltos e as bibliotecas documentadas de strings, matemática, arquivos e caminhos.

Os operadores numéricos escalares `++` e `--` avaliam seu destino uma única vez, mantêm proprietários temporários vivos durante a operação e preservam a promoção, o estreitamento verificado e o comportamento de estouro da VM. Sobrecargas de `++` e `--` em tipos de usuário atualmente não são suportadas; use um método explícito de atualização para esses tipos.

Em uma lista de inicializadores de campo de construtor dentro de um tipo genérico aberto, o alvo C++
suporta inicialização direta de `T` para `T`. Construir um parâmetro de tipo de campo sem restrição
com zero ou múltiplos argumentos é rejeitado durante a emissão AOT; use um tipo de campo concreto
ou construa o valor antes de passá-lo como `T`.

A VM e o AOT compartilham as regras da linguagem-fonte, mas não todas as fronteiras de execução.
A VM é mais adequada para carregamento dinâmico, depuração e hot reload. O AOT
usa threads do host para concorrência gerada; valide bindings de host, tempo de vida de
callbacks, sincronização e serviços de runtime específicos da implantação no
projeto de destino.

## Cobertura de sintaxe atual

O AOT C++ também emite literais `char` com sinal de 8 bits, grupos de declarações locais
do mesmo tipo, `do`/`while` e listas clássicas de inicializadores ou expressões de passo em `for`.
Ele preserva o sombreamento léxico: todo inicializador de declaração é avaliado no
ambiente VeroScript anterior antes de a nova vinculação se tornar visível.
O C++ gerado pode usar temporários de higiene ou nomes locais distintos para manter
essa regra de origem intacta; esses nomes de implementação não fazem parte da ABI AOT
nem representam uma mudança de comportamento no nível do código-fonte.

## Suporte de memória de runtime

O AOT independente atualmente não suporta consultas, buffers, visualizações ou tipos de `std::memory`. Chamadas reais ou o uso desses tipos produzem um erro explícito de geração; importar `memory.vs` ou `core.vs` sem utilizá-los continua suportado.

[SDK de Runtime](index.md)

## Retornos por referência e tempo de vida de avaliação

<a id="reference-return-lifetime"></a>

Quando uma chamada que retorna por referência é lida como valor, o AOT copia esse valor antes de liberar o receptor salvo, incluindo chamadas sem argumentos. A vinculação de referência permanece separada da conversão de valor e da dedução genérica. Referências numéricas usam a mesma promoção, verificações de estreitamento e verificações de estouro que valores comuns. A atribuição por meio de um método que retorna por referência avalia o receptor e os argumentos, invoca o método uma vez e, em seguida, avalia o lado direito.

Um alias local pode reter o armazenamento do receptor para acesso direto a campo de classe ou para um método resolvido e não sobrescrevível que retorna diretamente seu próprio campo não estático e não referência. O receptor, suas bases, campos e tipos derivados conhecidos não devem exigir limpeza de script nem possuir recursos opacos. Revincular o receptor original não invalida esse alias. Referências a armazenamento global comum e receptores diretos de struct continuam suportados.

Reter armazenamento de campo na VM não adia a destruição de script. Portanto, o AOT rejeita explicitamente esses caminhos de referência de classe quando limpeza gerenciada é necessária. Retornar um alias retido localmente, uma origem de referência não comprovada ou uma referência que escapa de armazenamento de chamável retido também exige o backend VM; o gerador relata o caso não suportado.

Aliases indexados persistentes e retornos por referência indexados exigem caminhos de armazenamento gerenciados. Referências persistentes obtidas de receptores de valor temporários também exigem proprietários gerenciados. Esses casos são explicitamente rejeitados pelo AOT; use o backend VM.

Campos implícitos de struct, incluindo campos genéricos e elementos de arrays fixos inicializados por padrão, usam a seleção normal de construtor padrão e executam o corpo do construtor selecionado. Inicializadores explícitos de campo constroem seus valores diretamente sem antes construí-los por padrão.

## Processamento de compilação e metadados de código-fonte

`FCodegenOptions::CompileProcessing` configura processadores de código-fonte e de declaração. A preparação preserva cada instância de processador entre as fases, e programas preparados são emitidos sem executar seus processadores novamente. Metadados de código-fonte em tempo de compilação e declarações geradas podem alimentar o AOT C++. Consultas de metadados de código-fonte em tempo de execução (anotações, comentários, nós de declaração/código-fonte e definições de anotação) exigem a VM; a emissão C++ independente relata um erro explícito.

## Extensões de script e sobreposições de código-fonte

`FCppCodegenBackend` encaminha `FCodegenOptions::ScriptCompileExtensions`, `SourceOverlays` e `StdlibSearchPaths` ao carregador do núcleo. `EmitFromFile` usa a mesma resolução de sobreposição de entrada que Core/Session, incluindo entradas fornecidas inteiramente em memória; um caminho vazio é rejeitado. `EmitFromSource` usa seu argumento explícito de código-fonte para a entrada e sobreposições para dependências.

Scripts de compilador são executados apenas durante a geração. O C++ de negócio emitido não retém a VM deles nem exige bindings exclusivos de compilador em tempo de execução. Bindings de host de negócio ainda exigem suas implementações de destino. Configure bindings exclusivos de compilador, controles, limites e dependências conforme descrito em [incorporação](embedding.md); consultas de metadados de código-fonte em tempo de execução ainda exigem a VM.

## Templates de pares do usuário

Tipos `pair<T, U>` definidos pelo usuário usam campos e métodos genéricos comuns. Quando esse template de dois parâmetros substitui o builtin flexível, o AOT independente rejeita `entries()` de mapas e iteração de pares chave/valor; use o backend VM para essas operações. Iterar valores de mapa de um tipo de par do usuário continua suportado.

<a id="cleanup-container-operations"></a>

O AOT C++ independente rejeita `array<T>.remove` / `remove_at` e atribuição indexada em `map<K,T>` / `ordered_map<K,T>` quando a struct `T` exige limpeza de script, incluindo limpeza de propriedade de seus campos ou bases. Essas restrições se aplicam às operações listadas; VM, Mixed e JIT têm suporte completo a elas.

O AOT C++ independente suporta reter ou publicar o `this` de uma classe durante uma construção bem-sucedida. Se a construção falhar enquanto outra referência ainda retiver o receptor, o programa gerado relata um erro fatal em vez de retomar por meio de um `catch` de script com limpeza atrasada de subobjetos. Use o backend VM ou Core AOT quando esse caso exigir recuperação gerenciada. Referências temporárias liberadas durante o desenrolamento não acionam essa restrição.

<a id="standalone-file-io"></a>

As operações de arquivo C++ independentes suportadas aceitam caminhos UTF-8 e rejeitam NUL embutido. No Windows, caminhos absolutos longos, incluindo caminhos UNC completos, recebem o tratamento nativo de caminhos longos; caminhos relativos permanecem relativos e não recebem automaticamente um prefixo de caminho estendido. Limites de sistema de arquivos, permissões e sistema operacional ainda se aplicam. Isso é separado das regras léxicas de consulta de caminho em [a referência de fundação](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/foundation.md).

Argumentos de referência indexados também exigem identidade de elemento gerenciada pelo Core. O AOT de código-fonte C++ independente os rejeita em vez de revincular uma referência a um armazenamento substituto ou aceitar um elemento ausente após a execução de argumentos posteriores. Use Core AOT, VM, Mixed ou JIT para essas chamadas; leituras e atribuições indexadas comuns continuam suportadas.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
