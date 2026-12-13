# Vinculações, pacotes e compatibilidade em C#

## Modelo de vinculação do host

Definições gerenciadas representam funções do host, tipos do host, membros, operadores,
anotações, valores de enumeração, documentação, parâmetros de tipo e callbacks de
protocolo. Protocolos de tipos do host podem incluir clonagem, igualdade, hash e
fábricas de subclasse. Modelos de tipos genéricos do host são instanciados por meio do
contrato de callback do Interop e devem preservar a identidade de tipo usada pelo catálogo.

O catálogo gerado consiste em metadados. Os callbacks de registro conectam objetos e
funções gerenciados ativos; um catálogo por si só não invoca um método C#.

## Pacotes

As opções de compilação de pacote incluem tipo de pacote, nome do pacote, versão do pacote,
metadados do host e política de informações de depuração. Um pacote é lido a partir de bytes,
expõe metadados e bytes canônicos assinados e é descartado explicitamente. O carregamento
consome o módulo compilado somente quando a sessão aceita o pacote e o formato de seu tipo
e ponto de entrada.

## Compatibilidade de API

O contrato de API verificado é a fronteira de compatibilidade para tipos gerenciados públicos,
construtores, propriedades, valores de enumeração, assinaturas de callback e frameworks de
destino. Alterações de layout nativo devem ser revisadas em conjunto com
`VeroScriptInterop.h`. Uma alteração em wrapper permanece incompleta até que os testes
gerenciados, o contrato de API pública, a verificação de pacotes e o consumidor nativo da ABI
continuem consistentes.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/bindings-and-packages.md) · [de-DE](../de-DE/bindings-and-packages.md) · [es-ES](../es-ES/bindings-and-packages.md) · [fr-FR](../fr-FR/bindings-and-packages.md) · [it-IT](../it-IT/bindings-and-packages.md) · [ja-JP](../ja-JP/bindings-and-packages.md) · [ko-KR](../ko-KR/bindings-and-packages.md) · [pt-BR](bindings-and-packages.md) · [ru-RU](../ru-RU/bindings-and-packages.md) · [zh-CN](../zh-CN/bindings-and-packages.md) · [zh-TW](../zh-TW/bindings-and-packages.md)
