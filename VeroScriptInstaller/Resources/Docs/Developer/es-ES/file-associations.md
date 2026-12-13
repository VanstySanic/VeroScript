# Implementación de asociaciones de archivos del instalador

El comportamiento público de usuario se mantiene en la [guía de instalación](../../User/es-ES/index.md#file-associations). `Core/FileAssociationModels.cs` declara `FileAssociationOptions`, `FileAssociationRecord` y registros de propiedad a nivel de valor. `InstallOptions.FileAssociations` tiene todos los valores en falso por defecto. `InstallerEngine.SupportsFileAssociations` y `GetSupportedFileAssociations(manifest)` exponen el adaptador de registro seleccionado y las capacidades del paquete; la instalación requiere el Runtime seleccionado, un manifiesto de Windows y los ejecutables e iconos declarados correspondientes.

`Core/FileAssociationRegistration.cs` planifica los cambios; `Core/Platform/IFileAssociationRegistry.cs` separa el acceso al registro de la planificación. La implementación de Windows escribe en Classes del usuario actual, en aplicaciones registradas y en entradas de capacidades propias. Las identidades de controladores tienen ámbito por instalación. No escribe ProgID predeterminados de extensión ni `UserChoice`; `.vspkg` recibe únicamente una entrada protegida de DefaultIcon. `Core/Platform/DefaultAppsSettings.cs` solicita la página de configuración y el éxito significa únicamente que la página fue solicitada.

El campo opcional `fileAssociations` del registro de instalación almacena opciones, identidad del propietario, valores y claves creadas. Un campo ausente significa que no hay asociaciones registradas. Registre la intención en el diario antes de aplicar los cambios, vuelva a comprobar el valor anterior y el marcador de propietario en el momento de la aplicación y revierta en orden inverso. La reparación y actualización no deben reclamar ediciones posteriores del usuario: las lápidas conservan la propiedad perdida. Pode únicamente claves propias vacías, preservando otras aplicaciones y valores concurrentes.

El comando `install` de la herramienta Tool acepta los modificadores `--associate-vs`, `--associate-vsapp`, `--package-icon` y `--choose-defaults`; el último requiere al menos uno de los dos primeros. Estos son modificadores de Tool, no argumentos del instalador gráfico. La aplicación App gestiona la página opcional del asistente y `App/Resources/Localization/<locale>/associations.json`; conserve las claves y marcadores de posición localizados e informe el fallo al abrir la configuración por separado del éxito de la instalación.

Cuando se permita la verificación en tiempo de ejecución, cubra capacidades no disponibles, Runtime deseleccionado, propietarios existentes, ediciones de usuario, reparación/actualización, aplicación parcial, recuperación y desinstalación mediante un adaptador/colmena de registro aislado. Verifique por separado el comportamiento real del shell de Windows. Las comprobaciones estáticas de documentación no certifican efectos del registro, actualización de iconos ni la interfaz de aplicaciones predeterminadas.

Las comparaciones de nombres de claves y valores del registro no distinguen entre mayúsculas y minúsculas, mientras que los identificadores de propiedad conservan su valor exacto. La aplicación y la reversión se ejecutan fuera del hilo de la interfaz de usuario. La reversión restaura los valores de registro antes que los archivos administrados, suprime la notificación intermedia del shell y notifica únicamente después de que tanto las referencias del registro como las rutas originales de los iconos vuelvan a ser utilizables.

<!-- docs-navigation -->

---

[Instalador](index.md)

[en-US](../en-US/file-associations.md) · [de-DE](../de-DE/file-associations.md) · [es-ES](file-associations.md) · [fr-FR](../fr-FR/file-associations.md) · [it-IT](../it-IT/file-associations.md) · [ja-JP](../ja-JP/file-associations.md) · [ko-KR](../ko-KR/file-associations.md) · [pt-BR](../pt-BR/file-associations.md) · [ru-RU](../ru-RU/file-associations.md) · [zh-CN](../zh-CN/file-associations.md) · [zh-TW](../zh-TW/file-associations.md)
