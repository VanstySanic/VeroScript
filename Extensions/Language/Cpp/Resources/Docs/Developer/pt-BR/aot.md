# Emissor AOT C++

`VeroScriptCppAot` emite C++ a partir de um programa VeroScript verificado pela compilação. A
API pública suporta strings de código-fonte, arquivos, programas, uma única string de código-fonte
gerada e resultados `FCppAotSourceBundle` contendo arquivos relativos e um manifesto JSON.

## Invariante de pacote

O pacote gerado usa intencionalmente uma única unidade de tradução C++ mais fragmentos `.inl`
gerados. Dividir a saída textual em módulos vinculados independentemente alteraria a
instanciação de templates, a vinculação interna e a ordem de inicialização global. O layout do
pacote é, portanto, um contrato de saída, e não uma escolha opcional de formatação.

## Elegibilidade e suporte de runtime

O emissor valida o módulo de entrada e aceita apenas os formatos suportados de `main`:
`void main()`, `int main()` ou as formas correspondentes com `string[] args`. Ele emite
suporte de compatibilidade apenas para os recursos usados pelo programa, incluindo valores,
contêineres, canais e tarefas worker. Variáveis globais e campos estáticos de workers AOT são
isolados por thread nativa; canais são o recurso explícito de compartilhamento sincronizado.

Entradas de tarefa nomeadas por string, `std::concurrent::cancel_task()` / `std::concurrent::cancel_requested()` cooperativos e as operações de sistema de arquivos
`std::filesystem::is_file()`, `std::filesystem::is_directory()` e `std::filesystem::remove_dir()` são
suportados. Entradas de tarefa chamáveis e reflexão executável `field_info<T>` /
`method_info<T>` são rejeitadas com um diagnóstico AOT.

O emissor deve rejeitar um programa quando o rebaixamento alterar a semântica numérica, de
propriedade, de exceção, de destruição, de módulo ou de concorrência do VeroScript. Ele não deve
retornar código-fonte parcial após uma falha de compilação, verificação de elegibilidade, etapa de
rebaixamento ou gravação de saída.

O `array<bool>` gerado usa um slot booleano endereçável por elemento para que a indexação e os
argumentos por referência possam fornecer um `bool&` real. Seu armazenamento de elementos não é
compactado por bits e usa mais memória do que `std::vector<bool>` com capacidade igual.

## Manutenção

O cabeçalho público do emissor, a implementação do emissor, os testes de código-fonte gerado, os
testes de pacote e o caminho de validação de arquivos gerados são autoritativos. Qualquer novo
auxiliar de runtime deve ser adicionado somente quando um teste demonstrar o comportamento
correspondente do VeroScript e o auxiliar permanecer autossuficiente no pacote gerado.

Consulte [AOT C++ — Templates de pares do usuário](../../User/pt-BR/aot.md#cleanup-container-operations).

Mantenha a conversão decimal independente alinhada com `Shared/Private/VeroScriptFloatParsing.h`. Os componentes `VeroScriptFloatParsingSource.h`, `MakeRuntimeSupport` do emissor e o `VsFloatParsingDetail` gerado formam o caminho de saída autossuficiente. Ao mover a entrada compartilhada, atualize juntos o caminho de leitura no CMake e a dependência de configuração; os consumidores gerados não devem precisar de um cabeçalho privado da árvore de código-fonte. Valide o arredondamento independente para a largura de destino e o comportamento de localidade/intervalo separadamente da execução do Core AOT.

<a id="standalone-file-paths"></a>

O `VsPathFromUtf8` gerado permanece autossuficiente. No Windows, tanto o ramo `char8_t` quanto o ramo `u8path` do C++17 constroem um caminho, tornam os separadores nativos e adicionam um prefixo estendido apenas a caminhos absolutos com pelo menos 248 unidades UTF-16 nativas. UNC completo usa a forma estendida de UNC; um prefixo estendido existente é preservado e caminhos relativos não são tornados absolutos. Mantenha a rejeição de NUL embutido antes da conversão. Atualize juntos a geração de E/S de arquivos e a cobertura de regressão para Unicode, caminhos absolutos/UNC longos, caminhos relativos e ambos os ramos de padrão de linguagem; não exija um cabeçalho de código-fonte privado nos consumidores emitidos.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
