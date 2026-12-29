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
- 使用自包含的插入有序对象存储。

## 将注释作为一等公民

许多 JSON 库即使接受注释作为输入扩展，也会在解析后将其丢弃。libjsonc 的设计目标
不同：注释属于文档模型的一部分，会在 JSONC 解析时保留；编辑文档时可以操作注释，
序列化时也会将其写回。因此，它适合用来处理那些注释承载着说明信息或用户上下文的
配置文件，而不只是把注释当作语法。需要保留注释时请使用 JSONC 类型；JSON 类型则
有意不存储注释。

[基准测试文档](BENCHMARKS.zh.md)包含当前 JSON 类型的对照和有序对象操作的测量结果。

## 快速开始

包含公开头文件，即可解析和写入文档：

```cpp
#include <sculk/jsonc/libjsonc.hpp>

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
expected 模式的错误提供 `category()`，解析和序列化错误还提供稳定的
`parse_error_code` 或 `serialization_error_code`，可通过 `error_code()` 获取。
定义 `JSONC_EXPECTED_NO_DETAIL_INFO` 可移除诊断字符串。
该模式使用 `get<T>()` 显式转换值，不提供可能失败的隐式转换。纯无异常模式下，
转换前需检查类型和数值范围，否则转换失败会终止进程。

## 自定义分配器

`basic_ordered_json`、`basic_sorted_json` 及对应的
`basic_*jsonc` 别名接受分配器类型，支持有状态分配器。现有别名使用
`std::allocator<std::byte>`；`pmr` 命名空间提供
`std::pmr::polymorphic_allocator<std::byte>` 的便捷别名：

```cpp
#include <sculk/jsonc/libjsonc.hpp>
#include <memory_resource>

std::pmr::monotonic_buffer_resource resource;
using json = sculk::jsonc::pmr::ordered_jsonc;
json::allocator_type allocator{&resource};
auto document = json::parse_full(R"({"name": "example"})", false, false, true, allocator);
auto text = document.dump();
```

示例使用默认异常模式。可将分配器作为 `parse`、`parse_full`、`validate` 的
最后一个参数，或传入支持分配器的构造函数和工厂；`get_allocator()` 获取值的
分配器。值、嵌套存储和注释、解析与序列化缓冲区、序列化结果以及详细
`std::expected` 错误信息使用指定分配器。注释设置接口接收 JSON 类型的
`comment_list_type`；使用自定义分配器时，应使用该类型构造注释列表。
`get<string_type>()` 和启用时的字符串隐式转换使用 JSON 值的分配器复制。
以 NUL 结尾的 `const char*` 构造 JSON 字符串。空字符串指针在异常模式下抛出
`type_error`，在 `JSONC_NO_EXCEPTION` 或 `JSONC_USE_EXPECTED` 模式下中止；
`nullptr` 本身仍构造 JSON null。
标准库格式化内部和异常存储不属于此
保证；调用者要求转换到其他独立拥有存储的类型时，使用该类型自己的分配规则。

分配器资源必须比所有使用它的值、输出和错误信息活得更久。复制赋值、移动赋值和
交换遵循对应的 `std::allocator_traits` 传播 trait。赋值不传播分配器时，目标保留
自己的分配器；分配器不相等时可能需要重建相关值。交换不传播分配器时，两端分配器
必须相等，与标准库 allocator-aware 容器一致。
复制构造未显式传入分配器时使用
`allocator_traits::select_on_container_copy_construction`；PMR 因此会选用
当前默认资源。需要其他资源时应显式传入分配器。

### C API 分配器

编译型 C API 默认使用 `malloc` 和 `free`。如需自定义回调，在首次 C API
分配前调用 `jsonc_set_allocator(allocate, deallocate)`。两个回调均不可为空；
成功设置后不可更改。如果首次分配先发生，则永久使用默认分配器。之后再次设置
返回 `JSONC_ERROR_INVALID_STATE`；回调无效时返回 `JSONC_ERROR_INVALID_ARGUMENT`，
且不会锁定配置。

回调使用与 `malloc`/`free` 相同的参数形式，并须线程安全。分配失败时返回
`NULL`，成功时提供普通 `malloc` 对齐；更严格的对齐由库处理。回调不得抛出异常
或重入本库，并须在所有句柄、迭代器及线程局部序列化缓存释放前保持有效。可在线程
内清除其缓存，或等待线程退出后再卸载回调实现。分配失败沿用现有错误报告机制。

C API 库拥有的值、句柄、迭代器、动态诊断字符串、临时缓冲区和序列化缓存均使用这些
回调。最后错误信息本身使用线程局部固定缓冲区。标准库格式化内部、异常存储及
操作系统运行时分配不在此保证内。分配器属于
对应 C API 库实例；库不会替换进程级 C++ 分配函数。

## 在 CMake 项目中使用

将仓库加入工程，并选择纯头文件 C++ 目标：

```cmake
add_subdirectory(path/to/JSONC)
target_link_libraries(your_target PRIVATE libjsonc::libjsonc)
```

作为子项目时，默认仅提供纯头文件 C++ 目标。设置
`JSONC_BUILD_ALL_VARIANTS=ON` 可构建静态和动态 C API。

作为独立项目时，默认构建并安装全部变体：

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --install build --config Release --prefix <安装目录>
```

