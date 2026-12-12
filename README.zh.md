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

将仓库加入工程，并链接纯头文件 C++ 目标：

```cmake
add_subdirectory(path/to/JSONC)
target_link_libraries(your_target PRIVATE libjsonc::libjsonc)
```

C++ API 不需要单独构建库。要构建可选的 C API：

```powershell
cmake -S . -B build -DJSONC_BUILD_C_API=ON
cmake --build build --config Release
```

随后从 CMake 链接 `libjsonc::capi`。C API 声明位于
`include/sculk/cjsonc/jsonc.h`。

## 对象类型

主要类型位于 `sculk::jsonc` 命名空间：

- `ordered_json` / `ordered_jsonc`：按插入顺序排列的对象。
- `sorted_flat_json` / `sorted_flat_jsonc`：使用连续存储、按键排序的对象。
- `sorted_node_json` / `sorted_node_jsonc`：使用节点存储、按键排序的对象。

`json` 和 `jsonc` 别名使用 flat 类型。JSON 类型不保留注释；JSONC 类型保留注释。

## 构建要求

- 使用 CMake 项目时需要 CMake 3.24 或更新版本。
- 支持 C++23 的编译器。

## 许可证

MPL-2.0，详见 [LICENSE](LICENSE)。
