# Manutenção do serviço de compilação

## Planejamento e execução

`FBuilder::Plan` congela o grafo, identidades de código-fonte/artefato, provedores e modelo de inicializador sem executar processadores, fábricas ou subprocessos. Caminhos de fronteira em `FBuildRequest` são absolutos; caminhos de configuração são resolvidos em relação à raiz do projeto selecionada sem alterar o diretório do processo. `FServices` retém catálogos do host, callbacks e identidade explícita de toolchain/ambiente. O `Plan` do provedor deve permanecer livre de efeitos colaterais de execução.

`FBuilder::Execute` verifica novamente as entradas congeladas; entradas alteradas exigem um novo plano. Rastreie entradas adicionais do provedor por meio de `FStepContext::TrackInput` sem substituir um resumo existente. Referências de artefatos são interpretadas apenas em campos de entrada declarados; `options` do provedor permanecem JSON opaco. Identidades de cache incluem configuração, conteúdo upstream, identidade do provedor e hashes de saída. Cache personalizado exige uma identidade determinística explícita de provedor/toolchain; processadores dinâmicos e compilações sensíveis a criptografia/confiança executam de forma conservadora.

## Varredura e inspeção de código-fonte

Veja [Incorporando o serviço de compilação](../../User/pt-BR/index.md#embedding-build-service) para a interface pública. Verifique separadamente o roteamento de declarações e o de compilação padrão. Cubra entradas protegidas ou geradas, resoluções de importação obsoletas, provas de entrada não reutilizáveis e saída inválida do gravador de pacotes.

## Publicação e política de destino

Publique cada alvo atomicamente em seu volume com recibos de propriedade. Nunca sobrescreva saídas estrangeiras/modificadas. Uma falha em um alvo posterior não desfaz alvos independentes já publicados. Mantenha proprietários de artefatos e concessões de implantação vivos enquanto consumidores usam o conteúdo. `Deploy` e `LeaseDeployment` consomem ambientes congelados instalados sem fallback de instalação.

Valide o conteúdo da aplicação em relação à plataforma/ABI de destino selecionada, não ao host de compilação; a execução nativa real ainda requer validação no destino. Aplicações em código-fonte retêm padrões portáveis de compilação e uso de ambiente de runtime+compilação, e rejeitam caminhos de pesquisa exclusivos de desenvolvimento. Componentes de runtime e modelos de bootstrap são entradas explícitas verificadas; alterar bytes do modelo invalida plano/cache. Mantenha wrappers nativos de plataforma e assinatura separados da montagem de conteúdo.

Processos recebem arrays de executável/argumentos sem um shell. Scripts restritos expõem auxiliares declarados de entrada/saída e impõem limites; provedores/processos nativos confiáveis não constituem uma sandbox de sistema operacional. A proteção de recursos verifica assinaturas existentes de artefatos antes da transformação. A recriptografia decodifica um envelope existente uma vez; alterar conteúdo assinado exige uma nova política, enquanto cópias inalteradas mantêm suas assinaturas. Falhe antes da publicação quando a verificação falhar e nunca serialize chaves secretas em configurações ou artefatos.

## Integração e verificação

Mantenha `Public/VeroScriptBuild.h`, planejamento/execução de grafo, `Resources/Schemas/veroscript-build.schema.json`, análise de CLI e adaptadores de Application/pacotes consistentes. A compilação raiz habilita `VeroScriptBuildTests`; `Resources/Examples/hello` e `Resources/Examples/generated` exercitam saídas de aplicação/biblioteca/distribuição e geradores de script. Verificações de manutenção devem cobrir planos obsoletos, invalidação de cache, concessões de proprietário, seleção de alvo, falhas de assinatura e publicação atômica. Fluxos de CLI e exemplos executáveis estão no guia do usuário; execução e assinatura de plataforma exigem validação registrada separadamente.

<!-- docs-navigation -->

---

[Guia do usuário](../../User/pt-BR/index.md) · [Documentação do desenvolvedor](../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
