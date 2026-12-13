# 10: Compilar paquetes y distribuir una aplicación

Cuando un script se convierte en un programa entregable, empaquétalo como aplicación o como biblioteca. `.vsapp` está pensado para ejecutarse, mientras que `.vslib` está pensado para ser importado por otro script.

## Paso 1: crear un módulo de biblioteca

Crea `package_library.vs`:

```VeroScript
export enum class OperationKind
{
	Add
};

export int calculate(int left, int right)
{
	return left + right;
}
```

Solo las declaraciones exportadas forman parte de la API de la biblioteca. Compila e inspecciona la biblioteca:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
veroscript package inspect DemoLibrary.vslib
```

## Paso 2: crear el punto de entrada de la aplicación

Crea `package_app.vs`:

```VeroScript
#ifdef VERO_USE_BINARY_PACKAGE
import "DemoLibrary.vslib";
#else
import "package_library.vs";
#endif

int main()
{
	print(calculate(20, 22));
	return 0;
}
```

Compila y ejecuta la aplicación:

```powershell
veroscript -D VERO_USE_BINARY_PACKAGE --emit-package DemoApp.vsapp package_app.vs
veroscript package inspect DemoApp.vsapp
veroscript DemoApp.vsapp
```

El último comando imprime `42`. Si cambias de versión de Runtime, recompila `DemoLibrary.vslib` y `DemoApp.vsapp` con el Runtime seleccionado antes de volver a ejecutar la aplicación.

El paquete de aplicación contiene su punto de entrada y sus dependencias, por lo que el paquete de biblioteca fuente no necesita estar junto a él en tiempo de ejecución. `package_app.vs` importa el módulo fuente por defecto; `-D VERO_USE_BINARY_PACKAGE` lo cambia a la biblioteca generada `DemoLibrary.vslib`, que por tanto debe estar disponible durante la compilación de la aplicación.

## Paso 3: revisar la frontera pública

Una función no exportada puede usarse dentro del propio código fuente de su biblioteca, pero los scripts consumidores no pueden invocarla. Antes de publicar un paquete, comprueba:

1. Que solo se exporten los tipos y funciones previstos.
2. Que los tipos de parámetros, tipos de retorno y valores de enumeraciones sean estables.
3. Que la versión del paquete sea compatible con el runtime y los enlaces de destino.
4. Que se haya ejecutado `package inspect` sobre los archivos generados.

Los ejemplos distribuidos incluyen un flujo de empaquetado completo en [`examples/package/README.md`](../../../../../VeroScript/Resources/Scripts/examples/package/README.md), [`package_library.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_library.vs) y [`package_app.vs`](../../../../../VeroScript/Resources/Scripts/examples/package/package_app.vs).

## Ejercicios

1. Añade una función exportada `subtract`.
2. Quita `export` y observa el error de compilación de la aplicación.
3. Establece una versión de paquete y registra el comando exacto de compilación usado para la publicación.

Consulta [Paquetes y distribución](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/packages.md). Siguiente: [Depuración y generación AOT](11-debugging-and-aot.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/toolchain/10-packages-and-distribution.md) · [de-DE](../../de-DE/toolchain/10-packages-and-distribution.md) · [es-ES](10-packages-and-distribution.md) · [fr-FR](../../fr-FR/toolchain/10-packages-and-distribution.md) · [it-IT](../../it-IT/toolchain/10-packages-and-distribution.md) · [ja-JP](../../ja-JP/toolchain/10-packages-and-distribution.md) · [ko-KR](../../ko-KR/toolchain/10-packages-and-distribution.md) · [pt-BR](../../pt-BR/toolchain/10-packages-and-distribution.md) · [ru-RU](../../ru-RU/toolchain/10-packages-and-distribution.md) · [zh-CN](../../zh-CN/toolchain/10-packages-and-distribution.md) · [zh-TW](../../zh-TW/toolchain/10-packages-and-distribution.md)
