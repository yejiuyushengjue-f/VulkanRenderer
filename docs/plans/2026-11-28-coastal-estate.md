# 现代海滨庄园

默认场景使用 Grab3D 的 CC0 海滨别墅、棕榈和树篱，加入地块与步道。原四物体演示通过 `--demo` 和 `--scene-test` 进入。

离线生成 Z-up OBJ，复用现有不透明绘制阶段。该阶段读取逐帧相机、对象变换和材质颜色纹理，写入现有颜色和深度附件。附件尺寸、格式、采样数、所有权和重建规则沿用架构文档。Mesh 和 Texture 由 ResourceCache 持有，Material 由 MaterialLibrary 持有，Scene 借用这些资源。纹理仍通过 set 1 binding 0 的单个 fragment combined image sampler 读取，沿用现有初始化写入和上传同步。

## 验证计划

核对原始 ZIP 哈希、转换后网格和运行时部署。运行 Debug/Release 构建、缩放和稳定性检查、原演示回归，检查实际截图和相机输入。完成后在此记录结果。

## 资源与复现

| Grab3D CC0 源包 | SHA-256 |
| --- | --- |
| [Luxury Beach House](https://grab3d.com/dl/luxury-beach-house/luxury-beach-house-obj.zip) | `069cc414c826486556e0c53fc99e9c41353f592e48c5bad8a335a17faeaf2e40` |
| [Palm Tree](https://grab3d.com/dl/palm-tree/palm-tree-obj.zip) | `af4f38f9b660a645bb5e2fabdd7f06945629295559dc00733da9b92bc2856432` |
| [Hedge](https://grab3d.com/dl/hedge/hedge-obj.zip) | `37159f628d3c0758e561cb7c7c02bb376b86ac4834777496bb1f1466d5c62e4c` |

将 ZIP 分别保存为 `luxury-beach-house.zip`、`palm-tree.zip`、`hedge.zip`，放到同一目录。从项目根目录运行 `python tools/prepare_estate.py <ZIP目录> assets/estate`。脚本使用 Python 标准库验证哈希，按 `(x, -z, y)` 旋转位置与法线，将材质色写入顶点色，方向光由运行时计算，保留面顶点的 UV，生成庭院地面和步道。部署包包括原始许可证和所用颜色贴图。常规构建直接使用仓库内的转换结果。
