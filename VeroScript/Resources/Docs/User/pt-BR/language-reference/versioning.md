# Versionamento e compatibilidade


As informações de versão afetam arquivos de código-fonte, caches de bytecode, pacotes de aplicação, pacotes de biblioteca e vinculações de host. Uma implantação deve usar versões de linguagem e runtime mutuamente compatíveis para todos esses componentes.

Inspecione a versão instalada com:

```powershell
veroscript --version
```

## Compatibilidade de formatos de arquivo

O formato de bytecode do Core tem sua própria versão. `veroscript --version` a informa junto com a versão nativa. A ABI C Interop é `0.1.2` (`0x102`). WebAssembly usa sua ABI independente `0.1.1`. Carregadores de bytecode exigem correspondência exata de versão de formato e assinatura mágica (*magic*). Recompile a partir do código-fonte arquivos `.vsbc`, `.vsapp` e `.vslib` feitos com compilações de desenvolvimento mais antigas; não há compatibilidade com esses binários.

- `.vs` é código-fonte e normalmente deve ser verificado novamente pelo compilador correspondente;
- `.vsbc` é um cache de bytecode e não deve ser tratado como formato de distribuição entre versões;
- `.vsapp` é um pacote de aplicação executável e deve corresponder à sua versão de runtime e de pacote;
- `.vslib` é um pacote de biblioteca cujas declarações públicas, versão de pacote e runtime devem permanecer compatíveis.

Após uma atualização de versão, execute `--check` novamente, recompile os pacotes e regenere ou valide os artefatos nativos ao usar AOT ou vinculações de host.

As APIs atuais de comprimento e índice linear usam `int64`. Recompile pacotes binários e caches de bytecode produzidos antes dessa alteração, mesmo que `--version` informe a mesma versão do produto. Use a biblioteca padrão correspondente e regenere saídas AOT ao atualizar.

## Limites da linguagem

A implementação atual não fornece semântica de ponteiros de script; cláusulas finais `requires (...)`, declarações `concept`, atalhos `template<Concept T>` (dentro do escopo v1 documentado), `__VA_OPT__` para macros variádicas, capturas por referência em lambdas, retornos por referência e reflexão em tempo de execução são recursos públicos. Interfaces gráficas de usuário ficam fora do runtime principal. Trate a lista de recursos implementados e as notas de versão como referência oficial em vez de assumir que a sintaxe de C++ está automaticamente disponível.

## Compatibilidade de vinculação de host

Use a versão instalada do pacote do SDK em `find_package(VeroScript ...)`. Vinculações pré-compiladas podem exigir exatamente a versão e a compilação do SDK com as quais foram compiladas. Para pacotes nativos instaláveis, `requires.core` verifica a versão do Runtime nativo. A reutilização também depende da ABI registrada, do alvo e das dependências. [Requisitos de alvo de pacotes nativos](../../../../../../VeroScriptPackageManager/Resources/Docs/User/pt-BR/authoring.md#native-package-targets)

Vinculações de host dependem não apenas de nomes de funções, mas também de tipos de parâmetros, tipos de retorno, tipos de elementos de contêineres, tipos de chave/valor e tempo de vida de objetos do host. Quando esses limites mudarem, atualize juntos o catálogo de vinculações, o código do host e os chamadores em script e, em seguida, repita a verificação e a validação em tempo de execução.

## Limites de formato de artefato, imagem e cache

Distinga quatro camadas separadas ao atualizar ou implantar artefatos:

- **Contêiner ZIP `.vsapp` externo**: validado por `veroscript-app.json` e `veroscript-app.files.json`, incluindo correspondência exata de `requirements.coreVersion` com o Core alvo e identidade do lock de dependências. Uma entrada `source` compila sob esse Core alvo; uma entrada `compiled-image` (`program/entry.bin`) valida adicionalmente a imagem `VSPK` incorporada.
- **Imagem binária de pacote `VSPK` incorporada**: assinatura mágica `VSPK` permanentemente fixa (`1.1`) usada por bibliotecas `.vslib` e imagens de entrada `.vsapp` compiladas. Artefatos `.vslib` e `.vsapp` compilados mais antigos e incompatíveis são rejeitados antes do carregamento e devem ser recompilados a partir do código-fonte.
- **Cache gerenciado de inicialização `.vsbc`**: assinatura mágica `VSBC` permanentemente fixa com versão de bytecode independente (`0.7.1`). Caches de inicialização `.vsbc` obsoletos invalidam-se automaticamente e são reconstruídos a partir do código-fonte.
- **Cache incremental em disco local `VSIC v3`**: cache opcional por módulo do compilador (`mod_<sha256_24>.vsic`, `FormatVersion = 3`, chaveado por `VEROSCRIPT_CORE_IMPLEMENTATION_ID` e resumo SHA-256 do payload; distinto da versão da prova de entrada de compilação `CompileInputProofVersion = 3`). Shards legados `VSIC v1`/`v2` e qualquer incompatibilidade, corrupção, aviso ou diretório sem permissão de escrita fazem fallback silencioso para compilação em memória sem afetar `VSBC`, `VSPK` ou a ABI C Interop `0x102`.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-reference/versioning.md) · [de-DE](../../de-DE/language-reference/versioning.md) · [es-ES](../../es-ES/language-reference/versioning.md) · [fr-FR](../../fr-FR/language-reference/versioning.md) · [it-IT](../../it-IT/language-reference/versioning.md) · [ja-JP](../../ja-JP/language-reference/versioning.md) · [ko-KR](../../ko-KR/language-reference/versioning.md) · [pt-BR](versioning.md) · [ru-RU](../../ru-RU/language-reference/versioning.md) · [zh-CN](../../zh-CN/language-reference/versioning.md) · [zh-TW](../../zh-TW/language-reference/versioning.md)
