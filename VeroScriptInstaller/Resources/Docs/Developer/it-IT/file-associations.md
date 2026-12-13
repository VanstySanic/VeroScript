# Implementazione delle associazioni di file nell'installer

Il comportamento pubblico per l'utente è mantenuto nella [guida all'installazione](../../User/it-IT/index.md#file-associations). `Core/FileAssociationModels.cs` dichiara `FileAssociationOptions`, `FileAssociationRecord` e i record di proprietà a livello di valore. `InstallOptions.FileAssociations` ha tutti i campi impostati su `false` per impostazione predefinita. `InstallerEngine.SupportsFileAssociations` e `GetSupportedFileAssociations(manifest)` espongono l'adattatore di registro selezionato e le capacità del pacchetto; l'installazione richiede il Runtime selezionato, un manifest Windows e i corrispondenti eseguibili/icone dichiarati.

`Core/FileAssociationRegistration.cs` pianifica le modifiche; `Core/Platform/IFileAssociationRegistry.cs` separa l'accesso al registro dalla pianificazione. L'implementazione Windows scrive le classi dell'utente corrente, le applicazioni registrate e le voci di capacità di proprietà. Le identità dei gestori sono limitate all'installazione. Non scrive ProgID predefiniti per le estensioni né `UserChoice`; `.vspkg` riceve solo una voce `DefaultIcon` protetta. `Core/Platform/DefaultAppsSettings.cs` richiede l'apertura della pagina delle impostazioni e il successo indica solo che la pagina è stata richiesta.

Il campo opzionale `fileAssociations` del record di installazione memorizza opzioni, identità del proprietario, valori e chiavi create. Un campo assente indica nessuna associazione registrata. Registrare l'intento nel journal prima di applicare le modifiche, ricontrollare il valore precedente e il marcatore del proprietario al momento dell'applicazione ed eseguire il rollback in ordine inverso. Riparazione e aggiornamento non devono riappropriarsi di modifiche successive dell'utente: i tombstone conservano la proprietà persa. Eliminare solo le chiavi di proprietà vuote, preservando le altre applicazioni e i valori concorrenti.

Il comando `install` del Tool di bundle accetta i flag senza valore `--associate-vs`, `--associate-vsapp`, `--package-icon` e `--choose-defaults`; l'ultimo richiede almeno uno dei primi due. Si tratta di flag del Tool, non di argomenti dell'installer grafico. `App` gestisce la pagina opzionale della procedura guidata e `App/Resources/Localization/<locale>/associations.json`; preservare chiavi e segnaposto localizzati e segnalare il fallimento dell'apertura delle impostazioni separatamente dal successo dell'installazione.

Quando è consentita la verifica a runtime, coprire capacità non disponibili, Runtime deselezionato, proprietari esistenti, modifiche utente, riparazione/aggiornamento, applicazione parziale, ripristino e disinstallazione tramite un adattatore/hive di registro isolato. Verificare separatamente il comportamento effettivo della shell Windows. I controlli statici della documentazione non certificano effetti sul registro, aggiornamento delle icone o UI delle app predefinite.

I confronti tra chiavi di registro e nomi di valori non distinguono tra maiuscole e minuscole, mentre gli identificatori di proprietà mantengono il loro valore esatto. Applicazione e rollback vengono eseguiti fuori dal thread della UI. Il rollback ripristina i valori di registrazione prima dei file gestiti, sopprime la notifica intermedia della shell e invia la notifica solo dopo che sia i riferimenti di registro sia i percorsi originali delle icone sono nuovamente utilizzabili.

<!-- docs-navigation -->

---

[Installer](index.md)

[en-US](../en-US/file-associations.md) · [de-DE](../de-DE/file-associations.md) · [es-ES](../es-ES/file-associations.md) · [fr-FR](../fr-FR/file-associations.md) · [it-IT](file-associations.md) · [ja-JP](../ja-JP/file-associations.md) · [ko-KR](../ko-KR/file-associations.md) · [pt-BR](../pt-BR/file-associations.md) · [ru-RU](../ru-RU/file-associations.md) · [zh-CN](../zh-CN/file-associations.md) · [zh-TW](../zh-TW/file-associations.md)
