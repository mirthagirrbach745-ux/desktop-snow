# 桌面飘雪 · Desktop Snow

雪落在 Windows 任务栏上，慢慢积起来，可以滚雪球、堆雪人。换个天气，雪人会撑伞、戴墨镜、提灯笼，8 种天气各有各的玩法。

![演示：滚雪球堆雪人，下雨撑伞，雨后彩虹，夜里连星座](docs/demo.gif)

**English**: A tiny desktop toy for Windows. Snow piles up on your taskbar. Roll snowballs, build a snowman, then switch between eight kinds of weather, each with its own thing to play with. Grab the zip from [Releases](../../releases/latest), unzip, double-click. The menu is in Chinese.

## 下载

到 [Releases](../../releases/latest) 下载 zip，解压后双击 `桌面飘雪.exe`，不用安装。需要 64 位的 Windows 10 或 11。

程序没有数字签名，第一次打开时 Windows 可能提示“已保护你的电脑”，点“更多信息”，再点“仍要运行”。

想关掉，就再双击一次，或者右键托盘里的雪人图标 → 退出。

## 怎么玩

右键托盘里的雪人图标 → 天气：

| | |
|---|---|
| ![雪天](docs/snow.png)<br>**雪天**：按住积雪拖动，滚出雪球；球叠球就成了雪人。点一下雪人会散掉。 | ![雨天](docs/rain.png)<br>**雨天**：雪化成水，雪人撑着伞慢慢化掉。可以拿走他的伞，点水面放纸船。 |
| ![雷雨](docs/storm.png)<br>**雷雨**：拖动乌云，点一下劈闪电，专劈底下最高的东西。 | ![大风](docs/wind.png)<br>**大风**：拉风筝，拉太远会断线。猛甩鼠标，风就换个方向吹。 |
| ![晴天](docs/sun.png)<br>**晴天**：拖着太阳走，照到哪里，哪里的雪就化、花就开。 | ![晴夜](docs/night.png)<br>**晴夜**：鼠标划过星星连成星座，连成一圈就下流星雨。 |
| ![多云](docs/cloud.png)<br>**多云**：按住云挤出雨来，两朵云合到一起会变成雷云。 | ![雾天](docs/fog.png)<br>**雾天**：用鼠标擦开雾，找躲在里面的兔子。 |

天气之间会互相影响：

- 积水遇到下雪会结冰，雪球在冰上滑得更远。
- 雪人化完会剩下胡萝卜和树枝，再下雪就从那里长回来。
- 雨后出太阳有彩虹。晒开的花，夜里会合上。
- 起风会卷走雨伞，把雪吹成堆，推着纸船走。
- 雾里找到三次的兔子，雾散了也会留下来陪雪人。

## 跟着真实天气变

右键图标 → 天气 → 跟随真实天气。

读的是任务栏上“小组件”按钮里的天气文字，所以需要 Windows 11，并且任务栏上显示着小组件。程序自己不联网，也不需要位置。白天黑夜按日期和时间估算。这时雪人化得很慢，要几十分钟到几小时，晴朗的夜里会慢慢长回来。

## 不打扰

- 鼠标平时完全穿透，只有指在雪、雪人、水面这些东西上才接住点击。
- 太阳、云、风筝压在别的窗口上时会变淡，点击归窗口。想玩它们，先露出桌面，或者从菜单里选一次天气，之后一分钟内可以直接抓。
- 有全屏程序时自动隐藏。只在主显示器上显示。

在 2560×1440 的 Windows 11 上实测：独占内存约 7 MB（算上系统共享的是 24–47 MB）；不动时 CPU 占单核的 0.2–2%，玩的时候 3–5%。

## 卸载

如果勾过“开机自动启动”，先取消，再退出，然后删掉文件。设置存在注册表 `HKCU\Software\DesktopSnow`。

## 自己编译

需要 [MinGW-w64](https://www.mingw-w64.org/) 的 `g++`（C++17，用 8.1 编译过），不依赖别的库。

```powershell
.\build.ps1          # 生成 DesktopSnow.exe
.\build.ps1 -Test    # 先不开窗口把每种天气玩一遍，都对了再生成
```

画面全部由代码画成小贴图，移动、旋转和透明度交给系统合成器（DirectComposition），不整屏重画，所以占用很低。

| 文件 | 内容 |
|---|---|
| [snow.cpp](snow.cpp) | 窗口、托盘菜单、读天气 |
| [src/gfx.h](src/gfx.h) | 画图和系统合成器 |
| [src/world.h](src/world.h) | 各种天气的参数、积雪和积水 |
| [src/snowman.h](src/snowman.h) | 雪球、雪人、碎屑 |
| [src/props.h](src/props.h) | 雨伞、灯笼、风筝、纸船 |
| [src/garden.h](src/garden.h) | 花草、蝴蝶、萤火虫、兔子 |
| [src/sky.h](src/sky.h) | 雨雪落叶、太阳月亮、星星、云、雾 |
| [src/play.h](src/play.h) | 鼠标操作和每一帧的推进 |
| [src/test.h](src/test.h) | 离屏测试 |

## 说明

灵感来自 claude.ai 的冬日飘雪装饰，画面是重新用代码画的。这是个人作品，和 Anthropic 没有关系。

## 许可证

[MIT](LICENSE)：可以自由使用、修改和再发布，保留版权声明就行。
