# 光路重启

第一间光学实验室的可玩原型，使用 C++17、OpenGL 3.3 Core、GLFW、GLAD 和 GLM。工程自带依赖源码，配置时无需下载。

![光束命中接收器，实验室出口打开](preview/mechanism-solved.png)

## 编译与运行

在已将 CMake、Ninja 和 MinGW-w64 加入 PATH 的 PowerShell 中，从工程根目录执行：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
.\build\LightPathReboot.exe
```

也可选用 Visual Studio 的 CMake 生成器，并使用该生成器对应的配置目录和可执行文件。

## 第一关

- 单击窗口捕获鼠标，按 Esc 释放。
- WASD 移动。走近并瞄准镜台，准星变青后按 E 切换镜面角度。
- 光束照到接收器，出口解锁并滑开。走过门洞完成第一关。
- R 重置关卡与视角。F2 放置或移除测试挡板，可检查射线被截断时接收器是否熄灭。

人物眼高为 1.62 场景单位，水平碰撞半径为 0.28。镜面提供四个固定朝向。光束取各段的最近几何交点，命中镜面正面时反射一次。出口在接收器首次被点亮时解锁，重置才会重新上锁。

当前场景以 Y 为竖直轴，出口位于负 Z 方向。`src/scene.cpp` 创建房间并更新光路，`src/geometry.cpp` 处理射线和人物碰撞，`src/laboratory.cpp` 管理转镜、开门、通关与重置。`src/renderer.cpp` 先绘制实体，再利用场景深度绘制光束。

实验室的主聚光灯通过 2048 × 2048 的阴影贴图生成投影，着色时使用 PCF 过滤阴影边缘。接收器和出口用局部点光表达通电状态。色调映射采用 Krzysztof Narkowicz 的 ACES 拟合曲线。[阴影贴图参考](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps) · [色调映射曲线](https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/)

程序可在隐藏窗口渲染一帧并保存为 PPM，便于复现预览：

```powershell
.\build\LightPathReboot.exe --capture standby.ppm
.\build\LightPathReboot.exe --solved --capture powered.ppm
.\build\LightPathReboot.exe --solved --blocked --capture blocked.ppm
```

## 项目规划

后续的观察走廊、滤色实验室和组内分工见[场景与关卡规划书](docs/光路重启场景与关卡规划书.docx)。
