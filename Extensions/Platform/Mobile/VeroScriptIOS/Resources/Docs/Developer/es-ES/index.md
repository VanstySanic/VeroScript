# iOS — Documentación para desarrolladores

iOS es propietario del adaptador Objective-C/Objective-C++ y de la integración del XCFramework estático. Mantén el despacho de interfaz de usuario y el ciclo de vida de la aplicación en el adaptador o host; preserva la identidad de dispositivo/simulador en cada porción.

Las responsabilidades compartidas de compilación integrada, ciclo de vida, salida de paquetes y localización se mantienen en [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/es-ES/index.md).

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py ios --out-root dist/mobile/ios
```

El empaquetado de iOS requiere macOS/Xcode, tres compilaciones de porción y comprobaciones de `LC_BUILD_VERSION`/CPU/versión mínima de iOS para cada objeto de archivo. Rechaza archivos de macOS o de plataforma mixta. El enlazado real de aplicaciones Objective-C/Swift, la firma, el paso a segundo plano/reanudación, la cancelación y las mediciones de recursos siguen siendo puertas de publicación.

[Documentación para usuarios](../../User/es-ES/index.md)

## Recursos móviles y localización

El inventario compartido de catálogos móviles, las rutas de despliegue y el procedimiento de carga explícita se mantienen en [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/es-ES/index.md#mobile-localization).

La propiedad de los búferes de traducción, los errores y el mantenimiento de exportaciones se especifican en [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/es-ES/abi-and-lifetime.md#localization-abi).

<a id="ios-acceptance-evidence"></a>

Mantén evidencias por identidad exacta de fuente/artefacto, versión de Xcode y SDK, destino de despliegue, SO en tiempo de ejecución y arquitectura de dispositivo/simulador. Compila arm64 de dispositivo y arm64/x86_64 de simulador por separado con CMAKE_SYSTEM_NAME=iOS y el sysroot iphoneos/iphonesimulator correspondiente; las compilaciones integradas usan Interop estático. Valida los archivos combinados y el XCFramework antes de consumirlos desde aplicaciones Objective-C++, Swift, ABI de C y AOT estático. Comprueba importaciones, puenteo NSError/fábrica, recursos del paquete, reutilización de caché escribible, denegación de capacidades, cancelación, análisis/recuperación con pila pequeña, ciclo de vida ARC y paso a segundo plano/reanudación en una aplicación real. Una porción de dispositivo compilada no equivale a ejecución en dispositivo físico; la firma y las capturas en simulador no cualifican firma de dispositivo, Metal nativo ni rendimiento. La compilación con iOS 15.0 mínimo no establece validación en tiempo de ejecución en iOS 15. Conserva recibos reales y diferencias de código fuente en evidencias temporales, no en párrafos de estado fechados en los manuales; los recibos existentes de simulador nunca aprueban automáticamente una compilación posterior.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
