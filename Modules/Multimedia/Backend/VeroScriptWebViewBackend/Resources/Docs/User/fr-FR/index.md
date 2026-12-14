# WebView Backend

## Utiliser le service

`VeroScript::WebView::Backend` fournit le moteur WebView natif de la plateforme pour `VeroScript::WebView` : `webview2` (Edge WebView2) sous Windows, `wkwebview` (`WKWebView`) sous macOS et `webkitgtk` (`WebKitGTK`) sous Linux.

Appelez `ProbeNativeRuntime(BrowserExecutableFolder)` pour inspecter `FNativeRuntimeInfo` (plateforme prise en charge, disponibilité du runtime, identifiant du fournisseur, type de handle parent requis, version et diagnostic). Utilisez `CreateNativeService(Error, BrowserExecutableFolder)` pour créer le service directement ou `RegisterNativeProvider()` pour l’enregistrer dans `WebView::GetGlobalProviderRegistry()`.

## SDK et intégration

```cmake
find_package(VeroScriptWebViewBackend 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

Nom du paquet : `vs-webview-backend`. Activez avec `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` (`OFF` par défaut). Sous Windows, fournissez `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>` vers un paquet NuGet `Microsoft.Web.WebView2` extrait ; sous macOS, les frameworks système `Cocoa` et `WebKit` sont liés automatiquement ; sous Linux, `pkg-config` recherche `webkit2gtk-4.1` et `gtk+-3.0`. Si le SDK plateforme manque sous Windows ou Linux, un mode de repli diagnostique est compilé.

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/fr-FR/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/fr-FR/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/fr-FR/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/fr-FR/index.md)

## Prise en charge des plateformes et licences

Windows exige un parent Win32 STA `HWND` et le runtime Edge WebView2 ; macOS exige un `NSView` sur le fil principal Cocoa ; Linux exige un conteneur GTK3 `GtkWidget` avec `webkit2gtk-4.1`. Le code VeroScript est sous licence MIT (`LICENSE`). Le SDK WebView2 relève des conditions de licence Microsoft WebView2 ([`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)), et WebKitGTK / GTK+ 3 des licences LGPL-2.1-or-later et BSD ([`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
