# Localização de diagnósticos

Esta página aborda o idioma de diagnósticos e a interface de ferramentas de host. Os catálogos carregados selecionam o texto de exibição sem alterar a semântica dos scripts. O texto da aplicação usa a [API std::i18n](standard-library/i18n.md) separada; alterar o contexto de uma aplicação não altera o idioma de diagnóstico do processo.

A seleção de idioma aplica-se aos diagnósticos representados nos catálogos carregados. A ajuda da CLI e algumas mensagens de validação de argumentos permanecem atualmente em inglês; mensagens ausentes dos catálogos mantêm seu texto original.

## Política de suporte

Os pacotes padrão incluem os catálogos de diagnóstico publicados pelo projeto. Os idiomas disponíveis para sua aplicação dependem dos catálogos que ela realmente carrega; use `GetAvailableLanguageTags` (ou a API correspondente do SDK) para inspecioná-los. Um diretório de cultura adicional válido pode fornecer outro idioma. Distribua esse diretório junto com sua aplicação ou carregue sua raiz de catálogo explicitamente.

As aplicações devem usar tags BCP 47 canônicas, como `en-US`, `zh-CN` e `zh-TW`. O runtime também normaliza formas comuns de sistema operacional, como `ja_JP.UTF-8`, tags com um `@modifier` e `C`/`POSIX`; a forma resolvida usa hífens, idioma em minúsculas, escrita em iniciais maiúsculas (*title-case*) e subtags alfabéticas de região em maiúsculas.

A normalização remove espaços em branco ao redor e elimina sufixos de codificação e modificador antes de resolver `C`/`POSIX` para `en-US`; isso também cobre `C.UTF-8` e `POSIX.UTF-8@modifier`.

## Correspondência e fallback

A resolução de idioma procede da seguinte forma:

1. corresponde exatamente a uma tag canônica já carregada;
2. remove a última subtag repetidamente e tenta tags pai;
3. escolhe um candidato determinístico do mesmo idioma principal;
4. se nenhum candidato existir, uma API de seleção explícita relata falha, enquanto a inicialização usa `en-US` como fallback.

A escrita chinesa é preservada: `zh-Hant-HK` pode corresponder a `zh-TW` e `zh-Hans` pode corresponder a `zh-CN`. Uma subtag explícita `Hans` ou `Hant` tem prioridade sobre a inferência de região; subtags de extensão e de uso privado não selecionam a escrita. Com os catálogos padrão, `zh-Hans-TW` corresponde a `zh-CN` e `zh-Hant-CN` corresponde a `zh-TW`. Uma solicitação de chinês simplificado ou chinês tradicional não corresponde silenciosamente à escrita oposta. Quando um arquivo traduzido ou uma chave de mensagem está ausente, o runtime usa o texto `en-US` correspondente como fallback, desde que a linha de base em inglês contenha essa entrada.

Após `TrySetLanguageFromTag` ter sucesso, o idioma ativo é a tag canônica que realmente correspondeu. Uma seleção com falha deixa o idioma atual inalterado. `GetAvailableLanguageTags` retorna os idiomas atualmente carregados dos catálogos.

Um diagnóstico ausente da linha de base em inglês mantém seu texto original. Carregar um catálogo traduzido não traduz a saída de scripts nem strings arbitrárias da aplicação.

## Selecionando um idioma

A CLI usa `--lang`; a variável de ambiente é `VERO_LANG`:

```powershell
veroscript --lang zh-CN --check script.vs
$env:VERO_LANG = "en-US"
veroscript --check script.vs
```

A CLI inicializa o ambiente e os catálogos antes de analisar os argumentos de linha de comando, portanto `--lang` substitui `VERO_LANG`. `VERO_LANG` substitui o idioma do sistema operacional; se nenhum dos valores puder ser resolvido, a inicialização usa `en-US`. Um `--lang` explicitamente não suportado é relatado como erro de argumento.

