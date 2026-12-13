# 21: Instalar un paquete de extensión local

Usa un Runtime de escritorio con la gestión de paquetes activada. Trabaja en una carpeta de lección vacía. Este ejercicio funciona sin conexión y no requiere ningún registro.

## 1. Crea los archivos

Guarda el manifiesto del paquete como `library/veroscript-package.json`, su módulo como `library/scripts/math.vs`, el manifiesto del proyecto como `app/veroscript-project.json` y el punto de entrada como `app/main.vs`. Mantén la relación de directorios que indica la dependencia de archivo.

### library/veroscript-package.json

```json
{
	"format": "veroscript-package",
	"formatVersion": "0.2.1",
	"name": "demo-math",
	"version": "0.1.1",
	"entries": {
		"modules": {
			"demo/math.vs": "scripts/math.vs"
		}
	}
}
```

### library/scripts/math.vs

```VeroScript
export int answer()
{
	return 42;
}
```

### app/veroscript-project.json

```json
{
	"format": "veroscript-project",
	"formatVersion": "0.1.1",
	"name": "demo-app",
	"version": "0.1.1",
	"dependencies": {
		"demo-math": {
			"version": "0.1.1",
			"archive": "../demo-math-0.1.1.vspkg"
		}
	}
}
```

### app/main.vs

```VeroScript
import "demo/math.vs";
int main()
{
	print(answer());
	return 0;
}
```

## 2. Empaqueta, instala y ejecuta

Ejecuta estos comandos desde la carpeta de la lección. El script final imprime `42`; `install`, `list` y `verify` imprimen antes sus propios resultados. La extensión del archivo identifica una distribución ZIP de instalación, no un `.vslib`.

```sh
veroscript pack ./library --output ./demo-math-0.1.1.vspkg
veroscript install --path ./app --offline
veroscript list --path ./app --json
veroscript verify --path ./app
veroscript --backend=vm --path ./app ./app/main.vs
```

## 3. Inspecciona y cambia

`pack` nunca sobrescribe una salida existente. Mueve el archivo anterior de la lección a otro nombre antes de volver a empaquetar en su ruta original.

Cambia `answer()` a `43` y vuelve a empaquetar. La instantánea inmutable ya instalada sigue devolviendo `42` hasta que vuelvas a ejecutar `install`. `--locked` detecta que el archivo ha cambiado en lugar de aceptar silenciosamente los nuevos bytes. Restaura o regenera el bloqueo previsto al modificar el código fuente.

## 4. Continúa

Una instalación correcta no importa módulos automáticamente: `main.vs` importa explícitamente `demo/math.vs`. Las dependencias exclusivas de compilación no pertenecen al despliegue en tiempo de ejecución. No elimines archivos de recibo o bloqueo ni edites el contenido instalado para actualizar un paquete.

[Referencia](../../../../../VeroScriptPackageManager/Resources/Docs/User/es-ES/index.md)

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/toolchain/21-package-manager.md) · [de-DE](../../de-DE/toolchain/21-package-manager.md) · [es-ES](21-package-manager.md) · [fr-FR](../../fr-FR/toolchain/21-package-manager.md) · [it-IT](../../it-IT/toolchain/21-package-manager.md) · [ja-JP](../../ja-JP/toolchain/21-package-manager.md) · [ko-KR](../../ko-KR/toolchain/21-package-manager.md) · [pt-BR](../../pt-BR/toolchain/21-package-manager.md) · [ru-RU](../../ru-RU/toolchain/21-package-manager.md) · [zh-CN](../../zh-CN/toolchain/21-package-manager.md) · [zh-TW](../../zh-TW/toolchain/21-package-manager.md)
