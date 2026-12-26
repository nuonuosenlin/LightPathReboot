# 光路重启

[RC1 实现简介与代码入口](docs/IMPLEMENTATION.md)

第一人称光学解谜原型，使用 C++17、OpenGL 3.3 Core、GLFW、GLAD 和 GLM。工程自带依赖源码，配置时无需下载。

## Windows RC1 · 存档和设置

[按 P 暂停并打开设置](preview/release-menu.jpg)。上下方向键选择，左右方向键调整，Enter 确认，P 或 Esc 返回。选关会从入口重新开始该关。自由实验中请按 F8 返回闯关后选关。

- 普通模式每次解锁下一关、核心重启完成或更改设置时保存。Windows 存档位于 `%LOCALAPPDATA%\LightPathReboot\profile.txt`。再次启动从最高已解锁的关卡入口开始。通关后进入已供电的核心室，按 F9 重播尾声。当前坐标、未完成关卡的仪器角度和实验参数不写入存档。
- 重玩旧关不会降低最高进度。通过直达脚本进入第三、四关时不记录闯关进度。自由实验和截图测试不会解锁关卡。
- 支持 1280 × 720、1600 × 900、1920 × 1080 三种窗口尺寸，视角灵敏度 25% 到 200%。流畅档保留抗锯齿，均衡档增加材质与天空反射，高画质再开启环境遮蔽和柔和阴影。F3 至 F7 手动开关仅在本次运行中生效。
- 色觉辅助提供[滤片实测和目标百分比](preview/release-filter.jpg)、[光谱目标标记和步骤符号](preview/release-prism.jpg)、[核心通道字母和功率格数](preview/release-core.jpg)。光束的原始色彩不变。

### 发布与回归

在仓库根目录运行 `python tools/package_windows.py build/equipment build/LightPathReboot-RC1-Windows.zip` 可打包已编译的 Windows Release 版本。替换第一个参数即可指定其他构建目录。命令行截图支持 `--menu`、`--assist` 和 `--quality 0|1|2`。配合 `--capture frame.ppm` 使用 `--benchmark` 测量 90 帧或 `--soak` 测量 3600 帧。

## 自由实验

双击解压目录中的 `Start-Experiment.cmd`，或用 `LightPathReboot.exe --sandbox` 启动。在闯关中按 F8 也可以进入。再次按 F8 返回之前的位置和进度。切换模式时会结束当前调节。自由实验的两组参数只在本次运行期间保留。

| 操作 | 用途 |
|---|---|
| F9 | 在自由实验中依次前往反射、滤光、光谱、核心实验室 |
| F10 | 在同一位置切换两组实验参数，调节设备时也可以使用 |
| R | 在自由实验中将两组恢复到出厂设置并回到第一间，不重置闯关进度 |
| 按住 V | 临时隐藏界面，松开恢复。手册和滤片操作面板打开时保留界面 |

A 组初始光路已校准，B 组初始设备未校准。两组各自保存四间实验室的镜面、棱镜、狭缝、滤片和功率设置。门始终开启，白光稳定后可以继续调节，不播放尾声。可先在 A 组移动狭缝，观察[选光范围、接收样本和临界角](preview/experiment-prism.jpg)，或在[滤片面板](preview/experiment-filter.jpg)比较各分量的透射率与目标竖线，再查看[核心输出](preview/experiment-core.jpg)。

双声道音效随角色位置和朝向变化。靠近光束会听到低音量提示音，按实际光路的最近点定位。舱门机械声按距离衰减，各实验室采用不同强度的短延迟反射。M 静音，主键盘减号和等号调音量。

![黄昏反射实验室](preview/studio-first.png)

第一关的落地窗面向[黄昏港湾](preview/bay-day.png)。西侧水域宽 288 米，通海航道朝向落日。近处有[沿岸道路与码头](preview/bay-street.png)，对岸分布着阶梯式地标塔和低层街区。在[高空连廊](preview/bay-bridge.png)和[分析室](preview/bay-analysis.png)可以从不同角度看到同一片港湾。[夜间](preview/bay-night.png)供电恢复前灯塔熄灭，[通关后](preview/bay-end.png)可看到引航灯和水面倒影。

街区在 src/harbor.hpp 中按 36 米地块生成三维体块。src/dusk.hpp 按射线穿过地块的先后次序查找最近交点，水面沿波纹扰动后的反射方向再次查询场景。[港内货船](preview/motion-harbor.jpg)沿独立航道以每秒 2.4 米航行，船体、倒影与尾流共用场景时间。截图时使用 `--scene-time 22` 可对照 22 秒后的船位，关卡供电状态保持不变。使用 `--view harbor --1080p --capture harbor.ppm` 检查窗边视角，追加 `--night` 切至夜景。

