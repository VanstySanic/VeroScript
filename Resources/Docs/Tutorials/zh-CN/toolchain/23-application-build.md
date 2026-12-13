# 构建库与应用

前提：匹配且包含 Build/Application 服务的 CLI、可写目录和分发的 hello 示例。本教程仅使用脚本内容，不需要原生提供者安装或网络服务。

将 `/absolute/hello` 替换为实际系统的绝对路径；Windows 例如 `C:/work/hello`。

1. 通过清单链接找到 `hello` 示例，将整个示例目录复制到选定的可写绝对路径，保留 `src` 和 `package`。先查看计划，再使用 `release` 配置构建 `application` 目标。所需的库会自动构建。

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. 计划显示依赖图而不执行自定义步骤。成功构建产生 dist/release/portable/application/sample.vsapp 及库，运行打印 result: 42、返回0。计划/构建失败须先修复，不能把生成文件当成运行成功。

3. 把库中的回答改为43，重新获取计划并构建，预期输出 result: 43。不要编辑生成容器，持续以源码和构建配置为输入。

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/zh-CN/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/zh-CN/index.md)

## 源码输入

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## 外置锁定依赖桌面端实战

将依赖改为首次运行时按锁文件安装的步骤如下：

1. 在 `veroscript-build.json` 中使用非 `portable` 的具体桌面目标（`"platform": "host"`），项目根目录保留 `veroscript-project.json` 与 `veroscript.lock`，并配置 `"environment": {"mode": "external", "provision": "locked"}` 的 `bundle` 目标。
2. 构建应用包（`veroscript build --path /absolute/project`）。
3. 依次验证首次运行前的只读检查（`--check` 与 `--no-install` 不创建 `--application-data-root` 并返回非 0）、首次冷启动、暖启动，以及纯消费 Runtime 手动导出安装：

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# 纯消费 Runtime 手动导出与离线锁定安装：
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

预期结果：首次 `--check` 退出非 0 且不会写入 `/absolute/data-root`；冷启动完成锁定环境安装并正常输出；暖启动与第二次 `--check` 复用既有环境直接返回成功；`--export-dependencies` 导出 `veroscript-project.json` 与 `veroscript.lock` 供离线安装。

<!-- docs-navigation -->

---

[教程](../index.md)

语言: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](../../de-DE/toolchain/23-application-build.md) · [es-ES](../../es-ES/toolchain/23-application-build.md) · [fr-FR](../../fr-FR/toolchain/23-application-build.md) · [it-IT](../../it-IT/toolchain/23-application-build.md) · [ja-JP](../../ja-JP/toolchain/23-application-build.md) · [ko-KR](../../ko-KR/toolchain/23-application-build.md) · [pt-BR](../../pt-BR/toolchain/23-application-build.md) · [ru-RU](../../ru-RU/toolchain/23-application-build.md) · [zh-CN](23-application-build.md) · [zh-TW](../../zh-TW/toolchain/23-application-build.md)
