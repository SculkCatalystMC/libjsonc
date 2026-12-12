# C++23 JSON with Comments 库

<p align="center">
    <a href="./README.md"><img alt="English" src="https://img.shields.io/badge/Language-English-1f6feb"></a>
    <a href="./README.zh.md"><img alt="简体中文" src="https://img.shields.io/badge/Language-%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-0f766e"></a>
</p>

**libjsonc** 是一个 C++23 JSON with Comments 库，用于处理 JSON 和 JSONC 文档。
C++ API 为纯头文件；也可构建编译型 C API，供 C 或混合语言项目使用。

本库面向需要读取、编辑和保存 JSONC、且不能丢失注释的配置文件及应用。设计上致力于
兼顾完善的注释支持、易用性与有竞争力的性能，并在特定工作负载下提供高性能。
详见[基准测试结果与分析](BENCHMARKS.zh.md)。

## 特性

- 纯头文件 C++ API。
- 同时支持 JSON 和 JSONC 文档。
- 支持有序对象模型和按键排序的对象模型。
- 完整解析并保留 JSONC 注释；注释是一等文档数据，可读取、编辑并随文档序列化。
- 支持大整数及部分高精度浮点数的文本保留。
- 提供适合 C 或混合语言工程使用的可选编译型 C API。
- 可配置的错误处理模型：异常、`std::expected` 或无异常解析。
- 支持 CMake 构建。
- 支持将 C API 构建为静态库或动态库。
- 默认使用内置有序映射，也可选择通过 CMake 集成 `tsl::ordered_map`。

## 将注释作为一等公民

许多 JSON 库即使接受注释作为输入扩展，也会在解析后将其丢弃。libjsonc 的设计目标
不同：注释属于文档模型的一部分，会在 JSONC 解析时保留；编辑文档时可以操作注释，
序列化时也会将其写回。因此，它适合用来处理那些注释承载着说明信息或用户上下文的
配置文件，而不只是把注释当作语法。需要保留注释时请使用 JSONC 类型；JSON 类型则
有意不存储注释。

在纯 JSON 基准中，解析含 512 项、8 字节键的有序对象时，内置和 TSL 后端分别耗时
101.94 µs、110.34 µs；对应的 `nlohmann::ordered_json` 测量值分别为
339.76 µs、332.20 µs，相对吞吐量分别为 333.3%、301.1%。更多工作负载、
测量方法和分析请参阅[基准测试文档](BENCHMARKS.zh.md)。

## 快速开始

包含公开头文件，即可解析和写入文档：

```cpp
#include <sculk/jsonc/jsonc.hpp>

#include <iostream>

int main() {
    auto document = sculk::jsonc::ordered_jsonc::parse(R"({
        // JSONC 会在文档中保留注释。
        "enabled": true
    })");

    document["enabled"] = false;
    std::cout << document.dump(2) << '\n';
}
```

默认情况下，解析和序列化错误会通过异常报告。定义 `JSONC_USE_EXPECTED` 可使用
`std::expected`；定义 `JSONC_NO_EXCEPTION` 可使用 optional 解析结果及
`try_dump` 处理序列化错误。

## 在 CMake 项目中使用

将仓库加入工程，并选择纯头文件 C++ 目标：

```cmake
add_subdirectory(path/to/JSONC)
target_link_libraries(your_target PRIVATE libjsonc::builtin)
```

作为子项目时，默认提供内置后端。在 `add_subdirectory` 前设置
`JSONC_USE_TSL_ORDERED_MAP=ON` 可同时启用 `libjsonc::tsl`，设置
`JSONC_BUILD_ALL_VARIANTS=ON` 则构建全部变体。

作为独立项目时，默认构建并安装全部变体：

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --install build --config Release --prefix <安装目录>
```

配置使用方时，将安装前缀加入 `CMAKE_PREFIX_PATH`。安装包提供六个目标：

```cmake
find_package(libjsonc 2 CONFIG REQUIRED)

# C++ 选择一个后端：
target_link_libraries(cpp_app PRIVATE libjsonc::builtin) # 或 libjsonc::tsl

# C API 选择一个变体：
target_link_libraries(c_app PRIVATE libjsonc::capi_static)
# 其他选项：libjsonc::capi_shared、libjsonc::capi_static_tsl、
#           libjsonc::capi_shared_tsl。
```

也可以按目标名请求组件，例如
`find_package(libjsonc CONFIG REQUIRED COMPONENTS capi_shared)`。同一程序不能混用
后端或 C API 链接方式；同时使用两种 API 时请选择相同后端。使用静态 C API 的 CMake
项目需启用 C++ 以链接运行时；使用动态库时须保证运行时能够找到对应的共享库。
错误处理模式和后端使用不同的 C++ ABI；不同配置的 C++ 值不能跨配置传递。
C API 与 C++ API 的解析深度应分别设置，不应依赖它们共享运行时状态。

完整构建优先查找 1.2 或兼容的更新版本的 `tsl-ordered-map`，找不到时才获取
1.2.0。其头文件及其中的 MIT 许可证声明随 libjsonc 安装，使用方无需查找或下载
TSL。若只构建一种后端和 C API 变体，可关闭 `JSONC_BUILD_ALL_VARIANTS`，
并按需设置 `JSONC_USE_TSL_ORDERED_MAP`、`JSONC_BUILD_C_API` 和
`JSONC_BUILD_SHARED_LIBRARY`。

构建共享 C API 时，使用
`cmake --build build --config Release --target libjsonc_package` 显式生成发布压缩包，
保存在 `build/artifacts`。

## 对象类型

主要类型位于 `sculk::jsonc` 命名空间：

- `ordered_json` / `ordered_jsonc`：按插入顺序排列的对象。
- `sorted_flat_json` / `sorted_flat_jsonc`：使用连续存储、按键排序的对象。
- `sorted_node_json` / `sorted_node_jsonc`：使用节点存储、按键排序的对象。

`json` 和 `jsonc` 别名使用 flat 类型。JSON 类型不保留注释；JSONC 类型保留注释。

## 构建要求

- 使用 CMake 项目时需要 CMake 3.20 或更新版本。
- 支持 C++23 的编译器。

## 许可证

MPL-2.0，详见 [LICENSE](LICENSE)。
