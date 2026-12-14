# Automazione dell'installer

Per manutentori e autori di strumenti di distribuzione. Eseguire i comandi Tool da un checkout dei sorgenti con l'SDK .NET 10. Un bundle dell'installer non è un archivio runtime portatile. Le operazioni dell'installer grafico rivolte all'utente finale sono documentate nella [guida all'installazione](../../User/it-IT/index.md).

## Punto di ingresso per sviluppo e automazione

Il Tool utilizza un bundle dell'installer espanso contenente `manifest.json` e `payload/`, non un normale ZIP Runtime. L'esempio seguente ha come target il profilo runtime; `--root` è la radice del prodotto:

Questo esempio dimostra un ciclo di vita completo: verifica, installazione iniziale, rilocazione, riparazione e disinstallazione. Eseguire solo i passaggi necessari. Seleziona solo `runtime`, quindi funziona anche con un bundle preparato usando solo `--source-runtime`. Aggiungere `examples` a `--components` solo se il manifest del bundle include tale componente; durante un aggiornamento, i componenti opzionali omessi vengono rimossi. `--root` è la radice del prodotto e il componente Runtime viene installato nella sua sottodirectory `Runtime`.

```powershell
$tool = '.\VeroScriptInstaller\Tool\VeroScriptInstaller.Tool.csproj'
$bundle = 'D:\Bundles\runtime-installer-bundle'
dotnet run --project $tool -c Release -- verify --bundle $bundle
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScript' --components runtime
dotnet run --project $tool -c Release -- install --bundle $bundle --root 'D:\Apps\VeroScriptMoved' --existing-record 'D:\Apps\VeroScript\Runtime\0.8.1\.veroscript-install.json' --components runtime
dotnet run --project $tool -c Release -- repair --bundle $bundle --record 'D:\Apps\VeroScriptMoved\Runtime\0.8.1\.veroscript-install.json'
dotnet run --project $tool -c Release -- uninstall --record 'D:\Apps\VeroScriptMoved\Runtime\0.8.1\.veroscript-install.json'
```

`--add-to-path` è un'opzione booleana del Tool senza valore e deve essere specificata esplicitamente quando desiderata. Ometterla durante un aggiornamento o una rilocazione rimuove la voce `PATH` di proprietà dell'installazione precedente. I downgrade vengono rifiutati per impostazione predefinita; aggiungere `--allow-downgrade` solo quando realmente necessario.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/automation.md) · [de-DE](../de-DE/automation.md) · [es-ES](../es-ES/automation.md) · [fr-FR](../fr-FR/automation.md) · [it-IT](automation.md) · [ja-JP](../ja-JP/automation.md) · [ko-KR](../ko-KR/automation.md) · [pt-BR](../pt-BR/automation.md) · [ru-RU](../ru-RU/automation.md) · [zh-CN](../zh-CN/automation.md) · [zh-TW](../zh-TW/automation.md)
