# 光路重启

第一人称光学解谜原型，使用 C++17、OpenGL 3.3 Core、GLFW、GLAD 和 GLM。工程自带依赖源码，配置时无需下载。

![黄昏反射实验室](preview/dusk-lab.png)

第一关的落地窗面向程序生成的黄昏城市。[窗边视角](preview/dusk-window.png)中能看到缓慢移动的云层和三层带视差的建筑剪影。近处街区通过网格遍历和射线求交绘制楼顶、立面和街道，远处使用城市剪影。贴窗可观察[黄昏街景](preview/street-day.png)和[夜间街景](preview/street-night.png)。街区仅作窗外景观。窗玻璃保持实体碰撞，窗框、设备和人物会遮挡夕阳。漂浮尘埃与空气散射共用正交太阳阴影图。

地板和窗玻璃各使用一层实时平面倒影，地面用不同 mip 层近似粗糙反射。材质使用 [Poly Haven 贴图](assets/SOURCES.md)，按物体尺寸投影，地砖缝由着色器生成。主画面与倒影先在 RGBA16F 中合成，最后统一执行色调映射和 Gamma 校正。全场景使用多尺度泛光。天空、粒子和最终合成着色器见 `src/dusk.hpp`。

![镜面实时映出人物和房间](preview/planar-mirror.png)

## 高空连廊

![连廊晚霞](preview/skybridge.png)

第一关首次通电时，接收器释放粒子，地面导光线、滑门和六段连廊灯带依次启动，约 4.5 秒后第二关入口完全打开。日落动画持续 32 秒，[入夜后](preview/skybridge-night.png)回头走不会改变时间。按 R 可重置。

## 编译与运行

