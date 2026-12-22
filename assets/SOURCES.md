# 材质来源

以下三组材质来自 Poly Haven，采用 [CC0](https://polyhaven.com/license) 授权。项目随附原始 1K JPG 文件，可离线使用。

- [Smooth Concrete Floor](https://polyhaven.com/a/smooth_concrete_floor) 用于地面。
- [Grey Plaster](https://polyhaven.com/a/grey_plaster) 用于墙面与涂装表面。
- [Metal Plate](https://polyhaven.com/a/metal_plate) 用于门槛和线缆保护盖的防滑钢板。

每组包含 diff（sRGB 基础颜色）、nor_gl（线性切线空间法线）和 arm（线性环境遮蔽、粗糙度、金属度）。在着色器中对材质进行调色、粗糙度调整和细节混合。JPEG 解码使用 stb_image，授权见源码 vendor/stb_image.h。

额外的微表面纹理由 src/materials.hpp 在本地生成，包括拉丝、纤维、划痕和局部指纹纹路。
