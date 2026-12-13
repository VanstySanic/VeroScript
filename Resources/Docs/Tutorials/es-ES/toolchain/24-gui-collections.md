# 24: Usar colecciones, navegación y diálogos

Abre el ejemplo GUI proporcionado, selecciona elementos, ordena una tabla virtual y devuelve el resultado de un diálogo modal. El ejemplo contiene 10 000 elementos de lista y filas de tabla mientras materializa únicamente las filas visibles en la ventana gráfica.

## 1. Prepara el entorno

Usa un Runtime de escritorio coincidente y conserva su directorio `Vm/` incluido. En el proyecto de la lección, instala y activa `vs-gui` y los paquetes que proporcionan los proveedores seleccionados. Esta lección usa `sdl3` para plataforma y gráficos, `rmlui` para GUI, `stb` para imágenes y `font-backend` para fuentes y maquetación de texto. Mantén los recursos de proveedores junto al proyecto.

Copia los tres archivos enlazados en el mismo directorio de proyecto con permisos de escritura: [main.vs](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/main.vs), [page.vswml](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswml) y [page.vswcss](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/CompositeControls/page.vswcss). Conserva sus nombres y disposición relativa. Abre un terminal en ese directorio.

## 2. Comprueba

Los comandos siguientes establecen el tiempo límite del procesador de compilación en 20 segundos; los límites de instrucciones y demás políticas del anfitrión siguen aplicándose. Ajusta esos presupuestos al proyecto y al anfitrión. Una comprobación exitosa devuelve cero sin abrir ninguna ventana ni ejecutar `main`.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-check main.vs
```

## 3. Ejecuta e interactúa

Previsualiza la entrada de script con las mismas opciones. Invoca `Application.Run()`; cierra la ventana para salir. `--frames` solo se admite para entradas de previsualización ML; usarlo con esta entrada `.vs` devuelve un error de uso.

```sh
veroscript --compiler-timeout 20000 --platform-backend sdl3 --graphics-backend sdl3 --gui-backend rmlui --image-backend stb --font-backend font-backend --text-layout-backend font-backend gui-preview main.vs
```

En `ListView` y `TreeView`, selecciona una fila y navega con las flechas. Cambia la selección de `ComboBox` y las páginas de `TabView`. Haz clic en una cabecera de tabla para ordenar su texto; la ordenación es ordinal UTF-8, por lo que texto con aspecto numérico no se ordena numéricamente. Abre el menú File y su diálogo, y elige aceptar/cancelar o pulsa Escape; el texto de estado muestra el resultado. Mientras el diálogo está abierto, los controles de fondo no reciben entrada normal de puntero ni teclado.

## 4. Observa la virtualización

Desplaza las dos vistas de 10 000 filas. Las filas lógicas permanecen en la fuente de datos mientras los widgets se reciclan. La selección pertenece a la clave, no a la instancia de widget reciclada. El ejemplo usa una altura fija de fila de 28 unidades; el contenido personalizado debe ajustarse a ella. Las filas de altura variable y los árboles virtualizados quedan fuera de esta característica.

## 5. Ejercicio

Cambia las etiquetas o cadenas de estado y repite la comprobación. Aumenta el número de filas fuente manteniendo `count × rowHeight ≤ 16,777,216`; observa de nuevo el desplazamiento. Para fábricas de filas personalizadas, restablece por completo el estado reciclado y usa claves estables, no vacías y únicas. Consulta [Colecciones, navegación y diálogos](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/es-ES/Reference/Framework.md) para las API de `SetVirtualSource`, sobreescaneo (*overscan*), propiedad y selección.

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/toolchain/24-gui-collections.md) · [de-DE](../../de-DE/toolchain/24-gui-collections.md) · [es-ES](24-gui-collections.md) · [fr-FR](../../fr-FR/toolchain/24-gui-collections.md) · [it-IT](../../it-IT/toolchain/24-gui-collections.md) · [ja-JP](../../ja-JP/toolchain/24-gui-collections.md) · [ko-KR](../../ko-KR/toolchain/24-gui-collections.md) · [pt-BR](../../pt-BR/toolchain/24-gui-collections.md) · [ru-RU](../../ru-RU/toolchain/24-gui-collections.md) · [zh-CN](../../zh-CN/toolchain/24-gui-collections.md) · [zh-TW](../../zh-TW/toolchain/24-gui-collections.md)
