# glTF 导入依赖

构建直接使用本目录中的本地源码。上游代码不随配置过程更新。

| 依赖 | 取用内容 | 许可 |
| --- | --- | --- |
| [fastgltf v1.0.0](https://github.com/spnda/fastgltf/releases/tag/v1.0.0) | include、src、CMake 配置 | [MIT](fastgltf/LICENSE.md) |
| [simdjson v5.1.0](https://github.com/simdjson/simdjson/releases/tag/v5.1.0) | 单文件发行版 | [Apache 2.0](simdjson/LICENSE) |
| [simdutf v9.3.3](https://github.com/simdutf/simdutf/releases/tag/v9.3.3) | 单文件发行版 | [MIT](simdutf/LICENSE-MIT) 或 [Apache 2.0](simdutf/LICENSE-APACHE) |
| [MikkTSpace 3e895b4](https://github.com/mmikk/MikkTSpace/tree/3e895b49d05ea07e4c2133156cfa94369e19e409) | mikktspace.c、mikktspace.h | [文件头许可](mikktspace/mikktspace.h) |

simdjson、simdutf 的 .h 和 .cpp 可按 [fastgltf 上游固定哈希](fastgltf/cmake/dependencies.cmake)核对。MinGW 构建禁用两库的 Icelake 和 Haswell 路径，避免调试配置的宽向量调用问题。样片由项目脚本生成。用于验证的外部模型未随项目分发。