Para uma sessão de servidor de linguagem gerenciada por editor, defina a preferência BCP 47 em
`initialize.locale` antes de abrir documentos. `workspace/didChangeConfiguration`
pode alterar configurações de análise, mas a preferência de idioma deve ser aplicada na
próxima inicialização para que cada documento aberto comece com o mesmo catálogo.
`veroscript-lsp` usa os mesmos catálogos `tooling.json` e do compilador que a CLI;
clientes devem usar IDs de diagnóstico em vez de mensagens traduzidas para lógica.
Diagnósticos de declaração do analisador sintático, incluindo as restrições de `static class` e
`static struct`, usam os mesmos IDs estáveis e o mesmo caminho de catálogo. A CLI e o LSP, portanto,
selecionam a mesma mensagem localizada para o mesmo erro de código-fonte.

## Layout de diretórios

Uma raiz de localização deve conter uma linha de base `en-US` completa. Todos os outros diretórios imediatos são diretórios de cultura, e seu nome deve ser uma tag BCP 47 canônica qualificada. O VeroScript exige atualmente um nome de cultura qualificado com hífen, portanto um diretório simples `zh`, `ja` ou não canônico `zh_cn` é rejeitado.

O layout padrão de catálogo é:

```text
localization/
  en-US/
    embedding.json
    host-binding.json
    interop.json
    i18n.json
    memory.json
    language.json
    runtime.json
    shared.json
    tooling.json
    lsp.json
    dap.json
  <culture>/
    embedding.json
    host-binding.json
    interop.json
    i18n.json
    memory.json
    language.json
    runtime.json
    shared.json
    tooling.json
    lsp.json
    dap.json
```

A árvore pode adicionar mais culturas ou dividir arquivos JSON em subdiretórios mantendo as mesmas regras:

```text
localization/
  en-US/
    runtime.json
    tooling/compiler.json
  <culture>/
    runtime.json
    tooling/compiler.json
```

O carregador descobre arquivos `.json` recursivamente e os mescla por caminho relativo. Para cada cultura traduzida:

- cada arquivo traduzido deve ter o mesmo caminho sob `en-US`;
- um arquivo traduzido não pode adicionar um ID de mensagem ausente em seu equivalente em inglês;
- um arquivo ou chave traduzida ausente usa o texto em inglês;
- arquivos dentro de uma mesma cultura não podem definir IDs de mensagem duplicados;
- um diretório de cultura não pode ser duplicado, vazio, não canônico ou não qualificado.

Cada arquivo JSON deve ser um objeto plano UTF-8 cujas chaves e valores sejam strings:

```json
{
	"diag.example": "Example message",
	"diag.with_argument": "Value: {0}"
}
```

O texto pode usar `{0}` até `{9}` para receber argumentos de diagnóstico. O JSON deve ser um objeto completo sem chaves duplicadas, escapes inválidos, UTF-8 inválido, conteúdo extra ao final ou valores que não sejam strings.

## Carregamento, substituição e mesclagem

`VERO_LOCALIZATION_DIR` seleciona uma raiz de localização completa. Defina-a antes de iniciar a ferramenta ou inicializar o SDK. Sem uma árvore explícita válida, o runtime tenta recursos empacotados ao lado do executável (`localization` e `../assets/localization`) antes dos recursos do diretório de trabalho. Para selecionar seus próprios catálogos com confiabilidade, forneça a variável de ambiente ou chame `LoadCatalogDirectory` explicitamente. A descoberta automática só é executada enquanto nenhuma árvore de catálogo tiver sido carregada.

`LoadCatalogDirectory` valida e substitui toda a árvore de catálogos do processo; se o carregamento falhar, a árvore carregada anteriormente permanece ativa. `MergeCatalogDirectory` exige que seu argumento seja uma árvore de catálogos válida e completa e, em seguida, mescla cada cultura no conjunto ativo: IDs de mensagem existentes são preservados por padrão e substituídos somente quando a sobrescrita é explicitamente habilitada. Ambas as operações usam o estado de localização seguro para threads e de escopo de processo do núcleo.