第三、四关的[狭缝色带](preview/motion-slit.jpg)按每条光线的终点和可见表面深度合成，光谱采样间隔为 2 nm。[导光棱镜](preview/motion-guide.jpg)只在光线发生全反射的转折处增加局部散射。两种效果均不参与接收器判定。

[实验台近景](preview/finish-worktop.jpg)可见分层抽屉、拉手、记录本和旋钮。台面通过粗糙度变化表现擦拭痕迹，墙板与地板边缘使用法线模拟圆角。半分辨率环境遮蔽以完整像素中心重建法线。高亮区域按饱和度调整色调映射，便于区分[狭缝色带](preview/finish-slit.jpg)和[核心白光](preview/finish-core.jpg)。[第一关全景](preview/finish-reflection.jpg)

窗玻璃保持实体碰撞，窗框、设备和人物会遮挡夕阳。漂浮尘埃与空气散射共用正交太阳阴影图。

地板和窗玻璃各使用一层实时平面倒影，地面用不同 mip 层近似粗糙反射。材质使用 [Poly Haven 贴图](assets/SOURCES.md)，按材质的实际尺度采样，地板由独立面板和下沉底托构成。主画面与倒影先在 RGBA16F 中合成，最后统一执行色调映射和 Gamma 校正。全场景使用多尺度泛光。天空、粒子和最终合成着色器见 `src/dusk.hpp`。

镜台、发射器、接收器和滤片夹具使用程序化零件。旋转刻度盘指针随镜头转动，接收器外圈从琥珀色切换到青色呼吸灯表示激活。使用 `--view emitter` 或 `--view receiver --solved` 配合 `--capture` 可查看设备特写。

`src/instruments.cpp` 按光学表面位置组装模型。`Scene::details` 只供渲染，`Scene::boxes` 保留交互和碰撞范围。`src/player.hpp` 中的 `visitSuit` 为倒影、阴影和光束遮挡提供同一套行走姿态。

![镜面实时映出人物和房间](preview/studio-mirror.png)

## 当前开发进度

当前版本已完成四关光学解谜、中文操作引导、环境音效、夜班叙事和通关演出。视觉升级已完成 A–E 与 G，最新版本统一了四关光色并改进了间接光照。

| 阶段 | 内容 | 状态 |
| --- | --- | --- |
| A | 三维城市与滨海港湾 | 完成 |
| B | 室内建筑结构细化 | 完成 |
| C | 独立材质库与表面细节 | 完成 |
| D | 实验仪器与家具精细化 | 完成 |
| E | 间接光照与环境反射 | 完成 |
| F | 人物模型与骨骼动画 | 待开发 |
| G | 美术统一与性能优化 | 完成 |

当前 159 项自动检查通过。最终工程验收与答辩准备仍待完成。

## 中文界面与引导

按 G 查看当前步骤的原理提示，再按一次显示具体解法，第三次收起。切换任务目标时自动收起。身体挡光时先移开，再查看提示。[调节界面](preview/interaction-dial.jpg) · [滤片提示](preview/interaction-filter.jpg)

前三关解锁后出现短暂的[开门反馈](preview/interaction-gate.jpg)，门楣指示灯从中心向两侧点亮。解锁后仍可自由移动。第四关白光稳定时显示两秒充能进度，保持稳定直至进入尾声。

按住 F1 查阅操作手册和当前关卡提示，松开回到游戏。H 切换设备与出口方向标记。标记只指示方向，遇到实体障碍物需要自行绕行。准星对准可操作设备后会变色，并显示设备名和按键。控制台直接使用数字键。

[开场引导](preview/hud-first.png) · [操作手册](preview/hud-manual.png) · [滤片架](preview/hud-filter.png) · [光谱读数](preview/hud-slit.png) · [核心能源室](preview/hud-core.png)

画面使用随包提供的 assets/hud.png 字形图集。修改 src/hud.cpp 的中文文案后，在项目根目录运行 python tools/hud.py 重建图集和 src/hud_glyphs.inc，再编译。生成脚本需要 Pillow 和微软雅黑，运行游戏无需 Python。

## 夜班记录与通关演出

