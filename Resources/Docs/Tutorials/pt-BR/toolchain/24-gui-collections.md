# 24: Usar coleções, navegação e diálogos

Abra o exemplo GUI fornecido, selecione itens, ordene uma tabela virtual e retorne um resultado de diálogo modal. O exemplo contém 10.000 itens de lista e linhas de tabela enquanto materializa apenas as linhas visíveis na janela de visualização.

## 1. Prepare

Use um Runtime desktop correspondente e mantenha seu diretório `Vm/` distribuído. No projeto da lição, instale e habilite `vs-gui` e os pacotes que fornecem os provedores selecionados. Esta lição usa `sdl3` para plataforma e gráficos, `rmlui` para GUI, `stb` para imagens e `font-backend` para fontes e layout de texto. Mantenha os recursos dos provedores com o projeto.

Copie os três arquivos vinculados para o mesmo diretório de projeto gravável: [main.vs](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/main.vs), [page.vswml](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswml) e [page.vswcss](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswcss). Mantenha seus nomes e layout relativo. Abra um terminal nesse diretório.

## 2. Verifique

Os comandos abaixo definem o tempo limite do processador de compilação em 20 segundos; limites de instruções e outras políticas do host continuam aplicáveis. Ajuste esses orçamentos para o projeto e o host. Uma verificação bem-sucedida retorna zero sem abrir uma janela nem executar `main`.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-check main.vs
```

## 3. Execute e interaja

Pré-visualize a entrada de script com as mesmas opções. Ela chama `Application.Run()`; feche a janela para sair. `--frames` é aceito apenas para entradas de pré-visualização ML; usá-lo com esta entrada `.vs` retorna um erro de uso.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-preview main.vs
```

Em ListView e TreeView, selecione uma linha e navegue com as setas. Altere a seleção de ComboBox e as páginas de TabView. Clique em um cabeçalho de tabela para ordenar seu texto; a ordenação é ordinal UTF-8, portanto texto com aparência numérica não é ordenação numérica. Abra o menu File e seu diálogo, depois escolha aceitar/cancelar ou pressione Escape; o texto de status mostra o resultado. Enquanto o diálogo está aberto, controles em segundo plano não recebem entrada normal de ponteiro/teclado.

## 4. Observe a virtualização

Role as duas visualizações de 10.000 linhas. Linhas lógicas permanecem na fonte de dados enquanto widgets são reciclados. A seleção pertence à chave, não à instância de widget reciclada. O exemplo usa uma altura fixa de linha de 28 unidades; conteúdo personalizado deve caber nela. Linhas de altura variável e árvores virtualizadas estão fora deste recurso.

## 5. Exercício

Altere os rótulos ou strings de status e repita a verificação. Aumente a contagem de linhas da fonte mantendo `count × rowHeight ≤ 16,777,216`; observe a rolagem novamente. Para fábricas de linha personalizadas, redefina completamente o estado reciclado e use chaves estáveis, não vazias e únicas. Consulte [Coleções, navegação e diálogos](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/pt-BR/Reference/Framework.md) para `SetVirtualSource`, overscan, propriedade e APIs de seleção.

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/toolchain/24-gui-collections.md) · [de-DE](../../de-DE/toolchain/24-gui-collections.md) · [es-ES](../../es-ES/toolchain/24-gui-collections.md) · [fr-FR](../../fr-FR/toolchain/24-gui-collections.md) · [it-IT](../../it-IT/toolchain/24-gui-collections.md) · [ja-JP](../../ja-JP/toolchain/24-gui-collections.md) · [ko-KR](../../ko-KR/toolchain/24-gui-collections.md) · [pt-BR](24-gui-collections.md) · [ru-RU](../../ru-RU/toolchain/24-gui-collections.md) · [zh-CN](../../zh-CN/toolchain/24-gui-collections.md) · [zh-TW](../../zh-TW/toolchain/24-gui-collections.md)