Uma raiz de biblioteca padrão, uma raiz de pacote de biblioteca ou um diretório irmão de um arquivo de módulo pode conter um diretório `localization/`. O carregador de módulos mescla essas árvores sem sobrescrever IDs existentes, permitindo que uma biblioteca adicione suas próprias mensagens sem alterar inesperadamente o texto do host. Sobreposições de código-fonte (*source overlays*) mantêm seu caminho lógico de módulo, de modo que catálogos irmãos continuam detectáveis.

## Limites do SDK

- Um host C++ usa a API `VeroScript::Locale` diretamente; o idioma e o estado dos catálogos têm escopo de processo no núcleo.
- Interop expõe a mesma política por meio de `vs_interop_locale_set_language`, `vs_interop_locale_get_language`, `vs_interop_locale_get_available_languages`, `vs_interop_locale_load_catalog_directory` e `vs_interop_locale_merge_catalog_directory`.
- Uma compilação WebAssembly/WASM incorpora a árvore `localization` completa do tempo de compilação em seu sistema de arquivos virtual; `setLanguage` pode selecionar apenas culturas incluídas nessa compilação, enquanto `language` e `availableLanguages` relatam o idioma atual canônico e os catálogos disponíveis.

Consulte [Ferramenta de linha de comando](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md) para opções de CLI e variáveis de ambiente, [Integração com host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md) para hosts C++, [SDK Interop](../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md) para a ABI C e [SDK WebAssembly/WASM](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md) para a fronteira Web.

As ferramentas independentes Python Frontend, BindGen, Transpiler e AOT selecionam mensagens `python_tools.*` de forma independente do runtime nativo. Sua opção `--lang` tem precedência sobre `VERO_LANG` e o locale do sistema. Elas normalizam tags do sistema operacional, preservam a escrita chinesa e resolvem catálogos exatos, pai e depois determinísticos do mesmo idioma com fallback para inglês. Isso não altera o idioma de escopo de processo do SDK nativo. Consulte [Frontend Python](../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/frontend.md).


## Localização móvel explícita

O Android AAR nativo e o SDK C ABI para iOS fornecem catálogos localizados e exigem carregamento explícito. Copie a árvore completa para um diretório real pertencente ao aplicativo antes de executar scripts; caminhos de assets de APK não são diretórios do sistema de arquivos. Os recursos do Android AAR ficam em `veroscript/localization`; os recursos do SDK iOS ficam em `assets/localization`. O Android expõe `VeroScriptEngine.loadCatalogDirectory(path)` e `setLanguage(tag)`; ambos retornam sucesso booleano. A ABI C para iOS expõe `vs_interop_locale_load_catalog_directory` e `vs_interop_locale_set_language`; libere os buffers de erro com `vs_interop_buffer_destroy`. Verifique cada valor de retorno.

Aplicações móveis C# primeiro instalam recursos com `VeroScriptMobileResources.InstallAsync`, depois chamam `VeroScriptRuntime.LoadCatalogDirectory` e definem `VeroScriptRuntime.CurrentLanguage`. O Python carrega a árvore adjacente `veroscript/localization` ao importar `veroscript`; preserve essa árvore no pacote implantado e depois chame `veroscript.set_language`. Consulte [Integração móvel C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/mobile.md) e [Integração móvel Python](../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/mobile.md).

A seleção de idioma tem escopo de processo, não por mecanismo. Uma seleção com falha preserva o idioma atual. A saída dos scripts não é alterada. Mensagens ausentes dos catálogos mantêm seu texto original; falhas de alocação também podem manter o texto em inglês.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/localization.md) · [de-DE](../de-DE/localization.md) · [es-ES](../es-ES/localization.md) · [fr-FR](../fr-FR/localization.md) · [it-IT](../it-IT/localization.md) · [ja-JP](../ja-JP/localization.md) · [ko-KR](../ko-KR/localization.md) · [pt-BR](localization.md) · [ru-RU](../ru-RU/localization.md) · [zh-CN](../zh-CN/localization.md) · [zh-TW](../zh-TW/localization.md)
