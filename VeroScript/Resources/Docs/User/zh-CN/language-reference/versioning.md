# 版本与兼容性


版本信息同时影响源代码、字节码缓存、应用包、库包和宿主绑定。部署时应让这些组件使用相互兼容的语言和运行时版本。

可以使用以下命令查看实际安装版本：

```powershell
veroscript --version
```

## 文件格式兼容性

Core 字节码格式有独立版本，`veroscript --version` 会同时显示原生版本和字节码版本。Interop C ABI 为 `0.1.2`（`0x102`）。WebAssembly 使用独立的 ABI `0.1.1`。字节码加载器要求格式版本与魔数完全匹配。请从源码重建旧开发构建生成的 `.vsbc`、`.vsapp` 和 `.vslib`；不提供这些旧二进制文件的兼容性。

- `.vs` 是源文件，通常需要由对应版本的编译器重新检查；
- `.vsbc` 是字节码缓存，不应作为跨版本发布格式；
- `.vsapp` 是可运行应用包，运行时和包版本必须匹配；
- `.vslib` 是库包，公开声明、包版本和运行时必须保持兼容。

版本升级后，应重新执行 `--check`，重新构建包，并在使用 AOT 或宿主绑定时重新生成或验证本地产物。

当前长度及线性索引 API 使用 `int64`。即使 `--version` 显示相同产品版本，也须从源码重建此次变化之前生成的二进制包及字节码缓存。升级时使用匹配的标准库，并重新生成 AOT 产物。

## 语言能力边界

当前实现不提供脚本指针语义；尾置 `requires (...)` 子句、`concept` 声明、`template<Concept T>` 简写（在文档规定的 v1 范围内）、可变参数宏的 `__VA_OPT__`、Lambda 引用捕获、引用返回和运行时反射已经属于公开能力。图形界面也不属于核心运行时。文档中的能力列表以当前实现和版本说明为准，不应把 C++ 中存在的语法自动推断为 VeroScript 能力。

## 宿主绑定兼容性

`find_package(VeroScript ...)` 使用已安装 SDK 的包版本。预编译绑定可能要求与构建时使用的 SDK 版本和构建完全一致。原生安装包的 `requires.core` 检查 Runtime 的原生版本。复用时还须满足归档记录的 ABI、目标和依赖要求。 [原生包目标要求](../../../../../../VeroScriptPackageManager/Resources/Docs/User/zh-CN/authoring.md#native-package-targets)

宿主绑定不仅依赖函数名称，还依赖参数类型、返回类型、容器元素类型、键值类型和宿主对象生命周期。修改这些边界时，应同时更新绑定目录、宿主代码和脚本调用方，并进行完整的检查和运行验证。

## 制品、映像与缓存格式边界

升级与部署时需区分四个独立层次：

- **外层 `.vsapp` ZIP 容器**：由 `veroscript-app.json` 与 `veroscript-app.files.json` 描述并校验 `requirements.coreVersion` 目标 Core 精确匹配及外置锁身份。`source` 入口按目标 Core 编译，`compiled-image` 入口（`program/entry.bin`）还会校验内嵌 `VSPK` 映像。
- **内嵌 `VSPK` 二进制包映像**：永久固定魔数 `VSPK`（`1.1`），用于 `.vslib` 库与已编译 `.vsapp` 入口映像。旧版不兼容 `.vslib` 与已编译 `.vsapp` 在加载前即被拒绝，必须从源码重建。
- **受管 `.vsbc` 启动缓存**：永久固定魔数 `VSBC` 及独立字节码版本（`0.7.1`）。过期 `.vsbc` 启动缓存会自动失效并按新版本重建。
- **本地 `VSIC v3` 磁盘增量缓存**：可选的按模块编译缓存（`mod_<sha256_24>.vsic`，`FormatVersion = 3`，校验 `VEROSCRIPT_CORE_IMPLEMENTATION_ID` 与 SHA-256 负载摘要；与编译输入证明版本 `CompileInputProofVersion = 3` 分别独立管理）。旧版 `VSIC v1`/`v2` 分片以及任何不匹配、损坏、警告或不可写目录均静默降级为内存编译，不影响 `VSBC`、`VSPK` 或 C Interop ABI `0x102`。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/language-reference/versioning.md) · [de-DE](../../de-DE/language-reference/versioning.md) · [es-ES](../../es-ES/language-reference/versioning.md) · [fr-FR](../../fr-FR/language-reference/versioning.md) · [it-IT](../../it-IT/language-reference/versioning.md) · [ja-JP](../../ja-JP/language-reference/versioning.md) · [ko-KR](../../ko-KR/language-reference/versioning.md) · [pt-BR](../../pt-BR/language-reference/versioning.md) · [ru-RU](../../ru-RU/language-reference/versioning.md) · [zh-CN](versioning.md) · [zh-TW](../../zh-TW/language-reference/versioning.md)
