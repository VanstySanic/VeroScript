# Frontend de Python

`VeroScriptPythonFrontend` es el frontend estático de declaraciones compartido por el generador de enlaces de Python y el transpilador de Python a VeroScript. Analiza código fuente tipado de Python sin importar ni ejecutar el módulo de entrada y emite un modelo estable de declaraciones propiedad de VeroScript.

## Límite y superficie admitida

El frontend registra ubicaciones de origen, información de módulos e importaciones, funciones tipadas, clases, dataclasses, enumeraciones enteras, campos anotados, parámetros, decoradores, documentación y anotaciones de tipo normalizadas. También conserva los nombres calificados y la estructura de módulos relativa al proyecto.

La entrada aceptada es deliberadamente más estrecha que Python. La ejecución a nivel superior, las sentencias ejecutables no admitidas, las sentencias anidadas en cuerpos de clase, los tipos dinámicos o no resueltos y las construcciones cuya semántica no pueda ser representada por las herramientas posteriores de VeroScript producen diagnósticos. La entrada nunca se importa, por lo que el análisis no produce efectos secundarios en la aplicación.

## Comando de un solo archivo

```powershell
python -m veroscript_python_frontend input.py -o input.python-ast.json
```

Usa `--module-name` cuando el nombre lógico de módulo del archivo fuente deba ser explícito. `--lang` selecciona el idioma de los diagnósticos y `--version` imprime la versión de la herramienta. La salida es UTF-8 y solo se reemplaza después de que el análisis tenga éxito.

## Comando de proyecto

```powershell
python -m veroscript_python_frontend package/models.py package/service.py `
  --project-root . --output-dir generated/frontend
```

El modo proyecto analiza todas las entradas como un único conjunto de declaraciones, preserva la estructura de paquetes, resuelve declaraciones entre archivos y escribe un `*.python-ast.json` por entrada más `frontend.manifest.json`. Las entradas duplicadas, nombres de módulos duplicados y archivos fuera de `--project-root` fallan antes de reemplazar cualquier salida. `--output-dir` no puede combinarse con `-o` ni con `--module-name`.

## Límite de la biblioteca

La API de Python expone `parse_source`, `parse_file` y `parse_files` junto con los registros de declaraciones y diagnósticos. Usa el frontend cuando otra herramienta necesite la estructura; usa BindGen cuando el resultado deba convertirse en un catálogo de enlaces del host, o el transpilador cuando el propio código fuente deba convertirse en VeroScript.

Los diagnósticos conservan las ubicaciones de origen y códigos de diagnóstico estables. La localización usa los catálogos de VeroScript cuando están disponibles y recurre al texto autoritativo en inglés.

## Respaldo de diagnósticos

Usa `--lang` para elegir el idioma de los diagnósticos; tiene prioridad sobre `VERO_LANG` y la configuración regional del sistema. Los mensajes traducidos faltantes o inutilizables recurren al inglés. Los códigos de diagnóstico y las ubicaciones de origen permanecen iguales en todos los idiomas.

`--lang` se aplica a los mensajes de herramientas respaldados por los catálogos de VeroScript. No traduce la ayuda de `argparse` ni los errores del analizador de argumentos, ni el texto reenviado desde Python, el sistema operativo o un compilador externo; estos conservan su propio comportamiento lingüístico.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/frontend.md) · [de-DE](../de-DE/frontend.md) · [es-ES](frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](../it-IT/frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](../pt-BR/frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