- 第六阶段使用 Windows WinMM 输出 48 kHz 立体声。五个区域的风声和设备声随位置变化，脚步按实际位移触发。镜台、吸附、滤片、挡光、接收器、门机和供电操作各有反馈。M 静音，主键盘减号和等号调整游戏音量，失焦时静音。无音频设备时仍可解谜。
- 四个房间和连廊各有一条首次进入时显示的夜班记录。第一关西侧实验台、第二关西侧样品柜附近可读到两条附页。R 重置时清空已读记录。
- 第七阶段沿用白光稳定两秒的条件。锁定后进入 13 秒实时演出，前三秒与核心重启同步，随后镜头经过大厅、连廊和城市。引航灯与窗灯分批亮起，结尾后保留供电状态并恢复探索。空格跳过镜头，F9 在通关后重播，R 回到本次启动或手动选择的关卡入口。跳过镜头不会提前完成三秒重启。
- 使用 `--record --capture log.ppm` 检查记录，`--ending-frame 10.5 --capture skyline.ppm` 检查结尾。以 `--ending-sequence --capture frames/f` 在已有的 frames 目录中输出 24 fps 的 312 张静帧。字幕贴图 assets/records.png 已随包提供，修改文案时可在 Windows 下用 Pillow 运行 tools/captions.py 重建。

## 间接光照与环境反射

各房间的环境补光随位置平滑过渡。反射室保留暖色落日，分析室偏中性冷光，暗室降低环境亮度以突出连续光谱，核心室随充能增加青白补光。公共高光曲线与辉光强度统一处理。

屏幕空间遮蔽与近距离颜色反弹以半分辨率计算，合成时用深度加权采样保护轮廓。建筑玻璃的平面反射按粗糙度取样，动态天空探针在相机、昼夜和供电变化较小时复用缓存。屏幕空间反弹仅采样视野内可见表面。

[黄昏反射室](preview/lighting-bench.jpg) · [夜间连廊](preview/lighting-corridor.jpg) · [分析室](preview/lighting-filter.jpg) · [连续光谱](preview/lighting-prism.jpg) · [核心能源室](preview/lighting-core.jpg)

## 实验仪器与家具细化

[实验台](preview/equipment-lab-bench.jpg) · [桌面仪器](preview/equipment-worktop.jpg) · [分析室](preview/equipment-samples.jpg) · [镜台](preview/equipment-mirror.jpg) · [狭缝](preview/equipment-slit.jpg) · [导光棱镜](preview/equipment-guide.jpg) · [核心能源室](preview/equipment-core.jpg)

实验台柜体使用独立抽屉、底座和把手，办公椅包含曲面坐垫、气压杆、双轮脚轮。光学设备增加定位螺钉与端口，狭缝增加导轨和滑块，反应堆底座增加螺栓与安装板。新增可见零件通过原有细节渲染列表绘制，原碰撞体及光学求交面负责交互和解谜。

## 表面材质库

[墙板与拉丝盖板](preview/surface-service.jpg) · [实验台与纸页](preview/surface-worktop.jpg) · [镜台](preview/surface-mirror.jpg) · [门锁](preview/surface-lock.jpg) · [玻璃连廊](preview/surface-corridor.jpg)

src/materials.hpp 定义 13 种表面材质和默认回退值。包括环氧地坪、细灰泥、喷涂层、拉丝铝、缎面钢、铜合金、塑料、橡胶、织物、纸张、建筑玻璃、覆层台面和防滑钢板。材质由场景零件指定，启动时程序生成细节纹理。F3 可切换表面细节。玻璃擦痕仅用于建筑窗面，棱镜和滤片的光学参数保持原样。近景截图可使用 `--view worktop` 或 `--view lock` 配合 `--capture frame.ppm`。

## 室内建筑细化

[实验室](preview/fitout-lab.jpg) · [吊顶与风口](preview/fitout-ceiling.jpg) · [墙面检修盖板](preview/fitout-service.jpg) · [连廊](preview/fitout-bridge.jpg) · [分析室](preview/fitout-filter.jpg) · [光谱暗室](preview/fitout-prism.jpg) · [能源室](preview/fitout-hall.jpg) · [玻璃井盖](preview/fitout-pit.jpg)

src/architecture.cpp 生成架空地板、墙板、检修盖板、吊顶、风口、玻璃外片及门框。分块地板保留连续碰撞面，面板间隙为 11 毫米。三道双扇门的锁件跟随门扇，进入墙内时按门框裁切。新增构件用于实景、阴影和反射绘制，解谜和人物移动仍采用原来的碰撞体。

