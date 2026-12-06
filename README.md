# 光路重启

第一人称光学解谜原型，使用 C++17、OpenGL 3.3 Core、GLFW、GLAD 和 GLM。工程自带依赖源码，配置时无需下载。

![白光通过琥珀色滤片，接收器点亮并打开最终出口](preview/filter-amber.png)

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
- 从走廊左侧玻璃观察滤色室，再从右侧入口走进去。瞄准滤片或控制台，按 E 在透明、蓝色、琥珀色之间循环切换。
- 通光段的颜色和接收端光斑一起变化。最终接收器要求琥珀色，滑门开启后走过门洞即通关。
- R 重置两关与视角。F2 放置或移除第一关的测试挡板。

人物眼高为 1.62 场景单位，水平移动碰撞半径为 0.28。人物使用同一套低模部件绘制轮廓、投影和光束求交。站进光路会截断光束，接收器和光斑随之熄灭，走开后恢复。滑门首次解锁后保持开启，重置时重新上锁。

镜面有四个固定朝向。光束取各段的最近几何交点，命中镜面正面时反射一次。穿过薄滤片时保持方向，光色按线性 RGB 透射率逐通道衰减。

场景以 Y 为竖直轴，沿负 Z 方向通关。`src/scene.cpp` 创建反射室，`src/filter_room.cpp` 创建走廊与滤色室，`src/geometry.cpp` 处理射线和人物碰撞，`src/laboratory.cpp` 管理互动、开门、通关与重置。`src/renderer.cpp` 先绘制实体和光束，再混合透明玻璃。

反射室、走廊和滤色室各有一张 2048 × 2048 的聚光灯阴影贴图，使用 PCF 过滤边缘。直接光照按距离衰减，材质通过粗糙度和金属度控制高光，设备外壳使用几何倒角。色调映射采用 Krzysztof Narkowicz 的 ACES 拟合曲线。[阴影贴图参考](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps) · [色调映射曲线](https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/)

程序可在隐藏窗口渲染一帧并保存为 PPM，便于复现预览：

```powershell
.\build\LightPathReboot.exe --capture standby.ppm
.\build\LightPathReboot.exe --solved --capture powered.ppm
.\build\LightPathReboot.exe --solved --blocked --capture blocked.ppm
.\build\LightPathReboot.exe --view corridor --capture corridor.ppm
.\build\LightPathReboot.exe --view filter --filter amber --capture filtered.ppm
.\build\LightPathReboot.exe --view filter --filter amber --player-blocks --capture person-blocks.ppm
```

## 项目规划

布局基准、验收目标和组内分工见[场景与关卡规划书](docs/光路重启场景与关卡规划书.docx)。
