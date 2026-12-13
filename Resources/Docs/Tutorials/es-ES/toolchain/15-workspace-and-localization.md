# 15: Configurar opciones de proyecto y localización de diagnósticos

Usa las opciones de la CLI para seleccionar rutas de importación, definiciones y argumentos de script. Estos ajustes de la cadena de herramientas no cambian la semántica del lenguaje VeroScript.

## Prepara los archivos de la lección

Usa un Runtime coincidente con su VM incluida y sus recursos de localización. Crea un directorio de trabajo con permisos de escritura que contenga `main.vs` y los subdirectorios `src` y `shared`. Guarda los tres archivos siguientes y ejecuta todos los comandos desde ese directorio. Las rutas de importación y definiciones son por invocación; se repiten en cada comando que comprueba o ejecuta `main.vs`.

### main.vs

```VeroScript
import "score.vs";

int main(string[] args)
{
#ifdef FEATURE_SCORE
	print("score={}, argc={}", scoreValue(), len(args));
#else
	print("feature disabled");
#endif
	return 0;
}
```

### src/score.vs

```VeroScript
import "settings.vs";

export int scoreValue()
{
	return baseValue() + 2;
}
```

### shared/settings.vs

```VeroScript
export int baseValue()
{
	return 40;
}
```

Con `FEATURE_SCORE=1`, la ejecución con los argumentos `demo 42` imprime `score=42, argc=2` y devuelve cero. Quitar la definición selecciona la rama `feature disabled`. Una comprobación exitosa devuelve cero sin invocar `main`.

## Paso 1: configurar opciones de compilación

Pasa rutas de importación con `-I` y definiciones con `-D`; repite estas opciones para múltiples valores. La CLI lee sus opciones directamente.

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

## Paso 2: elegir un backend de ejecución

Para esta lección, usa la VM incluida en el Runtime para no necesitar ningún paquete JIT opcional. El comando siguiente pasa `demo` y `42` a `main.vs` y conserva la salida normal y el código de salida del script. Otras políticas y la selección del entorno de módulos se describen en la [referencia de backends de la CLI](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md#cli-backend-policy).

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

## Paso 3: comprobar antes de ejecutar

Comprueba la entrada antes de ejecutarla:

```powershell
veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript -I src -I shared -D FEATURE_SCORE=1 main.vs demo 42
```

`main(string[] args)` recibe los argumentos posteriores a la ruta del script; la propia ruta no está en `args`. El código de salida del proceso CLI procede del resultado final de `int main`, `void main` o `exit(n)`.

## Paso 4: elegir un idioma para los diagnósticos

Usa `--lang` para seleccionar un idioma en una invocación de la CLI:

```powershell
veroscript --lang zh-CN --check -I src -I shared -D FEATURE_SCORE=1 main.vs
veroscript --lang en-US --check -I src -I shared -D FEATURE_SCORE=1 main.vs
```

También puedes establecer `VERO_LANG` para la sesión actual de PowerShell:

El ejemplo de variable de entorno restaura el valor anterior de `VERO_LANG` tras la comprobación.

```powershell
$tutorialPreviousLanguage = $env:VERO_LANG
try
{
	$env:VERO_LANG = "zh-CN"
	veroscript --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
	$env:VERO_LANG = $tutorialPreviousLanguage
}
```

Las etiquetas de idioma se descubren a partir de los directorios de catálogos desplegados. Las traducciones faltantes recurren al inglés; un valor explícito de `--lang` no admitido produce un error de argumento.
Los diagnósticos de declaración del analizador sintáctico, incluidas las declaraciones inválidas de `static class` y `static struct`, usan los mismos ID estables y catálogos en la CLI y en LSP. Usa el ID de diagnóstico para la lógica de herramientas; trata el mensaje traducido como texto de visualización.

## Paso 5: proporcionar un directorio de localización del proyecto

Copia el árbol `localization/` completo de la distribución en el proyecto y conserva su línea base `en-US` íntegra. La estructura siguiente muestra el catálogo del lenguaje; conserva también el resto de archivos de catálogo copiados.

```text
localization/
  en-US/
    language.json
    ...
  zh-CN/
    language.json
    ...
```

Selecciona explícitamente el árbol del proyecto con `VERO_LOCALIZATION_DIR`: los catálogos situados junto al ejecutable tienen prioridad sobre la detección automática en el directorio de trabajo. El ejemplo restaura la configuración anterior tras el comando.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang zh-CN --check -I src -I shared -D FEATURE_SCORE=1 main.vs
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

`en-US` define la línea base completa. Otros directorios BCP 47 canónicos cualificados solo pueden contener archivos e ID de mensaje presentes en el árbol en inglés. Los archivos o claves traducidos faltantes recurren al inglés. Los archivos deben ser objetos JSON UTF-8 planos con valores de cadena, sin claves duplicadas ni contenido adicional al final. Para añadir un idioma, agrega su directorio canónico y sus archivos JSON a este árbol seleccionado.

## Ejercicios

1. Quita `-D FEATURE_SCORE=1` en una ejecución y observa `feature disabled`; restáuralo y confirma `score=42, argc=2` con `demo 42`.
2. Pasa tres argumentos a la entrada e imprímelos desde `main(string[] args)`.
3. Con el árbol del proyecto seleccionado, elimina `diag.expected_expression` de `zh-CN/language.json`, ejecuta el comando siguiente y confirma que «expected expression» aparece en inglés.

```powershell
$tutorialPreviousLocalization = $env:VERO_LOCALIZATION_DIR
try {
    $env:VERO_LOCALIZATION_DIR = (Resolve-Path ./localization).Path
    veroscript --lang zh-CN -e 'int main() { return +; }'
}
finally
{
    $env:VERO_LOCALIZATION_DIR = $tutorialPreviousLocalization
}
```

[Referencia de la CLI](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md) · [Localización](../../../../../VeroScript/Resources/Docs/User/es-ES/localization.md)

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/toolchain/15-workspace-and-localization.md) · [de-DE](../../de-DE/toolchain/15-workspace-and-localization.md) · [es-ES](15-workspace-and-localization.md) · [fr-FR](../../fr-FR/toolchain/15-workspace-and-localization.md) · [it-IT](../../it-IT/toolchain/15-workspace-and-localization.md) · [ja-JP](../../ja-JP/toolchain/15-workspace-and-localization.md) · [ko-KR](../../ko-KR/toolchain/15-workspace-and-localization.md) · [pt-BR](../../pt-BR/toolchain/15-workspace-and-localization.md) · [ru-RU](../../ru-RU/toolchain/15-workspace-and-localization.md) · [zh-CN](../../zh-CN/toolchain/15-workspace-and-localization.md) · [zh-TW](../../zh-TW/toolchain/15-workspace-and-localization.md)