在已将 CMake、Ninja 和 MinGW-w64 加入 PATH 的 PowerShell 中，从工程根目录执行：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
.\build\LightPathReboot.exe
```

也可选用 Visual Studio 的 CMake 生成器，并使用该生成器对应的配置目录和可执行文件。

运行时请将 assets 目录保留在可执行文件旁。CMake 在链接时自动复制资源。Windows 下请解压完整压缩包再启动游戏。

## 渲染对比

各项默认开启，按相应功能键可单独开关。推荐站在同一位置对比，重启后恢复默认设置。

| 按键 | 功能 | 观察位置 |
| --- | --- | --- |
| F3 | PBR 纹理和地砖缝 | 斜看地坪和镜台底座 |
| F4 | SSAO 与邻近颜色反弹 | 设备底座、门框和墙角 |
| F5 | PCSS 软阴影与硬阴影 | 黄昏窗框在地上的长影 |
| F6 | 天空环境光照 | 金属边缘、背光面 |
| F7 | FXAA | 灯带、远处窗框和光束边缘 |

天空每帧生成一张 512×256 的 HDR 经纬环境图，采用不同 mip 层近似漫反射与粗糙镜面反射。主相机通过深度反投影进行 20 点邻域采样，估算屏幕空间环境遮蔽和小范围颜色反弹。画面外的物体不会参与这项反弹计算。最后合成多尺度 Bloom，执行日夜曝光调整、ACES 和 FXAA。控制台在抗锯齿后绘制。

固定机位性能测试可在截图命令中添加 `--benchmark --1080p`。隐藏窗口预热 10 帧后统计 90 帧平均渲染耗时，不计素材加载、截图写盘或垂直同步。

## 两关玩法

- 单击窗口捕获鼠标，按 Esc 释放。
- 用 WASD 移动。第一关走近并瞄准镜台，准星变青后按 E 切换镜面角度。光束照到接收器后，滑门通往高空玻璃连廊。
- 沿灯带走过 12 米连廊，从尽头左侧观察窗查看滤色室，进入 02 下方右侧的自动门。沿白光找到带一道灯条的一号镜，按 E 将光束引向带两道灯条的二号镜，再转动二号镜照向滤片。
- 靠近滤片或控制台，瞄准后按 E 打开监控视角。拖动三条 RGB 滑块，刻度上方短线表示目标。C 恢复全透，E 或回车返回，Esc 关闭并释放鼠标。调色实时生效，监控视角不会移动玩家，若出现 CHECK BEAM 请检查镜面和人物遮挡。最终接收器需要光路对准且光色为琥珀色。滑门开启后走过门洞即通关。[滤色组合题](preview/filter-amber.png)
- R 重置两关与视角。F2 放置或移除第一关的测试挡板。

人物眼高为 1.62 场景单位，水平移动碰撞半径为 0.28。人物使用同一套低模部件绘制轮廓、投影和光束求交。站进光路会截断光束，接收器和光斑随之熄灭，走开后恢复。滑门首次解锁后保持开启，重置时重新上锁。

镜面有四个固定朝向。光束取各段的最近几何交点，最多反射 8 次，每次保留 90% 光能。第二关要求两次反射后穿过滤片，目标透射率为 100%、48%、11%，接收器对每个线性通道允许约 0.066 的绝对误差。穿过薄滤片时保持方向，光色按线性 RGB 透射率逐通道衰减。

![RGB 控制台](preview/spectrum-panel.png)

光束以有限线光源近似照亮周围表面，粒子按到实际光段的距离着色。滤片采用菲涅尔反射与透明混合。

场景以 Y 为竖直轴，沿负 Z 方向通关。`src/scene.cpp` 创建反射室，`src/filter_room.cpp` 创建走廊与滤色室，`src/geometry.cpp` 处理射线和人物碰撞，`src/laboratory.cpp` 管理互动、开门、通关与重置。`src/renderer.cpp` 先绘制实体和光束，再混合透明玻璃。

镜面倒影通过额外的离屏渲染生成。渲染采用相对镜面反射的相机变换和镜面裁剪，倒影显示房间、人物和光束。每帧只对从当前视角可见的镜面正面生成一层倒影。[OpenGL 帧缓冲对象](https://wikis.khronos.org/opengl/Framebuffer_Object)

反射室、走廊和滤色室各有一张 2048 × 2048 的聚光灯阴影贴图，使用 PCSS 搜索遮挡物并据此调整 PCF 过滤半径。直接光照按距离衰减，材质通过粗糙度和金属度控制高光，设备外壳使用几何倒角。色调映射采用 Krzysztof Narkowicz 的 ACES 拟合曲线。[阴影贴图参考](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps) · [色调映射曲线](https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/)

程序可在隐藏窗口渲染一帧并保存为 PPM，便于复现预览：

```powershell
.\build\LightPathReboot.exe --capture standby.ppm
.\build\LightPathReboot.exe --view window --capture window.ppm
.\build\LightPathReboot.exe --view street --capture street.ppm
.\build\LightPathReboot.exe --night --view street --capture night-street.ppm
.\build\LightPathReboot.exe --solved --capture powered.ppm
.\build\LightPathReboot.exe --solved --blocked --capture blocked.ppm
.\build\LightPathReboot.exe --view corridor --capture corridor.ppm
.\build\LightPathReboot.exe --view corridor --night --capture night.ppm
.\build\LightPathReboot.exe --power-up --capture power.ppm
.\build\LightPathReboot.exe --view filter --filter amber --capture filtered.ppm
.\build\LightPathReboot.exe --view filter --panel --filter amber --capture panel.ppm
.\build\LightPathReboot.exe --view filter --filter amber --unaligned --capture misaligned.ppm
.\build\LightPathReboot.exe --view filter --filter amber --player-blocks --capture person-blocks.ppm
.\build\LightPathReboot.exe --view mirror --capture mirror.ppm
.\build\LightPathReboot.exe --view mirror-side --capture mirror-side.ppm
```

## 可选通关测试

```powershell
cmake -S . -B build -DLIGHTPATH_TESTS=ON
cmake --build build --target BridgeTest
ctest --test-dir build --output-on-failure
```

## 项目规划

布局基准、验收目标和组内分工见[场景与关卡规划书](docs/光路重启场景与关卡规划书.docx)。
