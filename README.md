# 光路重启

第一人称光学解谜原型，使用 C++17、OpenGL 3.3 Core、GLFW、GLAD 和 GLM。工程自带依赖源码，配置时无需下载。

![黄昏反射实验室](preview/dusk-lab.png)

第一关的落地窗面向程序生成的黄昏城市。[窗边视角](preview/dusk-window.png)中能看到缓慢移动的云层和三层带视差的建筑剪影。城市仅作远景。窗玻璃保持实体碰撞，窗框、设备和人物会遮挡夕阳。漂浮尘埃与空气散射共用正交太阳阴影图。

地板和窗玻璃各使用一层实时平面倒影，地面用不同 mip 层近似粗糙反射。表面微纹理由着色器生成。主画面与倒影先在 RGBA16F 中合成，最后统一执行色调映射和 Gamma 校正。第一关额外使用多尺度泛光。天空、粒子和最终合成着色器见 `src/dusk.hpp`。

![镜面实时映出人物和房间](preview/planar-mirror.png)

人物按设定图重建为低模 chibi 造型：深棕色齐耳波波头、砖红围巾、黑色长大衣和白色球鞋。波波头是单个椭球，发际线不单独建模，而是头发壳前表面与脸的交线，因此头骨、刘海和鬓角是连续的曲面，不会出现帽檐或横向接缝。

![人物正面](preview/player-character.png)

## 编译与运行

在已将 CMake、Ninja 和 MinGW-w64 加入 PATH 的 PowerShell 中，从工程根目录执行：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
.\build\LightPathReboot.exe
```

也可选用 Visual Studio 的 CMake 生成器，并使用该生成器对应的配置目录和可执行文件。

## 两关玩法

- 单击窗口捕获鼠标，按 Esc 释放。
- 用 WASD 移动。第一关走近并瞄准镜台，准星变青后按 E 切换镜面角度。光束照到接收器后，滑门通往观察走廊。
- 从走廊左侧玻璃观察滤色室，再从右侧入口走进去。用房间左侧的镜面把白光引到滤片。
- 瞄准滤片或控制台，按 E 在透明、蓝色、琥珀色之间切换。最终接收器需要光路对准且光色为琥珀色。滑门开启后走过门洞即通关。[滤色组合题](preview/filter-amber.png)
- R 重置两关与视角。F2 放置或移除第一关的测试挡板。

人物眼高为 1.62 场景单位，水平移动碰撞半径为 0.28。人物使用同一套低模部件绘制轮廓、投影和光束求交。站进光路会截断光束，接收器和光斑随之熄灭，走开后恢复。滑门首次解锁后保持开启，重置时重新上锁。

镜面有四个固定朝向。光束取各段的最近几何交点，命中镜面正面时反射一次。穿过薄滤片时保持方向，光色按线性 RGB 透射率逐通道衰减。

场景以 Y 为竖直轴，沿负 Z 方向通关。`src/scene.cpp` 创建反射室，`src/filter_room.cpp` 创建走廊与滤色室，`src/geometry.cpp` 处理射线和人物碰撞，`src/laboratory.cpp` 管理互动、开门、通关与重置。`src/renderer.cpp` 先绘制实体和光束，再混合透明玻璃。

镜面倒影通过额外的离屏渲染生成。渲染采用相对镜面反射的相机变换和镜面裁剪，倒影显示房间、人物和光束。每帧只对从当前视角可见的镜面正面生成一层倒影。[OpenGL 帧缓冲对象](https://wikis.khronos.org/opengl/Framebuffer_Object)

反射室、走廊和滤色室各有一张 2048 × 2048 的聚光灯阴影贴图，使用 PCF 过滤边缘。直接光照按距离衰减，材质通过粗糙度和金属度控制高光，设备外壳使用几何倒角。色调映射采用 Krzysztof Narkowicz 的 ACES 拟合曲线。[阴影贴图参考](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps) · [色调映射曲线](https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/)

程序可在隐藏窗口渲染一帧并保存为 PPM，便于复现预览：

```powershell
.\build\LightPathReboot.exe --capture standby.ppm
.\build\LightPathReboot.exe --view window --capture window.ppm
.\build\LightPathReboot.exe --solved --capture powered.ppm
.\build\LightPathReboot.exe --solved --blocked --capture blocked.ppm
.\build\LightPathReboot.exe --view corridor --capture corridor.ppm
.\build\LightPathReboot.exe --view filter --filter amber --capture filtered.ppm
.\build\LightPathReboot.exe --view filter --filter amber --unaligned --capture misaligned.ppm
.\build\LightPathReboot.exe --view filter --filter amber --player-blocks --capture person-blocks.ppm
.\build\LightPathReboot.exe --view mirror --capture mirror.ppm
.\build\LightPathReboot.exe --view mirror-side --capture mirror-side.ppm
.\build\LightPathReboot.exe --view reflection --portrait 5 --capture portrait.ppm
```

`--portrait N`（1–6）把镜头绕人物旋转 45° 一圈：1–4 为四向半身、5 为正面全身、6 为面部近景，用来检查轮廓和发际线。

## 项目规划

布局基准、验收目标和组内分工见[场景与关卡规划书](docs/光路重启场景与关卡规划书.docx)。
