# 适配基线与集成顺序

参考主仓库 3407bd22257867df96fc458134bbed5467fa0ba9，UniXNU 0c1bac3d51a3009dca1708b15a5198f4b43d057a，XNU ac9718fb1af618d5ce8678d0dc6e8a58f252216f。各差异针对不同阶段的本机构建树。先在独立副本核对路径与上下文，逐个运行 git apply --check，缺少前置修改时停止。

1. enable 的显示启用请求先于 rate 的显示和输入改动。全屏适配针对 3200×2000 面板上实测的 (66,80,3068,1917) 矩形，触控须同步变换。
2. 在 package/GopDisplaySupport.cpp 的 native_legacy_retirement_observed 定义前引入 Rate470.inc。在 gRetireLogged 置真后调用 `startRate470();`，在 gRetirements 自增后加入 `__atomic_fetch_add(&rateFrames470,1u,__ATOMIC_RELAXED);`。核对已有代码避免重复插入。
3. gfxws 基于 NativeMetal 24d15979，参考上游 58abced63c1b03c2fe5bbbafe2eabfa22ed2621d 的 0042 优化。render470.inc 是生成组合补丁的参考片段，勿再次叠加。用 PadCenter470/terminal-pattern.sh 比较局部重绘。
4. dragchain 和 rtc470 的头文件随对应改动集成。RTC 只读，时钟校正不能保证商店登录成功。
5. sleepq 仅保留稳定路径的电源、唤醒和电池修改。不要额外启用实验性深睡队列。
