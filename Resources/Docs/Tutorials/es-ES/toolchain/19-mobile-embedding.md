# 19: Ejecutar un script en una aplicación móvil

Usa un SDK móvil coincidente en una aplicación Android o iOS. La aplicación ya debe alojar el CPython de destino o usar .NET 10 MAUI; los paquetes de escritorio no proporcionan binarios nativos móviles. Estas integraciones son experimentales.

[Python](../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/mobile.md) · [CSharp](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/mobile.md)

1. Sigue la guía del enlace seleccionado para desplegar las bibliotecas nativas e instalar los recursos de biblioteca estándar y localización. Completa la instalación de recursos antes de crear una `Session`.

2. En un único hilo de trabajo, carga los catálogos, selecciona el idioma, crea/configura una `Session` de VM, carga `import "core.vs"; void main() { print(42); }`, comprueba los resultados tanto de carga como de ejecución, recoge el callback de impresión y cierra la `Session`. Devuelve el `42` recogido al hilo de interfaz de usuario.

3. Vuelve a probar con `void main() { int x = ; }` y un idioma distinto del inglés. Muestra los diagnósticos y confirma que la interfaz sigue respondiendo. Restaura el script válido, aplica límites de ejecución y valida la aplicación final firmada en cada destino admitido.

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/toolchain/19-mobile-embedding.md) · [de-DE](../../de-DE/toolchain/19-mobile-embedding.md) · [es-ES](19-mobile-embedding.md) · [fr-FR](../../fr-FR/toolchain/19-mobile-embedding.md) · [it-IT](../../it-IT/toolchain/19-mobile-embedding.md) · [ja-JP](../../ja-JP/toolchain/19-mobile-embedding.md) · [ko-KR](../../ko-KR/toolchain/19-mobile-embedding.md) · [pt-BR](../../pt-BR/toolchain/19-mobile-embedding.md) · [ru-RU](../../ru-RU/toolchain/19-mobile-embedding.md) · [zh-CN](../../zh-CN/toolchain/19-mobile-embedding.md) · [zh-TW](../../zh-TW/toolchain/19-mobile-embedding.md)
