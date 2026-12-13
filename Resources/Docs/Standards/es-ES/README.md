# Normas de desarrollo y contribución del proyecto VeroScript

Estas normas son de lectura pública y **se aplican únicamente al desarrollo y las contribuciones al proyecto VeroScript**. No constituyen una especificación del lenguaje, un requisito de uso del SDK ni una condición adicional de la Licencia MIT. Usar, integrar o modificar VeroScript en otro proyecto no exige adoptar estas convenciones de estilo ni indicar al titular de este proyecto como titular de los derechos de autor de tu propio código. Los avisos de derechos de autor y licencias existentes siguen sujetos a la [Licencia MIT](../../../../LICENSE) y a las licencias de terceros aplicables.

Las normas (`Standards`) permanecen en el repositorio de código fuente y se publican como material para desarrolladores dentro de la documentación completa `All`. La documentación `User`, la documentación de usuario en `Resources`, así como los paquetes de distribución e instaladores de Runtime, SDK y extensiones omiten `Standards`.

Este conjunto de documentos recoge las **normas de código y publicación mantenidas manualmente** para este proyecto. Las reglas de código se aplican al código fuente propiedad del repositorio y mantenido a mano, incluidos el núcleo de VeroScript, las herramientas, las extensiones de lenguajes y otros módulos nativos y de aplicación; [PACKAGING.md](PACKAGING.md) se aplica a las colecciones de distribución oficiales y a su aceptación.

La única fuente de mantenimiento de estas normas es `Resources/Docs/Standards/`. `zh-CN` es el original normativo que define las reglas y los demás idiomas son traducciones equivalentes; la traducción no añade ni modifica reglas.
Las normas se rigen por las decisiones explícitas del responsable de mantenimiento del proyecto, y no se infieren a partir del código existente, costumbres de terceros o comportamientos predeterminados de herramientas.
Las normas anteriores se conservan en el control de versiones para comparación; solo se aplican las normas actualmente confirmadas al código nuevo o modificado de forma sustancial.

Estas normas están en desarrollo continuo: las reglas ya confirmadas deben cumplirse directamente; los aspectos no especificados no deben convertirse arbitrariamente en requisitos obligatorios. Al añadir nuevas reglas, deben incorporarse en el archivo más cercano a su lenguaje o tema.

## Niveles de exigencia

- **Obligatorio**: el código nuevo y el código modificado sustancialmente deben cumplirlo.
- **Recomendado**: se adopta de forma predeterminada; cuando haya que apartarse por limitaciones del lenguaje, compatibilidad o legibilidad, debe mantenerse coherencia local y explicar el motivo.
- **Según necesidad**: usar únicamente cuando mejore la claridad estructural, la mantenibilidad o la comprensión para quien llama al código; no debe generar código repetitivo y mecánico.
- **Provisional**: valor predeterminado recomendado actualmente; el responsable de mantenimiento puede complementarlo o sustituirlo en cualquier momento.

## Contenido

| Archivo | Contenido | Estado |
| --- | --- | --- |
| [GENERAL.md](GENERAL.md) | Principios comunes de estructura, comentarios, saltos de línea y cambios para todos los lenguajes | Establecido |
| [CPP.md](CPP.md) | Formato de C++, disposición de tipos, orden de declaración/implementación, macros y `switch` | Confirmado |
| [CSHARP.md](CSHARP.md) | Adaptación a C# de los principios estructurales de C++ y formato provisional | Provisional, revisado |
| [PYTHON.md](PYTHON.md) | Disposición de módulos, tipos y comentarios en Python | Provisional, revisado |
| [WEB.md](WEB.md) | Disposición de módulos y tipos en TypeScript/JavaScript | Provisional, revisado |
| [VEROSCRIPT.md](VEROSCRIPT.md) | Disposición de código fuente y tipos en VeroScript | Provisional, revisado |
| [PACKAGING.md](PACKAGING.md) | Empaquetado, artefactos compartidos, perfiles de destino, aceptación y reconstrucción limpia | Adoptado; diseño y contratos estáticos implementados |

## Ámbito y migración

- Las reglas de código se aplican al código fuente y comentarios propiedad del repositorio mantenidos manualmente; el empaquetado y la publicación siguen [PACKAGING.md](PACKAGING.md).
- `ThirdParty/`, los directorios generados, los archivos autogenerados y los datos de prueba sin procesar usados para probar analizadores sintácticos no requieren migración obligatoria.
- Los archivos nuevos deben cumplir íntegramente la norma correspondiente; al modificar archivos existentes, prioriza que el código nuevo y el relacionado la cumplan, sin reordenar a gran escala código no relacionado durante un cambio funcional.
- Los contratos válidos de lenguaje, ABI, protocolo o compilación prevalecen sobre las reglas de formato. En caso de conflicto, preserva el contrato y registra la excepción en la norma correspondiente.

## Mantenimiento

Los cambios normativos deben ser pequeños y explícitos: indicar la regla, el ámbito, los ejemplos necesarios y las excepciones. No promuevas un estilo incidental de un archivo histórico a regla global.

- Modifica primero el original en `zh-CN` y sincroniza en el mismo cambio las traducciones de los demás idiomas registrados. Los niveles de exigencia, el ámbito, las excepciones y el estado «provisional» deben mantenerse equivalentes.
- Mantén el texto de cada idioma en este directorio; revisa los ejemplos al cambiar las reglas y no infieras nuevas reglas a partir del código existente.
- Las normas se mantienen en `Resources/Docs/Standards/<locale>`: `zh-CN` define las reglas y las traducciones de los idiomas registrados se mantienen equivalentes. Tras modificarlas, ejecuta `python Resources/Tools/Packaging/veroscript_docs.py check` y `check-collection`. Las normas canónicas solo se incluyen en `All` como material para desarrolladores, no en `User` ni en paquetes funcionales.
- No traduzcas el código, las API, los campos de protocolo, los comandos ni el encabezado SPDX de dos líneas; los comentarios en los ejemplos de código siguen estando en inglés.