用 `--view door` 查看[关门](preview/fitout-gate.jpg)，附加 `--half-open` 查看[半开](preview/fitout-half.jpg)，附加 `--solved` 查看[全开](preview/fitout-open.jpg)。另有 `--view ceiling` 和 `--view service`，均配合 `--capture frame.ppm` 使用。

## 场景与渲染更新

四关采用相同的连续光学交互和通关规则。场景道具和建筑细节集中在 `src/interiors.cpp`，大型设备有碰撞体。

| 区域 | 可观察的细节 |
|---|---|
| 01 反射室 | [黄昏实验台](preview/studio-lab-bench.png)、光具座、记录纸、工具和座椅 |
| 02 光谱分析室 | [冷白灯阵列](preview/studio-filter.png)、[滤片样本和监测屏](preview/studio-samples.png)。壁面图表是环境装饰，测量请看操作面板 |
| 03 暗室 | [封闭遮光墙和局部照明](preview/studio-prism.png)，保留隔墙的波长铭牌 |
| 04 能源室 | [9.8 米挑高与环形检修平台](preview/studio-hall.png)、供能立管、[玻璃盖板下的反应堆井](preview/studio-well.png)。检修平台只作上层建筑展示，玩家沿地面行走 |

棱镜外观在主视角使用一次屏幕空间折射，取样自不透明场景和体积光束的 HDR 副本。画面以外的信息和多层透明物体之间的反复折射无法恢复。镜中玻璃使用环境近似。解谜光路仍按波长追踪。各房间采用不同的地面粗糙度，暗室和能源室省去不可见的玻璃幕墙反射渲染。后处理对高亮进行压缩并限制泛光。

新增截图机位 `--view lab-bench`、`--view samples`、`--view hall` 和 `--view well`，均可配合 `--1080p --capture 文件名.ppm`。最后两项可配合 `--solved` 查看重启场景。

## 高空连廊

![连廊晚霞](preview/skybridge.png)

第一关首次通电时，接收器释放粒子，地面导光线、滑门和六段连廊灯带依次启动，约 4.5 秒后第二关入口完全打开。日落动画持续 32 秒，[入夜后](preview/studio-corridor.png)回头走不会改变时间。按 R 可重置。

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

## 连续调节

![狭缝导轨和实时位移刻度](preview/studio-slit.png)

| 操作 | 效果 |
|---|---|
| 靠近装置，准星变青后按 E | 锁定设备，切到能看清光路的操作视角 |
| 按住鼠标左键横拖 | 向右增大，向左减小。镜台和棱镜在每 5°、狭缝在每 50 mm 刻度附近轻微吸附 |
| Shift + 左键横拖 | 以普通速度的 1/8 调节，暂时关闭刻度吸附 |
| 滚轮或左右方向键 | 每格或每次按键微调 0.1° 或 1 mm，可脱离吸附点 |
| G | 依次显示原理提示、具体解法和收起提示 |
| X | 仅复位正在操作的装置，保留其他设备和已解锁的门 |
| 按住 Tab | 调节时看原第一人称视角，松开恢复操作视角 |
| E 或回车 | 保留设置，退出调节。Esc 还会释放鼠标 |

拖动时实时显示光路。松开左键并等装置停稳后，接收器才会触发开门或充能。SNAP 表示吸附到刻度，不代表光路正确。出现 BODY BLOCK 时，请退出调节，移到光路旁再操作。刻度栏以 DEG 表示角度、MM 表示毫米。

## 四关玩法

- 单击窗口捕获鼠标，按 Esc 释放。
- 第一关用 WASD 沿青色地标走到镜台，瞄准后按 E。琥珀色虚线是镜面法线，面板显示入射角与反射角。观察接收器上方的分段指示条，调节至光束命中，松手解锁。[反射教学](preview/hud-dial.png)
- 沿灯带走过 12 米连廊，从尽头左侧观察窗查看滤色室，进入 02 下方右侧的自动门。沿白光找到带一道灯条的一号镜，按 E 后拖动镜面，将光束引向带两道灯条的二号镜，再转动二号镜照向滤片。
- 第二关瞄准滤片架按 E。点击滤片或按 1–5 装卸，可同时插入多片。比较目标和透射色块，亮条表示滤片组的平均透射率。烟灰滤片会降低能量，即使颜色相近也可能无法解锁。C 清空，E 或回车退出，Esc 还会释放鼠标。若未命中接收器，检查镜面和身体遮挡。
- 第三关依次靠近青色分光台、橙色狭缝板和紫色导光台，瞄准后按 E 操作。在行走状态按住 Tab 查看光路，松开返回。人物不会随观察镜头移动，按 E 仍操作原来瞄准的设备。沿青色灯带穿过 04 门进入核心能源室。
- 第四关分别完成红路双反射、绿路色散选光和全反射、蓝路滤光反射。读出各路输出数值后再操作控制台。
- R 回到本次启动或手动选择的关卡入口和视角。F2 放置或移除第一关的测试挡板。