配置使用方时，将安装前缀加入 `CMAKE_PREFIX_PATH`。完整安装包提供三个目标：

```cmake
find_package(libjsonc 2 CONFIG REQUIRED)

# C++：
target_link_libraries(cpp_app PRIVATE libjsonc::libjsonc)

# C API 选择一个变体：
target_link_libraries(c_app PRIVATE libjsonc::capi_static)
# 其他选项：libjsonc::capi_shared。
```

Windows 上的 C API 函数使用 `__cdecl` 调用约定。
C API 的浮点数值接口使用 `double`；读取内部值时可能损失精度或下溢为零。
无法在支持的范围内转换时，读取函数返回错误码且不修改输出。
C API 错误还可通过 `jsonc_get_last_error()` 获取线程局部诊断信息。
`*_any_float` 文本接口避免经过 `double` 转换，但可由内部类型表示的值仍可能
以原生浮点数存储，而非保留原始文本。

## 对象类型

主要类型位于 `sculk::jsonc` 命名空间：

- `ordered_json` / `ordered_jsonc`：按插入顺序排列的对象。
- `sorted_json` / `sorted_jsonc`：按键排序的对象。

`json` 是 `ordered_json` 的别名；`jsonc` 是 `ordered_jsonc` 的别名。
JSON 类型不保留注释；JSONC 类型保留注释。

## 属性测试与模糊测试

启用 `JSONC_ENABLE_TEST` 后，可构建 `libjsonc_properties` 并通过 CTest
运行。测试使用固定种子生成 JSON 和 JSONC 文档，覆盖数字边界、注释和解析选项。

可选的 `JSONC_BUILD_FUZZER` 目标使用 Clang 的 libFuzzer 和 AddressSanitizer。
在 Windows 上，安装 LLVM、Ninja 和 CMake 后，可在 Visual Studio 开发者
PowerShell 中运行：

```powershell
cmake -S . -B build-fuzz -G Ninja -DCMAKE_CXX_COMPILER=clang++ `
  -DCMAKE_CXX_COMPILER_TARGET=x86_64-pc-windows-msvc `
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DJSONC_BUILD_ALL_VARIANTS=OFF `
  -DJSONC_ENABLE_TEST=ON -DJSONC_BUILD_FUZZER=ON
cmake --build build-fuzz --target libjsonc_properties libjsonc_fuzzer
ctest --test-dir build-fuzz -R "^libjsonc_properties$" --output-on-failure
Copy-Item tests\fuzz_corpus build-fuzz\corpus -Recurse
$env:PATH = "$(clang++ -print-resource-dir)\lib\windows;$env:PATH"
.\build-fuzz\libjsonc_fuzzer.exe .\build-fuzz\corpus -runs=10000 `
  -max_len=4096 -artifact_prefix=build-fuzz\
```

请使用种子语料的副本，因为 libFuzzer 会向语料目录添加输入。失败样本写入
指定的 artifact 目录，可将样本路径传给 `libjsonc_fuzzer` 以复现问题。
Windows 构建使用静态 MSVC 运行库并禁用 STL 容器标注，以匹配 LLVM 的
libFuzzer 运行库；AddressSanitizer 仍然启用。

## 构建要求

- 使用 CMake 项目时需要 CMake 3.20 或更新版本。
- 支持 C++23 的编译器。

## 许可证

MPL-2.0，详见 [LICENSE](LICENSE)。预编译压缩包还在 `THIRD_PARTY_NOTICES` 中
包含参考的 TSL 实现的 MIT 许可证声明。
