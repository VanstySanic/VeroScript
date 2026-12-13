# Runtime 0.2.1

- No Windows, a CLI agora reconhece extensões de arquivo suportadas em caminhos UTF-8 mesmo quando o nome do arquivo contém caracteres fora da página de código do sistema.
- O adaptador de depuração suporta inicialização preparada e anexação a programa preparado quando o host anuncia a capacidade correspondente. Um host compatível pode relatar atividade de corrotina mantendo a conexão de depuração aberta durante a suspensão. Consulte [depuração preparada de host](../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/debugging.md#prepared-host-debugging).
- O servidor de linguagem reconhece sintaxe de corrotina nos contextos apropriados. Se uma renomeação LSP relatar um retorno de carro isolado, converta os documentos afetados para LF ou CRLF e tente novamente. Consulte [quebras de linha na renomeação](../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/lsp.md#rename-line-endings).

Para atualizar, instale ou extraia o [Runtime correspondente](../../../../VeroScriptInstaller/Resources/Docs/User/pt-BR/index.md) incluindo sua biblioteca padrão e diretório `Vm/`. Verifique o executável selecionado com `veroscript --version`. Recompile bytecode e aplicativos antigos antes de implantar. Mesmo um `.vsapp` baseado em código-fonte declara a versão exata do Core no manifesto do aplicativo. Consulte [contêineres de aplicativo](../../../../VeroScriptApplication/Resources/Docs/User/pt-BR/index.md) e a [referência da CLI](../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md).

---

[Notas de versão](index.md) · [Guia de lançamento do Core 0.2.1](core-0.2.1.md)

<!-- locale-navigation -->

[English](../en-US/runtime-0.2.1.md) · [Deutsch](../de-DE/runtime-0.2.1.md) · [Español](../es-ES/runtime-0.2.1.md) · [Français](../fr-FR/runtime-0.2.1.md) · [Italiano](../it-IT/runtime-0.2.1.md) · [日本語](../ja-JP/runtime-0.2.1.md) · [한국어](../ko-KR/runtime-0.2.1.md) · **Português** · [Русский](../ru-RU/runtime-0.2.1.md) · [简体中文](../zh-CN/runtime-0.2.1.md) · [繁體中文](../zh-TW/runtime-0.2.1.md)