人物眼高为 1.62 场景单位，水平移动碰撞半径为 0.28。人物使用同一套低模部件绘制轮廓、投影和光束求交。站进光路会截断光束，接收器和光斑随之熄灭，走开后恢复。滑门首次解锁后保持开启，重置时重新上锁。

镜面在各自的机械限位内连续旋转。光束取各段的最近几何交点，最多反射 8 次，每次保留 90% 光能。第二关要求两次反射后穿过滤片，目标透射率为 100%、48%、11%，接收器对每个线性通道允许约 0.066 的绝对误差。穿过薄滤片时保持方向，光色按线性 RGB 透射率逐通道衰减。

![可叠加滤片架](preview/studio-amber.png)

`src/volume.hpp` 将每段光路视为有端面的圆柱。片元着色器计算视线与圆柱的交区间，用近裁剪面、当前视角的不透明深度和反射裁剪面限制积分范围。三层高斯密度建模亮芯和光晕，采用误差函数近似进行解析积分，并限制轴向眩光。该方法近似单次散射，不模拟多次介质散射。

两间实验室均以有限线光源近似照亮附近表面。光路高度附近布置了 36,000 个额外的浮尘采样点，按世界坐标漂移，只有靠近有效光段的粒子才显亮。设备底座与双脚附近的接触阴影由距离估计。滤片采用菲涅尔反射与透明混合。

截图模式支持 `--view impact --filter amber` 和 `--view impact --filter blue`，用于比较科研服受光。`--view axial` 将相机放到光束中心，检查沿轴方向的过曝。以上均需配合 `--capture 文件名.ppm`。

场景以 Y 为竖直轴，沿负 Z 方向通关。`src/scene.cpp` 创建反射室，`src/filter_room.cpp` 创建走廊与滤色室，`src/geometry.cpp` 处理射线和人物碰撞，`src/laboratory.cpp` 管理互动、开门、通关与重置。`src/renderer.cpp` 先绘制实体和光束，再混合透明玻璃。

镜面倒影通过额外的离屏渲染生成。渲染采用相对镜面反射的相机变换和镜面裁剪，倒影显示房间、人物和光束。每帧只对从当前视角可见的镜面正面生成一层倒影。[OpenGL 帧缓冲对象](https://wikis.khronos.org/opengl/Framebuffer_Object)

按沿走廊方向的距离选取至多三盏聚光灯，分别使用 2048 × 2048 的阴影贴图，并保留独立的日光阴影层。聚光灯切换时按距离差淡入。使用 PCSS 搜索遮挡物并据此调整 PCF 过滤半径。直接光照按距离衰减，材质通过粗糙度和金属度控制高光，设备外壳使用几何倒角。色调映射采用 Krzysztof Narkowicz 的 ACES 拟合曲线。[阴影贴图参考](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps) · [色调映射曲线](https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/)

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

## 03 光谱迷阵

![选取绿光并绕过隔墙](preview/studio-prism.png)

可双击构建目录的 `Start-Prism.cmd` 或运行 `LightPathReboot.exe --start-prism` 直达第三关。直达模式的 R 会重新开始第三关。默认从第一关启动时可按原路线连续完成四关。

`src/prism.cpp` 使用等边三角形的三个外法线构造棱镜，光学求交和显示网格共用同一组平面。白光从空气进入棱镜后，以 2 nm 为步长采样 380–780 nm，共 201 个波长。每个波长按自身折射率和斯涅尔定律追踪到下一界面，超过临界角则在棱镜内全反射（TIR）。遮挡逐波长计算，玩家可只挡住光谱的一部分。

折射率采用连续的游戏校准曲线。450、540、640 nm 处分别为 1.62、1.56、1.50。中段采用二次多项式，两端平滑延伸。色散经过放大，便于在室内观察。波长通过近似色表转换为线性 RGB。模型未标定具体玻璃或人眼响应，也未模拟每个界面的菲涅尔能量分配。

`src/volume.hpp` 根据相邻出射方向的夹角和传播距离调整高斯光束宽度与亮度，以重建连续色带。主视图与倒影复用同一批光束实例，表面补光和浮尘使用较稀疏的波长采样。

### 四步通关

1. 在青色圆台转动三棱镜，观察白光在遮光板上展开的完整光谱。
2. 观察隔墙上的绿色波长铭牌。瞄准橙色框架按 E 后横拖移动狭缝。两块挡板之间的开口宽 11.4 cm，光谱尺上的游标与 BAND NM 显示实际通过的波段。[狭缝特写](preview/studio-slit.png)
3. 从遮光板右边绕到紫色圆台，瞄准直角棱镜并按住 Tab 查看墙后视角。按 E 后横拖转动棱镜，让绿光在玻璃内部发生全反射，绕过实体隔墙。[墙后光路](preview/studio-guide.png)
4. 隐藏接收器检测 534–546 nm 的 7 个样本。完整分光后，至少 5 个样本通过狭缝、在导光棱镜内全反射并命中有效孔径，出口才会解锁。玩家能遮住入射、选光或导光后的光束。开门后再次遮挡会熄灭接收器，门仍保持开启。

状态栏显示透射波段、目标波长与分光、选光、导光、接收四步进度。目标光抵达导光棱镜后，面板显示内部入射角和临界角。发生漏光时可增大入射角，出现全反射后还需瞄准接收器。

<details><summary>查看解法</summary>

参考设置为青色分光台入射角 40°、橙色狭缝板位移 0 mm、紫色导光台偏角 0°。让开光路，等待门开启。

</details>

```powershell
.\build\studio\LightPathReboot.exe --view prism --solved --panel --capture prism.ppm
.\build\studio\LightPathReboot.exe --view prism-close --solved --capture close.ppm
.\build\studio\LightPathReboot.exe --view slit --solved --capture slit.ppm
.\build\studio\LightPathReboot.exe --view guide --solved --capture guide.ppm
```

## 04 核心能源室

![三束光汇入能源核心，白光接通顶棚](preview/studio-core.png)

双击构建目录下的 `Start-Core.cmd` 或运行 `LightPathReboot.exe --start-core` 直达第四关。左键捕获鼠标，按住 Tab 俯视光路。R 在直达模式下重置第四关。

1. 红路从左后方的红色发射器出发。先调后方中继镜，再调靠近入口的第二面镜，让红光绕开挡板。
2. 绿路在后墙，依次校准右侧的三棱镜、中央狭缝、左侧直角棱镜。选择 540 nm 附近的绿光。注意让开光路，观察到达核心的能量。[绿路分光台](preview/puzzle-split.png)
3. 蓝路从右侧白光源出发，用滤片架叠加滤片并调节反射镜。蓝光要有足够能量，也要尽量去除红光和绿光。
4. 回到入口一侧，瞄准带三列彩灯的控制台。按 1 从红移一格到绿，按 2 从绿移一格到蓝，按 3 从蓝移一格到红。总功率固定为九格，各路保留一到五格。观察核心的混合色，将三路调成等强白光。 面板上的读数以标称输出为 100，投入格数相同也可能因狭缝偏移而失衡。
5. 保持白光两秒。中断会清空充能。白光锁定后，实验室用三秒依次点亮灯环，重启完成后播放结尾演出。 红路按两次镜面反射衰减，蓝路按滤片透射率和一次反射衰减，绿路按七个目标样本的到达比例折算。三路的标称输出均校准到 0.81，实际每路需落在 0.68–0.86 才可充能。该范围是游戏容差。

<details><summary>查看解法</summary>

红路后镜 135°、前镜 -135°。绿路入射角 40°、狭缝 0 mm、导光偏角 0°。蓝路插入 CYAN 和 VIOLET，镜面调至 -45°。瞄准控制台按 1、1、2、2，把 5、3、1 调成 3、3、3。第二关的琥珀色组合为 GOLD 和 ROSE。

</details>

```powershell
.\build\studio\LightPathReboot.exe --view core --panel --capture core.ppm
.\build\studio\LightPathReboot.exe --view core --solved --player-blocks --panel --capture interrupted.ppm
.\build\studio\LightPathReboot.exe --view core-close --solved --capture reboot.ppm
```

## 可选通关测试

```powershell
cmake -S . -B build -DLIGHTPATH_TESTS=ON
cmake --build build --target BridgeTest
ctest --test-dir build --output-on-failure
```

## 项目规划

布局基准、验收目标和组内分工见[场景与关卡规划书](docs/光路重启场景与关卡规划书.docx)。
